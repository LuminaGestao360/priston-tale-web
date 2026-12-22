// ptgfx_aura.cpp - the auras round the players (auravisual.cpp says who wears which): the
// light on the ground under them, flames, sparks, feathers, stars, banners, crystals; and the wings
// on their backs.
//
// Nothing is loaded: every shape is made in the pixel shader, in one draw call for all the
// auras on the screen. The pieces are quads built here each frame from the time alone (no
// state to keep), placed in the world, projected like the game's own vertices and tested
// against its depth without writing it: walls and the character hide what is behind them.

#include <stdio.h>
#include <math.h>
#include <string.h>
#include "ptgfx_internal.h"

// Shapes (aV.z in the shader). From FX_FLOOR on: the drawing on the ground, FX_FLOOR + aura number
enum { FX_GLOW, FX_STAR, FX_FEATHER, FX_FLAME, FX_LINE, FX_CRYSTAL, FX_BANNER, FX_CROWN, FX_MIST, FX_BEAM, FX_BOLT,
	FX_PLUME, FX_LEAF, FX_SHARD, FX_FIREPLUME, FX_WEB, FX_FLOOR = 20 };

static const char *s_AuraVS =
	"uniform mat3 uRot; uniform vec4 uProj; uniform vec2 uZQ; uniform vec2 uScreen;\n"
	"in vec3 aP; in vec4 aV; in vec4 aC;\n"
	"out vec2 vP; out vec4 vC; flat out int vKind; flat out float vSeed;\n"
	"void main() {\n"
	"	vec3 c = uRot*aP;\n"
	"	vP = aV.xy; vC = aC; vKind = int( aV.z + 0.5 ); vSeed = aV.w;\n"
	"	if ( c.z<24.0 ) { gl_Position = vec4( 0.0, 0.0, 2.0, 1.0 ); return; }\n"		// beyond the far plane: not drawn
	"	vec2 px = vec2( uProj.z*(1.0 + uProj.x*c.x/c.z), uProj.w*(1.0 - uProj.y*c.y/c.z) );\n"
	"	float zb = uZQ.x + uZQ.y/( vKind>=20 ? c.z - 5.0 : c.z );\n"					// the ground's drawing: over the ground
	"	gl_Position = vec4( ((px.x+0.5)/uScreen.x*2.0-1.0)*c.z, ((px.y+0.5)/uScreen.y*2.0-1.0)*c.z,\n"
	"		(clamp( zb, 0.0, 1.0 )*0.9999*2.0-1.0)*c.z, c.z );\n"
	"}\n";

