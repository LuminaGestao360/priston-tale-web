// The neon night of Ricarten (multiverso.md). Included by weather.cpp, client with OpenGL only.
//
// At night the city is lit like a neon city: every lamp, roof tube and sign throws cyan, pink or violet
// light on the streets, the walls and the people. The light is one picture of the city from above
// (NEON_N x NEON_N, made here once from the lamps of the map and from NoiteNeonLuzes.h), looked up once
// per pixel by the device shader. So it costs one texture read, there is no limit of lamps, and it is
// the same on every graphics level and draw distance. With it: a violet haze and night light, a glow with
// an aurora in the sky, and motes of light rising in the air.

#define NEON_FIELD		3			// StageField[]->FieldCode of Ricarten
#define NEON_N			256
#define NEON_X0			(-3700.0)	// the map's corner and side, world units
#define NEON_Z0			(-22600.0)
#define NEON_SIDE		9600.0

struct NeonLuz { short x, y, z, Raio; unsigned char Cor, Forca; };		// Forca: 100 = a street lamp
#include "NoiteNeonLuzes.h"

static const float s_NeonCor[3][3] = { { 0.05f, 0.78f, 1.0f }, { 1.0f, 0.08f, 0.62f }, { 0.50f, 0.14f, 1.0f } };	// cyan, pink, violet
static float s_NeonLuz, s_NeonAr;		// 0..1: the light on the city; the air and the sky (the player is in it)
static BYTE *s_NeonMapa;
static BOOL s_NeonNovo;

// the lamps' colours: neighbours differ, and a lamp always keeps its own
static int NeonCorDe( double x, double z )
{
	int a = (int)floor( x/370.0 ), b = (int)floor( z/370.0 );
	return ( ( a*2 + b*5 )%3 + 3 )%3;
}

static void NeonSoma( float *m, double x, double y, double z, double raio, const float *cor, float forca )
{
	const double c = NEON_SIDE/NEON_N;
	int x0 = (int)( ( x-raio-NEON_X0 )/c ), x1 = (int)( ( x+raio-NEON_X0 )/c ), z0 = (int)( ( z-raio-NEON_Z0 )/c ), z1 = (int)( ( z+raio-NEON_Z0 )/c );
	if ( x0<1 ) x0 = 1; if ( z0<1 ) z0 = 1; if ( x1>NEON_N-2 ) x1 = NEON_N-2; if ( z1>NEON_N-2 ) z1 = NEON_N-2;
	for ( int j=z0; j<=z1; j++ ) for ( int i=x0; i<=x1; i++ ) {
		double dx = NEON_X0+( i+0.5 )*c-x, dz = NEON_Z0+( j+0.5 )*c-z, q = 1.0-( dx*dx+dz*dz )/( raio*raio );
		if ( q<=0 ) continue;
		float f = (float)( q*q )*forca, *p = m+( j*NEON_N+i )*5;
		for ( int k=0; k<3; k++ ) p[k] += cor[k]*f;
		p[3] += (float)y*f; p[4] += f;
	}
}

static BOOL NeonFazMapa( smSTAGE3D *st )
{
	float *m = new float[NEON_N*NEON_N*5];
	memset( m, 0, sizeof(float)*NEON_N*NEON_N*5 );
	int n = 0;
	for ( int i=0; i<st->nLight; i++ ) {
		const smLIGHT3D &l = st->smLight[i];
		if ( !( l.type&smLIGHT_TYPE_LENS ) ) continue;
		double x = (double)l.x/fONE, z = (double)l.z/fONE;
		NeonSoma( m, x, (double)l.y/fONE-90, z, 430, s_NeonCor[NeonCorDe( x, z )], 1.0f );
		n++;
	}
	for ( int i=0; i<(int)( sizeof(s_NeonLuzes)/sizeof(s_NeonLuzes[0]) ); i++ ) {
		const NeonLuz &l = s_NeonLuzes[i];
		NeonSoma( m, l.x, l.y, l.z, l.Raio, s_NeonCor[l.Cor%3], l.Forca*0.01f );
	}
	s_NeonMapa = new BYTE[NEON_N*NEON_N*4];
	for ( int j=0; j<NEON_N; j++ ) for ( int i=0; i<NEON_N; i++ ) {
		float *p = m+( j*NEON_N+i )*5;
		BYTE *o = s_NeonMapa+( j*NEON_N+i )*4;
		// many lights together stay a colour (never white): the strongest channel fills up, the weakest is taken down
		float alto = p[0], baixo = p[0];
		for ( int k=1; k<3; k++ ) { if ( p[k]>alto ) alto = p[k]; if ( p[k]<baixo ) baixo = p[k]; }
		float forca = alto>0.0001f ? ( 1.0f-expf( -alto*1.1f ) )/( alto-baixo*0.75f ) : 0;
		for ( int k=0; k<3; k++ ) o[k] = (BYTE)( 255.0f*( p[k]-baixo*0.75f )*forca );
		float y = p[4]>0.001f ? p[3]/p[4] : 200.0f;
		y = ( y+256.0f )/1024.0f*255.0f;
		o[3] = (BYTE)( y<0 ? 0 : y>255 ? 255 : y );
	}
	delete[] m;
	s_NeonNovo = TRUE;
	printf( "[neon] Ricarten: %d lamps\n", n );
	return TRUE;
}

static void NeonQuadro()
{
	extern smSTAGE3D *smGameStage[2];
	BOOL perto = FALSE, dentro = FALSE;
	for ( int i=0; i<2; i++ )
		if ( smGameStage[i] && StageField[i] && StageField[i]->FieldCode==NEON_FIELD ) {
			perto = TRUE;
			if ( !s_NeonMapa ) NeonFazMapa( smGameStage[i] );
		}
	if ( lpCurPlayer && lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField] )
		dentro = StageField[lpCurPlayer->OnStageField]->FieldCode==NEON_FIELD;
	// it comes on with the dark, after the sunset (which darkens by 24)
	float noite = ( DarkLevel-30 )/80.0f;
	if ( noite<0 ) noite = 0;
	if ( noite>1 ) noite = 1;
	s_NeonLuz = perto && s_NeonMapa ? noite : 0;
	float k = s_Dt*0.7f, alvo = dentro ? noite : 0;
	if ( s_NeonAr<alvo ) { s_NeonAr += k; if ( s_NeonAr>alvo ) s_NeonAr = alvo; }
	else { s_NeonAr -= k; if ( s_NeonAr<alvo ) s_NeonAr = alvo; }
}

// how much of the neon night there is round the player (Winmain.cpp: the night's own light)
float PtNeon_Ar() { return s_NeonAr; }

// the colour (0..255) of a lamp of the map at night; FALSE: not one of Ricarten's, or by day
BOOL PtNeon_Lampada( int x, int z, int *r, int *g, int *b )
{
	if ( s_NeonLuz<=0 ) return FALSE;
	double wx = (double)x/fONE, wz = (double)z/fONE;
	if ( wx<NEON_X0 || wz<NEON_Z0 || wx>NEON_X0+NEON_SIDE || wz>NEON_Z0+NEON_SIDE ) return FALSE;
	const float *c = s_NeonCor[NeonCorDe( wx, wz )];
	int *o[3] = { r, g, b };
	for ( int i=0; i<3; i++ ) *o[i] = (int)( *o[i]*( 1.0f+( c[i]-1.0f )*s_NeonLuz ) );
	return TRUE;
}
