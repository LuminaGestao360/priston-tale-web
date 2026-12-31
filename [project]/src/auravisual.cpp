// auravisual.cpp - the auras seen in the game: who wears one on this map, and drawing the
// nearest of them (ptgfx\ptgfx_aura.cpp makes the shapes).
//
// The server decides (SrcServer\Aura.cpp, auras.md). The game asks "/auras_mapa" when the map
// changes and every 20 seconds, as for the titles (AutoHunt.cpp); the answer is "#PTAURA|-|"
// and a line "#PTAURA|name|aura|wings|wings level|aura level|bodas|spouse" per wearer (0: none of that one; bodas:
// SrcServer\Casamento.cpp, a couple near each other). The wings (SrcServer\Asas.cpp,
// asas.md) sit on the back: smCHAR::Draw tells where it is in this picture (PtAura_Body). The first questions may go unanswered: just after
// entering, the server does not have the character's name yet. So it asks again soon.

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "field.h"
#include "Mount.h"
#include "auravisual.h"
#include "Veteranos.h"

int PtBoss_Portrait = 0;		// character.cpp: while it draws the small picture of the target, always solid

#if defined(PT_WEB) && defined(PT_GFX_GL)
#include <emscripten.h>
#include "ptgfx\\ptgfx.h"

int PtAura_Setting = 2;

int SendChatMessageToServer( char *szChatMessage );				// netplay.cpp
extern void smRender_GetWeatherCamera( PtWeatherScene *s );		// smRend3d.cpp
extern int DispCharLimitMode;									// playmain.cpp: crowded, only the near ones are drawn

#define AURA_KINDS		8
#define AURA_ALMA		10			// the aura that evolves: 10..17 (ptgfx.h)
#define AURA_SHOP		18			// the collection's: 18..22
#define AURA_IS(k)		( ( (k)>=1 && (k)<=AURA_KINDS ) || ( (k)>=AURA_ALMA && (k)<AURA_ALMA+AURA_KINDS ) || ( (k)>=AURA_SHOP && (k)<AURA_SHOP+5 ) )
#define AURA_MAX		64			// wearers known on the map
#define AURA_DRAWN		12			// the nearest, at most
#define AURA_FULL		4			// of those, how many with everything (the others: light)
#define AURA_FAR		1000.0f		// world units: not drawn from there on
#define AURA_ASK_MS		20000
#define PTLOVE_NEAR		500.0f		// a couple this close has petals round both...
#define AURA_WAIT_MS	4000		// until the first answer, so often...
#define AURA_TRIES		15			// ...and so many times; then every AURA_ASK_MS like the rest

struct WEARER {
	char	Name[32];
	int		Kind;
	int		Wing;
	int		WingLevel, AuraLevel;	// strengthened, 0..PTWING_LEVELS
	int		Feathers;				// of the wing that evolves, 0..PTWING_FEATHERS
	int		Couple;					// 1..5: petals while the spouse is close
	int		Vip;					// 1..3: the VIP mark (SrcServer\Vip.cpp)
	char	Mate[32];
	float	Love;					// 0..1, that comes and goes softly
	int		Round;					// the answer it last came in
	float	Fade;					// 0..1, comes and goes softly
	float	Fold;					// 0..1, wings swept back
	float	Flap;					// seconds of beating so far (faster when folded), 0..100: PtAura::Flap
	// how the back lies against the way he faces, without the shake of every step (Steady)
	DWORD	dwHeld;					// 0: not known yet
	float	HeldSide[3], HeldSpine[3];
	// the ground round the feet, looked up again when he has walked a little
	int		HaveGround, GroundX, GroundY, GroundZ;
	float	Heights[PTAURA_GRID*PTAURA_GRID];
};
static WEARER	Wearer[AURA_MAX];
static int		nWearer = 0;
static int		Round = 0;
static DWORD	dwAsked = 0;
static int		Known = FALSE, Tries = 0;		// Known: the server has answered since he entered

// The player's own wings, for their bonus (sinInvenTory.cpp). An answer without his line takes them off, a
// moment later: his line comes right after the first one.
static int		MyWing = 0, MyWingLevel = 0, MyFeathers = 0;
static DWORD	dwMyWait = 0;

int PtAura_MyWings( int *lpLevel )
{
	*lpLevel = MyWing ? MyWingLevel : 0;
	return MyWing;
}

int PtAura_MyFeathers() { return MyFeathers; }

static int Level( const char *p ) { int n = p ? atoi( p+1 ) : 0; return n<0 ? 0 : n>PTWING_LEVELS ? PTWING_LEVELS : n; }