static const char *s_AuraFS =
	"in vec2 vP; in vec4 vC; flat in int vKind; flat in float vSeed;\n"
	"uniform float uTime;\n"
	"out vec4 oColor;\n"
	"const float TAU = 6.2831853;\n"
	"float gPx;\n"										// size of a screen pixel in the shape's units
	"float ln( float d, float w ) { return clamp( ( w - d )/gPx + 0.5, 0.0, 1.0 )*min( 1.0, 0.45 + w/gPx ); }\n"	// a line, w half its width
	"float ring( float r, float R, float w ) { return ln( abs( r - R ), w ) + 0.35*exp( -abs( r - R )*22.0 ); }\n"
	"float seg( vec2 p, vec2 a, vec2 b ) { vec2 q = p - a, d = b - a; return length( q - d*clamp( dot( q, d )/dot( d, d ), 0.0, 1.0 ) ); }\n"
	"float hash( float n ) { return fract( sin( n*127.1 )*43758.545 ); }\n"
	"vec2 rot( vec2 p, float a ) { float s = sin( a ), c = cos( a ); return vec2( c*p.x - s*p.y, s*p.x + c*p.y ); }\n"
	// lines of the star polygon {n/k} with its points at radius R
	"float poly( vec2 p, int n, float k, float R, float w ) {\n"
	"	float h = R*cos( 3.14159265*k/float( n ) ), m = 0.0;\n"
	"	if ( dot( p, p )>R*R*1.02 ) return 0.0;\n"
	"	for ( int i=0; i<n; i++ ) { float a = TAU*float( i )/float( n ); m = max( m, ln( abs( dot( p, vec2( cos( a ), sin( a ) ) ) - h ), w ) ); }\n"
	"	return m;\n"
	"}\n"
	// distance to a five-pointed star, points at radius r
	"float star5( vec2 p, float r ) {\n"
	"	const vec2 k1 = vec2( 0.809016994, -0.587785252 ), k2 = vec2( -0.809016994, -0.587785252 );\n"
	"	p.x = abs( p.x ); p -= 2.0*max( dot( k1, p ), 0.0 )*k1; p -= 2.0*max( dot( k2, p ), 0.0 )*k2;\n"
	"	p.x = abs( p.x ); p.y -= r;\n"
	"	vec2 ba = 0.42*vec2( 0.587785252, 0.809016994 ) - vec2( 0.0, 1.0 );\n"
	"	float h = clamp( dot( p, ba )/dot( ba, ba ), 0.0, r );\n"
	"	return length( p - ba*h )*sign( p.y*ba.x - p.x*ba.y );\n"
	"}\n"
	// made-up letters round the GM's circle: a stem and strokes chosen by the letter's number
	"float runes( vec2 p, float r ) {\n"
	"	float a = atan( p.y, p.x )/TAU*18.0, id = floor( a );\n"
	"	vec2 q = vec2( ( fract( a ) - 0.5 )*TAU/18.0*r, r - 0.86 );\n"
	"	if ( abs( q.y )>0.075 ) return 0.0;\n"
	"	float h = hash( id + 3.0 ), g = hash( id + 31.0 ), f = hash( id + 77.0 ), s = g>0.5 ? 1.0 : -1.0;\n"
	"	float d = seg( q, vec2( 0.0, -0.05 ), vec2( 0.0, 0.05 ) );\n"
	"	d = min( d, seg( q, vec2( 0.0, h>0.5 ? 0.05 : 0.0 ), vec2( 0.045*s, h>0.5 ? 0.015 : 0.04 ) ) );\n"
	"	d = min( d, seg( q, vec2( 0.045*s, 0.015 ), vec2( f>0.4 ? 0.0 : -0.04*s, -0.02 ) ) );\n"
	"	return ln( d, 0.009 );\n"
	"}\n"
	"vec4 lit( vec3 c, float a, float body ) { a = clamp( a, 0.0, 1.0 ); return vec4( c*a, a*( 0.6 + 0.4*body ) ); }\n"	// body 1: paint; 0: more of a light. Light alone would not be seen on snow
	"vec4 floorDrawing( int k, vec2 p, vec3 c ) {\n"
	"	float r = length( p ), t = uTime, glow = max( 0.0, 1.0 - r ); glow *= glow;\n"
	"	if ( r>=1.0 ) return vec4( 0.0 );\n"
	"	if ( k==7 ) {\n"								// Mestre do Jogo
	"		vec2 q = rot( p, t*0.35 ), i = rot( p, -t*0.6 );\n"
	"		float l = ring( r, 0.95, 0.011 ) + ring( r, 0.77, 0.011 );\n"
	"		vec4 o = lit( mix( c, vec3( 1.0 ), 0.25 ), l + runes( q, r ), 1.0 );\n"
	"		o += lit( c, poly( q, 8, 3.0, 0.77, 0.009 )*0.9, 0.4 );\n"
	"		o += lit( mix( c, vec3( 1.0 ), 0.5 ), poly( i, 6, 2.0, 0.52, 0.008 )*0.9, 0.6 );\n"
	"		return o + lit( c, glow*0.7, 0.1 );\n"
	"	}\n"
	"	if ( k==1 ) {\n"								// Gloria Eterna: a laurel wreath
	"		vec2 q = rot( p, t*0.3 ); float a = atan( q.y, q.x )/TAU*24.0;\n"
	"		vec2 f = rot( vec2( ( fract( a ) - 0.5 )*TAU/24.0*r, r - 0.76 ), 0.6 );\n"
	"		float e = length( f/vec2( 0.05, 0.115 ) );\n"
	"		float leaf = clamp( ( 1.0 - e )/( gPx*14.0 ) + 0.5, 0.0, 1.0 )*( 0.55 + 0.45*smoothstep( 0.0, 0.02, abs( f.x ) ) );\n"
	"		return lit( c, ring( r, 0.92, 0.012 ) + leaf*0.75, 0.55 ) + lit( c, glow*0.75, 0.1 );\n"
	"	}\n"
	"	if ( k==2 ) {\n"								// Estrela da Classe
	"		vec2 q = rot( p, t*0.4 ); float d = star5( q, 0.88 );\n"
	"		vec4 o = lit( mix( c, vec3( 1.0 ), 0.12 ), ring( r, 0.92, 0.014 ) + ln( abs( d ), 0.012 ), 1.0 );\n"
	"		return o + lit( c, clamp( 0.5 - d/gPx, 0.0, 1.0 )*0.38 + glow*0.5, 0.3 );\n"
	"	}\n"
	"	if ( k==3 ) {\n"								// Brasao do Castelo: a shield, upright to the viewer (vSeed: the camera's turn)
	"		vec2 q = rot( p, vSeed ); q.x = abs( q.x );\n"
	"		float side = 0.5*sqrt( clamp( ( q.y + 0.72 )/1.0, 0.0, 1.0 ) );\n"	// narrows to the point below
	"		if ( q.y>0.28 ) side = 0.5;\n"
	"		float d = max( ( q.x - side )*0.8, q.y - 0.56 ); d = max( d, -0.72 - q.y );\n"
	"		float in_ = clamp( 0.5 - d/gPx, 0.0, 1.0 );\n"
	"		float gold = ln( abs( d ), 0.02 ) + in_*max( ln( q.x, 0.016 ), ln( abs( q.y - 0.12 ), 0.016 ) );\n"
	"		vec4 o = lit( mix( c, vec3( 1.0 ), 0.2 ), ring( r, 0.94, 0.014 ), 1.0 );\n"
	"		o += lit( c*0.9, in_*0.6, 0.6 );\n"
	"		return o + lit( vec3( 1.0, 0.86, 0.5 ), gold, 0.8 ) + lit( c, glow*0.45, 0.1 );\n"
	"	}\n"
	"	if ( k==4 ) {\n"								// Chama do Sobrevivente
	"		float a = atan( p.y, p.x ), n = 0.5 + 0.25*sin( a*5.0 + t*1.7 ) + 0.25*sin( a*9.0 - t*2.3 + r*8.0 );\n"
	"		return lit( c, smoothstep( 1.0, 0.35, r + n*0.18 )*0.85, 0.2 ) + lit( vec3( 1.0, 0.7, 0.3 ), glow*0.5, 0.0 );\n"
	"	}\n"
	"	if ( k==5 ) {\n"								// Brasa do Sobrevivente
	"		float a = fract( atan( p.y, p.x )/TAU*14.0 + t*0.45 );\n"
	"		return lit( c, ring( r, 0.8, 0.014 )*smoothstep( 0.0, 0.08, a )*smoothstep( 0.62, 0.54, a )*0.8, 0.4 ) + lit( c, glow*0.7, 0.1 );\n"
	"	}\n"
	"	float a = atan( p.y, p.x ), n = 0.5 + 0.5*sin( a*3.0 + r*7.0 - t*0.9 )*sin( a*2.0 - r*5.0 + t*0.6 );\n"		// Fulgor das Masmorras
	"	return lit( c, smoothstep( 1.0, 0.2, r )*( 0.35 + 0.5*n ), 0.25 ) + lit( c, ring( r, 0.86, 0.008 )*0.35, 0.2 );\n"
	"}\n"
	"void main() {\n"
	"	vec2 p = vP; vec3 c = vC.rgb; float t = uTime, r = length( p );\n"
	"	gPx = max( max( length( dFdx( p ) ), length( dFdy( p ) ) ), 0.0001 );\n"
	"	vec4 o = vec4( 0.0 );\n"
	"	if ( vKind>=20 ) o = floorDrawing( vKind - 20, p, c );\n"
	"	else if ( vKind==0 ) { float g = max( 0.0, 1.0 - r ); o = lit( mix( c, vec3( 1.0, 0.97, 0.9 ), smoothstep( 0.55, 0.95, g ) ), g*g*1.5, 0.25 ); }\n"
	"	else if ( vKind==1 ) { float d = star5( p, 0.6 ), g = max( 0.0, 1.0 - r );\n"
	"		o = lit( mix( vec3( 1.0 ), c*0.85, smoothstep( -0.13, -0.03, d ) ), clamp( 0.5 - d/gPx, 0.0, 1.0 ), 1.0 ) + lit( c, g*g*0.9, 0.1 ); }\n"
	"	else if ( vKind==2 ) { float w = 0.34*sqrt( max( 0.0, 1.0 - p.y*p.y ) )*( 0.75 - 0.25*p.y );\n"
	"		float b = clamp( 0.5 + ( w - abs( p.x ) )/gPx, 0.0, 1.0 )*step( abs( p.y ), 0.98 ), g = max( 0.0, 1.0 - r );\n"
	"		o = lit( mix( c, vec3( 1.0, 0.97, 0.85 ), 0.6 )*( 0.72 + 0.28*smoothstep( 0.02, 0.08, abs( p.x ) ) ), b*0.95, 0.85 ) + lit( c, g*g*0.4, 0.0 ); }\n"
	"	else if ( vKind==3 ) {\n"						// a tongue of flame, its foot at the bottom
	"		float y = p.y*0.5 + 0.5, s = vSeed;\n"
	"		float x = p.x + ( sin( t*6.0 + s*7.0 - y*4.5 )*0.32 + sin( t*10.7 + s*3.0 - y*9.0 )*0.13 )*y;\n"
	"		float top = 0.72 + 0.2*sin( t*5.3 + s*11.0 )*sin( t*3.1 + s*5.0 );\n"
	"		float w = 0.62*smoothstep( -0.02, 0.2, y )*sqrt( max( 0.0, 1.0 - y/top ) );\n"
	"		float b = smoothstep( 0.0, 0.3, w - abs( x ) );\n"
	"		o = lit( mix( c, vec3( 1.0, 0.92, 0.55 ), b*( 1.0 - y )*0.9 ), b*( 1.0 - y*0.55 ), 0.25 ); }\n"
	"	else if ( vKind==4 ) o = lit( c, clamp( ( 1.0 - abs( p.x ) )/max( gPx, 0.4 ), 0.0, 1.0 ), 0.9 );\n"
	"	else if ( vKind==5 ) { vec2 q = p/vec2( 0.42, 0.82 ); float d = abs( q.x ) + abs( q.y ) - 1.0, g = max( 0.0, 1.0 - r );\n"
	"		float sh = ( p.x>0.0 ? 1.0 : 0.55 )*( p.y>0.0 ? 1.0 : 0.8 );\n"
	"		o = lit( mix( c, vec3( 1.0 ), 0.35 )*sh, clamp( 0.5 - d*0.4/gPx, 0.0, 1.0 ), 0.9 ) + lit( c, g*g*0.7, 0.1 ); }\n"
	"	else if ( vKind==6 ) {\n"						// cloth, held at the left
	"		float u = p.x*0.5 + 0.5, w = sin( t*4.0 + vSeed - u*4.0 )*0.16*u, y = p.y - w;\n"
	"		float d = max( abs( y ) - 0.74, ( u - 0.98 ) + 0.3*( 1.0 - abs( y )/0.74 ) );\n"
	"		float b = clamp( 0.5 - d/gPx, 0.0, 1.0 );\n"
	"		vec3 k = mix( c, vec3( 1.0, 0.87, 0.52 ), max( ln( abs( abs( y ) - 0.62 ), 0.05 ), ln( abs( length( vec2( u - 0.36, y*0.5 ) ) - 0.13 ), 0.035 ) ) );\n"
	"		o = lit( k*( 0.86 + 0.5*cos( t*4.0 + vSeed - u*4.0 )*u*0.5 ), b*0.95, 0.95 ); }\n"
	"	else if ( vKind==7 ) {\n"
	"		float x = abs( p.x ), top = x<0.33 ? mix( 0.62, 0.02, x/0.33 ) : mix( 0.02, 0.42, ( x - 0.33 )/0.42 );\n"
	"		float d = max( max( x - 0.75 + 0.1*( 0.42 - p.y ), p.y - top ), -0.48 - 0.12*( 1.0 - x*x*1.7 ) - p.y );\n"
	"		float g = max( 0.0, 1.0 - r );\n"
	"		o = lit( mix( vec3( 1.0, 0.96, 0.86 ), c*0.75, max( ln( abs( p.y + 0.3 ), 0.05 ), smoothstep( -0.16, -0.05, d ) ) ), clamp( 0.5 - d*0.7/gPx, 0.0, 1.0 ), 0.9 ) + lit( c, g*g*0.8, 0.0 ); }\n"
	"	else if ( vKind==8 ) { float g = max( 0.0, 1.0 - r ); o = lit( c, g*g, 0.35 ); }\n"
	"	else if ( vKind==9 ) { float y = p.y*0.5 + 0.5; o = lit( c, ( 1.0 - p.x*p.x )*( 1.0 - y )*smoothstep( 0.0, 0.06, y ), 0.05 ); }\n"
	"	else if ( vKind==10 ) {\n"						// a thin bolt, jumping to a new shape several times a second
	"		float y = ( p.y*0.5 + 0.5 )*7.0, i = floor( y ), a = hash( i + vSeed ) - 0.5, b = hash( i + 1.0 + vSeed ) - 0.5;\n"
	"		float d = abs( p.x - mix( a, b, fract( y ) )*1.5 );\n"
	"		o = lit( mix( c, vec3( 1.0 ), 0.45 ), ( ln( d, 0.06 ) + 0.3*exp( -d*7.0 ) )*smoothstep( 1.0, 0.7, abs( p.y ) )*smoothstep( 1.0, 0.6, abs( p.x ) ), 0.2 ); }\n"
	// pieces of the wings: v runs from the root (0) to the tip (1); vSeed: how light the tip is
	"	else if ( vKind>=11 && vKind<=14 ) {\n"
	"		float v = p.y*0.5 + 0.5, x = p.x, ax = abs( p.x ), s = vSeed, w; vec3 k; float a = 1.0;\n"
	"		if ( vKind==11 ) {\n"							// a feather
	"			w = 0.92*sqrt( smoothstep( 0.0, 0.4, v )*0.92 + 0.08 )*sqrt( max( 0.0, 1.0 - pow( smoothstep( 0.55, 1.0, v ), 2.0 ) ) );\n"
	"			k = mix( c*0.62, mix( c, vec3( 1.0 ), s ), smoothstep( 0.05, 0.95, v ) );\n"
	"			k *= 0.93 + 0.07*sin( v*70.0 - ax*16.0 );\n"
	"			k *= mix( 0.62, 1.0, smoothstep( 0.0, 0.22, w - ax ) );\n"				// a darker rim keeps the feathers apart
	"			k = mix( k, vec3( 1.0 ), ln( ax, 0.05 )*0.4*( 1.0 - v ) );\n"
	"		} else if ( vKind==12 ) {\n"						// a leaf
	"			w = 0.95*pow( max( 0.0, sin( 3.14159*pow( v, 0.8 ) ) ), 0.8 );\n"
	"			k = mix( c*0.7, mix( c, vec3( 1.0, 0.95, 0.5 ), s ), v );\n"
	"			k *= 0.86 + 0.14*step( 0.5, fract( v*7.0 - ax*1.1 ) );\n"
	"			k = mix( k, vec3( 0.93, 1.0, 0.7 ), ln( ax, 0.06 )*0.55 );\n"
	"			k *= mix( 0.6, 1.0, smoothstep( 0.0, 0.2, w - ax ) );\n"
	"		} else if ( vKind==13 ) {\n"						// a splinter of crystal
	"			w = v<0.22 ? v/0.22 : ( 1.0 - v )/0.78; w *= 0.95;\n"
	"			k = mix( c, vec3( 1.0 ), 0.5*s )*( x>0.0 ? 1.0 : 0.58 )*( v<0.22 ? 0.8 : 1.0 );\n"
	"			k += vec3( 0.5 )*exp( -pow( ( fract( t*0.35 + s ) - v )*9.0, 2.0 ) );\n"		// a gleam running along it
	"			k = mix( k, vec3( 1.0 ), ln( ax, 0.045 )*0.6 ); a = 0.86;\n"
	"		} else {\n"									// a feather of fire
	"			x += ( sin( t*7.0 + s*20.0 - v*7.0 )*0.24 + sin( t*12.0 + s*9.0 - v*13.0 )*0.1 )*v; ax = abs( x );\n"
	"			w = 0.85*sqrt( smoothstep( 0.0, 0.3, v ) + 0.05 )*sqrt( max( 0.0, 1.0 - v ) );\n"
	"			k = mix( mix( vec3( 1.0, 0.9, 0.5 ), c, smoothstep( 0.0, 0.5, v + ax*0.4 ) ), c*0.5, smoothstep( 0.6, 1.0, v ) );\n"
	"			a = smoothstep( 0.0, 0.35, w - ax )*( 1.0 - v*0.4 );\n"
	"		}\n"
	"		o = lit( min( k, vec3( 1.0 ) ), a*clamp( 0.5 + ( w - ax )/gPx, 0.0, 1.0 ), vKind==14 ? 0.35 : 1.0 );\n"
	"	}\n"
	"	else if ( vKind==15 ) {\n"						// the skin between two fingers of a wing: a triangle from its root (y 0) to a hollow edge (y 1)
	"		float q = p.x/max( p.y, 0.001 ), e = 1.0 - 0.24*( 1.0 - q*q ) - p.y;\n"
	"		vec3 k = c*( 0.45 + 0.55*p.y )*( 0.82 + 0.18*abs( q ) );\n"
	"		k = mix( k, mix( c, vec3( 1.0 ), 0.45 ), ln( e, 0.025 )*0.8 + 0.25*exp( -abs( fract( q*1.5 + 0.5 ) - 0.5 )*14.0 )*p.y );\n"
	"		o = lit( k, clamp( 0.5 + e/gPx, 0.0, 1.0 )*0.9, 1.0 ); }\n"
	"	o *= vC.a;\n"
	"	if ( max( max( o.r, o.g ), max( o.b, o.a ) )<0.004 ) discard;\n"
	"	oColor = o;\n"
	"}\n";

