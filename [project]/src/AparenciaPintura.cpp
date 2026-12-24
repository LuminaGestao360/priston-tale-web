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
static const BYTE EyeColor[PTLOOK_EYE_ART][3] = {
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
		if ( PTLOOK_EYE( dwLook )<=PTLOOK_EYE_MAX ) dwBits |= PTLOOK_EYE_PUT( PTLOOK_EYE( dwLook ) );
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
	case 7:		// a tear, silver-blue
		a = Blob( u, v, .98f, .62f, .15f, .19f, .35f )+Stroke( u, v, .98f, .24f, .98f, .56f, .015f, .09f );
		Mix( px, s*.92f*Clip( a ), 235, 165, 60 );
		Mix( px, s*.9f*Blob( u, v, .93f, .66f, .06f, .08f, .5f ), 255, 250, 235 );
		break;
	case 8:		// lightning down the cheek
		a = Stroke( u, v, 1.45f, .22f, 1.02f, .56f, .05f, .085f );
		a += Stroke( u, v, 1.02f, .56f, 1.4f, .6f, .075f, .075f );
		a += Stroke( u, v, 1.4f, .6f, .92f, 1.12f, .085f, .01f );
		Mix( px, s*.92f*Clip( a ), (int)( 40*Shade ), (int)( 200*Shade ), (int)( 255*Shade ) );
		break;
	case 9:		// runes: forehead and cheek, sea green
		a = Stroke( u, v, 0, -.5f, 0, -1.1f, .045f, .045f );
		a += Stroke( u, v, 0, -.52f, .26f, -.74f, .045f, .045f )+Stroke( u, v, .26f, -.74f, 0, -.92f, .045f, .045f );
		a += Stroke( u, v, 1.05f, .36f, 1.05f, .98f, .045f, .045f );
		a += Stroke( u, v, 1.05f, .38f, 1.36f, .56f, .045f, .045f )+Stroke( u, v, 1.05f, .68f, 1.36f, .86f, .045f, .045f );
		a += Blob( u, v, .76f, .66f, .08f, .08f, .4f );
		Mix( px, s*.92f*Clip( a ), 190, 225, 40 );
		break;
	case 10:	// skull: bone white, black sockets, nose and teeth
		Mix( px, s*.8f*Clip( ( 1-sqrtf( u*u/6.5f+( v-.25f )*( v-.25f )/2.9f ) )/.14f ), (int)( 215*Shade ), (int)( 228*Shade ), (int)( 236*Shade ) );
		a = Blob( u, v, 1, 0, .78f, .5f, .3f )+Blob( u, v, .1f, .58f, .16f, .2f, .4f );
		a += Stroke( u, v, 0, 1, 1.35f, .92f, .035f, .02f );
		for ( cnt=0; cnt<5; cnt++ ) a += Stroke( u, v, .1f+cnt*.25f, .86f, .1f+cnt*.25f, 1.14f, .03f, .03f );
		Mix( px, s*.9f*Clip( a ), 26, 20, 22 );
		break;
	case 11:	// blush: rosy cheeks and nose
		Mix( px, s*.62f*Blob( u, v, 1.15f, .52f, .75f, .34f, 1 ), 120, 85, 245 );
		Mix( px, s*.3f*Blob( u, v, 0, .5f, .4f, .2f, 1 ), 120, 90, 240 );
		break;
	case 12:	// beauty spots, under the eyes
		Mix( px, s*.92f*Blob( u, v, 1.3f, .4f, .1f, .085f, .4f ), 24, 26, 52 );
		break;
	case 13:	// a jewel on the forehead, on a gold thread
		a = Stroke( u, v, .16f, -.72f, 1.9f, -1, .035f, .03f );
		a += Clip( ( .3f-u-fabsf( v+.72f )*.8f )/.07f );
		Mix( px, s*.92f*Clip( a ), (int)( 60*Shade ), (int)( 190*Shade ), (int)( 250*Shade ) );
		Mix( px, s*Clip( ( .2f-u-fabsf( v+.72f )*.8f )/.05f ), 60, 20, 205 );
		Mix( px, s*.8f*Blob( u, v, .05f, -.79f, .05f, .06f, .5f ), 235, 215, 255 );
		break;
	case 14:	// long eyeliner, with a curl under the eye
		a = Stroke( u, v, 1.3f, .02f, 2.3f, -.3f, .1f, .015f )+Stroke( u, v, .45f, .24f, 1.5f, .2f, .035f, .07f );
		a += Stroke( u, v, 1.5f, .2f, 1.95f, .5f, .07f, .035f )+Stroke( u, v, 1.95f, .5f, 1.72f, .62f, .035f, .02f );
		Mix( px, s*.92f*Clip( a ), 34, 22, 20 );
		break;
	case 15:	// three gold stars on the cheek
		{
			static const float Star[3][3] = { {1.02f,.5f,.25f}, {1.5f,.34f,.18f}, {1.42f,.76f,.14f} };
			for ( cnt=0; cnt<3; cnt++ ) {
				float dx = u-Star[cnt][0], dy = v-Star[cnt][1], t = ( atan2f( dx, -dy )/6.2831853f+1 )*5;
				t = fabsf( t-floorf( t+.5f ) )*2;		// 0 on a point, 1 between two
				a += Clip( ( Star[cnt][2]*( 1-.56f*t )-sqrtf( dx*dx+dy*dy ) )/.045f+.4f );
			}
			Mix( px, s*.95f*Clip( a ), (int)( 60*Shade ), (int)( 205*Shade ), (int)( 255*Shade ) );
		}
		break;
	}
}