void PtAura_Line( const char *szLine )		// "#PTAURA|name|aura|wings|wings level|aura level|bodas|spouse|feathers|hidden"
{
	const char *p = szLine+8, *bar = strchr( p , '|' );
	char name[32];
	if ( !bar || bar==p || bar-p>=(int)sizeof(name) ) return;
	memcpy( name , p , bar-p ); name[bar-p] = 0;
	if ( name[0]=='-' && !name[1] ) { Known = TRUE; Round++; dwMyWait = GetCurrentTime() | 1; return; }
	int kind = atoi( bar+1 ), wing = 0;
	const char *bar2 = strchr( bar+1 , '|' );
	if ( bar2 ) wing = atoi( bar2+1 );				// a server from before the wings does not send it, nor the levels
	const char *bar3 = bar2 ? strchr( bar2+1 , '|' ) : NULL, *bar4 = bar3 ? strchr( bar3+1 , '|' ) : NULL;
	int wingLevel = Level( bar3 ), auraLevel = Level( bar4 );
	const char *bar5 = bar4 ? strchr( bar4+1 , '|' ) : NULL, *bar6 = bar5 ? strchr( bar5+1 , '|' ) : NULL;
	const char *bar7 = bar6 ? strchr( bar6+1 , '|' ) : NULL;		// an older server ends at the spouse
	char mate[32] = "";
	if ( bar6 ) lstrcpyn( mate , bar6+1 , bar7 && bar7-bar6<(int)sizeof(mate) ? (int)( bar7-bar6 ) : (int)sizeof(mate) );
	int feathers = bar7 ? atoi( bar7+1 ) : 0;
	const char *bar8 = bar7 ? strchr( bar7+1 , '|' ) : NULL;		// hidden: his own, that he does not want seen but still give their bonus
	if ( feathers<0 || feathers>PTWING_FEATHERS ) feathers = 0;
	int couple = mate[0] ? Level( bar5 ) : 0;
	const char *bar9 = bar8 ? strchr( bar8+1 , '|' ) : NULL;
	int vip = bar9 ? atoi( bar9+1 ) : 0;
	if ( vip<0 || vip>3 ) vip = 0;
	if ( !AURA_IS( kind ) ) kind = 0;
	if ( wing<0 || wing>PTWING_KINDS ) wing = 0;
	if ( lpCurPlayer && !lstrcmpi( lpCurPlayer->smCharInfo.szName , name ) ) { MyWing = wing; MyWingLevel = wingLevel; MyFeathers = feathers; dwMyWait = 0; }
	if ( bar8 && atoi( bar8+1 ) ) wing = 0;
	if ( !kind && !wing && !couple && !vip ) return;
	for ( int i=0; i<nWearer; i++ )
		if ( !lstrcmpi( Wearer[i].Name , name ) ) {
			Wearer[i].Couple = couple;
			Wearer[i].Vip = vip;
			lstrcpyn( Wearer[i].Mate , couple ? mate : "" , sizeof(Wearer[i].Mate) );
			if ( Wearer[i].Kind!=kind ) { Wearer[i].Kind = kind; Wearer[i].Fade = 0; }
			if ( Wearer[i].Wing!=wing ) { Wearer[i].Wing = wing; Wearer[i].Fold = 1; }		// the new ones open; the aura stays lit
			Wearer[i].WingLevel = wingLevel; Wearer[i].AuraLevel = auraLevel; Wearer[i].Feathers = feathers;
			Wearer[i].Round = Round;
			return;
		}
	if ( nWearer>=AURA_MAX ) return;
	WEARER *w = &Wearer[nWearer++];
	memset( w , 0 , sizeof(*w) );
	lstrcpy( w->Name , name );
	w->Kind = kind;
	w->Wing = wing;
	w->WingLevel = wingLevel; w->AuraLevel = auraLevel; w->Feathers = feathers;
	w->Couple = couple;
	w->Vip = vip;
	lstrcpyn( w->Mate , couple ? mate : "" , sizeof(w->Mate) );
	w->Round = Round;
}

static smCHAR *Named( const char *szName )		// the character on this screen, NULL: not here
{
	if ( !lstrcmpi( lpCurPlayer->smCharInfo.szName , szName ) ) return lpCurPlayer;
	for ( int k=0; k<OTHER_PLAYER_MAX; k++ )
		if ( chrOtherPlayer[k].Flag && chrOtherPlayer[k].smCharInfo.State==smCHAR_STATE_USER && !lstrcmpi( chrOtherPlayer[k].smCharInfo.szName , szName ) )
			return &chrOtherPlayer[k];
	return NULL;
}
static int Standing( smCHAR *c )		// drawn, and alive
{
	return c && c->DisplayFlag && c->Pattern && c->MotionInfo && c->PlayVanish<=0 && ( c==lpCurPlayer || c->FlagShow ) && c->MotionInfo->State!=CHRMOTION_STATE_DEAD;
}

