// MontariaPintura.cpp - paints a mount's picture in one of its cromas (montarias.md). It works on the bytes just read
// from the file and needs nothing else of the game, so tools/montarias/previa.py builds it alone to draw them all.
//
// Only the coat takes the colour: saddle, metal, eyes, ice and fire stay as the artist drew them. Which points are coat
// is told by their own colour (Coat), and the new colour follows how light each point is, so the fur keeps its strokes.
#include <math.h>
#include <ctype.h>
#include "MontariaPintura.h"

// A point belongs to the coat when its hue, saturation and light fall inside one of the rows of its picture
struct COATROW {
	const char *szName;			// lower case, no folder
	float	Hue, Half;			// degrees; Half 180 = any hue
	float	Sat0, Sat1, Light0, Light1;
	float	Gain;				// the light of the brightest part of the coat, 0..1
};
static const COATROW Coat[] = {
	{ "horse_1.tga",			30, 26,		.05f, .70f, .30f, 1,	.95f },
	{ "ji.tga",					22, 24,		.35f, 1,	.16f, 1,	.72f },
	{ "festivalmonster_1.tga",	6, 13,		.45f, 1,	.0f, 1,		.62f },
	{ "festivalmonster_2.tga",	8, 24,		.40f, 1,	.0f, 1,		.55f },
	{ "hopy_yellow.tga",		46, 34,		.0f, 1,		.14f, 1,	.88f },
	{ "icemonster_1.tga",		204, 26,	.12f, .74f,	.0f, .80f,	.72f },
	{ "icemonster_2.tga",		204, 40,	.03f, 1,	.02f, .93f,	.80f },
	{ "icetiger.tga",			205, 40,	.0f, .66f,	.24f, 1,	.88f },
	{ "t_jiaoyingshou_d.tga",	120, 180,	.0f, .16f,	.30f, 1,	.92f },
	{ "mtt.tga",				207, 24,	.42f, 1,	.08f, 1,	.62f },
	{ "piggy.tga",				21, 9,		.35f, 1,	.0f, .66f,	.50f },
	{ "rabbie.tga",				345, 180,	.0f, .24f,	.40f, 1,	.96f },
	{ "snowdeer.tga",			217, 24,	.25f, 1,	.0f, 1,		.80f },
	{ "steammotobike_1.tga",	30, 20,		.40f, 1,	.05f, .62f,	.40f },
	{ "turtle.tga",				350, 46,	.08f, .62f,	.06f, .70f,	.50f },
	{ "ll_blackwolf_02.tga",	245, 60,	.0f, .48f,	.0f, 1,		.62f },
};
#define COAT_COUNT	( (int)( sizeof(Coat)/sizeof(Coat[0]) ) )

// Dark, middle and light of each colour: R, G, B
enum { SNOW, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS, ROSE, COCOA };
static const BYTE Colour[][3][3] = {
	{ { 52, 60, 80 },	{ 172, 182, 200 },	{ 255, 255, 255 } },
	{ { 4, 5, 10 },		{ 34, 37, 52 },		{ 128, 138, 172 } },
	{ { 34, 2, 6 },		{ 158, 22, 28 },	{ 255, 142, 112 } },
	{ { 4, 20, 58 },	{ 34, 108, 204 },	{ 168, 226, 255 } },
	{ { 2, 32, 22 },	{ 24, 132, 80 },	{ 182, 248, 176 } },
	{ { 64, 28, 2 },	{ 216, 148, 24 },	{ 255, 246, 176 } },
	{ { 12, 4, 44 },	{ 88, 40, 184 },	{ 224, 178, 255 } },
	{ { 68, 12, 42 },	{ 218, 92, 148 },	{ 255, 218, 232 } },
	{ { 24, 10, 6 },	{ 112, 62, 36 },	{ 224, 178, 136 } },
};

// The seven of each mount, in the order of MountList. The numbers are in the players' saves: never change their order.
// One that is already the mount's own colour gives its place to another. The names are in montarias.js, on the site.
static const BYTE Seven[][CROMA_MAX] = {
	{ SNOW, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS },		// cavalo
	{ SNOW, NIGHT, ROSE, SKY, EMERALD, GOLD, STARS },			// galinha
	{ SNOW, NIGHT, ROSE, SKY, EMERALD, GOLD, STARS },			// festival
	{ SNOW, NIGHT, CRIMSON, SKY, EMERALD, ROSE, STARS },		// hopy
	{ SNOW, NIGHT, CRIMSON, ROSE, EMERALD, GOLD, STARS },		// gelo
	{ COCOA, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS },		// tigre
	{ ROSE, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS },		// dragao
	{ SNOW, NIGHT, CRIMSON, ROSE, EMERALD, GOLD, STARS },		// mtt
	{ SNOW, NIGHT, ROSE, SKY, EMERALD, GOLD, STARS },			// porco
	{ COCOA, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS },		// coelho
	{ SNOW, NIGHT, CRIMSON, ROSE, EMERALD, GOLD, STARS },		// rena
	{ SNOW, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS },		// moto
	{ SNOW, NIGHT, CRIMSON, SKY, EMERALD, GOLD, STARS },		// tartaruga
	{ SNOW, ROSE, CRIMSON, SKY, EMERALD, GOLD, STARS },			// lobo
};
#define SEVEN_COUNT	( (int)( sizeof(Seven)/sizeof(Seven[0]) ) )