// ---- the drawn eyes (PTLOOK_EYE_ART and on). Our own drawings: nothing here copies an eye of another work.

static float Ramp( float v, float a, float b ) { return Clip( ( v-a )/( b-a ) ); }

static void Tint( float *c, float Alpha, float r, float g, float b )
{
	c[0] += ( b-c[0] )*Alpha;
	c[1] += ( g-c[1] )*Alpha;
	c[2] += ( r-c[2] )*Alpha;
}

static int EyeDark( int Eye ) { return Eye==14 || Eye==21; }		// the white of the eye turns black

// One point of an iris: x, y from its middle, 1 = its edge, y down. c: B, G, R
static void EyeArt( int Eye, float x, float y, float *c )
{
	const float Pi = 3.14159265f;
	float r = sqrtf( x*x+y*y ), t = atan2f( y, x );
	float a, k;
	c[0] = c[1] = c[2] = 0;
	switch ( Eye ) {
	case 8:		// dragon: gold and fire, a slit
		Tint( c, 1, 255, 214, 70 );
		Tint( c, Ramp( r, .25f, .85f ), 226, 74, 16 );
		Tint( c, .35f*Ramp( sinf( t*14 ), .1f, .9f )*Ramp( r, .3f, .6f ), 120, 20, 0 );
		k = 1-( y/.92f )*( y/.92f );
		if ( k>0 && fabsf( x )<.24f*k ) Tint( c, 1, 14, 4, 2 );
		break;
	case 9:		// blood moon: a pale crescent on dark red
		Tint( c, 1, 214, 14, 34 );
		Tint( c, Ramp( r, .2f, 1 ), 92, 0, 14 );
		a = sqrtf( ( x-.27f )*( x-.27f )+( y+.12f )*( y+.12f ) );
		if ( r<.7f && a>.52f ) Tint( c, 1, 255, 232, 200 );
		break;
	case 10:	// arcane spiral: one dark arm winding out of the middle
		Tint( c, 1, 222, 196, 255 );
		Tint( c, Ramp( r, .3f, 1 ), 134, 70, 236 );
		k = r*1.9f-t/( 2*Pi );
		k -= floorf( k );
		if ( k<.42f || r<.14f ) Tint( c, 1, 40, 8, 104 );
		break;
	case 11:	// golden sun: eight rays round a dark pupil
		Tint( c, 1, 240, 130, 12 );
		Tint( c, Ramp( r, .5f, 1 ), 170, 62, 0 );
		k = fabsf( t*8/( 2*Pi )-floorf( t*8/( 2*Pi )+.5f ) )*2;		// 0 on a ray, 1 between two
		if ( r<.84f-.42f*k ) Tint( c, 1, 255, 240, 130 );
		if ( r<.24f ) Tint( c, 1, 66, 22, 0 );
		break;
	case 12:	// ice star: six white arms
		Tint( c, 1, 120, 214, 255 );
		Tint( c, Ramp( r, .3f, 1 ), 12, 82, 196 );
		k = t*6/( 2*Pi )+.5f;
		k = ( k-floorf( k+.5f ) )*2*Pi/6;
		if ( fabsf( r*sinf( k ) )<.15f*( 1-r*.75f ) && r<.88f ) Tint( c, 1, 250, 255, 255 );
		if ( r<.2f ) Tint( c, 1, 8, 40, 110 );
		break;
	case 13:	// night flower: five pink petals on wine
		Tint( c, 1, 104, 4, 52 );
		Tint( c, Ramp( r, .5f, 1 ), 44, 0, 26 );
		k = fabsf( cosf( ( t+Pi/2 )*2.5f ) );
		if ( r<.84f*sqrtf( k ) ) { Tint( c, 1, 255, 206, 226 ); Tint( c, Ramp( r, .7f, .2f ), 246, 70, 140 ); }
		if ( r<.16f ) Tint( c, 1, 255, 226, 120 );
		break;
	case 14:	// abyss: a burning ring on black; the white of the eye is black too
		Tint( c, 1, 10, 4, 8 );
		a = 1-fabsf( r-.58f )/.3f;
		if ( a>0 ) { Tint( c, Clip( a*2 ), 226, 20, 12 ); Tint( c, Ramp( a, .5f, 1 ), 255, 176, 60 ); }
		break;
	case 15:	// charm: a heart
		Tint( c, 1, 255, 104, 186 );
		Tint( c, Ramp( r, .4f, 1 ), 176, 14, 112 );
		k = x*1.75f;
		a = -y*1.75f+.12f;
		if ( ( k*k+a*a-1 )*( k*k+a*a-1 )*( k*k+a*a-1 )-k*k*a*a*a<0 ) Tint( c, 1, 255, 240, 248 );
		break;
	case 16:	// red fox: a slit with flames round it
		Tint( c, 1, 236, 34, 22 );
		Tint( c, Ramp( r, .35f, 1 ), 128, 4, 10 );
		if ( r>.62f+.2f*fabsf( sinf( t*5.5f ) ) ) Tint( c, 1, 255, 138, 34 );
		k = 1-( y/.8f )*( y/.8f );
		if ( k>0 && fabsf( x )<.2f*k ) Tint( c, 1, 12, 2, 4 );
		break;
	case 17:	// hermit: a lying pupil, moss round the gold
		Tint( c, 1, 250, 206, 76 );
		Tint( c, Ramp( r, .45f, .95f ), 92, 132, 34 );
		a = sqrtf( x*x/.42f+y*y/.05f );
		if ( a<1.35f ) Tint( c, 1, 255, 240, 170 );
		if ( a<1 ) Tint( c, 1, 34, 24, 4 );
		break;
	case 18:	// white sight: no pupil, a breath of light
		Tint( c, 1, 250, 250, 255 );
		Tint( c, Ramp( r, .25f, .95f ), 176, 188, 226 );
		Tint( c, .4f*Ramp( sinf( t*12 ), .3f, 1 )*Ramp( r, .3f, .6f ), 255, 255, 255 );
		break;
	case 19:	// oracle: ripples on water
		Tint( c, 1, 176, 246, 232 );
		Tint( c, Ramp( r, .1f, 1 ), 20, 142, 152 );
		k = r*3.2f+.12f*sinf( t*3 );
		k -= floorf( k );
		if ( k>.62f ) Tint( c, 1, 4, 58, 78 );
		if ( r<.13f ) Tint( c, 1, 250, 255, 250 );
		break;
	case 20:	// serpent: green scales, a thin slit
		Tint( c, 1, 206, 232, 60 );
		Tint( c, Ramp( r, .3f, 1 ), 38, 112, 30 );
		if ( fabsf( sinf( ( x+y )*7 ) )<.24f || fabsf( sinf( ( x-y )*7 ) )<.24f ) Tint( c, .45f*Ramp( r, .3f, .6f ), 16, 54, 14 );
		k = 1-y*y;
		if ( k>0 && fabsf( x )<.13f*k ) Tint( c, 1, 6, 14, 4 );
		break;
	case 21:	// eclipse: the sun's crown behind a black disc; the white of the eye is black too
		Tint( c, 1, 14, 10, 16 );
		k = .76f+.13f*fabsf( sinf( t*9 ) );
		if ( r<k ) Tint( c, 1, 255, 196, 52 );
		if ( r<.62f ) Tint( c, 1, 255, 244, 190 );
		if ( r<.5f ) Tint( c, 1, 8, 6, 12 );
		break;
	case 22:	// pinwheel: four bent blades
		Tint( c, 1, 214, 12, 26 );
		Tint( c, Ramp( r, .4f, 1 ), 140, 0, 14 );
		k = ( t+r*1.7f )*4/( 2*Pi );
		k -= floorf( k );
		if ( r<.92f && k<.62f-.5f*r ) Tint( c, 1, 14, 4, 8 );
		if ( r<.27f ) Tint( c, 1, 14, 4, 8 );
		if ( r<.13f ) Tint( c, 1, 255, 120, 90 );
		break;
	case 23:	// wind rose: a long and a short four-pointed star
		Tint( c, 1, 24, 6, 16 );
		k = fabsf( t*8/( 2*Pi )-floorf( t*8/( 2*Pi )+.5f ) )*2;
		a = floorf( t*8/( 2*Pi )+.5f );
		a = a-2*floorf( a/2 )<.5f ? .92f : .58f;
		if ( r<a/( 1+3.2f*k ) ) Tint( c, 1, 240, 26, 44 );
		if ( r>.62f && r<.7f ) Tint( c, 1, 240, 26, 44 );
		if ( r<.12f ) Tint( c, 1, 255, 226, 200 );
		break;
	case 24:	// fire rune: a diamond and four sparks
		Tint( c, 1, 150, 10, 14 );
		Tint( c, Ramp( r, .3f, 1 ), 60, 0, 10 );
		a = fabsf( x )+fabsf( y );
		if ( a<.46f ) Tint( c, 1, 255, 168, 40 );
		if ( a<.27f ) Tint( c, 1, 30, 2, 6 );
		k = fabsf( fabsf( x )-.47f )+fabsf( fabsf( y )-.47f );
		if ( k<.2f ) Tint( c, 1, 255, 168, 40 );
		break;
	case 25:	// ghost: a pinhole in white, a heavy edge
		Tint( c, 1, 246, 250, 252 );
		Tint( c, Ramp( r, .3f, .8f ), 196, 210, 222 );
		if ( r>.74f ) Tint( c, 1, 18, 22, 34 );
		if ( r<.17f ) Tint( c, 1, 18, 22, 34 );
		break;
	case 26:	// jade: a cut stone, no pupil
		Tint( c, 1, 150, 255, 200 );
		k = floorf( ( t+Pi )*8/( 2*Pi ) );
		Tint( c, k-2*floorf( k/2 )<.5f ? .75f : .35f, 14, 148, 96 );
		if ( r<.42f ) Tint( c, .8f, 206, 255, 228 );
		Tint( c, Ramp( r, .7f, 1 ), 4, 78, 58 );
		break;
	case 27:	// thunder: a bolt on a night sky
		Tint( c, 1, 74, 58, 214 );
		Tint( c, Ramp( r, .2f, 1 ), 18, 10, 84 );
		k = y<0 ? x-.16f+( y+.8f )*.45f : x+.2f+( y-.05f )*.45f-.22f;
		a = y<0 ? .24f : .24f*( 1-y/.85f );
		if ( fabsf( y )<.82f && fabsf( k )<a ) Tint( c, 1, 255, 236, 74 );
		break;
	}
	if ( !EyeDark( Eye ) ) Tint( c, .8f*Ramp( r, .86f, 1 ), 16, 4, 10 );				// the dark edge
	Tint( c, .4f*Ramp( y, -.2f, -1 ), 0, 0, 0 );								// the eyelid's shadow
	if ( ( x+.36f )*( x+.36f )+( y+.42f )*( y+.42f )<.026f ) Tint( c, .9f, 255, 255, 255 );		// the shine
}