// The page's preview: the player sees this aura on himself (nobody else does). 0: the server's again
static int		Preview = 0;
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AuraPreview( int kind )
{
	Preview = AURA_IS( kind ) ? kind : 0;
}
// The same for wings; the Guarda-roupa shows them so before the player has them
static int		WingPreview = 0;
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_WingPreview( int wing )
{
	WingPreview = wing>=1 && wing<=PTWING_KINDS ? wing : 0;
}

// How strengthened the ones being tried on are shown (0..PTWING_LEVELS)
static int		PreviewLevel = 0;
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_LookLevel( int level )
{
	PreviewLevel = level<0 ? 0 : level>PTWING_LEVELS ? PTWING_LEVELS : level;
}

// ---- where the backs are ----
struct BODY {
	smCHAR	*c;
	float	Back[3], Side[3], Spine[3], Behind[3];
	float	Light[3];				// falling on the character, as smRender lights its body
};
static BODY		Body[AURA_MAX];
static int		nBody = 0;

static WEARER	Self;				// the player while he tries something on (the previews)
static WEARER	Veteran[VETERANOS];	// the NPCs with wings (Veteranos.cpp)

// Who holds the wings on c, NULL: none; *wing: which ones
static WEARER *WearsWings( smCHAR *c, int *wing )
{
	if ( const VETERANO *v = Veterano_Of( c ) ) {
		WEARER *w = &Veteran[Veterano_Index( v )];
		*wing = w->Wing = v->Wing;
		w->WingLevel = v->WingLevel;
		w->Fade = 1;
		return v->Wing ? w : NULL;
	}
	if ( c==lpCurPlayer && ( Preview || WingPreview ) ) {
		*wing = WingPreview;
		for ( int i=0; i<nWearer && !*wing; i++ ) if ( !lstrcmpi( Wearer[i].Name , c->smCharInfo.szName ) ) *wing = Wearer[i].Wing;
		return *wing ? &Self : NULL;
	}
	for ( int i=0; i<nWearer; i++ )
		if ( Wearer[i].Wing && !lstrcmpi( Wearer[i].Name , c->smCharInfo.szName ) ) { *wing = Wearer[i].Wing; return &Wearer[i]; }
	return NULL;
}

// The light on a character: the engine's own for a body facing it half way, darker by night, and the lamps and fires near him
static void BodyLight( smCHAR *c, float *out )
{
	float l[3] = { 208.0f+smRender.Color_R, 208.0f+smRender.Color_G, 208.0f+smRender.Color_B };
	for ( int i=0; i<smRender.nRendLight; i++ ) {
		const smRENDLIGHT &q = smRender.smRendLight[i];
		float dx = (float)( q.x-c->pX )/fONE, dy = (float)( q.y-c->pY )/fONE-32, dz = (float)( q.z-c->pZ )/fONE, r = (float)q.Range/fONE;
		float p = r>0 ? 1 - ( dx*dx + dy*dy + dz*dz )/( r*r ) : 0;
		if ( p<=0 ) continue;
		l[0] += q.r*p; l[1] += q.g*p; l[2] += q.b*p;
	}
	for ( int i=0; i<3; i++ ) out[i] = l[i]<20 ? 20/255.0f : l[i]>255 ? 1 : l[i]/255;
}

static float AuraTime()			// seconds, small enough for a float
{
	return (float)( GetCurrentTime() % 3600000 )/1000.0f;
}

static int BonePos( smPAT3D *skel, const char *name, float *out )		// relative to the feet, x y z of the world
{
	smOBJ3D *o = skel->GetObjectFromName( (char *)name );
	if ( !o ) return FALSE;
	out[0] = (float)o->mWorld._41/fONE; out[1] = (float)o->mWorld._43/fONE; out[2] = (float)o->mWorld._42/fONE;
	return TRUE;
}

static float Phase( const char *name ) { return (float)( ( name[0]*7 + name[1]*13 )%50 ); }		// two of the same do not move as one

static float Unit( float *v )
{
	float l = sqrtf( v[0]*v[0] + v[1]*v[1] + v[2]*v[2] );
	if ( l>1e-4f ) { v[0] /= l; v[1] /= l; v[2] /= l; }
	return l;
}

// Turned about the vertical: into the way the character faces (dir -1) and back (dir 1)
static void Yaw( const float *v, int angle, int dir, float *out )
{
	float a = ( angle & ANGCLIP )*6.2831853f/ANGLE_360, s = sinf( a )*dir, k = cosf( a ), x = v[0], z = v[2];
	out[0] = x*k + z*s; out[1] = v[1]; out[2] = z*k - x*s;
}

