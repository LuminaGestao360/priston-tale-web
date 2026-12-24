// AparenciaPintura.cpp - paints a head picture in the character's look (aparencia.md): the hair's
// colour, the eyes' colour and the mark on the face. It works on the bytes just read from the file and
// needs nothing else of the game, so tools/aparencia/previa.py builds it alone to draw a sheet of all.
#include <math.h>
#include <string.h>
#include <ctype.h>
#include "AparenciaPintura.h"

struct PTLOOKTEX {
	const char *szName;
	int		Gain;					// how bright the hair is in the picture; 0 = no hair in it
	int		Mask;					// PtLookMasc, from 1; 0 = all of the picture is hair
	int		Eyes;					// how many irises are drawn; 0 = no face in it
	float	Eye[2][2];				// their middles; every measure is 0..1, from the top left
	float	IrisX, IrisY;
	float	FaceX;					// the middle of the face (nose)
	float	MouthY;					// < 0: covered by a mask, which takes no paint
};
#include "AparenciaMascaras.h"

#define TEX_COUNT	( (int)( sizeof(PtLookTex)/sizeof(PtLookTex[0]) ) )

// B, G, R
static const BYTE HairColor[PTLOOK_HAIR_MAX+1][3] = {
	{ 0, 0, 0 }, { 52, 44, 48 }, { 40, 72, 120 }, { 30, 78, 196 }, { 110, 196, 236 }, { 230, 218, 214 },
	{ 220, 110, 50 }, { 80, 150, 50 }, { 170, 120, 236 }, { 200, 70, 130 },
};
static const BYTE EyeColor[PTLOOK_EYE_MAX+1][3] = {
	{ 0, 0, 0 }, { 235, 140, 40 }, { 80, 180, 50 }, { 40, 80, 130 }, { 30, 160, 235 }, { 205, 195, 185 }, { 215, 70, 150 }, { 40, 35, 215 },
};

int PtLook_Find( const char *szPath )
{
	const char *szName = szPath;
	for ( const char *p=szPath; *p; p++ ) if ( *p=='\\' || *p=='/' ) szName = p+1;
	for ( int cnt=0; cnt<TEX_COUNT; cnt++ ) {
		const char *a = szName, *b = PtLookTex[cnt].szName;
		while ( *a && tolower( (BYTE)*a )==*b ) { a++; b++; }
		if ( !*a && !*b ) return cnt;
	}
	return -1;
}

DWORD PtLook_Relevant( int Tex, DWORD dwLook )
{
	if ( Tex<0 || Tex>=TEX_COUNT ) return 0;
	DWORD dwBits = 0;
	if ( PtLookTex[Tex].Gain && PTLOOK_HAIR( dwLook )<=PTLOOK_HAIR_MAX ) dwBits |= PTLOOK_HAIR( dwLook );
	if ( PtLookTex[Tex].Eyes ) {
		if ( PTLOOK_EYE( dwLook )<=PTLOOK_EYE_MAX ) dwBits |= PTLOOK_EYE( dwLook )<<4;
		if ( PTLOOK_MARK( dwLook )<=PTLOOK_MARK_MAX ) dwBits |= PTLOOK_MARK( dwLook )<<8;
	}
	return dwBits;
}

static float Clip( float v ) { return v<0 ? 0 : v>1 ? 1 : v; }

// 1 inside the ellipse, 0 outside, soft on the way
static float Blob( float x, float y, float cx, float cy, float rx, float ry, float Soft )
{
	float dx = ( x-cx )/rx, dy = ( y-cy )/ry;
	return Clip( ( 1-sqrtf( dx*dx+dy*dy ) )/Soft );
}

// a stroke from a to b, Wide at a and Wide2 at b
static float Stroke( float x, float y, float ax, float ay, float bx, float by, float Wide, float Wide2 )
{
	float vx = bx-ax, vy = by-ay;
	float t = Clip( ( ( x-ax )*vx+( y-ay )*vy )/( vx*vx+vy*vy ) );
	float dx = x-ax-vx*t, dy = y-ay-vy*t;
	float w = Wide+( Wide2-Wide )*t;
	return Clip( ( w-sqrtf( dx*dx+dy*dy ) )/.045f+.5f );
}

static void Mix( BYTE *px, float Alpha, int b, int g, int r )
{
	if ( Alpha<=0 ) return;
	px[0] = (BYTE)( px[0]+( b-px[0] )*Alpha );
	px[1] = (BYTE)( px[1]+( g-px[1] )*Alpha );
	px[2] = (BYTE)( px[2]+( r-px[2] )*Alpha );
}