static GLuint s_Prog, s_VAO, s_VBO;
static GLint s_uRot, s_uProj, s_uZQ, s_uScreen, s_uTime;

static BOOL Init()
{
	static BOOL s_bTried = FALSE;
	if ( s_bTried ) return s_Prog!=0;
	s_bTried = TRUE;
	const char *attribs[] = { "aP", "aV", "aC" };
	s_Prog = PtGfx_CompileProgram( s_AuraVS, s_AuraFS, attribs, 3 );
	if ( !s_Prog ) { PtGL_Log( "auras: shader failed, none drawn" ); return FALSE; }
	s_uRot = glGetUniformLocation( s_Prog, "uRot" );
	s_uProj = glGetUniformLocation( s_Prog, "uProj" );
	s_uZQ = glGetUniformLocation( s_Prog, "uZQ" );
	s_uScreen = glGetUniformLocation( s_Prog, "uScreen" );
	s_uTime = glGetUniformLocation( s_Prog, "uTime" );
	glGenVertexArrays( 1, &s_VAO );
	glGenBuffers( 1, &s_VBO );
	PtGL_Log( "auras: ready" );
	return TRUE;
}

// ---- the quads ----
struct V3 { float x, y, z; };
struct AuVertex { V3 p; float u, v, kind, seed, r, g, b, a; };
#define AU_VERTS	( 6*2000 )
static AuVertex s_Verts[AU_VERTS];
static int s_nVerts;