// The shoulders swing with the arms at every step, and wings hung on them as they are shook from side to side. What
// they follow is the body without that: its slow part walking, running and in the saddle, nearly all of it otherwise.
static void Steady( WEARER *w, smCHAR *c, float *side, float *spine )
{
	DWORD now = GetCurrentTime();
	float s[3], p[3], dt = ( now-w->dwHeld )/1000.0f;
	Yaw( side, c->Angle.y, -1, s );
	Yaw( spine, c->Angle.y, -1, p );
	if ( !w->dwHeld || now-w->dwHeld>400 ) { memcpy( w->HeldSide, s, sizeof(s) ); memcpy( w->HeldSpine, p, sizeof(p) ); }
	else {
		int state = c->MotionInfo ? c->MotionInfo->State : 0;
		int stride = state==CHRMOTION_STATE_RUN || state==CHRMOTION_STATE_WALK;
		float k = 1-expf( -dt/( stride ? 0.28f : 0.07f ) );
		for ( int i=0; i<3; i++ ) { w->HeldSide[i] += ( s[i]-w->HeldSide[i] )*k; w->HeldSpine[i] += ( p[i]-w->HeldSpine[i] )*k; }
	}
	w->dwHeld = now | 1;
	Yaw( w->HeldSide, c->Angle.y, 1, side );
	Yaw( w->HeldSpine, c->Angle.y, 1, spine );
}

// From smCHAR::Draw, right after the body: its bones are posed for this picture (also in the saddle)
void PtAura_Body( smCHAR *c, smPAT3D *skel )
{
	if ( PtAura_Setting<=0 || ( !nWearer && !WingPreview && !Veterano_Of( c ) ) || !skel || nBody>=AURA_MAX ) return;
	int wing;
	WEARER *w = WearsWings( c, &wing );
	if ( !w ) return;
	float hip[3], neck[3], l[3], r[3];
	if ( !BonePos( skel, "Bip01 Pelvis", hip ) || !BonePos( skel, "Bip01 Neck", neck ) ||
		!BonePos( skel, "Bip01 L UpperArm", l ) || !BonePos( skel, "Bip01 R UpperArm", r ) ) return;
	BODY *b = &Body[nBody];
	for ( int i=0; i<3; i++ ) { b->Spine[i] = neck[i]-hip[i]; b->Side[i] = r[i]-l[i]; }
	float len = Unit( b->Spine );
	if ( len<4 || len>80 || Unit( b->Side )<1 ) return;			// not a body standing in front of us
	Steady( w, c, b->Side, b->Spine );
	if ( Unit( b->Spine )<0.1f || Unit( b->Side )<0.1f ) { w->dwHeld = 0; return; }
	float d = b->Side[0]*b->Spine[0] + b->Side[1]*b->Spine[1] + b->Side[2]*b->Spine[2];
	for ( int i=0; i<3; i++ ) b->Side[i] -= b->Spine[i]*d;
	if ( Unit( b->Side )<0.1f ) return;
	// out of the back: x to the right, y up, z ahead in this world
	b->Behind[0] = b->Side[2]*b->Spine[1] - b->Side[1]*b->Spine[2];
	b->Behind[1] = b->Side[0]*b->Spine[2] - b->Side[2]*b->Spine[0];
	b->Behind[2] = b->Side[1]*b->Spine[0] - b->Side[0]*b->Spine[1];
	for ( int i=0; i<3; i++ ) b->Back[i] = hip[i] + ( neck[i]-hip[i] )*0.78f;
	b->c = c;
	BodyLight( c, b->Light );
	nBody++;

	// their shadow, with the body's
	float dx = (float)( c->pX-lpCurPlayer->pX )/fONE, dz = (float)( c->pZ-lpCurPlayer->pZ )/fONE;
	if ( dx*dx + dz*dz>500*500 ) return;
	PtAura a; PtWeatherScene s;
	memset( &a, 0, sizeof(a) ); memset( &s, 0, sizeof(s) );
	smRender_GetWeatherCamera( &s );
	s.Time = AuraTime();
	a.Wing = wing; a.Fold = w->Fold; a.Flap = w->Flap; a.Scale = a.Wide = a.Alpha = 1;
	a.Pos[0] = (double)c->pX/fONE; a.Pos[1] = (double)c->pY/fONE; a.Pos[2] = (double)c->pZ/fONE;
	a.Phase = Phase( c->smCharInfo.szName );
	memcpy( a.Back, b->Back, sizeof(a.Back) ); memcpy( a.Side, b->Side, sizeof(a.Side) );
	memcpy( a.Spine, b->Spine, sizeof(a.Spine) ); memcpy( a.Behind, b->Behind, sizeof(a.Behind) );
	PtGfx_WingShadow( &s, &a );
}

