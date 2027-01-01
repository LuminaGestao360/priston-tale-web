// The coloured night of the magic cities (multiverso.md, CidadeMagica.h). Included by weather.cpp, client with OpenGL only.
//
// At night every lamp, roof tube, lantern and sign throws the city's colours (cyan, pink and violet in Ricarten)
// on the streets, the walls and the people. The light is one picture of the city from above
// (NEON_N x NEON_N, made here once from the lamps of the map and from NoiteNeonLuzes.h), looked up once
// per pixel by the device shader. So it costs one texture read, there is no limit of lamps, and it is
// the same on every graphics level and draw distance. With it: a coloured haze and night light, a glow with
// an aurora or stars in the sky, and motes of light rising in the air.

#define NEON_N			256

struct NeonLuz { short x, y, z, Raio; unsigned char Cor, Forca; };		// Forca: 100 = a street lamp
#include "NoiteNeonLuzes.h"

static const NeonLuz *s_NeonListas[CID_N] = { s_NeonLuzes, s_NeonLuzesPi, s_NeonLuzesNa };		// as s_Cidades
static const int s_NeonQuantas[CID_N] = { sizeof(s_NeonLuzes)/sizeof(NeonLuz), sizeof(s_NeonLuzesPi)/sizeof(NeonLuz), sizeof(s_NeonLuzesNa)/sizeof(NeonLuz) };

static float s_NeonLuz, s_NeonAr;		// 0..1: the light on the city; the air and the sky (the player is in it)
static BYTE *s_NeonMapa[CID_N];
static int s_NeonCid = -1, s_NeonPosto = -1;		// the city that is loaded; the one whose picture the graphics have

// the lamps' colours: neighbours differ, and a lamp always keeps its own
static int NeonCorDe( double x, double z )
{
	int a = (int)floor( x/370.0 ), b = (int)floor( z/370.0 );
	return ( ( a*2 + b*5 )%3 + 3 )%3;
}

static void NeonSoma( const CidMagica &cid, float *m, double x, double y, double z, double raio, const float *cor, float forca )
{
	const double c = cid.Lado/NEON_N, NEON_X0 = cid.X0, NEON_Z0 = cid.Z0;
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

static BOOL NeonFazMapa( smSTAGE3D *st, int qual )
{
	const CidMagica &cid = s_Cidades[qual];
	float *m = new float[NEON_N*NEON_N*5];
	memset( m, 0, sizeof(float)*NEON_N*NEON_N*5 );
	int n = 0;
	for ( int i=0; i<st->nLight; i++ ) {
		const smLIGHT3D &l = st->smLight[i];
		if ( !( l.type&smLIGHT_TYPE_LENS ) ) continue;
		double x = (double)l.x/fONE, z = (double)l.z/fONE;
		NeonSoma( cid, m, x, (double)l.y/fONE-90, z, 430, cid.Cor[NeonCorDe( x, z )], 1.0f );
		n++;
	}
	for ( int i=0; i<s_NeonQuantas[qual]; i++ ) {
		const NeonLuz &l = s_NeonListas[qual][i];
		if ( !l.Raio ) continue;
		NeonSoma( cid, m, l.x, l.y, l.z, l.Raio, cid.Cor[l.Cor%3], l.Forca*0.01f );
	}
	BYTE *mapa = s_NeonMapa[qual] = new BYTE[NEON_N*NEON_N*4];
	for ( int j=0; j<NEON_N; j++ ) for ( int i=0; i<NEON_N; i++ ) {
		float *p = m+( j*NEON_N+i )*5;
		BYTE *o = mapa+( j*NEON_N+i )*4;
		// many lights together stay a colour (never white): the strongest channel fills up, the weakest is taken down
		float alto = p[0], baixo = p[0];
		for ( int k=1; k<3; k++ ) { if ( p[k]>alto ) alto = p[k]; if ( p[k]<baixo ) baixo = p[k]; }
		float forca = alto>0.0001f ? ( 1.0f-expf( -alto*1.1f ) )/( alto-baixo*0.62f ) : 0;
		for ( int k=0; k<3; k++ ) o[k] = (BYTE)( 255.0f*( p[k]-baixo*0.62f )*forca );
		float y = p[4]>0.001f ? p[3]/p[4] : 200.0f;
		y = ( y+256.0f )/1024.0f*255.0f;
		o[3] = (BYTE)( y<0 ? 0 : y>255 ? 255 : y );
	}
	delete[] m;
	printf( "[neon] city %d: %d lamps, %d more lights\n", cid.Campo, n, s_NeonQuantas[qual] );
	return TRUE;
}

static void NeonQuadro()
{
	extern smSTAGE3D *smGameStage[2];
	int perto = -1;
	for ( int i=0; i<2; i++ )
		if ( smGameStage[i] && StageField[i] ) {
			int c = CidadeDe( StageField[i]->FieldCode );
			if ( c<0 ) continue;
			perto = c;
			if ( !s_NeonMapa[c] ) NeonFazMapa( smGameStage[i], c );
		}
	if ( perto>=0 ) s_NeonCid = perto;
	float noite = CidNoite();
	s_NeonLuz = perto>=0 ? noite : 0;
	float k = s_Dt*0.7f, alvo = CidadeAqui()>=0 ? noite : 0;
	if ( s_NeonAr<alvo ) { s_NeonAr += k; if ( s_NeonAr>alvo ) s_NeonAr = alvo; }
	else { s_NeonAr -= k; if ( s_NeonAr<alvo ) s_NeonAr = alvo; }
}

// the night's own light round the player, where the lamps do not reach (Winmain.cpp)
void PtNeon_Luz( int *r, int *g, int *b )
{
	if ( s_Cid<0 || s_NeonAr<=0 ) return;
	const int *l = s_Cidades[s_Cid].Luz;
	*r += (int)( l[0]*s_NeonAr ); *g += (int)( l[1]*s_NeonAr ); *b += (int)( l[2]*s_NeonAr );
}

// the colour (0..255) of a lamp of the map at night; FALSE: not one of the magic cities', or by day
BOOL PtNeon_Lampada( int x, int z, int *r, int *g, int *b )
{
	if ( s_NeonLuz<=0 || s_NeonCid<0 ) return FALSE;
	const CidMagica &cid = s_Cidades[s_NeonCid];
	double wx = (double)x/fONE, wz = (double)z/fONE;
	if ( wx<cid.X0 || wz<cid.Z0 || wx>cid.X0+cid.Lado || wz>cid.Z0+cid.Lado ) return FALSE;
	const float *c = cid.Cor[NeonCorDe( wx, wz )];
	int *o[3] = { r, g, b };
	for ( int i=0; i<3; i++ ) *o[i] = (int)( *o[i]*( 1.0f+( c[i]-1.0f )*s_NeonLuz ) );
	return TRUE;
}