static V3 Vec( float x, float y, float z ) { V3 v = { x, y, z }; return v; }
static V3 Add( const V3 &a, const V3 &b ) { return Vec( a.x+b.x, a.y+b.y, a.z+b.z ); }
static V3 Mul( const V3 &a, float k ) { return Vec( a.x*k, a.y*k, a.z*k ); }
static float Rnd( int i, int k ) { float s = sinf( i*127.1f + k*311.7f )*4375.85f; return s - floorf( s ); }

static void Vertex( const V3 &p, float u, float v, int kind, float seed, const float *col, float a )
{
	AuVertex &o = s_Verts[s_nVerts++];
	o.p = p; o.u = u; o.v = v; o.kind = (float)kind; o.seed = seed;
	o.r = col[0]; o.g = col[1]; o.b = col[2]; o.a = a;
}

// centre c, half sides x and y
static void Quad( const V3 &c, const V3 &x, const V3 &y, int kind, const float *col, float a, float seed = 0 )
{
	if ( a<=0.004f || s_nVerts+6>AU_VERTS ) return;
	static const float k[6][2] = { {-1,-1}, {1,-1}, {1,1}, {-1,-1}, {1,1}, {-1,1} };
	for ( int i=0; i<6; i++ ) Vertex( Add( c, Add( Mul( x, k[i][0] ), Mul( y, k[i][1] ) ) ), k[i][0], k[i][1], kind, seed, col, a );
}