void PtAura_Frame()
{
	static int lastField = -2;
	if ( !lpCurPlayer || GameMode!=2 ) { lastField = -2; nWearer = 0; Known = FALSE; Tries = 0; MyWing = 0; MyFeathers = 0; dwMyWait = 0; return; }
	DWORD now = GetCurrentTime();
	if ( dwMyWait && now-dwMyWait>2000 ) { MyWing = 0; MyFeathers = 0; dwMyWait = 0; }
	// with the drawing switched off he still asks: his wings' bonus goes on
	if ( PtAura_Setting<=0 ) nWearer = 0;
	DWORD wait = !Known && Tries<AURA_TRIES ? AURA_WAIT_MS : AURA_ASK_MS;
	if ( lpCurPlayer->OnStageField==lastField && now-dwAsked<wait ) return;
	if ( !Known ) Tries++;
	char szBuff[32] = "/auras_mapa";
	lastField = lpCurPlayer->OnStageField;
	dwAsked = now;
	SendChatMessageToServer( szBuff );
}

// Heights of the ground round (x, y, z), relative to y; where it is much higher or lower (a wall, a
// roof overhead, a ledge) the drawing goes on flat
static void LookGround( float *out, smSTAGE3D *g0, smSTAGE3D *g1, int x, int y, int z, float half )
{
	const int G = PTAURA_GRID;
	for ( int iz=0; iz<G; iz++ )
		for ( int ix=0; ix<G; ix++ ) {
			int px = x + (int)( ( ix*2.0f/(G-1) - 1 )*half*fONE ), pz = z + (int)( ( iz*2.0f/(G-1) - 1 )*half*fONE );
			float best = 0, d = half>60 ? half*0.4f : 16;
			for ( int k=0; k<2; k++ ) {
				smSTAGE3D *g = k ? g1 : g0;
				if ( !g ) continue;
				float h = (float)( g->GetHeight( px, pz ) - y )/fONE;
				if ( fabsf( h )<d ) { d = fabsf( h ); best = h; }
			}
			out[iz*G + ix] = best;
		}
}

// ---------- the bosses of a whole map (Chefes_Grand in SrcServer/Chefes.cpp) ----------
#define BOSS_DRAWN	2

static int BossesHere( smCHAR **out )
{
	int n = 0;
	for ( int k=0; k<OTHER_PLAYER_MAX && n<BOSS_DRAWN; k++ ) {
		smCHAR *c = &chrOtherPlayer[k];
		if ( !c->Flag || c->smCharInfo.State!=smCHAR_STATE_ENEMY || !rsIS_WORLD_BOSS( c->smCharInfo ) || !Standing( c ) ) continue;
		float dx = (float)( c->pX-lpCurPlayer->pX )/fONE, dz = (float)( c->pZ-lpCurPlayer->pZ )/fONE;
		if ( dx*dx + dz*dz<AURA_FAR*AURA_FAR ) out[n++] = c;
	}
	return n;
}

// The ground burnt and cracked under it, mist round its feet and embers rising
static void BossAura( PtAura *a, smCHAR *c, smSTAGE3D *g0, smSTAGE3D *g1 )
{
	float tall = (float)c->PatHeight/fONE*( c->smCharInfo.wPlayClass[1] ? (float)c->smCharInfo.wPlayClass[1]/fONE : 1 );
	float half = tall*0.5f;
	if ( half<60 ) half = 60;
	if ( half>120 ) half = 120;
	float dx = (float)( c->pX-lpCurPlayer->pX )/fONE, dz = (float)( c->pZ-lpCurPlayer->pZ )/fONE, d = sqrtf( dx*dx + dz*dz );
	memset( a, 0, sizeof(*a) );
	a->Kind = PTAURA_BOSS;
	a->Class = c->smCharInfo.dwTemp[9]&0xFF;
	a->Pos[0] = (double)c->pX/fONE; a->Pos[1] = (double)c->pY/fONE; a->Pos[2] = (double)c->pZ/fONE;
	a->Scale = half/PTAURA_GROUND;
	a->Wide = 1;
	a->Height = tall>260 ? 260 : tall;
	a->Alpha = d>AURA_FAR*0.75f ? ( AURA_FAR-d )/( AURA_FAR*0.25f ) : 1;
	a->bLight = PtAura_Setting==1;
	LookGround( a->Heights, g0, g1, c->pX, c->pY, c->pZ, half );
}

static DWORD	dwQuake = 0;
static float	QuakePower = 0;

void PtBoss_Quake( smCHAR *c, int power )
{
	if ( !lpCurPlayer || c->smCharInfo.State!=smCHAR_STATE_ENEMY || !rsIS_WORLD_BOSS( c->smCharInfo ) ) return;
	float dx = (float)( c->pX-lpCurPlayer->pX )/fONE, dz = (float)( c->pZ-lpCurPlayer->pZ )/fONE, k = 1 - sqrtf( dx*dx + dz*dz )/700;
	DWORD now = GetCurrentTime();
	if ( k<=0 || ( now-dwQuake<600 && power*k<=QuakePower ) ) return;		// one at a time, unless a stronger one comes
	dwQuake = now; QuakePower = power*k;
}