// How much of this pixel is skin (red > green > blue, clearly)
static float Skin( const BYTE *px )
{
	float b = px[0], g = px[1], r = px[2];
	float mx = r>g ? r : g;
	if ( b>mx ) mx = b;
	return Clip( ( r-b-.16f*mx-4 )/14 )*Clip( ( r-g+2 )/8 )*Clip( ( g-b+.06f*mx )/8 );
}

// u: from the nose sideways, 1 = the eye; v: from the eyes down, 1 = the mouth. Both sides alike,
// because most heads draw half a face and mirror it. Shade keeps the picture's own light and dark.
static void Mark( int Kind, BYTE *px, float u, float v, float s )
{
	static const float Dots[14][2] = { {.42f,.42f}, {.58f,.32f}, {.7f,.5f}, {.86f,.38f}, {.98f,.55f}, {1.12f,.42f}, {1.24f,.58f},
		{.62f,.64f}, {.84f,.68f}, {1.36f,.46f}, {.12f,.44f}, {.24f,.3f}, {1.04f,.7f}, {.3f,.56f} };
	float Shade = .45f+.55f*( px[0]*.11f+px[1]*.59f+px[2]*.3f )/170;
	float a = 0;
	int cnt;
	if ( Shade>1 ) Shade = 1;
	switch ( Kind ) {
	case 1:		// make-up: eyelids, cheeks, lips
		Mix( px, s*.55f*Blob( u, v, 1.05f, -.2f, .75f, .36f, .8f ), 140, 60, 150 );
		Mix( px, s*.4f*Blob( u, v, 1.3f, .55f, .55f, .32f, 1 ), 105, 90, 225 );
		Mix( px, s*.6f*Blob( u, v, 0, 1, .52f, .15f, .5f ), 60, 35, 190 );
		break;
	case 2:		// war paint: two stripes on the cheek
		a = Stroke( u, v, .5f, .4f, 1.7f, .5f, .075f, .06f );
		a += Stroke( u, v, .55f, .66f, 1.55f, .78f, .075f, .06f );
		Mix( px, s*.88f*Clip( a ), (int)( 28*Shade ), (int)( 30*Shade ), (int)( 200*Shade ) );
		break;
	case 3:		// a scar across the nose
		Mix( px, s*.5f*Stroke( u, v, 0, .3f, 1.3f, .52f, .085f, .05f ), 175, 195, 245 );
		a = Stroke( u, v, 0, .3f, 1.3f, .52f, .035f, .015f );
		for ( cnt=0; cnt<4; cnt++ ) {
			float x = .12f+cnt*.3f, y = .3f+x*.17f;
			a += .8f*Stroke( u, v, x-.03f, y-.09f, x+.03f, y+.09f, .02f, .02f );
		}
		Mix( px, s*.8f*Clip( a ), 50, 45, 130 );
		break;
	case 4:		// tribal, blue: forehead, cheek and chin
		a = Stroke( u, v, 0, -.45f, 0, -1.05f, .08f, .015f );
		a += Stroke( u, v, .3f, -.62f, .75f, -.95f, .07f, .015f );
		a += Stroke( u, v, 1.75f, .3f, .7f, .5f, .08f, .015f );
		a += Stroke( u, v, 1.6f, .55f, .85f, .85f, .075f, .015f );
		a += Stroke( u, v, 0, 1.25f, 0, 1.7f, .07f, .02f );
		a += Stroke( u, v, .22f, 1.22f, .3f, 1.5f, .05f, .015f );
		Mix( px, s*.85f*Clip( a ), (int)( 190*Shade ), (int)( 90*Shade ), (int)( 35*Shade ) );
		break;
	case 5:		// a dark band over the eyes
		a = Clip( ( .34f-fabsf( v-.02f )+.12f*( u>1 ? u-1 : 0 ) )/.1f )*Clip( ( 2.6f-u )/.5f );
		Mix( px, s*.82f*a, 32, 26, 30 );
		break;
	case 6:		// freckles
		for ( cnt=0; cnt<14; cnt++ ) a += Blob( u, v, Dots[cnt][0], Dots[cnt][1], .055f, .05f, .7f );
		Mix( px, s*.6f*Clip( a ), 40, 70, 130 );
		break;
	}
}

static int HexDigit( char c ) { return c<='9' ? c-'0' : c-'a'+10; }