// Everything about the aura being built, in its own frame: feet at Foot, S = 1 for a player's height
static struct {
	V3		Foot, Right, Up;		// Right, Up: of the camera (quads facing the viewer)
	float	S, H, T, Alpha, Wide;
	BOOL	bLight;
} A;

static int N( int n ) { return A.bLight ? ( n*2 + 4 )/5 : n; }		// the light version: 2 in 5
static V3 At( float ang, float r, float h ) { return Add( A.Foot, Vec( cosf( ang )*r*A.S*A.Wide, h*A.S, sinf( ang )*r*A.S*A.Wide ) ); }
static void Face( const V3 &c, float w, float h, int kind, const float *col, float a, float seed = 0 )
{
	Quad( c, Mul( A.Right, w*A.S ), Mul( A.Up, h*A.S ), kind, col, a*A.Alpha, seed );
}
static void FaceTurned( const V3 &c, float w, float h, float turn, int kind, const float *col, float a )
{
	float s = sinf( turn ), k = cosf( turn );
	V3 x = Add( Mul( A.Right, k ), Mul( A.Up, s ) ), y = Add( Mul( A.Right, -s ), Mul( A.Up, k ) );
	Quad( c, Mul( x, w*A.S ), Mul( y, h*A.S ), kind, col, a*A.Alpha );
}
// standing upright in the world, facing the viewer; c: the foot
static void Stand( const V3 &c, float w, float h, int kind, const float *col, float a, float seed = 0 )
{
	float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
	V3 x = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right;
	Quad( Add( c, Vec( 0, h*A.S, 0 ) ), Mul( x, w*A.S ), Vec( 0, h*A.S, 0 ), kind, col, a*A.Alpha, seed );
}

// n things rising round the body: speed, distance from it, height reached, half size
static void Rise( int n, float speed, float r, float h, float size, int kind, const float *col, float a, float pinch = 0, float spin = 0 )
{
	n = N( n );
	for ( int i=0; i<n; i++ ) {
		float p = A.T*speed*( 0.6f + 0.8f*Rnd( i, 1 ) ) + Rnd( i, 2 ); p -= floorf( p );
		float ang = Rnd( i, 3 )*6.2832f + A.T*spin + sinf( A.T*1.3f + i )*0.12f;
		V3 c = At( ang, r*( 0.55f + 0.45f*Rnd( i, 4 ) )*( 1 - pinch*p ), 1.5f + p*h );
		float k = size*( 0.7f + 0.6f*Rnd( i, 6 ) ), f = sinf( p*3.1416f )*a;
		if ( kind==FX_FEATHER ) FaceTurned( c, k, k, sinf( A.T*1.5f + i )*0.8f - 0.5f, kind, col, f );
		else Face( c, k, k, kind, col, f );
	}
}

static void Flames( int n, float r, float h, const float *col, float a, float seed )
{
	n = N( n );
	for ( int i=0; i<n; i++ )
		Stand( At( 6.2832f*i/n + seed, r, -1.5f ), A.bLight ? 9.5f : 7.0f, h*0.5f*( 0.75f + 0.5f*Rnd( i, 5 ) ), FX_FLAME, col, a, seed + i*1.37f );
}

// The drawing on the ground, following its slope: Heights (AURA_GRID points a side) is relative to the feet
static void Ground( const PtAura *w, float half, const float *col, float seed )
{
	const int G = PTAURA_GRID;
	half *= A.S*A.Wide;
	if ( s_nVerts+6*(G-1)*(G-1)>AU_VERTS ) return;
	static const int k[6][2] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
	for ( int iz=0; iz<G-1; iz++ )
		for ( int ix=0; ix<G-1; ix++ )
			for ( int i=0; i<6; i++ ) {
				int x = ix + k[i][0], z = iz + k[i][1];
				float u = x*2.0f/(G-1) - 1, v = z*2.0f/(G-1) - 1;
				Vertex( Add( A.Foot, Vec( u*half, w->Heights[z*G + x] + 0.6f, v*half ) ), u, v, FX_FLOOR + w->Kind, seed, col, A.Alpha );
			}
}

static const float s_ClassColor[12][3] = {
	{ 1, 1, 1 }, { 1, 0.47f, 0.27f }, { 1, 0.75f, 0.31f }, { 0.47f, 0.9f, 0.47f }, { 0.35f, 0.78f, 1 }, { 1, 0.55f, 0.78f },
	{ 0.47f, 0.63f, 1 }, { 0.67f, 0.47f, 1 }, { 1, 0.94f, 0.75f }, { 0.86f, 0.27f, 0.43f }, { 0.31f, 0.86f, 0.75f }, { 1, 0.84f, 0.35f } };

