// Aparencia.cpp - see Aparencia.h and aparencia.md.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "Aparencia.h"
#include "MontariaPintura.h"

DWORD PtLook_New = 0;
int PtLook_Turn = 0;
int PtLook_Near = 1;
int PtLook_Page = 0;
int PtLook_Future = 0;

int new_smCreateTexture( smTEXTUREHANDLE *lpTexHandle, int MipMap );		// smTexture.cpp
#ifdef PT_WEB
extern "C" int PtFs_Want( const char *szPath );		// web\ptwin\src\ptwin_fs.cpp
#endif

// The painted pictures: one for each head picture and look on the screen, not one for each player.
#define COPY_MAX		96
#define COPY_REST		3000		// ms without being drawn before its place may go to another
#define COPY_EVERY		8			// ms between two paintings while playing: a crowd arrives over some frames

struct LOOKCOPY {
	int				Tex;			// PtLook_Find, or CROMA_TEX+Croma_Find
	DWORD			dwBits;			// PtLook_Relevant, or the croma|mount<<8; 0 = free
	DWORD			dwUsed;
	smTEXTUREHANDLE	Handle;
};
#define CROMA_TEX		1000		// a mount's picture
static LOOKCOPY Copy[COPY_MAX];
static DWORD dwLastPaint = 0;

static int PaintTex = -1;			// the picture being read is to be painted
static DWORD dwPaintBits = 0;

void PtLook_Loaded( BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp )
{
	if ( PaintTex>=CROMA_TEX ) Croma_Paint( PaintTex-CROMA_TEX, dwPaintBits>>8, dwPaintBits&255, lpBits, Width, Height, Pitch, Bytes, BottomUp );
	else if ( PaintTex>=0 ) PtLook_Paint( PaintTex, dwPaintBits, lpBits, Width, Height, Pitch, Bytes, BottomUp );
}

int PtLook_Larger( int Width, int Height, int *lpWidth, int *lpHeight )
{
	return PaintTex>=0 && PtLook_Grown( PaintTex, dwPaintBits, Width, Height, lpWidth, lpHeight );
}

static void FreeCopy( LOOKCOPY *lpCopy )
{
	if ( lpCopy->Handle.lpD3DTexture ) lpCopy->Handle.lpD3DTexture->Release();
	if ( lpCopy->Handle.lpDDSurface ) lpCopy->Handle.lpDDSurface->Release();
	if ( lpCopy->Handle.lpDDSSysMemory ) lpCopy->Handle.lpDDSSysMemory->Release();
	ZeroMemory( lpCopy, sizeof(LOOKCOPY) );
}

void PtLook_Clear()
{
	for ( int cnt=0; cnt<COPY_MAX; cnt++ ) if ( Copy[cnt].dwBits ) FreeCopy( &Copy[cnt] );
}

// The picture painted that way. NULL: not yet (the plain one is drawn meanwhile).
static smTEXTUREHANDLE *GetCopy( smTEXTUREHANDLE *lpTex, int Tex, DWORD dwBits )
{
	DWORD dwNow = GetTickCount();
	LOOKCOPY *lpFree = 0;

	for ( int cnt=0; cnt<COPY_MAX; cnt++ ) {
		if ( Copy[cnt].dwBits==dwBits && Copy[cnt].Tex==Tex ) {
			Copy[cnt].dwUsed = dwNow;
			return Copy[cnt].Handle.lpD3DTexture ? &Copy[cnt].Handle : 0;
		}
		if ( !Copy[cnt].dwBits ) { if ( !lpFree || lpFree->dwBits ) lpFree = &Copy[cnt]; }
		else if ( dwNow-Copy[cnt].dwUsed>COPY_REST && ( !lpFree || ( lpFree->dwBits && dwNow-Copy[cnt].dwUsed>dwNow-lpFree->dwUsed ) ) ) lpFree = &Copy[cnt];
	}
	if ( !lpFree || ( GameMode==2 && dwNow-dwLastPaint<COPY_EVERY ) ) return 0;
#ifdef PT_WEB
	// Playing, the file is fetched in the background. On the login screens it is opened as those screens
	// open theirs, waiting for it: the choice must show at once, without a moment of the plain picture.
	if ( GameMode==2 && !PtFs_Want( lpTex->Name ) ) return 0;
#endif

	if ( lpFree->dwBits ) FreeCopy( lpFree );
	lpFree->Tex = Tex;
	lpFree->dwBits = dwBits;
	lpFree->dwUsed = dwNow;
	memcpy( lpFree->Handle.Name, lpTex->Name, sizeof(lpTex->Name) );
	memcpy( lpFree->Handle.NameA, lpTex->NameA, sizeof(lpTex->NameA) );
	lpFree->Handle.UseCounter = 1;

	smEnterTextureCriticalSection();
	PaintTex = Tex;
	dwPaintBits = dwBits;
	int Made = new_smCreateTexture( &lpFree->Handle, 0 );
	PaintTex = -1;
	smLeaveTextureCriticalSection();
	dwLastPaint = GetTickCount();
	if ( Made<=0 ) {				// it stays as a refused one, and is not tried on every frame
		lpFree->Handle.lpD3DTexture = 0;
		return 0;
	}
	lpFree->Handle.MapOpacity = lpTex->MapOpacity;
	return &lpFree->Handle;
}