// A drawn eye over this pixel. fx, fy: its middle; dx, dy: its size (all 0..1 of the picture)
static void DrawEye( int Eye, const PTLOOKTEX *T, int e, BYTE *px, float fx, float fy, float dx, float dy )
{
	const float Size = 1.22f;			// a little larger than the iris it covers
	float x = ( fx-T->Eye[e][0] )/( T->IrisX*Size ), y = ( fy-T->Eye[e][1] )/( T->IrisY*Size );
	if ( fabsf( x )>3 || fabsf( y )>1.6f ) return;
	float Light = px[0]*.11f+px[1]*.59f+px[2]*.3f;
	float r = sqrtf( x*x+y*y );

	// eyelid and lashes stay over it: only away from the middle, where a brown iris looks like skin
	float Lid = Ramp( r, y>0 ? .62f : .45f, .82f )*Ramp( (float)( px[2]-px[0] ), 38, 62 )*Ramp( Light, 80, 115 );
	if ( y<0 ) { float l = Ramp( -y, .5f, .75f )*Ramp( Light, 58, 34 ); if ( l>Lid ) Lid = l; }

	if ( EyeDark( Eye ) && r>.9f ) {			// the white of the eye
		float s = Clip( ( 1-sqrtf( x*x/5.3f+y*y/1.1f ) )/.12f )*Ramp( (float)( px[2]-px[0] ), 62, 34 )*Ramp( Light, 35, 70 );
		Mix( px, s*.92f, 14, 6, 12 );
	}
	if ( r>1.3f ) return;

	float c[3] = { 0, 0, 0 }, In = 0;
	const int N = 4;					// points of the drawing in each pixel, each way
	for ( int j=0; j<N; j++ ) for ( int i=0; i<N; i++ ) {
		float p[3];
		float sx = x+( ( i+.5f )/N-.5f )*dx/( T->IrisX*Size ), sy = y+( ( j+.5f )/N-.5f )*dy/( T->IrisY*Size );
		if ( sx*sx+sy*sy>1 ) continue;
		EyeArt( Eye, sx, sy, p );
		c[0] += p[0]; c[1] += p[1]; c[2] += p[2];
		In++;
	}
	if ( In>0 ) Mix( px, In/( N*N )*( 1-Lid ), (int)( c[0]/In ), (int)( c[1]/In ), (int)( c[2]/In ) );
}

