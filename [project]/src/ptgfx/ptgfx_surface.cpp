// ptgfx_surface.cpp - DirectDraw emulation: pixel formats, surfaces, blits,
// GetDC/text overlay, presenting, and the IDirectDraw4 object.
// See ptgfx.h for the overall design.

#include <stdio.h>
#include <math.h>
#include "ptgfx_internal.h"
#ifdef PT_WEB
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

PtGLState	g_PtGL;
PtFormat	g_PtDisplayFormat;
static DWORD g_PtDisplayW = 800, g_PtDisplayH = 600;


//////////////////////////////////////////////////////////////////////////////
// PtFormat
//////////////////////////////////////////////////////////////////////////////
static int MaskShift( DWORD m ) { int s = 0; if ( !m ) return 0; while ( !(m&1) ) { m >>= 1; s++; } return s; }
static int MaskBits( DWORD m )  { int b = 0; m >>= MaskShift( m ); while ( m&1 ) { m >>= 1; b++; } return b; }

void PtFormat::SetRGB( DWORD nBpp, DWORD r, DWORD g, DWORD b, DWORD a )
{
	bpp = nBpp;
	mask[0] = r; mask[1] = g; mask[2] = b; mask[3] = a;
	for ( int i=0; i<4; i++ ) { shift[i] = MaskShift( mask[i] ); bits[i] = MaskBits( mask[i] ); }
}

void PtFormat::Set( const DDPIXELFORMAT &pf )
{
	if ( pf.dwFlags & DDPF_ZBUFFER ) { SetRGB( pf.dwZBufferBitDepth ? pf.dwZBufferBitDepth : 16, 0, 0, 0, 0 ); return; }
	SetRGB( pf.dwRGBBitCount ? pf.dwRGBBitCount : 16, pf.dwRBitMask, pf.dwGBitMask, pf.dwBBitMask,
		(pf.dwFlags & DDPF_ALPHAPIXELS) ? pf.dwRGBAlphaBitMask : 0 );
}

void PtFormat::ToDDPF( DDPIXELFORMAT *pf ) const
{
	ZeroMemory( pf, sizeof(DDPIXELFORMAT) );
	pf->dwSize = sizeof(DDPIXELFORMAT);
	pf->dwFlags = DDPF_RGB | ( mask[3] ? DDPF_ALPHAPIXELS : 0 );
	pf->dwRGBBitCount = bpp;
	pf->dwRBitMask = mask[0]; pf->dwGBitMask = mask[1]; pf->dwBBitMask = mask[2];
	pf->dwRGBAlphaBitMask = mask[3];
}

DWORD PtFormat::Read( const BYTE *p ) const
{
	switch ( bpp ) {
	case 16: return *(const WORD *)p;
	case 24: return p[0] | (p[1]<<8) | (p[2]<<16);
	case 32: return *(const DWORD *)p;
	}
	return *p;
}

void PtFormat::Write( BYTE *p, DWORD raw ) const
{
	switch ( bpp ) {
	case 16: *(WORD *)p = (WORD)raw; break;
	case 24: p[0] = (BYTE)raw; p[1] = (BYTE)(raw>>8); p[2] = (BYTE)(raw>>16); break;
	case 32: *(DWORD *)p = raw; break;
	default: *p = (BYTE)raw;
	}
}

static inline DWORD Expand( DWORD raw, DWORD mask, int shift, int bits, DWORD def )
{
	if ( !mask ) return def;
	DWORD c = (raw & mask) >> shift;
	DWORD maxv = (1u<<bits) - 1;
	return ( c*255 + maxv/2 ) / maxv;
}

DWORD PtFormat::ToRGBA( DWORD raw ) const
{
	DWORD r = Expand( raw, mask[0], shift[0], bits[0], 0 );
	DWORD g = Expand( raw, mask[1], shift[1], bits[1], 0 );
	DWORD b = Expand( raw, mask[2], shift[2], bits[2], 0 );
	DWORD a = Expand( raw, mask[3], shift[3], bits[3], 255 );
	return r | (g<<8) | (b<<16) | (a<<24);
}

static inline DWORD Pack( DWORD c8, DWORD mask, int shift, int bits )
{
	if ( !mask ) return 0;
	DWORD maxv = (1u<<bits) - 1;
	return ( ((c8*maxv + 127)/255) << shift ) & mask;
}

DWORD PtFormat::FromRGBA( DWORD rgba ) const
{
	return Pack( rgba&0xFF, mask[0], shift[0], bits[0] ) | Pack( (rgba>>8)&0xFF, mask[1], shift[1], bits[1] ) |
		   Pack( (rgba>>16)&0xFF, mask[2], shift[2], bits[2] ) | Pack( rgba>>24, mask[3], shift[3], bits[3] );
}

//////////////////////////////////////////////////////////////////////////////
// PtTexture: IDirect3DTexture2 view of a surface
//////////////////////////////////////////////////////////////////////////////
STDMETHODIMP_(HRESULT) PtTexture::QueryInterface( REFIID riid, LPVOID FAR * ppvObj ) { return m_pSurface->QueryInterface( riid, ppvObj ); }
STDMETHODIMP_(ULONG) PtTexture::AddRef()  { return m_pSurface->AddRef(); }
STDMETHODIMP_(ULONG) PtTexture::Release() { return m_pSurface->Release(); }

//////////////////////////////////////////////////////////////////////////////
// PtSurface
//////////////////////////////////////////////////////////////////////////////
PtSurface::PtSurface()
{
	ZeroMemory( &m_Desc, sizeof(m_Desc) );
	ZeroMemory( &m_Format, sizeof(m_Format) );
	m_Kind = PTSURF_PLAIN;
	m_pPixels = 0; m_Pitch = 0;
	m_pAttached = 0;
	m_bKeepCPU = FALSE; m_bCompact = FALSE; m_pMipRoot = 0; m_MipLevel = 0;
	m_pPacked = 0; m_PackedSize = 0; m_bPacked16 = FALSE;
	m_Texture.m_pSurface = this;
	m_dwLockFlags = 0;
	m_bHasSrcKey = FALSE;
	ZeroMemory( &m_SrcKey, sizeof(m_SrcKey) );
	m_GLTex = 0; m_bDirty = TRUE; m_bGPUNewer = FALSE; m_ColorGen = 0; m_FBO = 0; m_DepthRB = 0;
	m_PhysW = m_PhysH = 0;
	m_hDC = 0; m_hDIB = 0; m_hOldBmp = 0; m_pDIBBits = 0;
}

//////////////////////////////////////////////////////////////////////////////
// Textures the game loaded but has not drawn yet. Most never are (window art, models and
// ground out of sight), and their pixels were the biggest part of the program's memory. So
// they wait packed: in Standard quality cut to the 16 bits it shows anyway, then a small
// byte-oriented LZ (LZ4's block layout), fast enough to undo at the first draw.
//////////////////////////////////////////////////////////////////////////////
static DWORD Load32( const BYTE *p ) { DWORD v; memcpy( &v, p, 4 ); return v; }
static BYTE *PutLen( BYTE *o, size_t n ) { for ( ; n>=255; n-=255 ) *o++ = 255; *o++ = (BYTE)n; return o; }

// dst holds at least n + n/255 + 16 bytes; returns the packed size
static size_t LzPack( const BYTE *src, size_t n, BYTE *dst )
{
	enum { BITS = 12 };
	DWORD table[1<<BITS] = { 0 };				// position+1 of the last place with this hash
	BYTE *o = dst;
	size_t p = 0, lit = 0, miss = 0;
	while ( p+4<=n ) {
		DWORD v = Load32( src+p ), h = ( v*2654435761u ) >> ( 32-BITS );
		size_t c = table[h];
		table[h] = (DWORD)( p+1 );
		if ( !c || p-(c-1)>0xFFFF || Load32( src+c-1 )!=v ) { p += 1 + ( miss++ >> 6 ); continue; }
		miss = 0;
		size_t m = c-1, len = 4, nl = p-lit;
		while ( p+len<n && src[m+len]==src[p+len] ) len++;
		*o++ = (BYTE)( ( nl<15 ? nl : 15 )<<4 | ( len-4<15 ? len-4 : 15 ) );
		if ( nl>=15 ) o = PutLen( o, nl-15 );
		memcpy( o, src+lit, nl ); o += nl;
		*o++ = (BYTE)( p-m ); *o++ = (BYTE)( ( p-m )>>8 );
		if ( len-4>=15 ) o = PutLen( o, len-4-15 );
		p += len;
		lit = p;
	}
	size_t nl = n-lit;							// the rest: no match after it
	*o++ = (BYTE)( ( nl<15 ? nl : 15 )<<4 );
	if ( nl>=15 ) o = PutLen( o, nl-15 );
	memcpy( o, src+lit, nl ); o += nl;
	return o-dst;
}

static BOOL LzUnpack( const BYTE *src, size_t n, BYTE *dst, size_t size )
{
	const BYTE *end = src+n;
	size_t o = 0;
	while ( src<end ) {
		BYTE tok = *src++;
		size_t nl = tok>>4, len = ( tok&15 )+4;
		if ( nl==15 ) { BYTE b; do { if ( src>=end ) return FALSE; b = *src++; nl += b; } while ( b==255 ); }
		if ( nl>(size_t)( end-src ) || nl>size-o ) return FALSE;
		memcpy( dst+o, src, nl ); o += nl; src += nl;
		if ( src==end ) break;
		if ( end-src<2 ) return FALSE;
		size_t off = src[0] | src[1]<<8; src += 2;
		if ( ( tok&15 )==15 ) { BYTE b; do { if ( src>=end ) return FALSE; b = *src++; len += b; } while ( b==255 ); }
		if ( !off || off>o || len>size-o ) return FALSE;
		for ( ; len; len--, o++ ) dst[o] = dst[o-off];
	}
	return o==size;
}

void PtSurface::PackCPU()
{
	if ( !m_pPixels || m_pPacked || m_GLTex || m_FBO || m_bKeepCPU || m_hDC || m_Kind!=PTSURF_PLAIN ) return;
	size_t px = (size_t)Width()*Height(), size = (size_t)m_Pitch*Height();
	BOOL b16 = g_PtColor16 && m_Format.bpp==32 && !m_bHasSrcKey;
	WORD *p16 = 0;
	if ( b16 ) {
		p16 = (WORD *)malloc( px*2 );
		if ( !p16 ) return;
		WORD *d = p16;
		for ( int y=0; y<Height(); y++ ) {
			const BYTE *src = m_pPixels + y*m_Pitch;
			for ( int x=0; x<Width(); x++, src+=4 ) {
				DWORD p = m_Format.ToRGBA( m_Format.Read( src ) ), r = p & 0xFF, g = (p>>8) & 0xFF, b = (p>>16) & 0xFF, a = p>>24;
				*d++ = m_Format.mask[3] ? (WORD)( (r>>4)<<12 | (g>>4)<<8 | (b>>4)<<4 | a>>4 ) : (WORD)( (r>>3)<<11 | (g>>2)<<5 | b>>3 );
			}
		}
		size = px*2;
	}
	BYTE *out = (BYTE *)malloc( size + size/255 + 16 );
	if ( out ) {
		m_PackedSize = (DWORD)LzPack( b16 ? (BYTE *)p16 : m_pPixels, size, out );
		m_pPacked = (BYTE *)malloc( m_PackedSize );		// (a block of its own: realloc would leave holes)
		if ( m_pPacked ) {
			memcpy( m_pPacked, out, m_PackedSize );
			m_bPacked16 = b16;
			FreeCPU();
		}
		free( out );
	}
	free( p16 );
}

// into m_pPixels, already allocated
void PtSurface::UnpackCPU()
{
	size_t px = (size_t)Width()*Height();
	BOOL bOK;
	if ( m_bPacked16 ) {
		WORD *p16 = (WORD *)malloc( px*2 ), *s = p16;
		bOK = p16 && LzUnpack( m_pPacked, m_PackedSize, (BYTE *)p16, px*2 );
		for ( int y=0; bOK && y<Height(); y++ ) {
			BYTE *dst = m_pPixels + y*m_Pitch;
			for ( int x=0; x<Width(); x++, dst+=4 ) {
				DWORD p = *s++, r, g, b, a = 255;
				if ( m_Format.mask[3] ) { r = (p>>12)*17; g = ((p>>8)&15)*17; b = ((p>>4)&15)*17; a = (p&15)*17; }
				else { r = (p>>11)<<3; g = ((p>>5)&63)<<2; b = (p&31)<<3; }
				m_Format.Write( dst, m_Format.FromRGBA( r | g<<8 | b<<16 | a<<24 ) );
			}
		}
		free( p16 );
	}
	else bOK = LzUnpack( m_pPacked, m_PackedSize, m_pPixels, (size_t)m_Pitch*Height() );
	if ( !bOK ) PtGL_Log( "texture %dx%d: cannot unpack", Width(), Height() );
	free( m_pPacked );
	m_pPacked = 0;
}