static void Build( const PtAura *w )
{
	static const float violet[3] = { 0.66f, 0.42f, 1 }, gold[3] = { 1, 0.74f, 0.26f }, amber[3] = { 1, 0.55f, 0.1f };
	static const float blue[3] = { 0.24f, 0.44f, 1 }, sky[3] = { 0.55f, 0.72f, 1 }, brass[3] = { 1, 0.88f, 0.6f };
	static const float red[3] = { 1, 0.2f, 0.06f }, ember[3] = { 1, 0.32f, 0.12f }, orange[3] = { 1, 0.5f, 0.17f };
	static const float green[3] = { 0.13f, 0.85f, 0.52f }, mint[3] = { 0.4f, 1, 0.75f };
	const float t = A.T, body = A.H/A.S;			// body: the wearer's height (on a mount: up to the rider's head)

	switch ( w->Kind ) {
	case 7: {										// Mestre do Jogo
		Ground( w, 34, violet, 0 );
		Stand( A.Foot, 17*A.Wide, body*0.62f, FX_BEAM, violet, 0.32f );
		int n = A.bLight ? 2 : 5;
		for ( int i=0; i<n; i++ ) {
			float ph = t*6 + i*1.7f, f = ph - floorf( ph ); int k = (int)floorf( ph );
			Stand( At( Rnd( k, i )*6.2832f, 17, 0 ), 5, body*0.36f, FX_BOLT, violet, 0.95f*( 1 - f ), Rnd( k, i+9 )*50 );
		}
		Rise( 24, 0.35f, 20, body*1.05f, 2.4f, FX_GLOW, violet, 1 );
		Face( Add( A.Foot, Vec( 0, A.H + ( 11 + sinf( t*2 )*0.8f )*A.S, 0 ) ), 8.5f, 8.5f, FX_CROWN, violet, 0.95f );
		break;
	}
	case 1:											// Gloria Eterna
		Ground( w, 32, gold, 0 );
		Flames( 16, 18, 21, amber, 0.8f, 0 );
		Rise( 13, 0.16f, 23, body*1.1f, 4.2f, FX_FEATHER, gold, 1, 0, 0.3f );
		break;
	case 2: {										// Estrela da Classe
		const float *c = s_ClassColor[ w->Class>=1 && w->Class<=11 ? w->Class : 0 ];
		Ground( w, 32, c, 0 );
		int n = N( 9 );
		for ( int i=0; i<n; i++ ) {
			float a = t*1.1f + i*6.2832f/n;
			FaceTurned( At( a, 21, body*( 0.52f + 0.22f*sinf( t*1.6f + i*2 ) ) ), 4.6f, 4.6f, t*0.8f + i, FX_STAR, c, 0.95f );
		}
		Rise( 14, 0.25f, 21, body*0.95f, 1.6f, FX_GLOW, c, 1 );
		break;
	}
	case 3: {										// Brasao do Castelo
		Ground( w, 34, blue, -atan2f( A.Right.z, A.Right.x ) );
		for ( int i=0; i<4; i++ ) {
			V3 c = At( t*0.7f + i*1.5708f, 25, 0 );
			Stand( c, 0.45f, 12.5f, FX_LINE, brass, 0.95f );
			float l = sqrtf( A.Right.x*A.Right.x + A.Right.z*A.Right.z );
			V3 side = l>1e-3f ? Vec( A.Right.x/l, 0, A.Right.z/l ) : A.Right;
			Stand( Add( Add( c, Vec( 0, 15*A.S, 0 ) ), Mul( side, 5.2f*A.S ) ), 5, 4.8f, FX_BANNER, blue, 0.95f, i*1.9f );
		}
		Rise( 12, 0.22f, 23, body*0.85f, 1.6f, FX_GLOW, sky, 1 );
		break;
	}
	case 4:											// Chama do Sobrevivente
		Ground( w, 33, red, 0 );
		Flames( 17, 21, 30, red, 0.8f, 0 );
		Flames( 10, 14, 21, ember, 0.65f, 0.4f );
		Rise( 28, 0.42f, 22, body*1.0f, 1.9f, FX_GLOW, ember, 1, 0.4f );
		break;
	case 5:											// Brasa do Sobrevivente
		Ground( w, 28, orange, 0 );
		Rise( 22, 0.28f, 20, body*0.78f, 1.7f, FX_GLOW, orange, 0.95f, 0.3f );
		break;
	case 6: {										// Fulgor das Masmorras
		Ground( w, 35, green, 0 );
		int n = N( 14 );
		for ( int i=0; i<n; i++ ) {
			float a = i*6.2832f/n + t*0.18f;
			Face( At( a, 20 + 6*sinf( t*0.7f + i*2 ), 4 ), 9, 6, FX_MIST, green, 0.42f );
		}
		n = A.bLight ? 4 : 6;
		for ( int i=0; i<n; i++ )
			Face( At( t*0.55f + i*6.2832f/n, 23, body*0.4f + sinf( t*1.8f + i*1.3f )*4 ), 5.4f, 5.4f, FX_CRYSTAL, mint, 0.95f );
		Rise( 12, 0.2f, 21, body*0.75f, 1.5f, FX_GLOW, mint, 1 );
		break;
	}
	}
}

