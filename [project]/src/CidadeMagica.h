// The magic cities (multiverso.md): Ricarten, Pillai and Navisko by day and by night. Included by weather.cpp.
//
// One line of s_Cidades per city holds all its colours. By day: the sun's gold and coloured shade over the
// world (two colours the weather already multiplied it by), a sky in the city's colours, leaves or golden dust
// in the air, a rainbow after the rain. By night: the lamps' colours on the streets (NoiteNeon.h), the haze,
// the sky and the fireflies. All of it follows the weather: s_Cur.Sun takes the gold away under clouds.

struct CidMagica {
	int		Campo;				// StageField[]->FieldCode
	double	X0, Z0, Lado;		// the map's corner and side, world units (the picture of its lamps)
	// day
	float	Sol[3], Sombra[3];	// the world is multiplied by these: its light parts and its dark parts
	float	Dia[3][3];			// the sky: horizon, middle, top
	float	Folha[3][3];		// what floats in the air
	int		Folhas;				// how many
	float	FolhaTam, FolhaQueda;
	BOOL	bPo;				// golden dust instead of leaves
	BOOL	bArco;				// a rainbow after the rain
	// night
	float	Cor[3][3];			// the lamps (NeonCorDe: neighbours differ)
	int		Luz[3];				// added to the night's own light (Winmain.cpp)
	float	Nevoa[3];			// the haze
	PtSkyCity Noite;			// the sky
	float	Brilho[3][3];		// motes of light in the air
	float	Brilhos;			// how many: 1 = Ricarten's
};

static const CidMagica s_Cidades[] = {
	{ 3, -3700, -22600, 9600,											// Ricarten, the arcane capital
		{ 1.13f, 1.00f, 0.82f }, { 0.76f, 0.73f, 0.98f },
		{ { 0.90f, 0.81f, 0.90f }, { 0.68f, 0.68f, 0.95f }, { 0.24f, 0.42f, 0.86f } },
		{ { 0.80f, 0.78f, 1.00f }, { 0.60f, 0.62f, 0.98f }, { 0.96f, 0.92f, 1.00f } }, 180, 3.6f, 24, FALSE, TRUE,
		{ { 0.05f, 0.78f, 1.0f }, { 1.0f, 0.08f, 0.62f }, { 0.50f, 0.14f, 1.0f } },
		{ 36, -16, 44 }, { 0.17f, 0.06f, 0.30f },
		{ { 0.022f, 0.012f, 0.075f }, { 0.126f, 0.042f, 0.258f }, { 0.10f, 0.75f, 1.0f }, { 1.0f, 0.16f, 0.62f }, 1.0f, 0.0f },
		{ { 0.25f, 0.85f, 1.0f }, { 1.0f, 0.30f, 0.78f }, { 0.66f, 0.42f, 1.0f } }, 1.0f },
	{ 21, -2900, 68900, 11000,											// Pillai, the enchanted autumn
		{ 1.10f, 0.97f, 0.74f }, { 0.82f, 0.71f, 0.80f },
		{ { 1.00f, 0.82f, 0.54f }, { 0.64f, 0.80f, 0.84f }, { 0.18f, 0.50f, 0.72f } },
		{ { 1.00f, 0.72f, 0.20f }, { 0.95f, 0.46f, 0.12f }, { 0.98f, 0.86f, 0.42f } }, 170, 4.4f, 30, FALSE, FALSE,
		{ { 1.0f, 0.40f, 0.09f }, { 1.0f, 0.48f, 0.16f }, { 0.10f, 0.90f, 0.62f } },
		{ 29, 66, 72 }, { 0.05f, 0.17f, 0.19f },
		{ { 0.010f, 0.030f, 0.055f }, { 0.030f, 0.120f, 0.135f }, { 0.12f, 0.80f, 0.66f }, { 1.0f, 0.50f, 0.16f }, 0.35f, 0.9f },
		{ { 1.0f, 0.78f, 0.30f }, { 0.75f, 1.0f, 0.38f }, { 1.0f, 0.62f, 0.22f } }, 0.8f },
	{ 9, 19900, -5000, 7800,											// Navisko, the mystic oasis
		{ 1.09f, 0.96f, 0.78f }, { 0.74f, 0.75f, 0.94f },
		{ { 1.00f, 0.82f, 0.58f }, { 0.56f, 0.82f, 0.88f }, { 0.10f, 0.46f, 0.74f } },
		{ { 1.00f, 0.82f, 0.42f }, { 1.00f, 0.90f, 0.62f }, { 1.00f, 0.74f, 0.34f } }, 220, 1.5f, -3, TRUE, FALSE,
		{ { 1.0f, 0.42f, 0.11f }, { 0.08f, 0.80f, 0.84f }, { 1.0f, 0.46f, 0.16f } },
		{ 27, -7, 40 }, { 0.15f, 0.10f, 0.22f },
		{ { 0.014f, 0.016f, 0.070f }, { 0.130f, 0.070f, 0.150f }, { 0.10f, 0.45f, 0.60f }, { 0.80f, 0.36f, 0.30f }, 0.0f, 1.0f },
		{ { 1.0f, 0.75f, 0.32f }, { 0.25f, 0.90f, 0.92f }, { 1.0f, 0.86f, 0.55f } }, 0.55f },
};
#define CID_N	(int)( sizeof(s_Cidades)/sizeof(s_Cidades[0]) )