int PtLook_Grown( int Tex, DWORD dwBits, int Width, int Height, int *lpWidth, int *lpHeight )
{
	if ( Tex<0 || Tex>=TEX_COUNT || !PtLookTex[Tex].Eyes || PTLOOK_EYE( dwBits )<PTLOOK_EYE_ART ) return 0;
	*lpWidth = Width<256 ? Width*2 : Width;
	*lpHeight = Height<256 ? Height*2 : Height;
	return *lpWidth!=Width || *lpHeight!=Height;
}

void PtLook_Scale( const BYTE *lpSrc, int Width, int Height, int Pitch, BYTE *lpDst, int Width2, int Height2, int Pitch2, int Bytes )
{
	for ( int y=0; y<Height2; y++ ) {
		float gy = ( y+.5f )*Height/Height2-.5f;
		if ( gy<0 ) gy = 0;
		int iy = (int)gy;
		float ty = gy-iy;
		const BYTE *a = lpSrc+iy*Pitch, *b = iy<Height-1 ? a+Pitch : a;
		BYTE *d = lpDst+y*Pitch2;
		for ( int x=0; x<Width2; x++ ) {
			float gx = ( x+.5f )*Width/Width2-.5f;
			if ( gx<0 ) gx = 0;
			int ix = (int)gx, i0 = ix*Bytes, i1 = ix<Width-1 ? i0+Bytes : i0;
			float tx = gx-ix;
			for ( int i=0; i<Bytes; i++ )
				*d++ = (BYTE)( ( a[i0+i]*( 1-tx )+a[i1+i]*tx )*( 1-ty )+( b[i0+i]*( 1-tx )+b[i1+i]*tx )*ty+.5f );
		}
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
			if ( Eye>=PTLOOK_EYE_ART ) for ( int e=0; e<T->Eyes; e++ ) DrawEye( Eye, T, e, px, fx, fy, 1.f/Width, 1.f/Height );
			else if ( Eye ) for ( int e=0; e<T->Eyes; e++ ) {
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

#ifdef PTLOOK_ALONE
// tools/aparencia/olhos.py: one iris alone, Size x Size points of B, G, R
void PtLook_EyePicture( int Eye, BYTE *lpBits, int Size )
{
	for ( int y=0; y<Size; y++ ) for ( int x=0; x<Size; x++, lpBits+=3 ) {
		float c[3], s[3] = { 0, 0, 0 };
		for ( int k=0; k<16; k++ ) {
			EyeArt( Eye, ( x+( k%4+.5f )/4 )*2/Size-1, ( y+( k/4+.5f )/4 )*2/Size-1, c );
			for ( int i=0; i<3; i++ ) s[i] += c[i]/16;
		}
		for ( int i=0; i<3; i++ ) lpBits[i] = (BYTE)s[i];
	}
}
#endif