// Heads are few and drawn on every frame: the number each file name gave
static int HairOf( const char *szHead )
{
	static struct { char szName[64]; int Hair; } Known[64];
	static int Next = 0;
	for ( int cnt=0; cnt<64; cnt++ ) if ( Known[cnt].szName[0] && !strcmp( Known[cnt].szName, szHead ) ) return Known[cnt].Hair;
	int Hair = PtLook_HairNumber( szHead );
	lstrcpyn( Known[Next].szName, szHead, sizeof(Known[Next].szName) );
	Known[Next].Hair = Hair;
	Next = ( Next+1 )&63;
	return Hair;
}

static struct { smTEXTUREHANDLE **lplpPlace, *lpTex; } Changed[32];
static int ChangedCount = 0;

void PtLook_Begin( smCHAR *lpChar )
{
	DWORD dwLook = PtLook_Of( &lpChar->smCharInfo );
	ChangedCount = 0;
	if ( !( dwLook&~PTLOOK_SIGN_MASK ) ) return;
	if ( !lpChar->Pattern2 || !lpChar->smCharInfo.szModelName2[0] ) return;

	if ( HairOf( lpChar->smCharInfo.szModelName2 )<0 ) return;		// a costume's head
	smMATERIAL_GROUP *lpGroup = lpChar->Pattern2->smMaterialGroup;
	if ( !lpGroup ) return;

	for ( DWORD cnt=0; cnt<lpGroup->MaterialCount; cnt++ ) {
		smMATERIAL *lpMat = &lpGroup->smMaterial[cnt];
		if ( !lpMat->InUse ) continue;
		for ( DWORD t=0; t<lpMat->TextureCounter && t<8; t++ ) {
			smTEXTUREHANDLE *lpTex = lpMat->smTexture[t];
			if ( !lpTex || !lpTex->lpD3DTexture || ChangedCount>=32 ) continue;
			int Tex = PtLook_Find( lpTex->Name );
			DWORD dwBits = PtLook_Relevant( Tex, dwLook );
			if ( !dwBits ) continue;
			smTEXTUREHANDLE *lpNew = GetCopy( lpTex, Tex, dwBits );
			if ( !lpNew ) continue;
			Changed[ChangedCount].lplpPlace = &lpMat->smTexture[t];
			Changed[ChangedCount].lpTex = lpTex;
			ChangedCount++;
			lpMat->smTexture[t] = lpNew;
		}
	}
}

void PtCroma_Begin( smMATERIAL_GROUP *lpGroup, int Mount, int Croma )
{
	ChangedCount = 0;
	if ( !lpGroup || Croma<1 || Croma>CROMA_MAX ) return;
	for ( DWORD cnt=0; cnt<lpGroup->MaterialCount; cnt++ ) {
		smMATERIAL *lpMat = &lpGroup->smMaterial[cnt];
		if ( !lpMat->InUse ) continue;
		for ( DWORD t=0; t<lpMat->TextureCounter && t<8; t++ ) {
			smTEXTUREHANDLE *lpTex = lpMat->smTexture[t];
			if ( !lpTex || !lpTex->lpD3DTexture || ChangedCount>=32 ) continue;
			int Tex = Croma_Find( lpTex->Name );
			if ( Tex<0 ) continue;
			smTEXTUREHANDLE *lpNew = GetCopy( lpTex, CROMA_TEX+Tex, (DWORD)( Croma|( Mount<<8 ) ) );
			if ( !lpNew ) continue;
			Changed[ChangedCount].lplpPlace = &lpMat->smTexture[t];
			Changed[ChangedCount].lpTex = lpTex;
			ChangedCount++;
			lpMat->smTexture[t] = lpNew;
		}
	}
}

void PtLook_End()
{
	while ( ChangedCount>0 ) {
		ChangedCount--;
		*Changed[ChangedCount].lplpPlace = Changed[ChangedCount].lpTex;
	}
}