int Croma_Find( const char *szPath )
{
	const char *szName = szPath;
	for ( const char *p=szPath; *p; p++ ) if ( *p=='\\' || *p=='/' ) szName = p+1;
	for ( int cnt=0; cnt<COAT_COUNT; cnt++ ) {
		const char *a = szName, *b = Coat[cnt].szName;
		while ( *a && tolower( (BYTE)*a )==*b ) { a++; b++; }
		if ( !*a && !*b ) return cnt;
	}
	return -1;
}

static float Clip( float v ) { return v<0 ? 0 : v>1 ? 1 : v; }

// 1 between a and b, down to 0 over "Soft" outside them
static float Within( float v, float a, float b, float Soft )
{
	return Clip( v<a ? 1-( a-v )/Soft : v>b ? 1-( v-b )/Soft : 1 );
}

static float IsCoat( const COATROW *c, float r, float g, float b )
{
	float hi = r>g ? r : g, lo = r<g ? r : g;
	if ( b>hi ) hi = b;
	if ( b<lo ) lo = b;
	float d = hi-lo, Sat = hi>0 ? d/hi : 0;
	float m = Within( Sat, c->Sat0, c->Sat1, .08f )*Within( hi, c->Light0, c->Light1, .10f );
	if ( m<=0 || c->Half>=180 || d<=0 ) return m;
	float h = hi==r ? ( g-b )/d : hi==g ? 2+( b-r )/d : 4+( r-g )/d;
	h = fabsf( h*60-c->Hue );
	if ( h>180 ) h = fabsf( 360-h );
	float Hue = Within( h, 0, c->Half, 12 );
	// almost grey: its hue says nothing
	float Grey = c->Sat0<=0 ? Clip( 1-Sat/.12f ) : 0;
	return m*( Hue>Grey ? Hue : Grey );
}

static float Noise( int x, int y )		// 0..1, always the same for the same place
{
	DWORD n = (DWORD)x*374761393u+(DWORD)y*668265263u;
	n = ( n^( n>>13 ) )*1274126177u;
	return ( ( n^( n>>16 ) )&0xFFFF )/65535.f;
}

void Croma_Paint( int Tex, int Mount, int Croma, BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp )
{
	if ( Tex<0 || Tex>=COAT_COUNT || Mount<0 || Mount>=SEVEN_COUNT || Croma<1 || Croma>CROMA_MAX || Bytes<3 ) return;
	const COATROW *c = &Coat[Tex];
	int Kind = Seven[Mount][Croma-1];
	const BYTE ( *Tone )[3] = Colour[Kind];

	for ( int y=0; y<Height; y++ ) {
		BYTE *px = lpBits+(long)( BottomUp ? Height-1-y : y )*Pitch;
		for ( int x=0; x<Width; x++, px+=Bytes ) {
			float b = px[0]/255.f, g = px[1]/255.f, r = px[2]/255.f;
			float m = IsCoat( c, r, g, b );
			if ( m<=0 ) continue;
			float t = ( r*.3f+g*.59f+b*.11f )/c->Gain;
			if ( t>1 ) t = 1;
			float v[3];
			for ( int i=0; i<3; i++ )
				v[i] = t<.5f ? Tone[0][i]+( Tone[1][i]-Tone[0][i] )*t*2 : Tone[1][i]+( Tone[2][i]-Tone[1][i] )*( t-.5f )*2;
			if ( t<.12f ) for ( int i=0; i<3; i++ ) v[i] *= t/.12f;		// black stays black
			if ( Kind==STARS ) {
				// a night sky: violet that drifts to blue and to pink, and stars
				float fx = (float)x/Width, fy = (float)y/Height;
				float w = sinf( fx*9+sinf( fy*7 )*1.6f )*.5f+sinf( fy*11+fx*4 )*.5f;
				if ( w>0 ) { v[0] += 70*w*t; v[1] += 6*w*t; }
				else { v[0] += 66*w*t; v[1] -= 78*w*t; v[2] -= 24*w*t; }
				int Cell = Width>=512 ? 22 : 13;
				int cx = x/Cell, cy = y/Cell;
				if ( Noise( cx, cy )>.45f ) {
					float sx = ( cx+.2f+.6f*Noise( cx+91, cy ) )*Cell, sy = ( cy+.2f+.6f*Noise( cx, cy+57 ) )*Cell;
					float dx = fabsf( x+.5f-sx ), dy = fabsf( y+.5f-sy ), Big = ( Width>=512 ? 2.f : 1.2f )*( .5f+Noise( cx+7, cy+3 ) );
					float s = Clip( 1.35f-( dx*dx+dy*dy )/( Big*Big ) )+.7f*Clip( 1-( dx<dy ? dx*2+dy*.4f : dy*2+dx*.4f )/Big );
					for ( int i=0; i<3; i++ ) v[i] += ( ( i==0 ? 235 : i==1 ? 240 : 255 )-v[i] )*Clip( s );
				}
			}
			for ( int i=0; i<3; i++ ) {
				float o = px[2-i]+( v[i]-px[2-i] )*m;
				px[2-i] = (BYTE)( o<0 ? 0 : o>255 ? 255 : o );
			}
		}
	}
}