// ---- wings ----
// Each wing is an arm from the back to the wrist and pieces (feathers, leaves, splinters...) set along
// it like a fan, all lying in one flat sheet hinged at the back: it beats by turning the sheet.
struct WingLook {
	int			Kind;					// of the pieces
	float		Main[3], Cover[3];		// colours: the long pieces, the short ones over their roots
	float		Tip;					// how light the tips are
	int			n;						// long pieces
	float		Long, Short;			// longest (at the wrist) and shortest (by the body)
	float		Width;					// of a piece, half
	float		ArmX, ArmY;				// the wrist: out and up
	float		First, Last;			// the fan: degrees over the horizon of the outer and the inner piece
	float		Beat, Speed;			// degrees, turns a second
	int			Spark;					// what falls from them
};
static const WingLook s_Wing[PTWING_KINDS] = {
	// 1 Asas de Folha
	{ FX_LEAF,	{ 0.3f, 0.74f, 0.25f }, { 0.62f, 0.86f, 0.3f }, 0.45f, 9, 22, 11, 3.6f, 10, 9, 58, -62, 9, 0.38f, FX_LEAF },
	// 2 Asas de Andorinha
	{ FX_PLUME,	{ 0.1f, 0.24f, 0.66f }, { 0.26f, 0.52f, 0.98f }, 0.4f, 11, 31, 10, 2.5f, 11, 10, 46, -70, 13, 0.55f, 0 },
	// 3 Asas de Cristal
	{ FX_SHARD,	{ 0.32f, 0.8f, 1 }, { 0.75f, 0.95f, 1 }, 0.4f, 8, 31, 12, 2.7f, 10, 10, 66, -58, 6, 0.3f, FX_GLOW },
	// 4 Asas da Estrela (in the class's colour)
	{ FX_PLUME,	{ 1, 1, 1 }, { 1, 1, 1 }, 0.3f, 12, 31, 12, 2.7f, 12, 12, 60, -66, 10, 0.42f, FX_STAR },
	// 5 Asas do Castelo
	{ FX_PLUME,	{ 0.9f, 0.93f, 1 }, { 0.3f, 0.5f, 1 }, 0.6f, 12, 33, 13, 2.9f, 13, 11, 52, -70, 9, 0.36f, 0 },
	// 6 Asas de Brasa
	{ FX_FIREPLUME, { 1, 0.24f, 0.06f }, { 1, 0.55f, 0.15f }, 0, 11, 33, 14, 4.2f, 11, 11, 66, -60, 11, 0.5f, FX_GLOW },
	// 7 Asas da Masmorra (skin on fingers)
	{ FX_WEB,	{ 0.1f, 0.5f, 0.36f }, { 0.55f, 1, 0.8f }, 0, 5, 33, 15, 1, 13, 14, 48, -72, 15, 0.45f, FX_GLOW },
	// 8 Asas da Gloria
	{ FX_PLUME,	{ 1, 0.64f, 0.1f }, { 1, 0.86f, 0.42f }, 0.3f, 13, 36, 14, 3.0f, 14, 13, 64, -70, 10, 0.36f, FX_FEATHER },
	// 9 Asas do Mestre
	{ FX_SHARD,	{ 0.5f, 0.16f, 1 }, { 0.78f, 0.52f, 1 }, 0.1f, 11, 37, 14, 2.7f, 13, 13, 72, -66, 8, 0.34f, FX_GLOW } };

static V3 V( const float *f ) { return Vec( f[0], f[1], f[2] ); }

// a piece from its root, along dir; across: the other way in the sheet
static void Piece( const V3 &root, const V3 &dir, const V3 &across, float len, float half, int kind, const float *col, float a, float seed )
{
	Quad( Add( root, Mul( dir, len*0.5f ) ), Mul( across, half ), Mul( dir, len*0.5f ), kind, col, a, seed );
}

static void OneWing( const PtAura *w, const WingLook &k, float side, const float *main, const float *cover, float size, float tilt )
{
	const float deg = 3.14159265f/180, t = A.T;
	float beat = sinf( t*k.Speed*6.2832f*( 1 + 0.9f*w->Fold ) )*k.Beat*( 1 - 0.35f*w->Fold );
	float turn = ( 24 + 34*w->Fold + beat )*deg;			// how far the sheet is turned out of the back
	V3 up = V( w->Spine ), out = Add( Mul( V( w->Side ), side*cosf( turn ) ), Mul( V( w->Behind ), sinf( turn ) ) );
	float s = size*A.S, al = A.Alpha;
	V3 root = Add( Add( A.Foot, V( w->Back ) ), Add( Mul( V( w->Behind ), 2.0f*A.S ), Mul( V( w->Side ), side*1.6f*A.S ) ) );
	float lift = -beat*0.35f*deg + tilt*deg - 0.22f*w->Fold;
	int n = A.bLight ? ( k.n*2 + 2 )/3 : k.n;
	float wide = k.Width*s*( A.bLight ? 1.4f : 1 );
	static V3 roots[16], dirs[16]; static float lens[16];
	for ( int i=0; i<n; i++ ) {
		float f = n>1 ? (float)i/( n-1 ) : 0;				// 0 at the wrist, 1 by the body
		float arm = f<0.35f ? 1 - f*0.25f : 0.9125f*( 1 - ( f-0.35f )/0.65f );
		float a = ( k.First + ( k.Last-k.First )*powf( f, 0.85f ) )*deg + lift + sinf( t*1.7f + i*0.6f )*0.02f;
		roots[i] = Add( root, Add( Mul( out, k.ArmX*arm*s ), Mul( up, k.ArmY*( 1 - ( 1-arm )*( 1-arm ) )*s*( 1 - 0.25f*w->Fold ) ) ) );
		dirs[i] = Add( Mul( out, cosf( a ) ), Mul( up, sinf( a ) ) );
		lens[i] = ( k.Long + ( k.Short-k.Long )*f )*s;
	}
	if ( k.Kind==FX_WEB ) {
		// skin between the fingers, then the fingers over it
		V3 wrist = roots[0];
		for ( int i=0; i+1<n; i++ ) {
			if ( s_nVerts+3>AU_VERTS ) return;
			Vertex( wrist, 0, 0, FX_WEB, 0, main, al );
			Vertex( Add( roots[i], Mul( dirs[i], lens[i] ) ), -1, 1, FX_WEB, 0, main, al );
			Vertex( Add( roots[i+1], Mul( dirs[i+1], lens[i+1] ) ), 1, 1, FX_WEB, 0, main, al );
		}
		for ( int i=0; i<=n; i++ ) {						// the last one: the arm itself
			V3 from = i<n ? wrist : root, to = i<n ? Add( roots[i], Mul( dirs[i], lens[i] ) ) : wrist;
			V3 d = Vec( to.x-from.x, to.y-from.y, to.z-from.z );
			float l = sqrtf( d.x*d.x + d.y*d.y + d.z*d.z );
			if ( l<0.01f ) continue;
			d = Mul( d, 1/l );
			float x = d.x*out.x + d.y*out.y + d.z*out.z, y = d.x*up.x + d.y*up.y + d.z*up.z;
			V3 ac = Add( Mul( up, x ), Mul( out, -y ) );
			Piece( from, d, ac, l, ( i<n ? 0.55f : 1.0f )*s, FX_LINE, cover, al, 0 );
		}
		return;
	}
	for ( int row=0; row<2; row++ )							// the long ones, then short ones over their roots
		for ( int i=n-1; i>=0; i-- ) {
			V3 d = dirs[i], ac;
			float c = d.x*out.x + d.y*out.y + d.z*out.z, u = d.x*up.x + d.y*up.y + d.z*up.z;
			ac = Add( Mul( up, c ), Mul( out, -u ) );
			if ( !row ) Piece( roots[i], d, ac, lens[i], wide, k.Kind, main, al, k.Kind==FX_FIREPLUME ? Rnd( i, 3 ) : k.Tip );
			else Piece( roots[i], d, ac, lens[i]*0.46f, wide*0.95f, k.Kind, cover, al, k.Kind==FX_FIREPLUME ? Rnd( i, 7 ) : k.Tip*0.7f );
		}
}