// The game finished loading this texture (smTexture.cpp new_smCreateTexture), on any thread,
// and has not handed it to the drawing code yet.
void PtGfx_TextureLoaded( LPDIRECTDRAWSURFACE4 lpSurface )
{
	for ( PtSurface *s = (PtSurface *)lpSurface; s; s = s->m_pAttached ) s->PackCPU();
}

//////////////////////////////////////////////////////////////////////////////
// Only the thread that made the GL context can use it, but the game also deletes textures
// on its loader threads: their GL objects wait here for the next frame (they used to leak).
//////////////////////////////////////////////////////////////////////////////
#include <mutex>
#include <vector>
static DWORD s_GLThread = 0;					// set by PtGfx_InitGL
struct PtDeadGL { GLuint tex, fbo, rb; };
static std::mutex s_DeadLock;
static std::vector<PtDeadGL> s_Dead;

static void DeleteGL( const PtDeadGL &d )
{
	PtGfx_Flush();							// (a kept draw may still use it)
	if ( d.tex ) glDeleteTextures( 1, &d.tex );
	if ( d.fbo ) glDeleteFramebuffers( 1, &d.fbo );
	if ( d.rb ) glDeleteRenderbuffers( 1, &d.rb );
}

static void FlushDeadGL()
{
	std::vector<PtDeadGL> dead;
	{
		std::lock_guard<std::mutex> lock( s_DeadLock );
		dead.swap( s_Dead );
	}
	for ( const PtDeadGL &d : dead ) DeleteGL( d );
}

PtSurface::~PtSurface()
{
	if ( g_PtGL.pBack==this ) g_PtGL.pBack = 0;
	if ( g_PtGL.pPrimary==this ) g_PtGL.pPrimary = 0;
	if ( g_PtGL.pRenderTarget==this ) g_PtGL.pRenderTarget = g_PtGL.pBack;
	for ( PtSurface *s = m_pAttached; s; s = s->m_pAttached ) if ( s->m_pMipRoot==this ) s->m_pMipRoot = 0;
	if ( m_pAttached ) m_pAttached->Release();
	if ( m_hDC ) { SelectObject( m_hDC, m_hOldBmp ); DeleteDC( m_hDC ); }
	if ( m_hDIB ) DeleteObject( m_hDIB );
	if ( g_PtGL.bContext && ( m_GLTex || m_FBO || m_DepthRB ) ) {
		PtDeadGL d = { m_GLTex, m_FBO, m_DepthRB };
		if ( GetCurrentThreadId()==s_GLThread ) DeleteGL( d );
		else {
			std::lock_guard<std::mutex> lock( s_DeadLock );
			s_Dead.push_back( d );
		}
	}
	free( m_pPacked );
	free( m_pPixels );
}

BOOL PtSurface::Create( DDSURFACEDESC2 *lpDesc, PtSurfaceKind kind )
{
	m_Desc = *lpDesc;
	m_Desc.dwSize = sizeof(DDSURFACEDESC2);
	m_Kind = kind;

	if ( kind==PTSURF_PRIMARY || !(m_Desc.dwFlags & DDSD_WIDTH) ) {
		if ( kind==PTSURF_PRIMARY || kind==PTSURF_BACK ) {
			m_Desc.dwWidth = g_PtDisplayW;
			m_Desc.dwHeight = g_PtDisplayH;
		}
	}
	if ( !m_Desc.dwWidth ) m_Desc.dwWidth = 1;
	if ( !m_Desc.dwHeight ) m_Desc.dwHeight = 1;

	if ( kind==PTSURF_ZBUFFER )
		m_Format.Set( m_Desc.ddpfPixelFormat );
	else if ( (m_Desc.dwFlags & DDSD_PIXELFORMAT) && m_Desc.ddpfPixelFormat.dwRGBBitCount )
		m_Format.Set( m_Desc.ddpfPixelFormat );
	else
		m_Format = g_PtDisplayFormat;

	m_Desc.dwFlags |= DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT | DDSD_CAPS | DDSD_PITCH;
	if ( kind!=PTSURF_ZBUFFER ) m_Format.ToDDPF( &m_Desc.ddpfPixelFormat );

	m_Pitch = ( Width()*m_Format.BytesPerPixel() + 3 ) & ~3;
	m_Desc.lPitch = m_Pitch;
	m_pPixels = (BYTE *)calloc( m_Pitch, Height() );
	if ( !m_pPixels ) return FALSE;

	if ( kind==PTSURF_BACK ) {
		// widescreen.md: the screen's back buffer (the first one, at the display size) may get a
		// bigger GPU copy than the game size - everything drawn into it is scaled up by the GPU,
		// so the game, its HUD layout and its mouse coordinates all stay at the game size
		// (windowed - always the case on the web - never calls SetDisplayMode: compare with
		// the window's client size too)
		RECT rcWnd = { 0, 0, 0, 0 };
		if ( g_PtGL.hWnd ) GetClientRect( g_PtGL.hWnd, &rcWnd );
		if ( !g_PtGL.pBack && ( ( Width()==(int)g_PtDisplayW && Height()==(int)g_PtDisplayH ) ||
								( Width()==rcWnd.right && Height()==rcWnd.bottom ) ) ) {
			int pw, ph;
			PtGfx_GetRenderSize( Width(), Height(), &pw, &ph );
			if ( pw!=Width() || ph!=Height() ) {
				m_PhysW = pw; m_PhysH = ph;
				PtGL_Log( "render scale: game %dx%d, GPU %dx%d", Width(), Height(), pw, ph );
			}
#ifdef PT_WEB
			// the page's canvas (default framebuffer) holds the GPU size too; the SDL window - and
			// so the mouse coordinates SDL reports - stays at the game size (ptplatform.cpp)
			emscripten_set_canvas_element_size( "#canvas", PhysW(), PhysH() );
			EM_ASM( { var r = {}; r.gw = $0; r.gh = $1; r.w = $2; r.h = $3; Module['ptRenderActual'] = r; }, Width(), Height(), PhysW(), PhysH() );
#endif
		}
		if ( !MakeRenderTarget() ) return FALSE;
		if ( !g_PtGL.pBack ) g_PtGL.pBack = this;
		if ( !g_PtGL.pRenderTarget ) g_PtGL.pRenderTarget = this;
	}
	return TRUE;
}

DWORD PtSurface::PixelRGBA( int x, int y ) const
{
	return m_Format.ToRGBA( m_Format.Read( m_pPixels + y*m_Pitch + x*m_Format.BytesPerPixel() ) );
}

BOOL	g_PtColor16 = FALSE;
DWORD	g_PtColorGen = 0;

void PtGfx_SetColor16( BOOL bOn )
{
	bOn = bOn ? TRUE : FALSE;
	if ( bOn==g_PtColor16 ) return;
	g_PtColor16 = bOn;
	g_PtColorGen++;						// every texture uploads again on its next use
	PtGfx_InvalidateDeviceState();
	PtGL_Log( "image quality: %s", bOn ? "Standard (16-bit colour)" : "Max (32-bit colour)" );
}

BOOL PtSurface::NeedsUpload() const
{
	// a render target (m_FBO) is never uploaded again for the image quality alone: its GPU copy
	// is what was drawn into it, and the back buffer's is bigger than its CPU copy (widescreen.md)
	return !m_bGPUNewer && ( m_bDirty || ( !m_FBO && m_ColorGen!=g_PtColorGen ) );
}

// Brings back a CPU copy freed by FreeCPU, from the GPU texture. FALSE: out of memory.
BOOL PtSurface::EnsureCPU()
{
	if ( m_pPixels ) return TRUE;
	m_pPixels = (BYTE *)calloc( m_Pitch, Height() );
	if ( !m_pPixels ) return FALSE;
	if ( m_pPacked ) { UnpackCPU(); return TRUE; }
	m_bKeepCPU = TRUE;
	PtGfx_Flush();
	GLuint tex = m_pMipRoot ? m_pMipRoot->m_GLTex : m_GLTex;
	int level = m_pMipRoot ? m_MipLevel : 0;
	m_pMipRoot = 0; m_MipLevel = 0;
	int w = Width(), h = Height();
	DWORD *rgba = tex && g_PtGL.bContext ? (DWORD *)malloc( (size_t)w*h*4 ) : 0;
	if ( !rgba ) return TRUE;					// nothing to read: blank, as a new surface is
	GLuint fbo = 0;
	glGenFramebuffers( 1, &fbo );
	glBindFramebuffer( GL_READ_FRAMEBUFFER, fbo );	// (what is being drawn into stays bound)
	glFramebufferTexture2D( GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, level );
	if ( glCheckFramebufferStatus( GL_READ_FRAMEBUFFER )==GL_FRAMEBUFFER_COMPLETE ) {
		glPixelStorei( GL_PACK_ALIGNMENT, 4 );
		glReadPixels( 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba );
		DWORD bpp = m_Format.BytesPerPixel();
		for ( int y=0; y<h; y++ ) {
			BYTE *dst = m_pPixels + y*m_Pitch;
			const DWORD *src = rgba + (size_t)y*w;
			// colour-keyed pixels were uploaded with alpha 0
			for ( int x=0; x<w; x++, dst+=bpp )
				m_Format.Write( dst, m_bHasSrcKey && !(src[x]>>24) ? m_SrcKey.dwColorSpaceLowValue : m_Format.FromRGBA( src[x] ) );
		}
	}
	else PtGL_Log( "texture %dx%d level %d: cannot read it back", w, h, level );
	free( rgba );
	glDeleteFramebuffers( 1, &fbo );
	return TRUE;
}

void PtSurface::FreeCPU()
{
	free( m_pPixels );
	m_pPixels = 0;
}

// 8-bit channel cut to n bits (dropping the low bits, as the game's own 16-bit loaders
// did) and widened back to 8
static inline DWORD Cut( DWORD c, int n )
{
	DWORD q = c >> (8-n), maxv = (1u<<n) - 1;
	return ( q*255 + maxv/2 ) / maxv;
}