// Between the camera and the player such a body would hide the whole fight, more so on a phone
int PtBoss_Glass( smCHAR *c, int step )
{
	extern int smCHAR_CameraX, smCHAR_CameraY, smCHAR_CameraZ;		// character.cpp
	static struct { DWORD serial, dwLast; float glass; } seen[BOSS_DRAWN];
	static int next = 0;
	if ( PtBoss_Portrait || !lpCurPlayer || c->smCharInfo.State!=smCHAR_STATE_ENEMY || !rsIS_WORLD_BOSS( c->smCharInfo ) ) return 0;
	int i = 0;
	while ( i<BOSS_DRAWN && seen[i].serial!=c->dwObjectSerial ) i++;
	if ( !step ) return i<BOSS_DRAWN ? -(int)( 150*seen[i].glass ) : 0;
	float tall = (float)c->PatHeight/fONE*( c->smCharInfo.wPlayClass[1] ? (float)c->smCharInfo.wPlayClass[1]/fONE : 1 ), round = tall*0.75f;		// the wings too
	float px = (float)( lpCurPlayer->pX-smCHAR_CameraX )/fONE, pz = (float)( lpCurPlayer->pZ-smCHAR_CameraZ )/fONE;
	float bx = (float)( c->pX-smCHAR_CameraX )/fONE, bz = (float)( c->pZ-smCHAR_CameraZ )/fONE;
	float l = px*px + pz*pz, t = l>1 ? ( bx*px + bz*pz )/l : 0;
	float want = bx*bx + bz*bz<round*round ? 1.0f : 0;				// the camera is inside it
	if ( t>0 && t<1.3f ) {
		float ax = bx-px*t, az = bz-pz*t;
		float eye = ( smCHAR_CameraY + ( lpCurPlayer->pY+30*fONE-smCHAR_CameraY )*t - c->pY )/fONE;		// how high the look passes there
		if ( ax*ax + az*az<round*round && eye<tall && want<1 ) want = t<0.97f ? 1.0f : 0.4f;		// beside or just behind him only the wings are in the way
	}
	DWORD now = GetCurrentTime();
	if ( i==BOSS_DRAWN ) { i = next; next = ( next+1 )%BOSS_DRAWN; seen[i].serial = c->dwObjectSerial; seen[i].glass = 0; seen[i].dwLast = now; }
	float turn = ( now-seen[i].dwLast )/300.0f;
	seen[i].dwLast = now;
	if ( seen[i].glass<want ) { seen[i].glass += turn; if ( seen[i].glass>want ) seen[i].glass = want; }
	else { seen[i].glass -= turn; if ( seen[i].glass<want ) seen[i].glass = want; }
	return -(int)( 150*seen[i].glass );
}

// Added to the picture only: the camera's own angles stay as the player left them
void PtBoss_Shake( int *turn, int *tilt )
{
	extern int WaveCameraMode;				// the game's own setting for a camera that shakes
	float t = ( GetCurrentTime()-dwQuake )/1000.0f;
	if ( !WaveCameraMode || QuakePower<=0 || t>=0.6f ) return;
	float k = QuakePower*( 1 - t/0.6f )*( 1 - t/0.6f );
	*tilt += (int)( k*sinf( t*62 ) );
	*turn += (int)( k*0.5f*sinf( t*47 + 1 ) );
}