static int s_Cid = -1;				// the city the player is in, or was last in (its colours fade with s_CidAr)
static float s_CidAr;				// 0..1: the player is in it
static float s_CidSol;				// 0..1: how much of its day there is now (the hour, the weather)
static float s_CidFolhas;			// 0..1: leaves in the air
static float s_Molhado, s_Arco;		// it has just rained; the rainbow

static int CidadeDe( int campo )
{
	for ( int i=0; i<CID_N; i++ ) if ( s_Cidades[i].Campo==campo ) return i;
	return -1;
}

static int CidadeAqui()
{
	if ( !lpCurPlayer || lpCurPlayer->OnStageField<0 || !StageField[lpCurPlayer->OnStageField] ) return -1;
	return CidadeDe( StageField[lpCurPlayer->OnStageField]->FieldCode );
}

// 0 by day .. 1 at night: it comes on with the dark, after the sunset (which darkens by 24)
static float CidNoite()
{
	float n = ( DarkLevel-30 )/80.0f;
	return n<0 ? 0 : n>1 ? 1 : n;
}

static void CidQuadro()
{
	int aqui = CidadeAqui();
	if ( aqui>=0 && aqui!=s_Cid ) { s_Cid = aqui; s_CidAr = 0; }
	float k = s_Dt*0.7f, alvo = aqui>=0 ? 1.0f : 0.0f;
	if ( s_CidAr<alvo ) { s_CidAr += k; if ( s_CidAr>alvo ) s_CidAr = alvo; }
	else { s_CidAr -= k; if ( s_CidAr<alvo ) s_CidAr = alvo; }

	float dia = 1.0f - CidNoite(), sol = s_Cur.Sun*1.15f;
	if ( sol>1 ) sol = 1;
	s_CidSol = s_CidAr*dia*sol;
	// the leaves stay under clouds and in fog; rain and snow take their place
	s_CidFolhas = s_CidAr*dia*( 1.0f - s_Cur.Rain )*( 1.0f - s_Cur.Snow )*( 1.0f - s_Cur.Lying );
	if ( s_CidFolhas<0 ) s_CidFolhas = 0;
	// the rainbow: comes out as the rain ends and lasts some three minutes
	if ( s_Cur.Rain>0.3f ) s_Molhado = 1;
	else { s_Molhado -= s_Dt/200.0f; if ( s_Molhado<0 ) s_Molhado = 0; }
	float seco = 1.0f - s_Cur.Rain*4.0f, forca = s_Molhado*2.5f;
	if ( seco<0 ) seco = 0;
	if ( forca>1 ) forca = 1;
	s_Arco = s_Cid>=0 && s_Cidades[s_Cid].bArco ? s_CidSol*seco*forca*( 1.0f - s_Cur.Snow ) : 0;
}

// the sky by day: its colours over the game's own sky, whose clouds still show; golden, then violet, at sunset
static void CidCeu( const PtWeatherScene *s )
{
	if ( s_Cid<0 || s_CidSol<0.004f ) return;
	const CidMagica &c = s_Cidades[s_Cid];
	static const float poente[3][3] = { { 1.00f, 0.56f, 0.28f }, { 0.78f, 0.42f, 0.62f }, { 0.30f, 0.24f, 0.62f } };
	float baixo = 1.0f - Smooth( 2, 24, ElevDeg( s_Sun.Dir ) ), cor[9];
	for ( int i=0; i<9; i++ ) cor[i] = c.Dia[i/3][i%3] + ( poente[i/3][i%3] - c.Dia[i/3][i%3] )*0.75f*baixo;
	float l = sqrtf( s_Sun.Dir[0]*s_Sun.Dir[0] + s_Sun.Dir[2]*s_Sun.Dir[2] ), arco[3] = { 0, 0, 0 };
	if ( l>1e-4f ) { arco[0] = -s_Sun.Dir[0]/l; arco[1] = -s_Sun.Dir[2]/l; }
	arco[2] = s_Arco;
	PtGfx_SkyDay( s, s_CidSol*( 1.0f - s_Cur.Overcast ), cor, arco );
}

// how much of the magic is on the world now: Sol and Sombra as multipliers
static void CidTinta( float sol[3], float sombra[3] )
{
	for ( int i=0; i<3; i++ ) sol[i] = sombra[i] = 1.0f;
	if ( s_Cid<0 ) return;
	const CidMagica &c = s_Cidades[s_Cid];
	for ( int i=0; i<3; i++ ) {
		sol[i] += ( c.Sol[i] - 1.0f )*s_CidSol;
		sombra[i] += ( c.Sombra[i] - 1.0f )*s_CidSol;
	}
}