static void Wings( const PtAura *w, const float *camZ )
{
	if ( w->Wing<1 || w->Wing>PTWING_KINDS ) return;
	const WingLook &k = s_Wing[w->Wing-1];
	const float *main = k.Main, *cover = k.Cover;
	if ( w->Wing==4 ) { main = s_ClassColor[ w->Class>=1 && w->Class<=11 ? w->Class : 0 ]; }
	// the one farther from the viewer first
	float z = ( w->Side[0]*camZ[0] + w->Side[1]*camZ[1] + w->Side[2]*camZ[2] );
	float first = z>0 ? 1.0f : -1.0f;
	for ( int i=0; i<2; i++ ) {
		float side = i ? -first : first;
		if ( w->Wing>=8 ) OneWing( w, k, side, main, cover, 0.6f, -42 );		// the two highest have a second, lower pair
		OneWing( w, k, side, main, cover, 1, 0 );
	}
	if ( !k.Spark || A.bLight ) return;
	for ( int i=0; i<7; i++ ) {								// what drifts down from them
		float p = A.T*( 0.16f + 0.12f*Rnd( i, 1 ) ) + Rnd( i, 2 ); p -= floorf( p );
		float side = ( i&1 ? 1 : -1 )*( 8 + 20*Rnd( i, 4 ) );
		V3 c = Add( Add( A.Foot, V( w->Back ) ), Add( Mul( V( w->Side ), side*A.S ), Mul( V( w->Behind ), ( 8 + 6*Rnd( i, 5 ) )*A.S ) ) );
		c.y += ( 14 - p*34 )*A.S;
		float f = sinf( p*3.1416f )*0.9f;
		if ( k.Spark==FX_GLOW ) Face( c, 1.5f, 1.5f, FX_GLOW, main, f );
		else FaceTurned( c, 2.2f, 2.2f, sinf( A.T*1.4f + i )*1.2f, k.Spark, main, f );
	}
}

void PtGfx_AuraDraw( const PtWeatherScene *s, const PtAura *auras, int n )
{
	PtSurface *rt = g_PtGL.pRenderTarget;
	if ( !s || !rt || n<=0 || s->ProjW==0 || s->ProjH==0 || s->CenterX<=0 || s->CenterY<=0 ) return;
	if ( !Init() ) return;

	s_nVerts = 0;
	A.Right = Vec( s->Rot[0], s->Rot[3], s->Rot[6] );
	A.Up = Vec( s->Rot[1], s->Rot[4], s->Rot[7] );
	const float camZ[3] = { s->Rot[2], s->Rot[5], s->Rot[8] };
	for ( int i=n-1; i>=0; i-- ) {				// they come nearest first: drawn from the far ones
		const PtAura *w = auras + i;
		A.Foot = Vec( (float)( w->Pos[0] - s->Cam[0] ), (float)( w->Pos[1] - s->Cam[1] ), (float)( w->Pos[2] - s->Cam[2] ) );
		A.S = w->Scale; A.H = w->Height; A.Wide = w->Wide; A.Alpha = w->Alpha; A.bLight = w->bLight;
		A.T = s->Time + w->Phase;
		Wings( w, camZ );
		Build( w );
	}
	if ( !s_nVerts ) return;
	PtGfx_Flush();

	glBindVertexArray( s_VAO );
	PtGfx_ScissorToViewport();
	if ( s->ClipHalfH>0 && s->ClipHalfH<s->CenterY ) {			// the engine's own top/bottom clipping
		glEnable( GL_SCISSOR_TEST );
		PtGfx_Scissor( 0, (int)( s->CenterY - s->ClipHalfH ), rt->Width(), (int)( 2*s->ClipHalfH ) );
	}
	glDisable( GL_CULL_FACE );
	glEnable( GL_DEPTH_TEST );
	glDepthFunc( GL_LEQUAL );
	glDepthMask( GL_FALSE );
	glEnable( GL_BLEND );
	glBlendFunc( GL_ONE, GL_ONE_MINUS_SRC_ALPHA );				// colours already multiplied: light (alpha 0) and paint in one call
	glColorMask( 1, 1, 1, 0 );
	glUseProgram( s_Prog );
	glUniformMatrix3fv( s_uRot, 1, GL_FALSE, s->Rot );
	glUniform4f( s_uProj, s->ProjW, s->ProjH, s->CenterX, s->CenterY );
	glUniform2f( s_uZQ, s->DepthQ1, s->DepthQ2 );
	glUniform2f( s_uScreen, (float)rt->Width(), (float)rt->Height() );
	glUniform1f( s_uTime, s->Time );
	glBindBuffer( GL_ARRAY_BUFFER, s_VBO );
	glBufferData( GL_ARRAY_BUFFER, sizeof(AuVertex)*s_nVerts, s_Verts, GL_STREAM_DRAW );
	static const int size[3] = { 3, 4, 4 }, ofs[3] = { 0, 12, 28 };
	for ( int i=0; i<3; i++ ) {
		glEnableVertexAttribArray( i );
		glVertexAttribPointer( i, size[i], GL_FLOAT, GL_FALSE, sizeof(AuVertex), (void *)(size_t)ofs[i] );
	}
	glDrawArrays( GL_TRIANGLES, 0, s_nVerts );
	for ( int i=0; i<3; i++ ) glDisableVertexAttribArray( i );

	rt->m_bGPUNewer = TRUE;
	PtGfx_InvalidateDeviceState();
}