void PtAura_Draw( smSTAGE3D *ground0, smSTAGE3D *ground1 )
{
	static DWORD dwLast = 0;
	DWORD now = GetCurrentTime();
	float dt = ( now-dwLast )/1000.0f;
	dwLast = now;
	if ( dt>0.1f ) dt = 0.1f;
	int bodies = nBody;
	nBody = 0;							// for the next picture
	smCHAR *veteran[VETERANOS] = { NULL };
	int veterans = 0;
	for ( int k=0; k<bodies; k++ )
		if ( const VETERANO *v = Veterano_Of( Body[k].c ) ) { veteran[Veterano_Index( v )] = Body[k].c; veterans = VETERANOS; }
	smCHAR *boss[BOSS_DRAWN];
	int bosses = lpCurPlayer && PtAura_Setting>0 ? BossesHere( boss ) : 0;
	if ( !lpCurPlayer || PtAura_Setting<=0 || ( !nWearer && !Preview && !WingPreview && !veterans && !bosses ) ) return;

	// who is here and seen, nearest first
	struct SEEN { WEARER *w; smCHAR *c; float d; } seen[AURA_DRAWN];
	int n = 0;
	WEARER *mine = NULL;
	for ( int i=-veterans; i<nWearer; i++ ) {		// below 0: the veterans
		WEARER *w = i<0 ? &Veteran[-1-i] : &Wearer[i];
		int gone = i>=0 && w->Round!=Round;			// not in the last answer: fades out, then forgotten
		w->Fade += gone ? -dt : dt;
		if ( w->Fade>1 ) w->Fade = 1;
		if ( w->Fade<=0 && gone ) { *w = Wearer[--nWearer]; i--; continue; }

		smCHAR *c = i<0 ? veteran[-1-i] : Named( w->Name );
		if ( !Standing( c ) ) continue;			// also one with no news for long: not drawn (smCHAR::Draw)
		float dx = (float)( c->pX-lpCurPlayer->pX )/fONE, dz = (float)( c->pZ-lpCurPlayer->pZ )/fONE;
		float d = sqrtf( dx*dx + dz*dz );
		if ( d>=AURA_FAR || ( DispCharLimitMode && d>=640 ) ) continue;
		if ( ( Preview || WingPreview ) && c==lpCurPlayer ) { mine = w; continue; }
		int at = n<AURA_DRAWN ? n++ : AURA_DRAWN;
		while ( at>0 && seen[at-1].d>d ) { if ( at<AURA_DRAWN ) seen[at] = seen[at-1]; at--; }
		if ( at<AURA_DRAWN ) { seen[at].w = w; seen[at].c = c; seen[at].d = d; }
	}
	if ( Preview || WingPreview ) {
		Self.Kind = Preview ? Preview : mine ? mine->Kind : 0;
		Self.Wing = WingPreview ? WingPreview : mine ? mine->Wing : 0;
		Self.WingLevel = WingPreview ? PreviewLevel : mine ? mine->WingLevel : 0;
		Self.AuraLevel = Preview ? PreviewLevel : mine ? mine->AuraLevel : 0;
		Self.Feathers = MyFeathers;
		Self.Fade = 1;
		Self.Couple = mine ? mine->Couple : 0;
		Self.Vip = mine ? mine->Vip : 0;
		lstrcpyn( Self.Mate , mine ? mine->Mate : "" , sizeof(Self.Mate) );
		lstrcpyn( Self.Name , lpCurPlayer->smCharInfo.szName , sizeof(Self.Name) );
		if ( n<AURA_DRAWN ) n++;
		for ( int i=n-1; i>0; i-- ) seen[i] = seen[i-1];
		seen[0].w = &Self; seen[0].c = lpCurPlayer; seen[0].d = 0;
	}
	if ( !n && !bosses ) return;

	static PtAura auras[AURA_DRAWN+BOSS_DRAWN];
	for ( int i=0; i<n; i++ ) {
		WEARER *w = seen[i].w; smCHAR *c = seen[i].c; PtAura *a = &auras[i];
		int lift = Mount_Lift( c );
		int riding = ( c==lpCurPlayer ) ? Mount_Riding()>=0 : c->MountIdx>0;
		a->Kind = w->Kind;
		a->Wing = 0;
		if ( w->Wing )
			for ( int k=0; k<bodies; k++ ) if ( Body[k].c==c ) {
				memcpy( a->Back, Body[k].Back, sizeof(a->Back) );
				memcpy( a->Side, Body[k].Side, sizeof(a->Side) );
				memcpy( a->Spine, Body[k].Spine, sizeof(a->Spine) );
				memcpy( a->Behind, Body[k].Behind, sizeof(a->Behind) );
				memcpy( a->Light, Body[k].Light, sizeof(a->Light) );
				a->Wing = w->Wing;
				break;
			}
		int state = c->MotionInfo->State;
		float fold = state==CHRMOTION_STATE_RUN ? 1.0f : state==CHRMOTION_STATE_WALK ? 0.4f : 0.0f;
		w->Fold += ( fold-w->Fold )*( dt*6<1 ? dt*6 : 1 );
		w->Flap = fmodf( w->Flap + dt*( 1 + 0.9f*w->Fold ), 100.0f );
		a->Fold = w->Fold;
		a->Flap = w->Flap;
		a->Class = (int)c->smCharInfo.JOB_CODE;
		a->Pos[0] = (double)c->pX/fONE; a->Pos[1] = (double)c->pY/fONE; a->Pos[2] = (double)c->pZ/fONE;
		a->Scale = 1;
		a->Wide = riding ? 1.45f : 1;				// round the mount too
		float h = (float)c->PatHeight/fONE;
		a->Height = ( h<44 ? 44 : h>70 ? 70 : h ) + (float)lift/fONE;
		a->Alpha = w->Fade*( seen[i].d>AURA_FAR*0.75f ? ( AURA_FAR-seen[i].d )/( AURA_FAR*0.25f ) : 1 );
		a->bLight = PtAura_Setting==1 || i>=AURA_FULL;
		a->Phase = Phase( c->smCharInfo.szName );
		a->WingLevel = w->WingLevel; a->AuraLevel = w->AuraLevel;
		a->Feathers = w->Feathers;
		// married: the petals while the other one is close, and one thread of light for the two
		smCHAR *m = w->Couple && w->Mate[0] ? Named( w->Mate ) : NULL;
		float far_ = 1e9f;
		if ( m!=c && Standing( m ) ) {
			a->Mate[0] = (float)( m->pX-c->pX )/fONE; a->Mate[1] = (float)( m->pY-c->pY )/fONE; a->Mate[2] = (float)( m->pZ-c->pZ )/fONE;
			far_ = sqrtf( a->Mate[0]*a->Mate[0] + a->Mate[1]*a->Mate[1] + a->Mate[2]*a->Mate[2] );
		}
		w->Love += far_<PTLOVE_NEAR ? dt : -dt;
		if ( w->Love>1 ) w->Love = 1;
		if ( w->Love<0 ) w->Love = 0;
		a->Couple = w->Couple; a->Love = w->Love;
		a->Vip = w->Vip;
		a->bThread = far_<PTLOVE_THREAD && lstrcmpi( w->Name , w->Mate )<0;
		if ( a->Kind && ( !w->HaveGround || abs( c->pX-w->GroundX )>3*fONE || abs( c->pZ-w->GroundZ )>3*fONE || abs( c->pY-w->GroundY )>2*fONE ) ) {
			LookGround( w->Heights, ground0, ground1, c->pX, c->pY, c->pZ, PTAURA_GROUND*a->Wide );
			w->HaveGround = TRUE; w->GroundX = c->pX; w->GroundY = c->pY; w->GroundZ = c->pZ;
		}
		memcpy( a->Heights, w->Heights, sizeof(a->Heights) );
	}
	for ( int i=0; i<bosses; i++ ) BossAura( &auras[n+i], boss[i], ground0, ground1 );

	PtWeatherScene s;
	memset( &s, 0, sizeof(s) );
	smRender_GetWeatherCamera( &s );
	s.Time = AuraTime();
	PtGfx_AuraDraw( &s, auras, n+bosses );
}