void PtLook_Paint( int Tex, DWORD dwBits, BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp )
{
	if ( Tex<0 || Tex>=TEX_COUNT || !dwBits || Width<=0 || Height<=0 || Bytes<3 ) return;
	const PTLOOKTEX *T = &PtLookTex[Tex];
	int Hair = T->Gain ? PTLOOK_HAIR( dwBits ) : 0;
	int Eye = T->Eyes ? PTLOOK_EYE( dwBits ) : 0;
	int Kind = T->Eyes ? PTLOOK_MARK( dwBits ) : 0;
	if ( Hair>PTLOOK_HAIR_MAX ) Hair = 0;
	if ( Eye>PTLOOK_EYE_MAX ) Eye = 0;

	static BYTE Mask[PTLOOK_LADO+1][PTLOOK_LADO+1];		// one more at the end, for the blend
	const char *szHex = T->Mask ? PtLookMasc[T->Mask-1].szHex : 0;
	int x, y;
	for ( y=0; y<=PTLOOK_LADO; y++ ) for ( x=0; x<=PTLOOK_LADO; x++ ) {
		int my = y<PTLOOK_LADO ? y : y-1, mx = x<PTLOOK_LADO ? x : x-1;
		Mask[y][x] = !T->Gain ? 0 : szHex ? (BYTE)HexDigit( szHex[my*PTLOOK_LADO+mx] ) : 15;
	}

	float FaceW = T->Eyes ? fabsf( T->Eye[0][0]-T->FaceX ) : 1, EyeY = T->Eye[0][1];
	if ( T->Eyes>1 ) FaceW = fabsf( T->Eye[1][0]-T->Eye[0][0] )/2;

	for ( y=0; y<Height; y++ ) {
		BYTE *px = lpBits+(long)( BottomUp ? Height-1-y : y )*Pitch;
		float fy = ( y+.5f )/Height;
		float gy = fy*PTLOOK_LADO-.5f;
		if ( gy<0 ) gy = 0;
		int iy = (int)gy;
		float ty = gy-iy;
		for ( x=0; x<Width; x++, px+=Bytes ) {
			float fx = ( x+.5f )/Width;
			float gx = fx*PTLOOK_LADO-.5f;
			if ( gx<0 ) gx = 0;
			int ix = (int)gx;
			float tx = gx-ix;
			float m = ( ( Mask[iy][ix]*( 1-tx )+Mask[iy][ix+1]*tx )*( 1-ty )+( Mask[iy+1][ix]*( 1-tx )+Mask[iy+1][ix+1]*tx )*ty )/15;
			float Light = px[0]*.11f+px[1]*.59f+px[2]*.3f;

			// half a face in the middle of the picture: something else is drawn past the nose
			int Past = T->Eyes==1 && T->FaceX>.3f && fx<T->FaceX-.04f;
			if ( Kind && m<1 ) {
				float s = Skin( px )*( 1-m );
				float v = ( fy-EyeY )/( fabsf( T->MouthY )-EyeY );
				if ( T->MouthY<0 && v>.36f ) s = 0;
				if ( Past ) s = 0;
				float u = fabsf( fx-T->FaceX )/FaceW;
				// the light on a pale face is almost white, and so is the eye itself
				if ( s<1 && px[0]>150 && px[2]+3>=px[1] && px[1]+3>=px[0] && v<1.6f && ( T->MouthY>0 || v<.36f )
					&& !Past && Blob( u, v, 1, .02f, .52f, .26f, .1f )<=0 ) s = 1-m;
				if ( s>0 ) Mark( Kind, px, u, v, s );
			}
			if ( Eye ) for ( int e=0; e<T->Eyes; e++ ) {
				float a = Blob( fx, fy, T->Eye[e][0], T->Eye[e][1], T->IrisX*1.12f, T->IrisY*1.12f, .25f );
				if ( a<=0 ) continue;
				a *= Clip( ( 215-Light )/30 );				// the shine stays white
				if ( px[2]>px[0]+45 && Light>110 ) a = 0;	// the eyelid
				float k = Light/85;
				if ( k>1.15f ) k = 1.15f;
				int c[3];
				for ( int i=0; i<3; i++ ) { c[i] = (int)( EyeColor[Eye][i]*k ); if ( c[i]>255 ) c[i] = 255; }
				Mix( px, a, c[0], c[1], c[2] );
			}
			if ( Hair && m>0 ) {
				float k = Light/T->Gain;
				float More = k>.8f ? ( k-.8f )*150 : 0;
				if ( k>1 ) k = 1;
				int c[3];
				for ( int i=0; i<3; i++ ) { c[i] = (int)( HairColor[Hair][i]*k+More ); if ( c[i]>255 ) c[i] = 255; }
				Mix( px, m, c[0], c[1], c[2] );
			}
		}
	}
}