// Converts the CPU copy (and mip chain) to RGBA and uploads it.
GLuint PtSurface::GetGLTexture()
{
	if ( m_GLTex && !NeedsUpload() ) return m_GLTex;
	if ( m_GLTex ) PtGfx_Flush();						// kept draws use its old pixels
	PTPERF_TIME( PTP_UPLOAD );
	// image quality changed: the pixels come back from the GPU. From Standard to Max a texture
	// already on the GPU stays at 16-bit colour until the game loads it again.
	for ( PtSurface *s = this; s; s = s->m_pAttached ) {
		BOOL bKeep = s->m_bKeepCPU;
		if ( !s->EnsureCPU() ) return m_GLTex;
		s->m_bKeepCPU = bKeep;				// not a use by the game: free it again below
		if ( !(s->m_pAttached && (s->m_pAttached->m_Desc.ddsCaps.dwCaps & DDSCAPS_MIPMAP)) ) break;
	}
	// changed pixels go into a new texture: writing over one the GPU is still reading stops
	// the game until the GPU is done (batching.md). (EnsureCPU above may have read the old one.)
	if ( m_GLTex && !m_FBO ) { glDeleteTextures( 1, &m_GLTex ); m_GLTex = 0; }
	if ( !m_GLTex ) glGenTextures( 1, &m_GLTex );
	glBindTexture( GL_TEXTURE_2D, m_GLTex );
	g_PtStats.Uploads++;

	// Standard quality cuts every pixel to 16 bits, so the GPU can hold it in 16 bits too: the
	// same picture in half the memory. Not with a colour key (it needs its own alpha bit).
	BOOL bAlpha16 = m_Format.mask[3]!=0;
	m_bCompact = g_PtColor16 && !m_FBO && m_Kind==PTSURF_PLAIN;
	for ( PtSurface *s = this; s && m_bCompact; s = s->m_pAttached )
		if ( s->m_Format.bpp<=16 || s->m_bHasSrcKey || ( s->m_Format.mask[3]!=0 )!=bAlpha16 ) m_bCompact = FALSE;

	int level = 0;
	BOOL bAll = TRUE;
	for ( PtSurface *s = this; s; s = s->m_pAttached, level++ ) {
		int w = s->Width(), h = s->Height();
		DWORD *rgba = (DWORD *)malloc( w*h*4 );
		if ( !rgba ) { bAll = FALSE; break; }
		DWORD bpp = s->m_Format.BytesPerPixel();
		for ( int y=0; y<h; y++ ) {
			const BYTE *src = s->m_pPixels + y*s->m_Pitch;
			DWORD *dst = rgba + y*w;
			for ( int x=0; x<w; x++, src+=bpp ) {
				DWORD raw = s->m_Format.Read( src );
				dst[x] = s->IsKeyed( raw ) ? 0 : s->m_Format.ToRGBA( raw ) | ( s->m_bHasSrcKey && !s->m_Format.mask[3] ? 0xFF000000 : 0 );
			}
		}
		// image quality Standard: the original 16-bit colour of a 32-bit surface - with an
		// alpha channel A4R4G4B4, without R5G6B5 (the formats the game picked in 16-bit mode)
		if ( g_PtColor16 && s->m_Format.bpp>16 ) {
			BOOL bAlpha = s->m_Format.mask[3]!=0;
			for ( int i=0; i<w*h; i++ ) {
				DWORD p = rgba[i];
				if ( !p ) continue;				// colour-keyed: stays transparent black
				DWORD r = p & 0xFF, g = (p>>8) & 0xFF, b = (p>>16) & 0xFF, a = p>>24;
				if ( bAlpha ) { r = Cut( r, 4 ); g = Cut( g, 4 ); b = Cut( b, 4 ); a = Cut( a, 4 ); }
				else { r = Cut( r, 5 ); g = Cut( g, 6 ); b = Cut( b, 5 ); }
				rgba[i] = r | (g<<8) | (b<<16) | (a<<24);
			}
		}
		// widescreen.md: with a scaled back buffer, 1:1 sprites are drawn with filtering
		// (sharp-bilinear), which reads a little of the neighbouring texel at a sprite's
		// edges. Colour-keyed pixels are transparent black (0): give them the colour of an
		// opaque neighbour (alpha stays 0) so cut-out edges don't get a dark fringe.
		if ( s->m_bHasSrcKey && g_PtGL.pBack && g_PtGL.pBack->IsScaled() ) {
			for ( int y=0; y<h; y++ )
				for ( int x=0; x<w; x++ ) {
					DWORD *p = rgba + y*w + x;
					if ( *p ) continue;
					static const int nb[8][2] = { {-1,0},{1,0},{0,-1},{0,1},{-1,-1},{1,-1},{-1,1},{1,1} };
					for ( int k=0; k<8; k++ ) {
						int nx = x+nb[k][0], ny = y+nb[k][1];
						if ( nx<0 || ny<0 || nx>=w || ny>=h ) continue;
						DWORD n = rgba[ny*w+nx];
						if ( n>>24 ) { *p = n & 0x00FFFFFF; break; }
					}
				}
		}
		if ( m_bCompact ) {
			WORD *p16 = (WORD *)rgba;			// packed in place: never ahead of the pixel being read
			for ( int i=0; i<w*h; i++ ) {
				DWORD p = rgba[i], r = p & 0xFF, g = (p>>8) & 0xFF, b = (p>>16) & 0xFF, a = p>>24;
				p16[i] = bAlpha16 ? (WORD)( (r>>4)<<12 | (g>>4)<<8 | (b>>4)<<4 | a>>4 ) : (WORD)( (r>>3)<<11 | (g>>2)<<5 | b>>3 );
			}
			glPixelStorei( GL_UNPACK_ALIGNMENT, 2 );
			if ( bAlpha16 ) glTexImage2D( GL_TEXTURE_2D, level, GL_RGBA4, w, h, 0, GL_RGBA, GL_UNSIGNED_SHORT_4_4_4_4, rgba );
			else glTexImage2D( GL_TEXTURE_2D, level, GL_RGB565, w, h, 0, GL_RGB, GL_UNSIGNED_SHORT_5_6_5, rgba );
			glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
		}
		else {
			glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
			glTexImage2D( GL_TEXTURE_2D, level, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba );
		}
		free( rgba );
		s->m_bDirty = FALSE;
		if ( !(s->m_pAttached && (s->m_pAttached->m_Desc.ddsCaps.dwCaps & DDSCAPS_MIPMAP)) ) break;
	}
	glTexParameteri( GL_TEXTURE_2D, 0x813D /*GL_TEXTURE_MAX_LEVEL*/, level>0 ? level : 0 );
	m_bDirty = FALSE;
	m_ColorGen = g_PtColorGen;

	// on the GPU now: free the CPU copies (see EnsureCPU)
	if ( bAll && m_Kind==PTSURF_PLAIN && !m_FBO ) {
		level = 0;
		for ( PtSurface *s = this; s; s = s->m_pAttached, level++ ) {
			if ( !s->m_bKeepCPU ) {
				s->FreeCPU();
				s->m_pMipRoot = level ? this : 0;
				s->m_MipLevel = level;
			}
			if ( !(s->m_pAttached && (s->m_pAttached->m_Desc.ddsCaps.dwCaps & DDSCAPS_MIPMAP)) ) break;
		}
	}
	return m_GLTex;
}

BOOL PtSurface::MakeRenderTarget()
{
	if ( m_FBO ) return TRUE;
	if ( !g_PtGL.bContext ) return FALSE;
	PtGfx_Flush();
	if ( !EnsureCPU() ) return FALSE;
	m_bKeepCPU = TRUE;
	if ( m_bCompact && m_GLTex ) { glDeleteTextures( 1, &m_GLTex ); m_GLTex = 0; m_bCompact = FALSE; }
	if ( !m_GLTex ) {
		glGenTextures( 1, &m_GLTex );
		glBindTexture( GL_TEXTURE_2D, m_GLTex );
		glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, PhysW(), PhysH(), 0, GL_RGBA, GL_UNSIGNED_BYTE, 0 );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		glTexParameteri( GL_TEXTURE_2D, 0x813D, 0 );
	}
	glGenRenderbuffers( 1, &m_DepthRB );
	glBindRenderbuffer( GL_RENDERBUFFER, m_DepthRB );
	glRenderbufferStorage( GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, PhysW(), PhysH() );
	glGenFramebuffers( 1, &m_FBO );
	glBindFramebuffer( GL_FRAMEBUFFER, m_FBO );
	glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_GLTex, 0 );
	glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_DepthRB );
	if ( glCheckFramebufferStatus( GL_FRAMEBUFFER )!=GL_FRAMEBUFFER_COMPLETE ) {
		PtGL_Log( "render target %dx%d (GPU %dx%d) incomplete", Width(), Height(), PhysW(), PhysH() );
		return FALSE;
	}
	glClearColor( 0, 0, 0, 1 );
	glClearDepth( 1.0 );
	glClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
	m_bDirty = FALSE;
	PtGfx_BindRenderTarget( g_PtGL.pRenderTarget ? g_PtGL.pRenderTarget : this );
	return TRUE;
}

// Render targets are kept top-down (row 0 = top of the screen), like uploaded textures.
void PtSurface::ReadBackFromGPU()
{
	if ( !m_FBO || !m_bGPUNewer ) return;
	PtGfx_Flush();
	int w = Width(), h = Height();
	int pw = PhysW(), ph = PhysH();			// widescreen.md: the GPU copy may be bigger
	DWORD *rgba = (DWORD *)malloc( (size_t)pw*ph*4 );
	if ( !rgba ) return;
	glBindFramebuffer( GL_READ_FRAMEBUFFER, m_FBO );
	glPixelStorei( GL_PACK_ALIGNMENT, 4 );
	glReadPixels( 0, 0, pw, ph, GL_RGBA, GL_UNSIGNED_BYTE, rgba );
	DWORD bpp = m_Format.BytesPerPixel();
	for ( int y=0; y<h; y++ ) {
		BYTE *dst = m_pPixels + y*m_Pitch;
		const DWORD *src = rgba + (size_t)( (y*2+1)*ph/(2*h) )*pw;		// nearest GPU row/column to each game pixel's centre
		for ( int x=0; x<w; x++, dst+=bpp ) m_Format.Write( dst, m_Format.FromRGBA( src[ (x*2+1)*pw/(2*w) ] ) );
	}
	free( rgba );
	m_bGPUNewer = FALSE;
	PtGfx_BindRenderTarget( g_PtGL.pRenderTarget );
}

STDMETHODIMP_(HRESULT) PtSurface::QueryInterface( REFIID riid, LPVOID FAR * ppvObj )
{
	if ( !ppvObj ) return E_POINTER;
	if ( riid==IID_IDirect3DTexture2 ) { *ppvObj = &m_Texture; AddRef(); return DD_OK; }
	if ( riid==IID_IDirectDrawSurface4 || riid==IID_IUnknown ) { *ppvObj = this; AddRef(); return DD_OK; }
	*ppvObj = 0;
	return E_NOINTERFACE;
}

STDMETHODIMP_(HRESULT) PtSurface::AddAttachedSurface( LPDIRECTDRAWSURFACE4 ) { return DD_OK; }			// z-buffer: render targets have their own depth
STDMETHODIMP_(HRESULT) PtSurface::DeleteAttachedSurface( DWORD, LPDIRECTDRAWSURFACE4 ) { return DD_OK; }