void PtAura_DrawTest( smSTAGE3D *ground )
{
	static int on = -1;
	if ( on<0 ) on = EM_ASM_INT({ return /[?&]auratest/.test( location.search ) ? 1 : 0; });
	if ( !on || !ground ) return;
	PtWeatherScene s;
	memset( &s, 0, sizeof(s) );
	smRender_GetWeatherCamera( &s );
	s.Time = AuraTime();
	float fx = s.Rot[2], fz = s.Rot[8], l = sqrtf( fx*fx + fz*fz );
	if ( l<1e-3f ) return;
	fx /= l; fz /= l;
	static PtAura auras[AURA_KINDS];
	for ( int i=0; i<AURA_KINDS; i++ ) {
		PtAura *a = &auras[i];
		memset( a, 0, sizeof(*a) );
		float ahead = 260, side = ( i - 3.5f )*66.0f;
		a->Kind = i+1; a->Class = 6; a->Scale = 1; a->Wide = 1; a->Height = 50; a->Alpha = 1;
		a->bLight = EM_ASM_INT({ return /auratest=light/.test( location.search ) ? 1 : 0; });
		a->Pos[0] = s.Cam[0] + fx*ahead + s.Rot[0]*side;
		a->Pos[2] = s.Cam[2] + fz*ahead + s.Rot[6]*side;
		int x = (int)( a->Pos[0]*fONE ), z = (int)( a->Pos[2]*fONE ), y = ground->GetHeight( x, z );
		a->Pos[1] = y>-200*fONE ? (double)y/fONE : s.Cam[1] - 60;
		LookGround( a->Heights, ground, NULL, x, (int)( a->Pos[1]*fONE ), z, PTAURA_GROUND );
	}
	PtGfx_AuraDraw( &s, auras, AURA_KINDS );
}

#else
int PtAura_Setting = 0;
int PtAura_MyWings( int *lpLevel ) { *lpLevel = 0; return 0; }
int PtAura_MyFeathers() { return 0; }
void PtAura_Line( const char * ) {}
void PtAura_Frame() {}
void PtAura_Draw( smSTAGE3D *, smSTAGE3D * ) {}
void PtAura_Body( smCHAR *, smPAT3D * ) {}
void PtAura_DrawTest( smSTAGE3D * ) {}
void PtBoss_Quake( smCHAR *, int ) {}
void PtBoss_Shake( int *, int * ) {}
int PtBoss_Glass( smCHAR *, int ) { return 0; }
#endif