STDMETHODIMP_(HRESULT) PtSurface::GetAttachedSurface( LPDDSCAPS2 lpCaps, LPDIRECTDRAWSURFACE4 FAR *lplpSurface )
{
	if ( !lplpSurface || !m_pAttached ) return DDERR_NOTFOUND;
	m_pAttached->AddRef();
	*lplpSurface = m_pAttached;
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::GetCaps( LPDDSCAPS2 lpCaps )
{
	if ( lpCaps ) *lpCaps = m_Desc.ddsCaps;
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::GetColorKey( DWORD dwFlags, LPDDCOLORKEY lpKey )
{
	if ( !m_bHasSrcKey ) return DDERR_NOCOLORKEY;
	if ( lpKey ) *lpKey = m_SrcKey;
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::SetColorKey( DWORD dwFlags, LPDDCOLORKEY lpKey )
{
	if ( dwFlags & DDCKEY_SRCBLT ) {
		if ( !EnsureCPU() ) return DDERR_OUTOFMEMORY;		// uploaded again with the new key
		m_bHasSrcKey = lpKey!=NULL;
		if ( lpKey ) {
			m_SrcKey = *lpKey;
			if ( !(dwFlags & DDCKEY_COLORSPACE) ) m_SrcKey.dwColorSpaceHighValue = m_SrcKey.dwColorSpaceLowValue;
		}
		m_bDirty = TRUE;
	}
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::GetPixelFormat( LPDDPIXELFORMAT lpPF )
{
	if ( !lpPF ) return DDERR_INVALIDPARAMS;
	*lpPF = m_Desc.ddpfPixelFormat;
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::GetSurfaceDesc( LPDDSURFACEDESC2 lpDesc )
{
	if ( !lpDesc ) return DDERR_INVALIDPARAMS;
	*lpDesc = m_Desc;
	lpDesc->lpSurface = 0;
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::Lock( LPRECT lpRect, LPDDSURFACEDESC2 lpDesc, DWORD dwFlags, HANDLE )
{
	if ( !lpDesc ) return DDERR_INVALIDPARAMS;
	if ( !EnsureCPU() ) return DDERR_OUTOFMEMORY;
	if ( m_bGPUNewer ) ReadBackFromGPU();
	m_dwLockFlags = dwFlags;
	*lpDesc = m_Desc;
	lpDesc->lPitch = m_Pitch;
	lpDesc->lpSurface = m_pPixels;
	if ( lpRect ) lpDesc->lpSurface = m_pPixels + lpRect->top*m_Pitch + lpRect->left*m_Format.BytesPerPixel();
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::Unlock( LPRECT )
{
	if ( m_dwLockFlags & DDLOCK_READONLY ) { m_dwLockFlags = 0; return DD_OK; }
	m_bDirty = TRUE;
	if ( m_FBO ) {
		// CPU writes into a render target: push them to the GPU copy.
		BOOL bWasNewer = m_bGPUNewer;
		m_bGPUNewer = FALSE;
		GLuint tex = m_GLTex; m_GLTex = 0;				// upload into a fresh texture...
		GetGLTexture();
		RECT r = { 0, 0, Width(), Height() };
		PtSurface *pOld = g_PtGL.pRenderTarget;
		PtGfx_BindRenderTarget( this );
		GLuint uploaded = m_GLTex; m_GLTex = tex;		// ...then draw it into the render target
		PtGfx_Draw2DQuad( uploaded, Width(), Height(), r, r, FALSE, TRUE );
		glDeleteTextures( 1, &uploaded );
		PtGfx_BindRenderTarget( pOld );
		m_bGPUNewer = bWasNewer;
		m_bDirty = FALSE;
	}
	return DD_OK;
}

//////////////////////////////////////////////////////////////////////////////
// Blits
//////////////////////////////////////////////////////////////////////////////
static void ClampRect( RECT &r, int w, int h )
{
	if ( r.left<0 ) r.left = 0;
	if ( r.top<0 ) r.top = 0;
	if ( r.right>w ) r.right = w;
	if ( r.bottom>h ) r.bottom = h;
}

// CPU copy with scaling, format conversion and optional source colour key.
static void CPUBlt( PtSurface *pDst, RECT dst, PtSurface *pSrc, RECT src, BOOL bKey )
{
	int dw = dst.right-dst.left, dh = dst.bottom-dst.top;
	int sw = src.right-src.left, sh = src.bottom-src.top;
	if ( dw<=0 || dh<=0 || sw<=0 || sh<=0 ) return;
	DWORD dbpp = pDst->m_Format.BytesPerPixel(), sbpp = pSrc->m_Format.BytesPerPixel();
	BOOL bSameFormat = pDst->m_Format.bpp==pSrc->m_Format.bpp && !memcmp( pDst->m_Format.mask, pSrc->m_Format.mask, sizeof(pDst->m_Format.mask) );
	for ( int y=0; y<dh; y++ ) {
		int dy = dst.top+y;
		if ( dy<0 || dy>=pDst->Height() ) continue;
		int sy = src.top + y*sh/dh;
		for ( int x=0; x<dw; x++ ) {
			int dx = dst.left+x;
			if ( dx<0 || dx>=pDst->Width() ) continue;
			int sx = src.left + x*sw/dw;
			DWORD raw = pSrc->m_Format.Read( pSrc->m_pPixels + sy*pSrc->m_Pitch + sx*sbpp );
			if ( bKey && pSrc->IsKeyed( raw ) ) continue;
			if ( !bSameFormat ) raw = pDst->m_Format.FromRGBA( pSrc->m_Format.ToRGBA( raw ) );
			pDst->m_Format.Write( pDst->m_pPixels + dy*pDst->m_Pitch + dx*dbpp, raw );
		}
	}
	pDst->m_bDirty = TRUE;
}

STDMETHODIMP_(HRESULT) PtSurface::Blt( LPRECT lpDst, LPDIRECTDRAWSURFACE4 lpSrcSurf, LPRECT lpSrc, DWORD dwFlags, LPDDBLTFX lpFX )
{
	PtSurface *pSrc = (PtSurface *)lpSrcSurf;
	RECT dst = { 0, 0, Width(), Height() };
	if ( lpDst ) dst = *lpDst;

	// Presenting: primary <- back buffer
	if ( m_Kind==PTSURF_PRIMARY ) {
		if ( pSrc ) {
			RECT src = { 0, 0, pSrc->Width(), pSrc->Height() };
			if ( lpSrc ) src = *lpSrc;
			PtGfx_Present( &src );
		}
		return DD_OK;
	}

	if ( dwFlags & DDBLT_COLORFILL ) {
		DWORD fill = lpFX ? lpFX->dwFillColor : 0;
		if ( m_FBO ) {
			PtSurface *pOld = g_PtGL.pRenderTarget;
			PtGfx_BindRenderTarget( this );
			DWORD rgba = m_Format.ToRGBA( fill );
			ClampRect( dst, Width(), Height() );
			glEnable( GL_SCISSOR_TEST );
			PtGfx_Scissor( dst.left, dst.top, dst.right-dst.left, dst.bottom-dst.top );		// top-down render target
			glColorMask( 1, 1, 1, 1 );
			glClearColor( (rgba&0xFF)/255.0f, ((rgba>>8)&0xFF)/255.0f, ((rgba>>16)&0xFF)/255.0f, 1.0f );
			glClear( GL_COLOR_BUFFER_BIT );
			glDisable( GL_SCISSOR_TEST );
			g_PtStats.Fills++;
			if ( g_PtTrace ) { fprintf( g_PtTrace, "COLORFILL %08X rect %d,%d-%d,%d\n", fill, dst.left, dst.top, dst.right, dst.bottom ); PtGfx_TracePixels( "fill" ); }
			PtGfx_InvalidateDeviceState();
			PtGfx_BindRenderTarget( pOld );
			m_bGPUNewer = TRUE;
		}
		else {
			if ( !EnsureCPU() ) return DDERR_OUTOFMEMORY;
			ClampRect( dst, Width(), Height() );
			DWORD bpp = m_Format.BytesPerPixel();
			for ( int y=dst.top; y<dst.bottom; y++ )
				for ( int x=dst.left; x<dst.right; x++ ) m_Format.Write( m_pPixels + y*m_Pitch + x*bpp, fill );
			m_bDirty = TRUE;
		}
		return DD_OK;
	}

	if ( !pSrc ) return DDERR_INVALIDPARAMS;
	RECT src = { 0, 0, pSrc->Width(), pSrc->Height() };
	if ( lpSrc ) src = *lpSrc;
	BOOL bKey = (dwFlags & (DDBLT_KEYSRC|DDBLT_KEYSRCOVERRIDE)) && pSrc->m_bHasSrcKey;

	if ( m_FBO ) {
		// onto the GPU (back buffer / render target): draw the source as a textured quad
		GLuint tex = pSrc->GetGLTexture();
		PtSurface *pOld = g_PtGL.pRenderTarget;
		PtGfx_BindRenderTarget( this );
		PtGfx_Draw2DQuad( tex, pSrc->Width(), pSrc->Height(), src, dst, bKey, !bKey );
		g_PtStats.Blits++;
		if ( g_PtTrace ) { fprintf( g_PtTrace, "BLT src %dx%d key %d -> %d,%d-%d,%d\n", pSrc->Width(), pSrc->Height(), bKey, dst.left, dst.top, dst.right, dst.bottom ); PtGfx_TracePixels( "blt" ); }
		PtGfx_BindRenderTarget( pOld );
		m_bGPUNewer = TRUE;
		return DD_OK;
	}

	if ( !EnsureCPU() || !pSrc->EnsureCPU() ) return DDERR_OUTOFMEMORY;
	if ( pSrc->m_bGPUNewer ) pSrc->ReadBackFromGPU();
	CPUBlt( this, dst, pSrc, src, bKey );
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::BltFast( DWORD x, DWORD y, LPDIRECTDRAWSURFACE4 lpSrcSurf, LPRECT lpSrc, DWORD dwTrans )
{
	PtSurface *pSrc = (PtSurface *)lpSrcSurf;
	if ( !pSrc ) return DDERR_INVALIDPARAMS;
	RECT src = { 0, 0, pSrc->Width(), pSrc->Height() };
	if ( lpSrc ) src = *lpSrc;
	// A source rectangle reaching outside the image: DirectDraw refuses the blit
	// (DDERR_INVALIDRECT); stretching the texture's edge instead drew long lines (an item's
	// aging bar past 100%, widescreen.md). Keep the part inside the image, 1:1 as BltFast is.
	if ( src.left<0 ) { x -= src.left; src.left = 0; }
	if ( src.top<0 ) { y -= src.top; src.top = 0; }
	if ( src.right>pSrc->Width() ) src.right = pSrc->Width();
	if ( src.bottom>pSrc->Height() ) src.bottom = pSrc->Height();
	if ( src.right<=src.left || src.bottom<=src.top ) return DD_OK;
	RECT dst = { (LONG)x, (LONG)y, (LONG)x + src.right-src.left, (LONG)y + src.bottom-src.top };
	return Blt( &dst, lpSrcSurf, &src, (dwTrans & DDBLTFAST_SRCCOLORKEY) ? DDBLT_KEYSRC : 0, NULL );
}

STDMETHODIMP_(HRESULT) PtSurface::Flip( LPDIRECTDRAWSURFACE4, DWORD )
{
	PtGfx_Present( NULL );
	return DD_OK;
}

//////////////////////////////////////////////////////////////////////////////
// GetDC / ReleaseDC
//////////////////////////////////////////////////////////////////////////////
static HBITMAP CreateDIB32( HDC *phDC, DWORD **ppBits, int w, int h, HGDIOBJ *phOld )
{
	BITMAPINFO bmi;
	ZeroMemory( &bmi, sizeof(bmi) );
	bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bmi.bmiHeader.biWidth = w;
	bmi.bmiHeader.biHeight = -h;			// top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;
	HBITMAP hBmp = CreateDIBSection( NULL, &bmi, DIB_RGB_COLORS, (void **)ppBits, NULL, 0 );
	if ( !hBmp ) return NULL;
	*phDC = CreateCompatibleDC( NULL );
	*phOld = SelectObject( *phDC, hBmp );
	return hBmp;
}

static inline DWORD BGRAtoRGBA( DWORD c ) { return (c & 0xFF00FF00) | ((c>>16)&0xFF) | ((c&0xFF)<<16); }

// Textures for the text overlay's pieces (batching.md). A piece never goes into a texture the
// GPU may still be reading: Safari (Metal) then stops the game until the GPU has finished
// everything sent so far, once per text on the screen. So each piece takes a texture that has
// rested for a few frames, and a new one is made only when none has.
#define PT_TEXTPOOL_REST	4			// frames a texture rests after its last use
#define PT_TEXTPOOL_KEEP	600			// frames an unused texture is kept
struct PtTextTex { GLuint tex; int w, h, LastUse; };
static std::vector<PtTextTex> s_TextPool;
static int s_PresentCount = 0;			// frames shown

static int TextPoolSize( int n ) { int s = 32; while ( s<n ) s *= 2; return s; }

static const PtTextTex &TakeTextTexture( int w, int h )
{
	w = TextPoolSize( w ); h = TextPoolSize( h );
	for ( PtTextTex &t : s_TextPool )
		if ( t.w==w && t.h==h && s_PresentCount-t.LastUse>=PT_TEXTPOOL_REST ) {
			t.LastUse = s_PresentCount;
			glBindTexture( GL_TEXTURE_2D, t.tex );
			return t;
		}
	PtTextTex n = { 0, w, h, s_PresentCount };
	glGenTextures( 1, &n.tex );
	glBindTexture( GL_TEXTURE_2D, n.tex );
	glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, 0 );
	s_TextPool.push_back( n );
	return s_TextPool.back();
}

static void TrimTextPool()
{
	for ( size_t i=0; i<s_TextPool.size(); ) {
		if ( s_PresentCount-s_TextPool[i].LastUse<PT_TEXTPOOL_KEEP ) { i++; continue; }
		glDeleteTextures( 1, &s_TextPool[i].tex );
		s_TextPool[i] = s_TextPool.back();
		s_TextPool.pop_back();
	}
}

// Text overlay layer -> back buffer: converts the changed rectangle r of bits (stride
// pixels per row; key colour = empty, alpha byte = our antialiased text), clears it for the
// next GetDC, uploads it into a texture of the pool and draws it blended. bPhys: bits/r are in the back
// buffer's GPU-size pixels (the hi-res text layer, widescreen.md), else game-size pixels.
static BOOL DrawOverlayLayer( DWORD *bits, int stride, const RECT &r, BOOL bPhys, PtSurface *pTarget )
{
	int w = r.right-r.left, h = r.bottom-r.top;
	if ( w<=0 || h<=0 ) return FALSE;
	PTPERF_TIME( PTP_TEXT );
	DWORD *rgba = (DWORD *)malloc( (size_t)w*h*4 );
	if ( !rgba ) return FALSE;
	for ( int y=0; y<h; y++ ) {
		DWORD *row = bits + (size_t)(r.top+y)*stride + r.left;
		for ( int x=0; x<w; x++ ) {
			DWORD p = row[x], c = p & 0x00FFFFFF;
			if ( p>>24 ) rgba[y*w+x] = BGRAtoRGBA( p );		// our antialiased text
			else rgba[y*w+x] = ( c==PT_OVERLAY_KEY ) ? 0 : ( BGRAtoRGBA( c ) | 0xFF000000 );
			row[x] = PT_OVERLAY_KEY;				// clear for the next GetDC
		}
	}
	const PtTextTex &t = TakeTextTexture( w, h );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
	glTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba );
	free( rgba );

	PtGfx_BindRenderTarget( pTarget );
	RECT src = { 0, 0, w, h };
	PtGfx_Draw2DQuad( t.tex, t.w, t.h, src, r, FALSE, FALSE, TRUE, bPhys );
	return TRUE;
}

STDMETHODIMP_(HRESULT) PtSurface::GetDC( HDC FAR *lphDC )
{
	if ( !lphDC ) return DDERR_INVALIDPARAMS;

	if ( this==g_PtGL.pBack ) {
		// Text overlay: GDI draws onto a key-coloured bitmap; ReleaseDC draws what changed.
		if ( !g_PtGL.hOverlayDC || g_PtGL.OverlayW!=Width() || g_PtGL.OverlayH!=Height() ) {
			if ( g_PtGL.hOverlayDC ) { SelectObject( g_PtGL.hOverlayDC, g_PtGL.hOverlayOld ); DeleteDC( g_PtGL.hOverlayDC ); DeleteObject( g_PtGL.hOverlayDIB ); }
			g_PtGL.hOverlayDIB = CreateDIB32( &g_PtGL.hOverlayDC, &g_PtGL.pOverlayBits, Width(), Height(), &g_PtGL.hOverlayOld );
			if ( !g_PtGL.hOverlayDIB ) return DDERR_OUTOFMEMORY;
			g_PtGL.OverlayW = Width(); g_PtGL.OverlayH = Height();
			for ( int i=0; i<Width()*Height(); i++ ) g_PtGL.pOverlayBits[i] = PT_OVERLAY_KEY;
		}
		// widescreen.md: scaled back buffer - text goes to a GPU-size layer (ptgfx_text.cpp)
		if ( IsScaled() && PhysW()>Width() ) {
			if ( !g_PtGL.pHiText || g_PtGL.HiW!=PhysW() || g_PtGL.HiH!=PhysH() ) {
				free( g_PtGL.pHiText );
				g_PtGL.HiW = PhysW(); g_PtGL.HiH = PhysH();
				g_PtGL.pHiText = (DWORD *)malloc( (size_t)g_PtGL.HiW*g_PtGL.HiH*4 );
				if ( g_PtGL.pHiText ) {
					for ( size_t i=0; i<(size_t)g_PtGL.HiW*g_PtGL.HiH; i++ ) g_PtGL.pHiText[i] = PT_OVERLAY_KEY;
				}
				SetRect( &g_PtGL.HiDirty, 0, 0, 0, 0 );
			}
			g_PtGL.HiSX = ScaleX(); g_PtGL.HiSY = ScaleY();
		}
		SetBoundsRect( g_PtGL.hOverlayDC, NULL, DCB_ENABLE | DCB_RESET );
		*lphDC = g_PtGL.hOverlayDC;
		return DD_OK;
	}

	if ( !m_hDC && !CreateDIB32( &m_hDC, &m_pDIBBits, Width(), Height(), &m_hOldBmp ) ) return DDERR_OUTOFMEMORY;
	if ( !m_hDIB ) m_hDIB = (HBITMAP)GetCurrentObject( m_hDC, OBJ_BITMAP );
	if ( !EnsureCPU() ) return DDERR_OUTOFMEMORY;
	if ( m_bGPUNewer ) ReadBackFromGPU();
	for ( int y=0; y<Height(); y++ )
		for ( int x=0; x<Width(); x++ ) m_pDIBBits[y*Width()+x] = BGRAtoRGBA( PixelRGBA( x, y ) );		// same swap both ways
	*lphDC = m_hDC;
	return DD_OK;
}

STDMETHODIMP_(HRESULT) PtSurface::ReleaseDC( HDC hDC )
{
	GdiFlush();

	if ( this==g_PtGL.pBack ) {
		RECT r;
		UINT res = GetBoundsRect( g_PtGL.hOverlayDC, &r, DCB_RESET );
		SetBoundsRect( g_PtGL.hOverlayDC, NULL, DCB_DISABLE );
		BOOL bDrew = FALSE;
		PtSurface *pOld = g_PtGL.pRenderTarget;
		// the game-size overlay: GDI drawing, and text when not scaled
		if ( res & DCB_SET ) {
			ClampRect( r, g_PtGL.OverlayW, g_PtGL.OverlayH );
			if ( DrawOverlayLayer( g_PtGL.pOverlayBits, g_PtGL.OverlayW, r, FALSE, this ) ) {
				bDrew = TRUE;
				if ( g_PtTrace ) { fprintf( g_PtTrace, "TEXT overlay %d,%d-%d,%d\n", r.left, r.top, r.right, r.bottom ); PtGfx_TracePixels( "text" ); }
			}
		}
		// widescreen.md: the GPU-size text layer, on top
		if ( g_PtGL.pHiText && !IsRectEmpty( &g_PtGL.HiDirty ) ) {
			RECT hr = g_PtGL.HiDirty;
			SetRect( &g_PtGL.HiDirty, 0, 0, 0, 0 );
			ClampRect( hr, g_PtGL.HiW, g_PtGL.HiH );
			if ( DrawOverlayLayer( g_PtGL.pHiText, g_PtGL.HiW, hr, TRUE, this ) ) bDrew = TRUE;
		}
		if ( bDrew ) {
			g_PtStats.Overlays++;
			PtGfx_BindRenderTarget( pOld );
			m_bGPUNewer = TRUE;
		}
		return DD_OK;
	}

	if ( hDC==m_hDC && m_pDIBBits ) {
		if ( !EnsureCPU() ) return DDERR_OUTOFMEMORY;
		DWORD bpp = m_Format.BytesPerPixel();
		for ( int y=0; y<Height(); y++ ) {
			BYTE *dst = m_pPixels + y*m_Pitch;
			for ( int x=0; x<Width(); x++, dst+=bpp )
				m_Format.Write( dst, m_Format.FromRGBA( BGRAtoRGBA( m_pDIBBits[y*Width()+x] ) | 0xFF000000 ) );
		}
		m_bDirty = TRUE;
		if ( m_FBO ) Unlock( NULL );
	}
	return DD_OK;
}

//////////////////////////////////////////////////////////////////////////////
// OpenGL setup, 2D quads and presenting
//////////////////////////////////////////////////////////////////////////////
GLuint PtGfx_CompileProgram( const char *szVS, const char *szFS, const char **attribs, int nAttribs )
{
	const char *src[2];
	GLuint sh[2];
	GLenum types[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
	const char *body[2] = { szVS, szFS };
	for ( int i=0; i<2; i++ ) {
		src[0] = PTGL_GLSL_HEADER;
		src[1] = body[i];
		sh[i] = glCreateShader( types[i] );
		glShaderSource( sh[i], 2, src, NULL );
		glCompileShader( sh[i] );
		GLint ok = 0;
		glGetShaderiv( sh[i], GL_COMPILE_STATUS, &ok );
		if ( !ok ) {
			char log[4096] = "";
			glGetShaderInfoLog( sh[i], sizeof(log), NULL, log );
			PtGL_Log( "%s shader error:\n%s", i ? "fragment" : "vertex", log );
			return 0;
		}
	}
	GLuint prog = glCreateProgram();
	glAttachShader( prog, sh[0] );
	glAttachShader( prog, sh[1] );
	for ( int i=0; i<nAttribs; i++ ) glBindAttribLocation( prog, i, attribs[i] );
	glLinkProgram( prog );
	glDeleteShader( sh[0] );
	glDeleteShader( sh[1] );
	GLint ok = 0;
	glGetProgramiv( prog, GL_LINK_STATUS, &ok );
	if ( !ok ) {
		char log[4096] = "";
		glGetProgramInfoLog( prog, sizeof(log), NULL, log );
		PtGL_Log( "shader link error:\n%s", log );
		return 0;
	}
	return prog;
}

#ifdef __EMSCRIPTEN__
#define PT_COMPLETION_STATUS_KHR 0x91B1
static BOOL s_bParallelCompile;
#endif

GLuint PtGfx_StartProgram( const char *szVS, const char *szFS, const char **attribs, int nAttribs )
{
#ifdef __EMSCRIPTEN__
	s_bParallelCompile = emscripten_webgl_enable_extension( emscripten_webgl_get_current_context(), "KHR_parallel_shader_compile" );
	if ( s_bParallelCompile ) {
		const char *body[2] = { szVS, szFS };
		GLenum types[2] = { GL_VERTEX_SHADER, GL_FRAGMENT_SHADER };
		GLuint prog = glCreateProgram();
		for ( int i=0; i<2; i++ ) {
			const char *src[2] = { PTGL_GLSL_HEADER, body[i] };
			GLuint sh = glCreateShader( types[i] );
			glShaderSource( sh, 2, src, NULL );
			glCompileShader( sh );			// no status asked: that would wait for the compiler
			glAttachShader( prog, sh );
			glDeleteShader( sh );
		}
		for ( int i=0; i<nAttribs; i++ ) glBindAttribLocation( prog, i, attribs[i] );
		glLinkProgram( prog );
		return prog;
	}
#endif
	return PtGfx_CompileProgram( szVS, szFS, attribs, nAttribs );
}

int PtGfx_ProgramState( GLuint prog )
{
	if ( !prog ) return -1;
#ifdef __EMSCRIPTEN__
	if ( s_bParallelCompile ) {
		GLint done = 0;
		glGetProgramiv( prog, PT_COMPLETION_STATUS_KHR, &done );
		if ( !done ) return 0;
	}
#endif
	GLint ok = 0;
	glGetProgramiv( prog, GL_LINK_STATUS, &ok );
	if ( ok ) return 1;
	char log[4096] = "";
	glGetProgramInfoLog( prog, sizeof(log), NULL, log );
	PtGL_Log( "shader link error:\n%s", log );
	return -1;
}

static const char *s_VS2D =
	"in vec2 aPos;\n"
	"in vec2 aTex;\n"
	"uniform vec2 uScreen;\n"
	"out vec2 vTex;\n"
	"void main() {\n"
	"	gl_Position = vec4( aPos.x/uScreen.x*2.0-1.0, aPos.y/uScreen.y*2.0-1.0, 0.0, 1.0 );\n"
	"	vTex = aTex;\n"
	"}\n";

// uSharp (widescreen.md): sharp-bilinear sampling, PTGL_SHARP_GLSL (ptgfx_internal.h)
static const char *s_FS2D =
	"in vec2 vTex;\n"
	"uniform sampler2D uTex;\n"
	"uniform int uKeyed;\n"
	"uniform int uOpaque;\n"
	"uniform int uSharp;\n"
	"uniform vec4 uBox;\n"		// widescreen.md round 5: the source rectangle (u0, v0, u1, v1)
	"out vec4 oColor;\n"
	PTGL_SHARP_GLSL
	"void main() {\n"
	"	vec2 dx = dFdx( vTex ), dy = dFdy( vTex );\n"
	"	vec2 sz = vec2( textureSize( uTex, 0 ) );\n"
	// scaled: sharp-bilinear, kept half a texel inside the source rectangle - a piece cut from a
	// bigger surface blended with its neighbours there (thin lines between window tiles)
	"	vec2 suv = clamp( ptSharpUV( vTex, sz, dx, dy ), uBox.xy + 0.5/sz, max( uBox.xy + 0.5/sz, uBox.zw - 0.5/sz ) );\n"
	"	vec4 c = uSharp!=0 ? textureGrad( uTex, suv, dx, dy ) : texture( uTex, vTex );\n"
	"	if ( uKeyed!=0 && c.a<0.5 ) discard;\n"
	"	if ( uOpaque!=0 ) c.a = 1.0;\n"
	"	oColor = c;\n"
	"}\n";

BOOL PtGfx_InitGL( HWND hWnd )
{
	if ( g_PtGL.bContext ) return TRUE;
	g_PtGL.hWnd = hWnd;
	if ( !PtGL_CreateContext( hWnd ) ) return FALSE;
	s_GLThread = GetCurrentThreadId();
	g_PtGL.bContext = TRUE;
#ifdef PT_WEB
	PtGLCache_Reset();						// a new context: nothing known about its state (fpsfix.md)
#endif

	const char *attribs[] = { "aPos", "aTex" };
	g_PtGL.Prog2D = PtGfx_CompileProgram( s_VS2D, s_FS2D, attribs, 2 );
	if ( !g_PtGL.Prog2D ) return FALSE;
	g_PtGL.u2D_Screen = glGetUniformLocation( g_PtGL.Prog2D, "uScreen" );
	g_PtGL.u2D_Tex    = glGetUniformLocation( g_PtGL.Prog2D, "uTex" );
	g_PtGL.u2D_Keyed  = glGetUniformLocation( g_PtGL.Prog2D, "uKeyed" );
	g_PtGL.u2D_Opaque = glGetUniformLocation( g_PtGL.Prog2D, "uOpaque" );
	g_PtGL.u2D_Sharp  = glGetUniformLocation( g_PtGL.Prog2D, "uSharp" );
	g_PtGL.u2D_Box    = glGetUniformLocation( g_PtGL.Prog2D, "uBox" );

	glGenVertexArrays( 1, &g_PtGL.VAO );
	glBindVertexArray( g_PtGL.VAO );
	glGenBuffers( 1, &g_PtGL.VBO );
	glBindBuffer( GL_ARRAY_BUFFER, g_PtGL.VBO );
	glBufferData( GL_ARRAY_BUFFER, 1<<20, NULL, GL_STREAM_DRAW );
	return TRUE;
}

void PtGfx_BindRenderTarget( PtSurface *pSurface )
{
	if ( !pSurface || !pSurface->m_FBO ) return;
	PtGfx_Flush();
#ifdef PT_WEB
	// fpsfix.md: texture units the device left alone may still hold this target's own texture;
	// WebGL refuses every draw while a bound texture is also being drawn into (a feedback loop)
	if ( pSurface->m_GLTex ) {
		for ( int u=0; u<10; u++ ) {
			if ( g_PtGLC.Tex[u]!=pSurface->m_GLTex ) continue;
			glActiveTexture( GL_TEXTURE0 + u );
			glBindTexture( GL_TEXTURE_2D, 0 );
		}
		glActiveTexture( GL_TEXTURE0 );
	}
#endif
	glBindFramebuffer( GL_FRAMEBUFFER, pSurface->m_FBO );
	glViewport( 0, 0, pSurface->PhysW(), pSurface->PhysH() );		// widescreen.md: GPU size
	g_PtGL.pBound = pSurface;
}

// widescreen.md: game-size rectangle -> GPU-size scissor of the bound target. Edges are
// rounded on their own (not x and width), so neighbouring rectangles still meet exactly.
void PtGfx_Scissor( int x, int y, int w, int h )
{
	PtSurface *b = g_PtGL.pBound;
	if ( !b || !b->IsScaled() ) { glScissor( x, y, w, h ); return; }
	float sx = b->ScaleX(), sy = b->ScaleY();
	int x0 = (int)floorf( x*sx + 0.5f ), x1 = (int)floorf( (x+w)*sx + 0.5f );
	int y0 = (int)floorf( y*sy + 0.5f ), y1 = (int)floorf( (y+h)*sy + 0.5f );
	glScissor( x0, y0, x1>x0 ? x1-x0 : 0, y1>y0 ? y1-y0 : 0 );
}

// widescreen.md: the GPU size of the screen's back buffer. Web: the page asks for one in
// Module.ptRenderSize = { w, h } (web\settings.js, from the monitor and the UI size
// setting); anything missing or odd keeps the game size (scale 1, exactly as before).
// Kept within 0.5x..4x the game size and the GPU's limits.
// a requested GPU size for game size lw x lh, kept within 0.5x..4x and the GPU's limits
static void ClampRenderSize( int lw, int lh, int *pw, int *ph )
{
	int w = *pw, h = *ph;
	if ( w<=0 || h<=0 ) { *pw = lw; *ph = lh; return; }
#ifdef PT_WEB
	GLint maxRB = 0, maxTex = 0;
	glGetIntegerv( GL_MAX_RENDERBUFFER_SIZE, &maxRB );
	glGetIntegerv( GL_MAX_TEXTURE_SIZE, &maxTex );
	int lim = maxRB>0 ? maxRB : 4096;
	if ( maxTex>0 && maxTex<lim ) lim = maxTex;
#else
	int lim = 4096;
#endif
	if ( w>lw*4 ) w = lw*4;
	if ( h>lh*4 ) h = lh*4;
	if ( w<lw/2 ) w = lw/2;
	if ( h<lh/2 ) h = lh/2;
	if ( w>lim ) w = lim;
	if ( h>lim ) h = lim;
	*pw = w; *ph = h;
}

void PtGfx_GetRenderSize( int lw, int lh, int *pw, int *ph )
{
	*pw = lw; *ph = lh;
#ifdef PT_WEB
	int w = EM_ASM_INT( { var r = Module['ptRenderSize']; return r && r.w > 0 ? Math.round( r.w ) : 0; } );
	int h = EM_ASM_INT( { var r = Module['ptRenderSize']; return r && r.h > 0 ? Math.round( r.h ) : 0; } );
	if ( w<=0 || h<=0 ) return;
	*pw = w; *ph = h;
	ClampRenderSize( lw, lh, pw, ph );
#endif
}

// widescreen.md: live change of the back buffer's game size and GPU size (see ptgfx.h).
// The same PtSurface object is kept (the game holds lpDDSBack): its description and CPU
// copy take the new game size, and its GL storage is made again at the new GPU size.
BOOL PtGfx_ResizeBackBuffer( int gw, int gh, int pw, int ph )
{
	PtSurface *b = g_PtGL.pBack;
	if ( !b || !g_PtGL.bContext || gw<1 || gh<1 ) return FALSE;
	ClampRenderSize( gw, gh, &pw, &ph );
	if ( b->Width()==gw && b->Height()==gh && b->PhysW()==pw && b->PhysH()==ph ) return TRUE;
	PtGfx_Flush();

	if ( b->Width()!=gw || b->Height()!=gh ) {
		BYTE *p = (BYTE *)calloc( ( gw*b->m_Format.BytesPerPixel() + 3 ) & ~3, gh );
		if ( !p ) return FALSE;
		free( b->m_pPixels );
		b->m_pPixels = p;
		b->m_Desc.dwWidth = gw; b->m_Desc.dwHeight = gh;
		b->m_Pitch = ( gw*b->m_Format.BytesPerPixel() + 3 ) & ~3;
		b->m_Desc.lPitch = b->m_Pitch;
		g_PtDisplayW = gw; g_PtDisplayH = gh;
		if ( PtSurface *s = g_PtGL.pPrimary ) {
			// Its GetDC bitmap and CPU copy have the old size: the loading screen (DispLoadingThreadProc) kept using
			// them at the new one and wrote past their end, over the game's memory - the page closed on the next map.
			if ( s->m_hDC ) { SelectObject( s->m_hDC, s->m_hOldBmp ); DeleteDC( s->m_hDC ); }
			if ( s->m_hDIB ) DeleteObject( s->m_hDIB );
			s->m_hDC = 0; s->m_hDIB = 0; s->m_hOldBmp = 0; s->m_pDIBBits = 0;
			free( s->m_pPixels );
			free( s->m_pPacked ); s->m_pPacked = 0;
			s->m_Desc.dwWidth = gw; s->m_Desc.dwHeight = gh;
			s->m_Pitch = ( gw*s->m_Format.BytesPerPixel() + 3 ) & ~3;
			s->m_Desc.lPitch = s->m_Pitch;
			// here and not in EnsureCPU, which draws first: that thread has no OpenGL
			s->m_pPixels = (BYTE *)calloc( s->m_Pitch, gh );
		}
	}
	b->m_PhysW = ( pw!=gw || ph!=gh ) ? pw : 0;
	b->m_PhysH = ( pw!=gw || ph!=gh ) ? ph : 0;

	if ( b->m_FBO ) glDeleteFramebuffers( 1, &b->m_FBO );
	if ( b->m_DepthRB ) glDeleteRenderbuffers( 1, &b->m_DepthRB );
	if ( b->m_GLTex ) glDeleteTextures( 1, &b->m_GLTex );
	b->m_FBO = 0; b->m_DepthRB = 0; b->m_GLTex = 0;
	b->m_bGPUNewer = FALSE;
	if ( g_PtGL.pBound==b ) g_PtGL.pBound = 0;
	if ( !b->MakeRenderTarget() ) return FALSE;
	b->m_bDirty = FALSE;
	PtGL_Log( "render scale: game %dx%d, GPU %dx%d (live change)", gw, gh, b->PhysW(), b->PhysH() );
#ifdef PT_WEB
	emscripten_set_canvas_element_size( "#canvas", b->PhysW(), b->PhysH() );
	EM_ASM( { var r = {}; r.gw = $0; r.gh = $1; r.w = $2; r.h = $3; Module['ptRenderActual'] = r; }, gw, gh, b->PhysW(), b->PhysH() );
#endif
	PtGfx_BindRenderTarget( g_PtGL.pRenderTarget ? g_PtGL.pRenderTarget : b );
	PtGfx_InvalidateDeviceState();
	return TRUE;
}

static BOOL s_2DSmooth = FALSE;		// PtGfx_DrawImageFit: mipmapped bilinear instead of nearest

// Draws src (in texture pixels, top-down) to dst (render target pixels, top-down).
void PtGfx_Draw2DQuad( GLuint tex, int texW, int texH, const RECT &src, const RECT &dst, BOOL bKeyed, BOOL bOpaque, BOOL bBlend, BOOL bPhysDst )
{
	PtGfx_Flush();
	PtSurface *rt = g_PtGL.pRenderTarget;
	PtSurface *b = g_PtGL.pBound;
	// dst units: the bound target's game size (widescreen.md - the viewport may be bigger)
	float scrW, scrH;
	if ( b ) { scrW = (float)( bPhysDst ? b->PhysW() : b->Width() ); scrH = (float)( bPhysDst ? b->PhysH() : b->Height() ); }
	else {
		GLint vp[4];
		glGetIntegerv( GL_VIEWPORT, vp );
		scrW = (float)vp[2]; scrH = (float)vp[3];
	}
	// drawn bigger than the game size: sharp-bilinear instead of nearest
	BOOL bSharp = b && b->IsScaled() && !bPhysDst && !s_2DSmooth;

	float u0 = (float)src.left/texW, u1 = (float)src.right/texW;
	float v0 = (float)src.top/texH,  v1 = (float)src.bottom/texH;
	float x0 = (float)dst.left, x1 = (float)dst.right, y0 = (float)dst.top, y1 = (float)dst.bottom;
	float verts[] = { x0,y0,u0,v0,  x1,y0,u1,v0,  x0,y1,u0,v1,  x1,y1,u1,v1 };

	glUseProgram( g_PtGL.Prog2D );
	glUniform2f( g_PtGL.u2D_Screen, scrW, scrH );
	glUniform1i( g_PtGL.u2D_Tex, 0 );
	glUniform1i( g_PtGL.u2D_Keyed, bKeyed );
	glUniform1i( g_PtGL.u2D_Opaque, bOpaque );
	glUniform1i( g_PtGL.u2D_Sharp, bSharp );
	glUniform4f( g_PtGL.u2D_Box, u0<u1 ? u0 : u1, v0<v1 ? v0 : v1, u0<u1 ? u1 : u0, v0<v1 ? v1 : v0 );
	glActiveTexture( GL_TEXTURE0 );
	glBindTexture( GL_TEXTURE_2D, tex );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, s_2DSmooth ? GL_LINEAR_MIPMAP_LINEAR : GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, ( bSharp || s_2DSmooth ) ? GL_LINEAR : GL_NEAREST );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
	glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );

	glDisable( GL_DEPTH_TEST );
	glDisable( GL_CULL_FACE );
	if ( bBlend ) {
		glEnable( GL_BLEND );
		glBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
	}
	else glDisable( GL_BLEND );
	glDisable( GL_SCISSOR_TEST );
	glColorMask( 1, 1, 1, 0 );

	glBindVertexArray( g_PtGL.VAO );
	glBindBuffer( GL_ARRAY_BUFFER, g_PtGL.VBO );
	glBufferData( GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STREAM_DRAW );
	// the 2D vertex array is used by nothing else: its layout is set once (fpsfix.md)
	static GLuint s_LayoutVAO = 0;
	if ( s_LayoutVAO!=g_PtGL.VAO ) {
		s_LayoutVAO = g_PtGL.VAO;
		for ( int i=0; i<16; i++ ) glDisableVertexAttribArray( i );
		glEnableVertexAttribArray( 0 );
		glVertexAttribPointer( 0, 2, GL_FLOAT, GL_FALSE, 16, (void *)0 );
		glEnableVertexAttribArray( 1 );
		glVertexAttribPointer( 1, 2, GL_FLOAT, GL_FALSE, 16, (void *)8 );
	}
	glDrawArrays( GL_TRIANGLE_STRIP, 0, 4 );

	PtGfx_InvalidateDeviceState();
	(void)rt;
}

// ptgfx.h: a whole picture onto the back buffer, as big as fits (aspect kept, centred), in
// the GPU's own pixels and smoothly scaled - the loading screens are 1920x1280 and the old
// code showed only their top-left 800x600.
void PtGfx_DrawImageFit( LPDIRECTDRAWSURFACE4 lpSrc )
{
	PtSurface *s = (PtSurface *)lpSrc, *b = g_PtGL.pBack;
	if ( !s || !b || !b->m_FBO || !g_PtGL.bContext ) return;
	int iw = s->Width(), ih = s->Height(), pw = b->PhysW(), ph = b->PhysH();
	if ( iw<=0 || ih<=0 || pw<=0 || ph<=0 ) return;
	int w = pw, h = (int)( (long long)ih*pw/iw );
	if ( h>ph ) { h = ph; w = (int)( (long long)iw*ph/ih ); }
	RECT src = { 0, 0, iw, ih };
	RECT dst = { (pw-w)/2, (ph-h)/2, (pw-w)/2 + w, (ph-h)/2 + h };
	GLuint tex = s->GetGLTexture();
	glBindTexture( GL_TEXTURE_2D, tex );
	glTexParameteri( GL_TEXTURE_2D, 0x813D /*GL_TEXTURE_MAX_LEVEL*/, 1000 );
	glGenerateMipmap( GL_TEXTURE_2D );
	PtSurface *pOld = g_PtGL.pRenderTarget;
	PtGfx_BindRenderTarget( b );
	s_2DSmooth = TRUE;
	PtGfx_Draw2DQuad( tex, iw, ih, src, dst, FALSE, TRUE, FALSE, TRUE );
	s_2DSmooth = FALSE;
	g_PtStats.Blits++;
	PtGfx_BindRenderTarget( pOld );
	b->m_bGPUNewer = TRUE;
}

//////////////////////////////////////////////////////////////////////////////
// Diagnostics: per-frame counters and occasional back-buffer snapshots
// (ptgfx_frame<N>.bmp next to game.exe) - shows what was really rendered.
//////////////////////////////////////////////////////////////////////////////
PtStats g_PtStats;
FILE *g_PtTrace = 0;

#ifdef PT_WEB
//////////////////////////////////////////////////////////////////////////////
// Performance overlay (ptgfx_stats.h, fpsfix.md): texture / renderbuffer memory, kept
// per GL object (bytes per mip level) from the GL calls ptgfx makes. "(glX)( ... )"
// calls the real function past the counting macro.
//////////////////////////////////////////////////////////////////////////////
#include <unordered_map>
#include <vector>
// the GL state cache (ptgfx_stats.h): starts with everything unknown
PtGLCache g_PtGLC;
void PtGLCache_Reset()
{
	PtGLCache &c = g_PtGLC;
	memset( c.Cap, -1, sizeof(c.Cap) );
	c.DepthFunc = c.CullFace = c.FrontFace = c.BlendS = c.BlendD = PTGLC_UNKNOWN;
	c.DepthMask = c.ColorMask = -1;
	c.bScissor = c.bViewport = FALSE;
	c.Prog = c.VAO = c.ArrayBuf = c.DrawFB = c.ReadFB = PTGLC_UNKNOWN;
	c.Unit = -1;
	for ( int i=0; i<32; i++ ) c.Tex[i] = PTGLC_UNKNOWN;
}
static struct PtGLCacheInit { PtGLCacheInit() { PtGLCache_Reset(); } } s_PtGLCacheInit;

// filters / wraps last set on each texture (by GL id): MAG, MIN, WRAP_S, WRAP_T (-1 unknown)
struct PtTexParams { GLint v[4]; };
static std::vector<PtTexParams> s_TexParams;
static int TexParamIndex( GLenum pname )
{
	switch ( pname ) {
	case GL_TEXTURE_MAG_FILTER: return 0; case GL_TEXTURE_MIN_FILTER: return 1;
	case GL_TEXTURE_WRAP_S: return 2; case GL_TEXTURE_WRAP_T: return 3;
	}
	return -1;
}
static void ForgetTexParams( GLuint tex )
{
	if ( tex<s_TexParams.size() ) for ( int i=0; i<4; i++ ) s_TexParams[tex].v[i] = -1;
}
void PtPerf_glTexParameteri( GLenum target, GLenum pname, GLint value )
{
	int k = TexParamIndex( pname );
	GLuint tex = g_PtGLC.Unit>=0 ? g_PtGLC.Tex[g_PtGLC.Unit] : PTGLC_UNKNOWN;
	if ( target==GL_TEXTURE_2D && k>=0 && tex!=PTGLC_UNKNOWN && tex!=0 && tex<(1u<<20) ) {
		if ( tex>=s_TexParams.size() ) {
			size_t n = s_TexParams.size();
			s_TexParams.resize( tex+256 );
			for ( size_t i=n; i<s_TexParams.size(); i++ ) for ( int j=0; j<4; j++ ) s_TexParams[i].v[j] = -1;
		}
		if ( s_TexParams[tex].v[k]==value ) { PTGLC_SKIP(); return; }
		s_TexParams[tex].v[k] = value;
	}
	(glTexParameteri)( target, pname, value );
}
void PtPerf_glDeleteBuffers( GLsizei n, const GLuint *buf )
{
	for ( int i=0; i<n; i++ ) if ( g_PtGLC.ArrayBuf==buf[i] ) g_PtGLC.ArrayBuf = PTGLC_UNKNOWN;
	(glDeleteBuffers)( n, buf );
}
void PtPerf_glDeleteVertexArrays( GLsizei n, const GLuint *vao )
{
	for ( int i=0; i<n; i++ ) if ( g_PtGLC.VAO==vao[i] ) g_PtGLC.VAO = PTGLC_UNKNOWN;
	(glDeleteVertexArrays)( n, vao );
}
void PtPerf_glDeleteFramebuffers( GLsizei n, const GLuint *fb )
{
	for ( int i=0; i<n; i++ ) {
		if ( g_PtGLC.DrawFB==fb[i] ) g_PtGLC.DrawFB = PTGLC_UNKNOWN;
		if ( g_PtGLC.ReadFB==fb[i] ) g_PtGLC.ReadFB = PTGLC_UNKNOWN;
	}
	(glDeleteFramebuffers)( n, fb );
}
void PtPerf_glDeleteProgram( GLuint prog )
{
	if ( g_PtGLC.Prog==prog ) g_PtGLC.Prog = PTGLC_UNKNOWN;
	(glDeleteProgram)( prog );
}

// texture / renderbuffer memory for the overlay
static GLuint	s_PerfBoundRB = 0;
static std::unordered_map<unsigned long long, double> s_PerfTexBytes;	// tex<<5 | level -> bytes
static std::unordered_map<GLuint, double> s_PerfRBBytes;
static double	s_PerfTexTotal = 0, s_PerfRBTotal = 0;
static int		s_PerfTexCount = 0;

static void PerfPublishMemory()
{
	g_PtPerf[PTP_TEXMB] = s_PerfTexTotal/1048576.0;
	g_PtPerf[PTP_TEXCOUNT] = s_PerfTexCount;
	g_PtPerf[PTP_RBMB] = s_PerfRBTotal/1048576.0;
}
void PtPerf_glTexImage2D( GLenum target, GLint level, GLint ifmt, GLsizei w, GLsizei h, GLint border, GLenum format, GLenum type, const void *pixels )
{
	(glTexImage2D)( target, level, ifmt, w, h, border, format, type, pixels );
	if ( pixels ) { g_PtPerf[PTP_TEXUP]++; g_PtPerf[PTP_TEXUPKB] += (double)w*h*4/1024.0; }
	GLuint tex = g_PtGLC.Unit>=0 ? g_PtGLC.Tex[g_PtGLC.Unit] : 0;
	if ( target!=GL_TEXTURE_2D || !tex || tex==PTGLC_UNKNOWN || level<0 || level>31 ) return;
	unsigned long long key = ( (unsigned long long)tex<<5 ) | (unsigned)level;
	double bytes = (double)w*h*( ifmt==GL_RGB565 || ifmt==GL_RGBA4 ? 2 : 4 );		// RGBA8 / DEPTH24 / DEPTH24_STENCIL8: 4 bytes a pixel
	auto it = s_PerfTexBytes.find( key );
	if ( it!=s_PerfTexBytes.end() ) { s_PerfTexTotal -= it->second; it->second = bytes; }
	else { s_PerfTexBytes[key] = bytes; if ( level==0 ) s_PerfTexCount++; }
	s_PerfTexTotal += bytes;
	PerfPublishMemory();
}
void PtPerf_glDeleteTextures( GLsizei n, const GLuint *tex )
{
	for ( int i=0; i<n; i++ ) {
		for ( int level=0; level<32; level++ ) {
			auto it = s_PerfTexBytes.find( ( (unsigned long long)tex[i]<<5 ) | (unsigned)level );
			if ( it==s_PerfTexBytes.end() ) { if ( level>0 ) break; continue; }
			s_PerfTexTotal -= it->second;
			if ( level==0 ) s_PerfTexCount--;
			s_PerfTexBytes.erase( it );
		}
		// GL unbinds a deleted texture; its id can come back for a new one
		for ( int u=0; u<32; u++ ) if ( g_PtGLC.Tex[u]==tex[i] ) g_PtGLC.Tex[u] = 0;
		ForgetTexParams( tex[i] );
	}
	(glDeleteTextures)( n, tex );
	PerfPublishMemory();
}
void PtPerf_glBindRenderbuffer( GLenum target, GLuint rb )
{
	s_PerfBoundRB = rb;
	(glBindRenderbuffer)( target, rb );
}
void PtPerf_glRenderbufferStorage( GLenum target, GLenum ifmt, GLsizei w, GLsizei h )
{
	(glRenderbufferStorage)( target, ifmt, w, h );
	if ( !s_PerfBoundRB ) return;
	double &b = s_PerfRBBytes[s_PerfBoundRB];
	s_PerfRBTotal += (double)w*h*4 - b;
	b = (double)w*h*4;
	PerfPublishMemory();
}
void PtPerf_glDeleteRenderbuffers( GLsizei n, const GLuint *rb )
{
	for ( int i=0; i<n; i++ ) {
		auto it = s_PerfRBBytes.find( rb[i] );
		if ( it!=s_PerfRBBytes.end() ) { s_PerfRBTotal -= it->second; s_PerfRBBytes.erase( it ); }
		if ( s_PerfBoundRB==rb[i] ) s_PerfBoundRB = 0;
	}
	(glDeleteRenderbuffers)( n, rb );
	PerfPublishMemory();
}
#endif

// Logs the render target colour at a few points after a draw (trace only).
void PtGfx_TracePixels( const char *szWhat )
{
	PtSurface *rt = g_PtGL.pRenderTarget;
	if ( !g_PtTrace || !rt ) return;
	int pts[4][2] = { { rt->Width()/2, rt->Height()/2 }, { 100, 100 }, { rt->Width()/2, rt->Height()*3/4 }, { rt->Width()-100, 100 } };
	fprintf( g_PtTrace, "   %s -> pixels", szWhat );
	for ( int i=0; i<4; i++ ) {
		BYTE p[4] = { 0 };
		glReadPixels( pts[i][0], pts[i][1], 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, p );
		fprintf( g_PtTrace, " (%d,%d)=%02X%02X%02X", pts[i][0], pts[i][1], p[0], p[1], p[2] );
	}
	fprintf( g_PtTrace, "\n" );
}

static void SaveBackBufferBMP( PtSurface *pBack, int frame )
{
	int w = pBack->PhysW(), h = pBack->PhysH();
	BYTE *rgba = (BYTE *)malloc( w*h*4 );
	if ( !rgba ) return;
	glBindFramebuffer( GL_READ_FRAMEBUFFER, pBack->m_FBO );
	glPixelStorei( GL_PACK_ALIGNMENT, 4 );
	glReadPixels( 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba );
	char name[64];
	sprintf( name, "ptgfx_frame%05d.bmp", frame );
	FILE *fp = fopen( name, "wb" );
	if ( fp ) {
		int rowSize = (w*3+3)&~3;
		BITMAPFILEHEADER bf = { 0x4D42, (DWORD)(54 + rowSize*h), 0, 0, 54 };
		BITMAPINFOHEADER bi; ZeroMemory( &bi, sizeof(bi) );
		bi.biSize = 40; bi.biWidth = w; bi.biHeight = -h; bi.biPlanes = 1; bi.biBitCount = 24;
		fwrite( &bf, sizeof(bf), 1, fp ); fwrite( &bi, sizeof(bi), 1, fp );
		BYTE *row = (BYTE *)calloc( rowSize, 1 );
		for ( int y=0; y<h; y++ ) {			// render targets are top-down
			for ( int x=0; x<w; x++ ) { BYTE *p = rgba + (y*w+x)*4; row[x*3] = p[2]; row[x*3+1] = p[1]; row[x*3+2] = p[0]; }
			fwrite( row, rowSize, 1, fp );
		}
		free( row );
		fclose( fp );
	}
	free( rgba );
}

static void LogFrameStats( int frame )
{
	GLenum err = glGetError();
	PtGL_Log( "frame %d: draws %d (verts %d), blits %d, colorfills %d, text overlays %d, uploads %d, rt switches %d, GL error 0x%X, back %dx%d (GPU %dx%d), rt %s",
		frame, g_PtStats.Draws, g_PtStats.Verts, g_PtStats.Blits, g_PtStats.Fills, g_PtStats.Overlays,
		g_PtStats.Uploads, g_PtStats.RTSwitches, err,
		g_PtGL.pBack ? g_PtGL.pBack->Width() : 0, g_PtGL.pBack ? g_PtGL.pBack->Height() : 0,
		g_PtGL.pBack ? g_PtGL.pBack->PhysW() : 0, g_PtGL.pBack ? g_PtGL.pBack->PhysH() : 0,
		g_PtGL.pRenderTarget==g_PtGL.pBack ? "back" : "other" );
}

void PtGfx_Present( const RECT *lpSrc )
{
	PtSurface *pBack = g_PtGL.pBack;
	if ( !pBack || !g_PtGL.bContext ) return;
	PtGfx_Flush();
	PTPERF_TIME( PTP_PRESENT );
#ifdef PT_WEB
	// fpsfix.md: this frame's DirectDraw counters and the sizes, for the overlay
	PTPERF_ADD( PTP_BLITS, g_PtStats.Blits );
	PTPERF_ADD( PTP_FILLS, g_PtStats.Fills );
	PTPERF_ADD( PTP_RTSW, g_PtStats.RTSwitches );
	PTPERF_SET( PTP_GAMEW, pBack->Width() );  PTPERF_SET( PTP_GAMEH, pBack->Height() );
	PTPERF_SET( PTP_GPUW, pBack->PhysW() );   PTPERF_SET( PTP_GPUH, pBack->PhysH() );
#endif

	static int frame = 0;
	frame++;
	if ( g_PtTrace ) { fclose( g_PtTrace ); g_PtTrace = 0; }
#ifndef PT_WEB			// browser: no snapshots (each one is a GPU read-back and a file in memory)
	if ( frame==299 ) g_PtTrace = fopen( "ptgfx_trace.txt", "wt" );		// traces the next frame (300)
#endif
	if ( frame==1 || frame==60 || frame==300 || frame%1800==0 ) {
		LogFrameStats( frame );
#ifndef PT_WEB
		if ( frame<=18000 ) SaveBackBufferBMP( pBack, frame );
#endif
	}
	ZeroMemory( &g_PtStats, sizeof(g_PtStats) );
	RECT client;
	GetClientRect( g_PtGL.hWnd, &client );
	RECT src = { 0, 0, pBack->Width(), pBack->Height() };
	if ( lpSrc ) src = *lpSrc;
	// widescreen.md: src is in game-size pixels, the FBO in GPU-size ones; the window (the
	// page's canvas on the web) holds the GPU size too, while GetClientRect reports the
	// game size the window was created at
	if ( pBack->IsScaled() ) {
		float sx = pBack->ScaleX(), sy = pBack->ScaleY();
		src.left = (LONG)floorf( src.left*sx + 0.5f ); src.right = (LONG)floorf( src.right*sx + 0.5f );
		src.top = (LONG)floorf( src.top*sy + 0.5f );   src.bottom = (LONG)floorf( src.bottom*sy + 0.5f );
		client.right = (LONG)floorf( client.right*sx + 0.5f );
		client.bottom = (LONG)floorf( client.bottom*sy + 0.5f );
	}

	glBindFramebuffer( GL_READ_FRAMEBUFFER, pBack->m_FBO );
	glBindFramebuffer( GL_DRAW_FRAMEBUFFER, 0 );
	glViewport( 0, 0, client.right, client.bottom );
	glDisable( GL_SCISSOR_TEST );
	glColorMask( 1, 1, 1, 1 );
	glClearColor( 0, 0, 0, 1 );
	glClear( GL_COLOR_BUFFER_BIT );
	// render targets are top-down; the window is bottom-up: flip while scaling
	glBlitFramebuffer( src.left, src.top, src.right, src.bottom,
		0, client.bottom, client.right, 0, GL_COLOR_BUFFER_BIT, GL_LINEAR );
	PtGL_SwapBuffers();
	FlushDeadGL();
	s_PresentCount++;
	TrimTextPool();
	PtGfx_BindRenderTarget( g_PtGL.pRenderTarget );
	PtGfx_InvalidateDeviceState();
}

//////////////////////////////////////////////////////////////////////////////
// Clipper (window clipping is implicit with OpenGL)
//////////////////////////////////////////////////////////////////////////////
class PtClipper : public PtStub_IDirectDrawClipper {
public:
	STDMETHODIMP_(HRESULT) SetHWnd( DWORD, HWND ) override { return DD_OK; }
};

//////////////////////////////////////////////////////////////////////////////
// IDirectDraw4
//////////////////////////////////////////////////////////////////////////////
IDirect3D3 *PtGfx_CreateD3D();			// ptgfx_device.cpp

class PtDirectDraw : public PtStub_IDirectDraw4 {
public:
	STDMETHODIMP_(HRESULT) QueryInterface( REFIID riid, LPVOID FAR * ppvObj ) override
	{
		if ( !ppvObj ) return E_POINTER;
		if ( riid==IID_IDirectDraw4 || riid==IID_IUnknown ) { *ppvObj = this; AddRef(); return DD_OK; }
		if ( riid==IID_IDirect3D3 ) { *ppvObj = PtGfx_CreateD3D(); return DD_OK; }
		*ppvObj = 0;
		return E_NOINTERFACE;
	}

	STDMETHODIMP_(HRESULT) SetCooperativeLevel( HWND hWnd, DWORD ) override
	{
		if ( hWnd && !PtGfx_InitGL( hWnd ) ) return DDERR_GENERIC;
		return DD_OK;
	}

	STDMETHODIMP_(HRESULT) SetDisplayMode( DWORD w, DWORD h, DWORD bpp, DWORD, DWORD ) override
	{
		g_PtDisplayW = w; g_PtDisplayH = h;
		if ( bpp==32 ) g_PtDisplayFormat.SetRGB( 32, 0xFF0000, 0xFF00, 0xFF, 0 );
		else g_PtDisplayFormat.SetRGB( 16, 0xF800, 0x07E0, 0x001F, 0 );
		return DD_OK;
	}
	STDMETHODIMP_(HRESULT) RestoreDisplayMode() override { return DD_OK; }
	STDMETHODIMP_(HRESULT) FlipToGDISurface() override { return DD_OK; }
	STDMETHODIMP_(HRESULT) WaitForVerticalBlank( DWORD, HANDLE ) override { return DD_OK; }

	STDMETHODIMP_(HRESULT) GetDisplayMode( LPDDSURFACEDESC2 lpDesc ) override
	{
		if ( !lpDesc ) return DDERR_INVALIDPARAMS;
		ZeroMemory( lpDesc, sizeof(DDSURFACEDESC2) );
		lpDesc->dwSize = sizeof(DDSURFACEDESC2);
		lpDesc->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
		lpDesc->dwWidth = g_PtDisplayW;
		lpDesc->dwHeight = g_PtDisplayH;
		g_PtDisplayFormat.ToDDPF( &lpDesc->ddpfPixelFormat );
		return DD_OK;
	}

	STDMETHODIMP_(HRESULT) GetCaps( LPDDCAPS lpHW, LPDDCAPS lpHEL ) override
	{
		LPDDCAPS caps[2] = { lpHW, lpHEL };
		for ( int i=0; i<2; i++ ) {
			if ( !caps[i] ) continue;
			DWORD size = caps[i]->dwSize ? caps[i]->dwSize : sizeof(DDCAPS);
			ZeroMemory( caps[i], size );
			caps[i]->dwSize = size;
			caps[i]->dwCaps = DDCAPS_3D | DDCAPS_BLT | DDCAPS_BLTSTRETCH | DDCAPS_COLORKEY | DDCAPS_BLTCOLORFILL;
			caps[i]->dwCKeyCaps = DDCKEYCAPS_SRCBLT;
			caps[i]->dwVidMemTotal = caps[i]->dwVidMemFree = 512*1024*1024;
			caps[i]->ddsCaps.dwCaps = DDSCAPS_3DDEVICE | DDSCAPS_TEXTURE | DDSCAPS_ZBUFFER | DDSCAPS_MIPMAP | DDSCAPS_VIDEOMEMORY;
		}
		return DD_OK;
	}

	STDMETHODIMP_(HRESULT) GetAvailableVidMem( LPDDSCAPS2, LPDWORD lpTotal, LPDWORD lpFree ) override
	{
		if ( lpTotal ) *lpTotal = 512*1024*1024;
		if ( lpFree ) *lpFree = 512*1024*1024;
		return DD_OK;
	}

	STDMETHODIMP_(HRESULT) EnumDisplayModes( DWORD, LPDDSURFACEDESC2, LPVOID lpContext, LPDDENUMMODESCALLBACK2 lpCallback ) override
	{
		static const DWORD modes[][2] = { {800,600}, {1024,768}, {1280,1024}, {1600,1200} };
		for ( int bpp=16; bpp<=32; bpp+=16 )
			for ( int i=0; i<4; i++ ) {
				DDSURFACEDESC2 d;
				ZeroMemory( &d, sizeof(d) );
				d.dwSize = sizeof(d);
				d.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
				d.dwWidth = modes[i][0]; d.dwHeight = modes[i][1];
				PtFormat f;
				if ( bpp==32 ) f.SetRGB( 32, 0xFF0000, 0xFF00, 0xFF, 0 ); else f.SetRGB( 16, 0xF800, 0x07E0, 0x001F, 0 );
				f.ToDDPF( &d.ddpfPixelFormat );
				if ( lpCallback( &d, lpContext )==DDENUMRET_CANCEL ) return DD_OK;
			}
		return DD_OK;
	}

	STDMETHODIMP_(HRESULT) CreateClipper( DWORD, LPDIRECTDRAWCLIPPER FAR *lplpClipper, IUnknown FAR * ) override
	{
		if ( !lplpClipper ) return DDERR_INVALIDPARAMS;
		*lplpClipper = new PtClipper;
		return DD_OK;
	}

	STDMETHODIMP_(HRESULT) CreateSurface( LPDDSURFACEDESC2 lpDesc, LPDIRECTDRAWSURFACE4 FAR *lplpSurface, IUnknown FAR * ) override
	{
		if ( !lpDesc || !lplpSurface ) return DDERR_INVALIDPARAMS;
		*lplpSurface = 0;
		DWORD caps = lpDesc->ddsCaps.dwCaps;

		PtSurfaceKind kind = PTSURF_PLAIN;
		if ( caps & DDSCAPS_PRIMARYSURFACE ) kind = PTSURF_PRIMARY;
		else if ( caps & DDSCAPS_ZBUFFER ) kind = PTSURF_ZBUFFER;
		else if ( (caps & DDSCAPS_3DDEVICE) && !(caps & DDSCAPS_TEXTURE) ) kind = PTSURF_BACK;

		PtSurface *pSurf = new PtSurface;
		if ( !pSurf->Create( lpDesc, kind ) ) { pSurf->Release(); return DDERR_OUTOFMEMORY; }

		// full-screen flip chain: primary + back buffer
		if ( kind==PTSURF_PRIMARY && (caps & DDSCAPS_FLIP) && (lpDesc->dwFlags & DDSD_BACKBUFFERCOUNT) && lpDesc->dwBackBufferCount ) {
			DDSURFACEDESC2 bd = *lpDesc;
			bd.dwFlags &= ~DDSD_BACKBUFFERCOUNT;
			bd.ddsCaps.dwCaps = DDSCAPS_BACKBUFFER | DDSCAPS_3DDEVICE;
			PtSurface *pBack = new PtSurface;
			if ( !pBack->Create( &bd, PTSURF_BACK ) ) { pBack->Release(); pSurf->Release(); return DDERR_OUTOFMEMORY; }
			pSurf->m_pAttached = pBack;
		}

		// mip-map chain
		if ( (caps & DDSCAPS_MIPMAP) && (lpDesc->dwFlags & DDSD_MIPMAPCOUNT) && lpDesc->dwMipMapCount>1 ) {
			PtSurface *pPrev = pSurf;
			for ( DWORD level=1; level<lpDesc->dwMipMapCount; level++ ) {
				DDSURFACEDESC2 md = pSurf->m_Desc;
				md.dwWidth = max( 1u, pSurf->m_Desc.dwWidth>>level );
				md.dwHeight = max( 1u, pSurf->m_Desc.dwHeight>>level );
				md.dwMipMapCount = lpDesc->dwMipMapCount - level;
				PtSurface *pLevel = new PtSurface;
				if ( !pLevel->Create( &md, PTSURF_PLAIN ) ) { pLevel->Release(); break; }
				pPrev->m_pAttached = pLevel;
				pPrev = pLevel;
			}
		}

		if ( kind==PTSURF_PRIMARY ) g_PtGL.pPrimary = pSurf;
		*lplpSurface = pSurf;
		return DD_OK;
	}
};

HRESULT PtGfx_DirectDrawCreate( LPDIRECTDRAW4 *lplpDD )
{
	if ( !lplpDD ) return DDERR_INVALIDPARAMS;
	if ( !g_PtDisplayFormat.bpp ) g_PtDisplayFormat.SetRGB( 16, 0xF800, 0x07E0, 0x001F, 0 );
	*lplpDD = new PtDirectDraw;
	PtText_Install();
	return DD_OK;
}

HFONT WINAPI PtGfx_CreateFontA( int cHeight, int cWidth, int cEscapement, int cOrientation, int cWeight,
	DWORD bItalic, DWORD bUnderline, DWORD bStrikeOut, DWORD iCharSet, DWORD iOutPrecision,
	DWORD iClipPrecision, DWORD iQuality, DWORD iPitchAndFamily, LPCSTR pszFaceName )
{
	return CreateFontA( cHeight, cWidth, cEscapement, cOrientation, cWeight, bItalic, bUnderline, bStrikeOut,
		iCharSet, iOutPrecision, iClipPrecision, NONANTIALIASED_QUALITY, iPitchAndFamily, pszFaceName );
}
