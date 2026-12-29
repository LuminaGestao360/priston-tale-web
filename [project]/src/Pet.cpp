// Pet.cpp - the companions ("Pets", pets.md): who has one on this map, and drawing it beside its owner.
//
// The server decides (SrcServer\Pets.cpp). The game asks "/pets_mapa" when the map changes and every 20 seconds, as
// for the auras (auravisual.cpp); the answer is "#PTPET|-|" and a line "#PTPET|player|kind|level;stage;star;hearts;hungry|name" for each.
// Nothing about them is on the server but that: each game walks them by itself, behind the owner it sees. Nobody
// can hurt them. When the owner strikes, they strike with him: what a pet adds is in his own blow (SrcServer\Forca.cpp).
//
// How they move (pets.md, "O movimento"): each has a speed that builds up and dies away, never a jump from place to
// place; it turns, leans into the curve, and passes softly from one clip to the next. While its owner fights it runs
// to his monster, strikes and backs off, again and again: a picture only, the damage is the owner's.
//
// What falls to the ground: it runs there, picks it up for its owner and comes back (the part "fetching"). It asks the
// server for the item exactly as his own click does (playmain.cpp), so the rules of the bag, the gold and the party are
// the same. How far it goes grows with its phase; what it may touch is his choice ("/pet_pega", LOOT_ in sinPetBonus.h).
// The character has a choice of his own, and what of it falls at his feet he picks up without a click (HandsTick).
//
// It talks (the part "talking"): one balloon at a time, over its head, on this screen only.
//
// The bodies are the monsters' own, in copies of ours (a monster's skeleton is shared by all of its kind on the map),
// and the little dragons of the old beginner's guide. They are drawn from smCHAR::Draw, so the map's light and the
// shadows on the ground are the owner's.

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <vector>
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "field.h"
#include "fileread.h"
#include "drawsub.h"
#include "Mount.h"
#include "Pet.h"
#include "AutoHunt.h"
#include "modelload.h"
#include "sinbaram\\sinLinkHeader.h"
#include "sinbaram\\sinPetBonus.h"

#ifdef PT_WEB
#include <emscripten.h>
#include "hobaram\\holinkheader.h"
#include "hobaram\\HoNewParticleLinkHeader.h"

int sinCostumeBonus_Here();										// sinInvenTory.cpp: FALSE in the Torneio
short sinGetLife();												// sinSubMain.cpp
void sinSetLife( short Life );
int SendChatMessageToServer( char *szChatMessage );				// netplay.cpp
int SendLowLevelPetDamage( smCHAR *lpChar , int petType );
int PtWeb_BagRoom( DWORD dwCode );								// AutoHunt.cpp
int sinMoneyLimit();											// sinInvenTory.cpp
extern int DispCharLimitMode;									// playmain.cpp: crowded, only the near ones are drawn
extern HFONT hFont;
extern int any;												// Winmain.cpp: to which side the camera of the game looks
extern int smCHAR_CameraAngX, smCHAR_CameraAngY, smCHAR_CameraAngZ;

extern "C" void PtFs_ProbeBegin();								// web\ptwin\src\ptwin_fs.cpp
extern "C" int PtFs_ProbeEnd();

#define PET_MAX			64			// known on the map
#define PET_DRAWN		12			// in one picture, at most...
#define PET_DRAWN_TOWN	8			// ...and in a town, where everybody meets
#define PET_DRAWN_PHONE	4
#define PET_ASK_MS		20000
#define PET_WAIT_MS		4000		// until the first answer, so often...
#define PET_TRIES		15			// ...and so many times; then every PET_ASK_MS like the rest
#define PET_NEAR		24.0f		// world units: from him to its side
#define PET_CHASE		430.0f		// it goes after his monster no farther from him than this
#define PET_LOST		520.0f		// farther than this, it is simply there again
#define PET_REACH		260.0f		// it goes for an item no farther from him than this; more with each phase, an awakened one twice
#define PET_TRIES		5			// how many times it is asked for
#define HANDS_REACH		170			// he picks up by himself what is this near

// Clips: from the monster's own table (szModel is its .ini), or written here (dragons: x160 later)
struct PET_INFO {
	const char	*szModel;
	float		Tall;				// world units, as read; the size it is seen at comes from Body(). A person is about 60
	float		Fly;				// how high over the ground it hovers
	const char	*szTrail;			// behind it when it has awakened (level 30); an Ultimate's, always
};
#define MON( m )	"char\\monster\\" m ".ini"
static const PET_INFO PetInfo[PET_KINDS+1] = {
	{ "", 0, 0, "" },
	{ "Effect\\LowLevelPet\\Pet_terry", 26, 26, "MontariaCavalo" },
	{ "Effect\\LowLevelPet\\Pet_nepsys", 26, 26, "MontariaTartaruga" },
	{ "Effect\\LowLevelPet\\Pet_io", 26, 26, "MontariaCoelho" },
	{ "Effect\\LowLevelPet\\Pet_mute", 26, 26, "MontariaHopy" },
	{ MON( "hopy\\hopy" ), 28, 0, "MontariaHopy" },
	{ MON( "hopy\\mopy" ), 28, 0, "MontariaCoelho" },
	{ MON( "Monmushroom\\Monmushroom" ), 28, 0, "MontariaTartaruga" },
	{ MON( "Monrebi\\Monrebi" ), 28, 0, "MontariaCoelho" },
	{ MON( "esnail\\esnail" ), 36, 0, "MontariaTartaruga" },
	{ MON( "Kakoa\\Kakoa" ), 32, 0, "MontariaCoelho" },
	{ MON( "mimic\\mimic" ), 28, 0, "MontariaCavalo" },
	{ MON( "Chimera\\kimera_A" ), 32, 0, "MontariaRena" },
	{ MON( "hellhound\\Bonehound" ), 30, 0, "MontariaTigre" },
	{ MON( "iceserpent\\iceserpent" ), 38, 0, "MontariaGelo" },
	{ MON( "Korpion\\Korpion" ), 34, 0, "MontariaMtt" },
	{ MON( "QuartzBat\\QuartzBat" ), 42, 0, "MontariaMtt" },
	{ MON( "sabertooth\\sabertooth" ), 26, 0, "MontariaTigre" },
	{ MON( "G_Wolverin\\Wolverin_A" ), 34, 0, "MontariaCavalo" },
	{ MON( "MapleFairy\\MapleFairy" ), 62, 0, "MontariaCavalo" },
	{ MON( "Wolverin\\Wolverin_A" ), 36, 0, "MontariaRena" },
	{ MON( "FlameMaiden\\FlameMaiden" ), 44, 0, "MontariaMoto" },
	{ MON( "lordhopy\\lordhopy" ), 42, 0, "MontariaDragao" },
	{ MON( "Bguardian\\Bguardian" ), 46, 0, "MontariaMtt" },
	{ MON( "Kelvezu\\Kelvezu" ), 38, 0, "MontariaMoto" },
	{ MON( "Midranda\\Midranda" ), 46, 0, "MontariaDragao" },
	{ MON( "Aragonian\\Aragonian" ), 44, 0, "MontariaMtt" },
	{ MON( "Samsara\\Samsara" ), 44, 0, "MontariaDragao" },
	{ MON( "eragon\\eragon" ), 46, 0, "MontariaMoto" },
	{ MON( "ArmBeetle\\ArmBeetle" ), 30, 0, "MontariaCoelho" },
	{ MON( "MonminiG\\MonminiG-a1" ), 36, 0, "MontariaHopy" },
	{ MON( "Mondirebee\\mondirebee" ), 58, 0, "MontariaCavalo" },
	{ MON( "doral\\doral" ), 30, 0, "MontariaTartaruga" },
	{ MON( "turtlecannon\\turtlecannon" ), 32, 0, "MontariaTartaruga" },
	{ MON( "Tarantulika\\tarantulika" ), 28, 0, "MontariaGelo" },
	{ MON( "Deadhopy\\deadhopy" ), 32, 0, "MontariaHopy" },
	{ MON( "devilbird\\devilbird" ), 42, 0, "MontariaGelo" },
	{ MON( "Mystic\\Mystic" ), 42, 0, "MontariaGelo" },
	{ MON( "MonKingspider\\ks" ), 34, 0, "MontariaMoto" },
	{ MON( "Amonk\\Amonk" ), 32, 0, "MontariaMtt" },
	{ MON( "QuartzSaurus\\QuartzSaurus" ), 28, 0, "MontariaMtt" },
	{ MON( "Roblanko\\Roblanko" ), 36, 0, "MontariaGelo" },
	{ MON( "CrystalWrath\\CrystalWrath" ), 46, 0, "MontariaMtt" },
	{ MON( "Amesyst\\Amesyst" ), 28, 0, "MontariaMtt" },
	{ MON( "Nihil\\Nihil" ), 46, 0, "MontariaGelo" },
	{ MON( "Monfury\\MonFury" ), 44, 0, "MontariaMoto" },
	{ MON( "Najan\\Najan" ), 34, 0, "MontariaRena" },
	{ MON( "Deius\\Deius" ), 46, 0, "MontariaGelo" },
	{ MON( "Draxos\\Draxos" ), 46, 0, "MontariaMoto" },
	{ MON( "Yagditha\\Yagditha" ), 46, 0, "MontariaTartaruga" },
	{ MON( "stingray\\stingray" ), 24, 0, "MontariaTartaruga" },
	{ MON( "KingBat\\KingBat" ), 50, 0, "MontariaDragao" },
	{ MON( "hopyking\\hopyking" ), 32, 0, "MontariaHopy" },
	{ MON( "chaoscara\\chaoscara" ), 46, 0, "MontariaRena" },
	{ MON( "strider\\strider" ), 50, 0, "MontariaTartaruga" },
	{ MON( "Igniculus\\Igniculus" ), 30, 0, "MontariaMoto" },
	{ MON( "Perma\\Perma" ), 34, 0, "MontariaMtt" },
};

enum { CLIP_STAND, CLIP_MOVE, CLIP_RUN, CLIP_STRIKE, CLIPS };

struct PET_RES {
	int			Loaded;				// 0 not tried, 1 ok, -1 failed
	smPAT3D		*Bone, *Mesh;		// Bone may be the mesh itself
	_MODELGROUP	Parts;				// of the mesh, the ones to draw (0: all)
	int			Start[CLIPS], End[CLIPS];		// x160
	int			Scale;				// grown up: fONE is the model's own size
	float		High, Wide;			// its height, and from the middle to the tip: world units, grown up
	float		Stride[CLIPS];		// ground a foot covers in one frame, world units, grown up (0: no feet on it)
	int			Jump[CLIPS];		// its end does not meet its beginning
	int			Asked;				// somebody has one: to be loaded
};
static PET_RES	PetRes[PET_KINDS+1];

struct PET {
	char	Owner[32], Name[16];
	sPETNOW	Now;
	int		Round;					// the answer it last came in
	int		Kind;					// the one drawn: the last one, until the new one's model is here
	int		Here;					// it has a place in the world
	float	x, y, z;				// world units
	float	vx, vz;					// its speed, units a second
	float	ox, oz, ovx, ovz;		// its owner, and his speed
	float	Head;					// where he faces, slowly: a quick turn of his does not swing it around
	float	Turn, Bank, Pitch;		// radians: where it faces, how much it leans
	float	Grown;					// how many times its table size it is drawn at now: it changes softly
	int		Moving, Clip, Frame;
	float	Rate;					// frames a second
	float	Pop;					// 0..1, a new one grows out of the light
	DWORD	dwLast;					// last drawn
	// standing about
	DWORD	dwStill, dwStroll;		// since when he stands; when it will move next
	float	StrollX, StrollZ, Look;
	// fighting
	smCHAR	*Foe; DWORD dwFoe, dwFight;
	int		Act, Hit;				// ACT_
	DWORD	dwAct;
	float	Side;					// which way round the monster
	float	Flank;					// at which side of its owner it walks: 1 right, -1 left
	// the pose last drawn, and the one it is passing from
	std::vector<smFMATRIX> Last, From;
	float	Blend;
	int		LabelX, LabelY; DWORD dwLabel;
	DWORD	dwSmell; float Smell;	// until when it sniffs at something, and to which side
	int		Fetch;					// it is the player's own and goes for something on the ground
};
enum { ACT_NONE, ACT_GO, ACT_STRIKE, ACT_BACK };
static int Fetching( PET *q , float *x , float *z );
static void SayRare( const char *szItem );
static void SayFull();
static PET		Pet[PET_MAX];
static int		nPet = 0, Round = 0, Drawn = 0;
static DWORD	dwAsked = 0;
static int		Known = FALSE, Tries = 0;		// Known: the server has answered since he entered

// The player's own, for its bonus (sinInvenTory.cpp). An answer without his line takes it off, a moment later
static sPETNOW	Mine;				// Kind 0: none
static DWORD	dwMyWait = 0;

// What it may pick up (LOOT_), and which dragon he met first ("#PTPET|=|fetch;dragon;mask"). A server from before the mask
// knows only three choices: then the page keeps the player's (PtWeb_PetLoot)
static int		FetchMask = LOOT_ALL, PageMask = -1, MyDragon = 0;
static int		NoDragon = FALSE, Met = FALSE;		// "#PTPET|*|0": he has none yet; Met: the server was told so
static DWORD	dwEntered = 0;

// ---- the scene of the meeting ----
// The page tells it (dragao.js in the site) with the camera of the photo mode; here his own dragon takes its places in it.
// Only on this screen: nobody else sees it, and nothing goes to the server.
enum { SCENE_OFF, SCENE_HIDDEN, SCENE_PEEK, SCENE_NEAR, SCENE_HERE, SCENE_JOY, SCENE_BACK };
static int		Scene = SCENE_OFF;
static float	SceneTo = 0, SceneFar = 150, SceneRound = 0;		// to which side of him it comes from, how far, and how much of the round of joy is done
static float	SceneLift = 0, SceneBody = 26;		// it flies up to his height where the ground is lower; the middle of its body, over q->y
static DWORD	dwHop = 0; static int Hops = 0;

static void Say( const char *szUtf8 , int ms );
static void Smell( int degrees );
static void WildLine( const char *sz );
static void WildTick( DWORD now );
static void WildForget();
static void WildDraw( DWORD now );
int PtPet_Dragon()	{ return MyDragon; }
int PtPet_HidesGuide()	{ return Mine.Kind && sinChar->Level<10 && cHelpPet.PetShow; }

int PtPet_My( sPETNOW *lpNow )
{
	*lpNow = Mine;
	return Mine.Kind;
}

// The light when one arrives or grows. Its files are asked for with the first pet of the map: the first use would wait for them
static int LightHere()
{
	int part = PtModel_Here( "Effect\\Particle\\Script\\MontariaMontar.part" ), a = PtModel_Here( "effect\\particle\\water2.tga" ), b = PtModel_Here( "effect\\particle\\star06Y_04.bmp" );
	return part && a && b;
}
static void Light( PET *q )
{
	static int Used = FALSE;
	if ( !Used && !LightHere() ) return;
	Used = TRUE;
	POINT3D pos;
	pos.x = (int)( q->x*fONE ); pos.y = (int)( q->y*fONE ); pos.z = (int)( q->z*fONE );
	g_NewParticleMgr.Start( "MontariaMontar" , pos );
}

void PtPet_Line( const char *szLine )
{
	const char *p = szLine+7, *bar = strchr( p , '|' );
	char name[32];
	if ( !bar || bar==p || bar-p>=(int)sizeof(name) ) return;
	memcpy( name , p , bar-p ); name[bar-p] = 0;
	if ( name[0]=='-' && !name[1] ) { Known = TRUE; Round++; dwMyWait = GetCurrentTime() | 1; return; }
	if ( name[0]=='+' && !name[1] ) { WildLine( bar+1 ); return; }
	if ( !name[1] && ( name[0]=='=' || name[0]=='*' || name[0]=='!' ) ) {
		int a = 0, b = 0, m = -1;
		sscanf( bar+1 , "%d;%d;%d" , &a , &b , &m );
		if ( name[0]=='=' ) { FetchMask = m>=0 ? m : PageMask>=0 ? PageMask : a==PET_FETCH_NONE ? 0 : a==PET_FETCH_RARE ? LOOT_RARE : LOOT_ALL; MyDragon = b<0 || b>PET_STARTERS ? 0 : b; NoDragon = FALSE; if ( MyDragon && cHelpPet.PetKind ) cHelpPet.PetKind = MyDragon; }
		else if ( name[0]=='*' ) NoDragon = TRUE;
		else Smell( a );
		return;
	}
	const char *bar2 = strchr( bar+1 , '|' ), *bar3 = bar2 ? strchr( bar2+1 , '|' ) : NULL;
	sPETNOW now;
	memset( &now , 0 , sizeof(now) );
	now.Kind = atoi( bar+1 );
	if ( now.Kind<1 || now.Kind>PET_KINDS || !bar2 ) return;
	if ( sscanf( bar2+1 , "%d;%d;%d;%d;%d" , &now.Level , &now.Stage , &now.Star , &now.Heart , &now.Hungry )<5 ) return;
	if ( now.Level<1 || now.Level>PET_LEVELS || now.Stage<0 || now.Stage>3 || now.Star<0 || now.Star>PET_STARS || now.Heart<0 || now.Heart>PET_HEARTS ) return;
	if ( lpCurPlayer && !lstrcmpi( lpCurPlayer->smCharInfo.szName , name ) ) { Mine = now; dwMyWait = 0; }
	PET *q = NULL;
	for ( int i=0; i<nPet && !q; i++ ) if ( !lstrcmpi( Pet[i].Owner , name ) ) q = &Pet[i];
	if ( !q ) {
		if ( nPet>=PET_MAX ) return;
		q = &Pet[nPet++];
		*q = PET();
		lstrcpy( q->Owner , name );
	}
	else if ( q->Here && q->Now.Kind==now.Kind && ( q->Now.Level<now.Level || q->Now.Stage<now.Stage || q->Now.Star<now.Star ) ) Light( q );		// it has just grown
	PetRes[now.Kind].Asked = TRUE;
	q->Now = now; q->Round = Round;
	lstrcpyn( q->Name , bar3 ? bar3+1 : "" , sizeof(q->Name) );
}

static void FetchTick( DWORD now , int dead );
static void HandsTick( DWORD now , int dead );
static void TalkTick( DWORD now );

static int Phone()			// the page's phone mode (mobile.js in the site)
{
	static int on = FALSE; static DWORD dwAt = 0; DWORD now = GetCurrentTime();
	if ( dwAt && now-dwAt<10000 ) return on;
	dwAt = now|1;
	on = EM_ASM_INT( { return document.documentElement.classList.contains( 'pt-mobile' ) ? 1 : 0; } );
	return on;
}

void PtPet_Frame()
{
	static int lastField = -2;
	Drawn = 0;
	if ( !lpCurPlayer || GameMode!=2 ) { Scene = SCENE_OFF; Hops = 0; lastField = -2; nPet = 0; Known = FALSE; Tries = 0; Mine.Kind = 0; dwMyWait = 0; NoDragon = Met = FALSE; MyDragon = 0; dwEntered = 0; WildForget(); return; }
	DWORD now = GetCurrentTime();
	if ( !dwEntered ) dwEntered = now|1;
	if ( NoDragon && !Met && now-dwEntered>3000 ) {			// one comes to him: the one of the beginner's guide, when he had it
		char szMeet[32];
		wsprintf( szMeet , "/pet_conhecer %d" , cHelpPet.PetKind );
		if ( SendChatMessageToServer( szMeet ) ) Met = TRUE;
	}
	if ( dwMyWait && now-dwMyWait>2000 ) {			// the whole answer is in: who was not in it has none
		Mine.Kind = 0; dwMyWait = 0;
	}
	// the beginner's little guide goes on teaching, but its body is the one that walks with him now
	static DWORD dwGuide = 0;
	if ( now-dwGuide>8000 && PtPet_HidesGuide() ) { dwGuide = now; g_LowLevelDeletePet( lpCurPlayer ); }
	// he falls: the one beside him is hurt too
	static int Fallen = FALSE;
	int dead = lpCurPlayer->MotionInfo && lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_DEAD;
	if ( dead && !Fallen && Mine.Kind && sinCostumeBonus_Here() ) {
		char szFell[16] = "/pet_caiu";
		SendChatMessageToServer( szFell );
	}
	Fallen = dead;
	FetchTick( now , dead );
	HandsTick( now , dead );
	TalkTick( now );
	WildTick( now );
	// one that heals does so by itself, when it is needed
	static DWORD dwHealed = 0;
	if ( Mine.Kind && sinPetBonus[Mine.Kind].Role==PET_CURA && now-dwHealed>=PET_HEAL_MS && sinCostumeBonus_Here() && !dead ) {
		int life = sinGetLife(), full = lpCurPlayer->smCharInfo.Life[1];
		if ( life>0 && life<full*95/100 ) {
			dwHealed = now;
			life += full*sinPet_Power( Mine )/100 + 1;
			sinSetLife( (short)( life<full ? life : full ) );
			POINT3D pos;
			pos.x = lpCurPlayer->pX; pos.y = lpCurPlayer->pY; pos.z = lpCurPlayer->pZ;
			g_NewParticleMgr.Start( "MontariaMontar" , pos );
		}
	}
	static DWORD dwClean = 0;
	if ( now-dwClean>2500 ) {
		dwClean = now;
		if ( now-dwAsked>3000 ) for ( int i=0; i<nPet; i++ ) if ( Pet[i].Round!=Round ) Pet[i--] = Pet[--nPet];
	}
	DWORD wait = !Known && Tries<PET_TRIES ? PET_WAIT_MS : PET_ASK_MS;
	if ( lpCurPlayer->OnStageField==lastField && now-dwAsked<wait ) return;
	if ( !Known ) Tries++;
	char szBuff[32] = "/pets_mapa";
	lastField = lpCurPlayer->OnStageField;
	dwAsked = now;
	SendChatMessageToServer( szBuff );
	char szForca[32] = "/forca_vida";		// the life of the Forca do Mundo (SrcServer\Forca.cpp), on the same beat
	SendChatMessageToServer( szForca );
	char szDom[32] = "/dom_jogo";			// this program knows the lines of the Doms (SrcServer\Classes.cpp)
	SendChatMessageToServer( szDom );
}

// ---- the bodies ----
static void SetClip( PET_RES *r , int n , int start , int end )
{
	r->Start[n] = start*160;
	r->End[n] = end>start ? end*160 : start*160+1;
}

// "char\monster\x\x.ASE" -> the .smd or .smb beside it: those are the files we ship
static void PartName( char *sz , const char *szFile , int bones )
{
	lstrcpyn( sz , szFile , PTMODEL_FILE-4 );
	char *dot = strrchr( sz , '.' );
	if ( dot && !strchr( dot , '\\' ) ) *dot = 0;
	lstrcat( sz , bones ? ".smb" : ".smd" );
}

static void Pose( smPAT3D *b , int frame )
{
	b->TmLastFrame = -1;
	b->TmAnimation( frame , 0 , 0 , 0 );
}

// Looks at a clip's bones: how fast the lowest ones go back while on the ground (so the feet will not slide), and
// whether its last picture meets its first
static void Measure( PET_RES *r , int c , float scale )
{
	const int N = 24;
	static float x[128][N+1], y[128][N+1], z[128][N+1];
	smPAT3D *b = r->Bone;
	int s = r->Start[c], len = r->End[c]-s, n = b->nObj3d;
	r->Stride[c] = 0; r->Jump[c] = FALSE;
	if ( len<4*160 || n<2 ) return;
	for ( int i=0; i<=N; i++ ) {
		Pose( b , s + (int)( (float)( len-1 )*i/N ) );
		for ( int k=0; k<n; k++ ) { smFMATRIX &m = b->obj3d[k]->TmResult; x[k][i] = m._41; y[k][i] = m._42; z[k][i] = m._43; }
	}
	b->TmLastFrame = -1;
	float tall = (float)r->Mesh->SizeHeight/fONE, floor_ = 1e9f, apart = 0, best = 0;
	static float low[128];
	for ( int k=0; k<n; k++ ) {
		low[k] = z[k][0];
		for ( int i=1; i<=N; i++ ) if ( z[k][i]<low[k] ) low[k] = z[k][i];
		if ( low[k]<floor_ ) floor_ = low[k];
		apart += sqrtf( ( x[k][N]-x[k][0] )*( x[k][N]-x[k][0] ) + ( y[k][N]-y[k][0] )*( y[k][N]-y[k][0] ) + ( z[k][N]-z[k][0] )*( z[k][N]-z[k][0] ) );
	}
	r->Jump[c] = apart/n>0.035f*tall;
	for ( int k=0; k<n; k++ ) {
		if ( low[k]>floor_+0.08f*tall ) continue;
		float way = 0; int cnt = 0;
		for ( int i=0; i<N; i++ )
			if ( z[k][i]<low[k]+0.05f*tall && z[k][i+1]<low[k]+0.05f*tall ) { way += fabsf( y[k][i+1]-y[k][i] ); cnt++; }
		if ( cnt>=3 && way/cnt>best ) best = way/cnt;
	}
	best = best*N*160/len*scale;
	if ( best>0.12f ) r->Stride[c] = best;
}

// How big it is seen, in the model's own units: the top of it as it stands, and how far to its sides it reaches from the
// middle, the wings open as it walks too. The size written in the file (SizeHeight, SizeWidth) is of the pose it was made
// in, and may be half of what is seen, or twice it
static void SizeSeen( PET_RES *r , float *tall , float *wide )
{
	float top = 0, side = 0;
	for ( int pose=0; pose<=6; pose++ ) {			// 0: standing; 1 to 6: along the walk
		Pose( r->Bone , pose ? r->Start[CLIP_MOVE] + ( r->End[CLIP_MOVE]-r->Start[CLIP_MOVE] )*( pose-1 )/6 : r->Start[CLIP_STAND] );
		for ( int i=0; i<r->Mesh->nObj3d; i++ ) {
			smOBJ3D *o = r->Mesh->obj3d[i];
			int drawn = !r->Parts.ModelNameCnt;
			for ( int k=0; k<(int)r->Parts.ModelNameCnt && !drawn; k++ ) drawn = !lstrcmpi( r->Parts.szModelName[k] , o->NodeName );
			if ( !drawn ) continue;
			for ( int v=0; v<o->nVertex; v++ ) {
				const smVERTEX &p = o->Vertex[v];
				const smMATRIX &m = o->Physique ? o->Physique[v]->mWorld : o->mWorld;
				float x = ( (float)p.x*m._11 + (float)p.y*m._21 + (float)p.z*m._31 )/fONE + m._41;
				float y = ( (float)p.x*m._13 + (float)p.y*m._23 + (float)p.z*m._33 )/fONE + m._43;
				if ( fabsf( x )>side ) side = fabsf( x );
				if ( !pose && y>top ) top = y;
			}
		}
	}
	r->Bone->TmLastFrame = -1;
	*tall = top/fONE; *wide = side/fONE;
}

static PTMODELLOAD	Loading;			// one at a time
static int			LoadingKind = 0, LoadingIni = FALSE;
static smMODELINFO	LoadingInfo;

static int Fail( int n )
{
	printf( "[pet] could not read %s\n" , PetInfo[n].szModel );
	PetRes[n].Loaded = -1;
	LoadingKind = 0;
	return FALSE;
}

static int TakeModel( int n );

// Once a drawn picture (PtPat_Tick in character.cpp), and only a piece: see modelload.h
void PtPet_LoadTick()
{
	if ( !LoadingKind ) {
		for ( int i=1; i<=PET_KINDS && !LoadingKind; i++ ) if ( PetRes[i].Asked && !PetRes[i].Loaded ) LoadingKind = i;
		if ( !LoadingKind ) return;
		memset( &Loading , 0 , sizeof(Loading) );
		LoadingIni = FALSE;
		LightHere();
	}
	int n = LoadingKind;
	if ( !LoadingIni ) {
		if ( n<=PET_STARTERS ) {
			wsprintf( Loading.szMesh , "%s.smd" , PetInfo[n].szModel );
			lstrcpy( Loading.szBone , "Effect\\LowLevelPet\\Pet_motion.smb" );
		}
		else {
			char szIni[MAX_PATH];
			lstrcpy( szIni , PetInfo[n].szModel );
			PtFs_ProbeBegin();
			int ok = smModelDecode( szIni , &LoadingInfo );
			if ( PtFs_ProbeEnd() ) return;						// on its way
			if ( !ok || !LoadingInfo.szModelFile[0] ) { Fail( n ); return; }
			PartName( Loading.szMesh , LoadingInfo.szModelFile , FALSE );
			if ( LoadingInfo.szMotionFile[0] ) PartName( Loading.szBone , LoadingInfo.szMotionFile , TRUE );
		}
		LoadingIni = TRUE;
	}
	int done = PtModel_Step( &Loading );
	if ( done<0 ) Fail( n );
	else if ( done ) {
		PetRes[n].Loaded = TakeModel( n ) ? 1 : -1;
		LoadingKind = 0;
	}
}

static int TakeModel( int n )
{
	PET_RES *r = &PetRes[n];
	int dragon = n<=PET_STARTERS;
	smMODELINFO &info = LoadingInfo;
	r->Mesh = Loading.Mesh;
	r->Bone = Loading.Bone ? Loading.Bone : Loading.Mesh;

	if ( dragon ) {
		SetClip( r , CLIP_STAND , 80 , 230 );
		SetClip( r , CLIP_MOVE , 10 , 70 );
		SetClip( r , CLIP_RUN , 10 , 70 );
		if ( n<=2 ) SetClip( r , CLIP_STRIKE , 240 , 300 );
		else SetClip( r , CLIP_STRIKE , 310 , 370 );
	}
	else {
		static const DWORD Want[CLIPS][2] = {
			{ CHRMOTION_STATE_STAND, CHRMOTION_STATE_WALK }, { CHRMOTION_STATE_WALK, CHRMOTION_STATE_RUN }, { CHRMOTION_STATE_RUN, CHRMOTION_STATE_WALK }, { CHRMOTION_STATE_ATTACK, CHRMOTION_STATE_STAND } };
		for ( int c=0; c<CLIPS; c++ )
			for ( int k=0; k<2 && !r->End[c]; k++ )
				for ( DWORD i=CHRMOTION_EXT; i<info.MotionCount && i<MOTION_INFO_MAX; i++ ) {
					smMOTIONINFO *m = &info.MotionInfo[i];
					if ( m->State!=Want[c][k] ) continue;
					int from = 0, f = m->MotionFrame-1;			// several files joined in one: where its own begins
					if ( r->Bone->TmFrameCnt>0 && f>=0 && f<OBJ_FRAME_SEARCH_MAX ) from = r->Bone->TmFrame[f].StartFrame/160;
					SetClip( r , c , m->StartFrame+from , m->EndFrame+from );
					break;
				}
		if ( !r->End[CLIP_STAND] ) { printf( "[pet] no clips in %s\n" , PetInfo[n].szModel ); return FALSE; }
		for ( int c=1; c<CLIPS; c++ ) if ( !r->End[c] ) { r->Start[c] = r->Start[CLIP_STAND]; r->End[c] = r->End[CLIP_STAND]; }
		r->Parts = info.DefaultModel;
	}
	// at its table size: Body() says how big it is seen
	float tall = (float)r->Mesh->SizeHeight/fONE, wide = (float)r->Mesh->SizeWidth/fONE;
	if ( sinPetBonus[n].Rarity==PET_ULTIMATE ) SizeSeen( r , &tall , &wide );
	if ( n==48 ) tall *= 0.6f;				// Draxos holds his sword up: the rest is him
	if ( tall<8 ) tall = 8;
	float scale = PetInfo[n].Tall/tall;
	r->Scale = (int)( scale*fONE );
	r->High = tall*scale;
	r->Wide = wide*scale;
	for ( int c=0; c<CLIPS; c++ ) Measure( r , c , scale );
	return TRUE;
}

// smCHAR::OnStageFieldState is only written when he walks from one map into another: after a teleport it is the old one's
static int InTown( smCHAR *c )	{ return c->OnStageField>=0 && StageField[c->OnStageField]->State==FIELD_STATE_VILLAGE; }

// How big it is seen, as times its table size. The young one fits in his lap; the jovem comes to his waist, the adulto
// over his shoulder, and the desperto is bigger than he is. Between two phases it grows a little with every level. In a
// town, in a crowd and on a phone the big ones shrink, or nobody would see the picture.
// An Ultimate is a boss: in the same phase it is far bigger than any other pet, wherever they are seen.
static float Body( PET_RES *r , const sPETNOW &n , int town )
{
	struct SIZES { float High[4][2], Wide[4], Crowd, Town, Phone; };
	static const SIZES Common = { { { 26 , 32 } , { 36 , 45 } , { 54 , 62 } , { 76 , 76 } } , { 26 , 36 , 48 , 62 } , 34 , 46 , 58 };
	static const SIZES Ultimate = { { { 84 , 90 } , { 96 , 106 } , { 114 , 124 } , { 140 , 140 } } , { 76 , 86 , 103 , 126 } , 66 , 96 , 96 };
	const SIZES &s = sinPetBonus[n.Kind].Rarity==PET_ULTIMATE ? Ultimate : Common;
	int stage = n.Stage;
	float high = s.High[stage][0] + ( s.High[stage][1]-s.High[stage][0] )*( n.Level%10 )/9.0f;
	float wide = s.Wide[stage];
	float most = DispCharLimitMode || ( town && Phone() ) ? s.Crowd : town ? s.Town : Phone() ? s.Phone : 999.0f;
	if ( high>most ) { wide *= most/high; high = most; }
	float k = high/( r->High>1 ? r->High : 1 );
	return r->Wide*k>wide ? wide/r->Wide : k;
}

// ---- walking ----
static float Ground( float x , float y , float z )		// the floor nearest to y; y itself where there is none (a wall, a ledge)
{
	float best = y, d = 48;
	for ( int k=0; k<2; k++ ) {
		if ( !smGameStage[k] ) continue;
		float h = (float)smGameStage[k]->GetHeight( (int)( x*fONE ) , (int)( z*fONE ) )/fONE;
		if ( fabsf( h-y )<d ) { d = fabsf( h-y ); best = h; }
	}
	return best;
}

static float Rad( int angle )	{ return angle*2*3.14159265f/ANGLE_360; }

static int Striking( int state )
{
	return state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL;
}

static float Near( float dt , float seconds )	{ return 1-expf( -dt/seconds ); }		// how much of the way in dt
static float Between( float a )
{
	while ( a>3.14159265f ) a -= 6.2831853f;
	while ( a<-3.14159265f ) a += 6.2831853f;
	return a;
}
static float Limit( float v , float most )	{ return v>most ? most : v<-most ? -most : v; }

// (the scene of the meeting)
#define HOP_MS	420

// How far one can walk from him to that side, world units
static float Clear( float side )
{
	POINT3D at, angle, next;
	at.x = lpCurPlayer->pX; at.y = lpCurPlayer->pY; at.z = lpCurPlayer->pZ;
	angle.x = angle.z = 0; angle.y = (int)( side*ANGLE_360/6.2831853f ) & ANGCLIP;
	float far_ = 0;
	while ( lpCurPlayer->Pattern && far_<160 ) {
		int ok = FALSE;
		for ( int k=0; k<2 && !ok; k++ )
			if ( smGameStage[k] && smGameStage[k]->CheckNextMove( &at , &angle , &next , 8*fONE , lpCurPlayer->Pattern->SizeWidth , lpCurPlayer->Pattern->SizeHeight )==1 ) ok = TRUE;
		if ( !ok || abs( next.y-at.y )>9*fONE ) break;
		float dx = (float)( next.x-lpCurPlayer->pX )/fONE, dz = (float)( next.z-lpCurPlayer->pZ )/fONE, now = sqrtf( dx*dx + dz*dz );
		if ( now<far_+4 ) break;			// it slides along a wall
		far_ = now; at = next;
	}
	return far_;
}

// How much of the way from one point to another is free of walls, trees and ground as they are drawn: 1 all of it.
// Things that move on the map (smSTAGE_OBJECT) are not asked for.
static float Open( float ax , float ay , float az , float bx , float by , float bz )
{
	double o[3] = { ax*fONE , ay*fONE , az*fONE }, d[3] = { ( bx-ax )*fONE , ( by-ay )*fONE , ( bz-az )*fONE }, first = 1;
	for ( int k=0; k<2; k++ ) {
		smSTAGE3D *st = smGameStage[k];
		if ( !st || !st->Head ) continue;
		int x0 = (int)min( o[0] , o[0]+d[0] )>>(6+FLOATNS), x1 = (int)max( o[0] , o[0]+d[0] )>>(6+FLOATNS);
		int z0 = (int)min( o[2] , o[2]+d[2] )>>(6+FLOATNS), z1 = (int)max( o[2] , o[2]+d[2] )>>(6+FLOATNS);
		for ( int x=x0; x<=x1; x++ ) for ( int z=z0; z<=z1; z++ ) {
			smAREA_INDEX *list = st->StageArea[x&0xFF][z&0xFF];
			for ( DWORD i=1; list && i<=list[0]; i++ ) {
				smSTAGE_FACE *f = &st->Face[ list[i] ];
				smMATERIAL &m = st->smMaterial[ f->Vertex[3] ];
				if ( ( !m.TextureCounter && !m.AnimTexCounter ) || m.Transparency>0.5f ) continue;		// not seen, or seen through
				smSTAGE_VERTEX &a = st->Vertex[ f->Vertex[0] ], &b = st->Vertex[ f->Vertex[1] ], &c = st->Vertex[ f->Vertex[2] ];
				double u[3] = { (double)b.x-a.x , (double)b.y-a.y , (double)b.z-a.z }, v[3] = { (double)c.x-a.x , (double)c.y-a.y , (double)c.z-a.z };
				double p[3] = { d[1]*v[2]-d[2]*v[1] , d[2]*v[0]-d[0]*v[2] , d[0]*v[1]-d[1]*v[0] };
				double det = u[0]*p[0] + u[1]*p[1] + u[2]*p[2];
				if ( det==0 ) continue;
				double t[3] = { o[0]-a.x , o[1]-a.y , o[2]-a.z }, g = ( t[0]*p[0] + t[1]*p[1] + t[2]*p[2] )/det;
				if ( g<0 || g>1 ) continue;
				double q[3] = { t[1]*u[2]-t[2]*u[1] , t[2]*u[0]-t[0]*u[2] , t[0]*u[1]-t[1]*u[0] };
				double h = ( d[0]*q[0] + d[1]*q[1] + d[2]*q[2] )/det, at = ( v[0]*q[0] + v[1]*q[1] + v[2]*q[2] )/det;
				if ( h>=0 && g+h<=1 && at>0 && at<first ) first = at;
			}
		}
	}
	return (float)first;
}

static float SceneDistance( int step )
{
	return step==SCENE_HIDDEN ? SceneFar : step==SCENE_PEEK ? SceneFar*0.72f : step==SCENE_NEAR ? 58.0f : step==SCENE_BACK ? 74.0f : 34.0f;
}

// How well a camera of the photo mode (PtWeb_PhotoCam, PtWeb_PhotoAim) placed so would see him and it, at the place it goes to: 0 to 1
static float SceneView( float yaw , float pitch , float dist , float height , float aim )
{
	float hx = (float)lpCurPlayer->pX/fONE, hy = (float)lpCurPlayer->pY/fONE, hz = (float)lpCurPlayer->pZ/fONE, far_ = SceneDistance( Scene );
	float px = hx + sinf( SceneTo )*far_, pz = hz + cosf( SceneTo )*far_, py = Ground( px , hy , pz );
	float cx = hx + ( px-hx )*aim - sinf( yaw )*cosf( pitch )*dist, cz = hz + ( pz-hz )*aim - cosf( yaw )*cosf( pitch )*dist;
	float body = ( py<hy ? hy : py ) + SceneBody - SceneLift;
	float cy = hy + ( body-24-hy )*aim + height + sinf( pitch )*dist, sx = cosf( yaw )*11, sz = -sinf( yaw )*11, worst = 1, v;
	for ( int i=-1; i<=1; i++ ) {
		if ( aim<0.85f && ( v = Open( hx+sx*i , hy+30 , hz+sz*i , cx+sx*i*0.6f , cy , cz+sz*i*0.6f ) )<worst ) worst = v;
		if ( aim>0.15f && ( v = Open( px+sx*i , body , pz+sz*i , cx+sx*i*0.6f , cy , cz+sz*i*0.6f ) )<worst ) worst = v;
	}
	return worst;
}

// Where it goes in the scene, and how fast
static void ScenePlace( PET *q , float ox , float oz , float dt , float *tx , float *tz , float *look , float *top )
{
	float far_ = SceneDistance( Scene ), to = SceneTo;
	*top = Scene==SCENE_NEAR ? 95.0f : Scene==SCENE_HERE ? 60.0f : Scene==SCENE_JOY ? 170.0f : 45.0f;
	if ( Scene==SCENE_JOY ) {				// twice round him, and back to its place before him
		SceneRound += dt*3.6f;
		if ( SceneRound<12.566371f ) { to += SceneRound; far_ = 42; }
	}
	*tx = ox + sinf( to )*far_; *tz = oz + cosf( to )*far_;
	*look = atan2f( ox-q->x , oz-q->z );
}

// The monster its owner fights, NULL: none for it to go to
static smCHAR *Foe( PET *q , smCHAR *c , int state , DWORD now )
{
	if ( Striking( state ) ) {
		q->dwFight = now;
		smCHAR *t = c->chrAttackTarget;
		if ( t && t!=c && t->Flag && t->smCharInfo.State==smCHAR_STATE_ENEMY && ( t!=q->Foe || t->dwObjectSerial!=q->dwFoe ) ) {
			q->Foe = t; q->dwFoe = t->dwObjectSerial;
			q->Act = ACT_GO;
			q->Side = rand()&1 ? 1.0f : -1.0f;
		}
	}
	smCHAR *t = q->Foe;
	if ( !t ) return NULL;
	float dx = (float)( t->pX-c->pX )/fONE, dz = (float)( t->pZ-c->pZ )/fONE;
	if ( now-q->dwFight>1800 || !t->Flag || t->dwObjectSerial!=q->dwFoe || !t->MotionInfo || t->MotionInfo->State==CHRMOTION_STATE_DEAD ||
		dx*dx + dz*dz>PET_CHASE*PET_CHASE || abs( t->pY-c->pY )>120*fONE ) { q->Foe = NULL; return NULL; }
	return t;
}

// dt: seconds since it was last drawn; tall, wide: its size now
static void Walk( PET *q , smCHAR *c , PET_RES *r , float dt , float tall , float wide , int flies , DWORD now )
{
	float ox = (float)c->pX/fONE, oy = (float)c->pY/fONE, oz = (float)c->pZ/fONE, face = Rad( c->Angle.y & ANGCLIP );
	int huge_ = sinPetBonus[q->Kind].Rarity==PET_ULTIMATE;
	float near_ = PET_NEAR + ( huge_ ? ( wide<110 ? wide : 110 )*0.85f : ( wide<60 ? wide : 60 )*0.6f );		// the big ones farther
	float behind = huge_ ? 0.1f : 0.45f;
	if ( !q->Flank ) q->Flank = 1;
	if ( huge_ ) {					// it would hide him: it walks at the side of his that is away from the camera
		float look = any*6.2831853f/ANGLE_360, away = cosf( q->Here ? q->Head : face )*sinf( look ) - sinf( q->Here ? q->Head : face )*cosf( look );
		if ( away*q->Flank<-0.35f ) q->Flank = -q->Flank;
	}
	else q->Flank = 1;
	if ( c==lpCurPlayer ? Mount_Riding()>=0 : c->MountIdx>0 ) near_ += 20;
	float dx = ox-q->x, dz = oz-q->z, far_ = sqrtf( dx*dx + dz*dz );
	if ( !q->Here || far_>( q->Fetch ? PET_LOST*2 : PET_LOST ) || fabsf( oy-q->y )>220 ) {
		q->Head = q->Turn = q->Look = face;
		q->x = ox + cosf( face )*near_*q->Flank - sinf( face )*near_*behind; q->z = oz - sinf( face )*near_*q->Flank - cosf( face )*near_*behind; q->y = oy;
		q->vx = q->vz = q->ovx = q->ovz = q->Bank = q->Pitch = 0;
		q->ox = ox; q->oz = oz;
		q->Here = TRUE; q->Moving = FALSE; q->Act = ACT_NONE; q->Foe = NULL; q->dwStill = now;
	}
	if ( dt<=0 ) return;

	float k = Near( dt , 0.12f );
	q->ovx += ( ( ox-q->ox )/dt - q->ovx )*k; q->ovz += ( ( oz-q->oz )/dt - q->ovz )*k;
	q->ox = ox; q->oz = oz;
	q->Head += Between( face-q->Head )*Near( dt , 0.35f );
	int state = c->MotionInfo ? c->MotionInfo->State : 0;
	int going = state==CHRMOTION_STATE_WALK || state==CHRMOTION_STATE_RUN;
	if ( going || Striking( state ) ) { q->dwStill = now; q->StrollX = q->StrollZ = 0; q->dwStroll = 0; }

	// where to: at his side (the right one, but for the huge), half a step behind
	float s = sinf( q->Head ), h = cosf( q->Head );
	float tx = ox + h*near_*q->Flank - s*near_*behind, tz = oz - s*near_*q->Flank - h*near_*behind, look = q->Head;
	float gain = 2.6f, top = sqrtf( q->ovx*q->ovx + q->ovz*q->ovz )*1.5f + 90 + far_*0.7f, quick = 0.18f, ax = 0, az = 0;
	int looking = FALSE;
	float ix, iz;
	int scene = Scene && c==lpCurPlayer;
	int fetching = !scene && Fetching( q , &ix , &iz );
	smCHAR *foe = scene ? NULL : Foe( q , c , state , now );
	if ( fetching ) { foe = NULL; q->dwSmell = 0; }
	if ( !foe ) q->Act = ACT_NONE;
	if ( scene ) {
		ScenePlace( q , ox , oz , dt , &tx , &tz , &look , &top );
		gain = 3; quick = 0.12f;
	}
	else if ( fetching ) {								// something on the ground, for its owner
		tx = ix; tz = iz;
		look = atan2f( ix-q->x , iz-q->z );
		gain = 6; top = q->Now.Stage>=3 ? 560 : 380; quick = 0.09f;
	}
	else if ( q->dwSmell && !foe && !going && (int)( q->dwSmell-now )>0 ) {		// a few steps to that side, and it stays looking
		tx = ox + sinf( q->Smell )*( near_+26 ); tz = oz + cosf( q->Smell )*( near_+26 );
		look = q->Smell;
		top = 70;
	}
	else if ( foe ) {
		if ( q->Act==ACT_NONE ) q->Act = ACT_GO;
		float fx = (float)foe->pX/fONE, fz = (float)foe->pZ/fONE;
		float from = atan2f( ox-fx , oz-fz ) + q->Side*0.95f;		// beside its owner's line, not in his way
		float reach = 24 + wide*0.45f + ( q->Act==ACT_BACK ? 24 : 0 );
		tx = fx + sinf( from )*reach; tz = fz + cosf( from )*reach;
		look = atan2f( fx-q->x , fz-q->z );
		looking = TRUE;
		gain = q->Act==ACT_BACK ? 3 : 5; top = q->Act==ACT_BACK ? 90 : 340; quick = 0.1f;
		float d = sqrtf( ( tx-q->x )*( tx-q->x ) + ( tz-q->z )*( tz-q->z ) );
		if ( q->Act==ACT_GO && d<12 ) { q->Act = ACT_STRIKE; q->Hit = FALSE; q->dwAct = now; }
		else if ( q->Act==ACT_BACK && (int)( now-q->dwAct )>=0 ) { q->Act = ACT_GO; if ( rand()%3==0 ) q->Side = -q->Side; }
	}
	else if ( going ) { ax = q->ovx; az = q->ovz; }
	else if ( now-q->dwStill>3500 && far_<near_*2.5f ) {					// he stays: it looks around, and takes a few steps now and then
		if ( !q->dwStroll ) q->dwStroll = now + 500 + rand()%2500;
		if ( (int)( now-q->dwStroll )>=0 ) {
			float a = ( rand()%628 )/100.0f, w = 8 + rand()%22;
			q->StrollX = sinf( a )*w; q->StrollZ = cosf( a )*w;
			q->Look = rand()%3 ? atan2f( ox-tx-q->StrollX , oz-tz-q->StrollZ ) : a;		// mostly at him
			q->dwStroll = now + 4000 + rand()%5000;
		}
		tx += q->StrollX; tz += q->StrollZ;
		if ( q->StrollX || q->StrollZ ) look = q->Look;
		top = 46; gain = 2;
	}

	// it speeds up and slows down
	float ex = tx-q->x, ez = tz-q->z, d = sqrtf( ex*ex + ez*ez );
	float wx = ax + ex*gain, wz = az + ez*gain;
	if ( !scene && !foe && !fetching && far_<near_*0.6f && far_>0.1f ) { wx -= dx/far_*60; wz -= dz/far_*60; }		// not through him
	float w = sqrtf( wx*wx + wz*wz );
	if ( w>top ) { wx *= top/w; wz *= top/w; }
	if ( !going && !foe && d<3 ) wx = wz = 0;
	k = Near( dt , quick );
	q->vx += ( wx-q->vx )*k; q->vz += ( wz-q->vz )*k;
	q->x += q->vx*dt; q->z += q->vz*dt;
	float v = sqrtf( q->vx*q->vx + q->vz*q->vz );
	q->Moving = v>( q->Moving ? 7 : 15 );

	// it turns, and leans into the turn
	float want = q->Moving && !( looking && ( d<30 || q->Act==ACT_BACK ) ) ? atan2f( q->vx , q->vz ) : look;
	float turn = Between( want-q->Turn )*Near( dt , q->Moving || looking ? 0.11f : 0.3f );
	turn = Limit( turn , 9*dt );
	q->Turn = Between( q->Turn+turn );
	float lean = Limit( turn/dt*v*0.0011f , 0.45f )*( flies ? 1 : 0.35f );
	q->Bank += ( lean-q->Bank )*Near( dt , 0.16f );
	float dive = flies ? Limit( v*0.0011f , 0.3f ) : 0;
	q->Pitch += ( dive-q->Pitch )*Near( dt , 0.25f );
	float g = Ground( q->x , fabsf( q->y-oy )<60 ? q->y : oy , q->z );
	q->y += ( g-q->y )*Near( dt , flies ? 0.18f : 0.07f );
}

// Which clip, and which of its frames. A change of clip starts from the pose it had (Passing)
static void Play( PET *q , PET_RES *r , float dt , float grown )
{
	float v = sqrtf( q->vx*q->vx + q->vz*q->vz );
	int clip = CLIP_STAND;
	float rate = 30;
	if ( q->Act==ACT_STRIKE ) clip = CLIP_STRIKE;
	else if ( q->Moving ) {
		int run = r->Start[CLIP_RUN]!=r->Start[CLIP_MOVE] && v>( q->Clip==CLIP_RUN ? 80 : 110 );
		clip = run ? CLIP_RUN : CLIP_MOVE;
		if ( r->Stride[clip]>0 ) rate = v/( r->Stride[clip]*grown );		// the feet keep up with the ground
		else rate = 26 + v*0.07f;
		rate = rate<16 ? 16 : rate>62 ? 62 : rate;
	}
	if ( clip!=q->Clip ) {
		int first = q->Clip<0;
		q->Clip = clip; q->Frame = r->Start[clip]; q->Rate = rate;
		if ( !first ) { q->From = q->Last; q->Blend = 0; }
		return;
	}
	q->Rate += ( rate-q->Rate )*Near( dt , 0.15f );
	q->Frame += (int)( dt*q->Rate*160 );
	int len = r->End[clip]-r->Start[clip];
	if ( clip==CLIP_STRIKE ) {
		if ( !q->Hit && q->Foe && q->Frame>=r->Start[clip]+len*45/100 ) {
			q->Hit = TRUE;
			StartEffect( q->Foe->pX , q->Foe->pY+22*fONE , q->Foe->pZ , EFFECT_NORMAL_HIT1 );
			// a beginner's dragon goes on giving the blow that the old guide gave
			if ( Mine.Kind==q->Kind && q->Kind<=PET_STARTERS && lpCurPlayer->smCharInfo.Level<10 && rand()%4==0 && !lstrcmpi( q->Owner , lpCurPlayer->smCharInfo.szName ) )
				SendLowLevelPetDamage( q->Foe , q->Kind-1 );
		}
		if ( q->Frame>=r->End[clip] ) {
			q->Frame = r->End[clip]-1;
			q->Act = ACT_BACK; q->dwAct = GetCurrentTime() + 700 + rand()%900;
		}
	}
	else if ( q->Frame>=r->End[clip] ) {
		q->Frame = r->Start[clip] + ( q->Frame-r->Start[clip] )%( len>0 ? len : 1 );
		if ( r->Jump[clip] ) { q->From = q->Last; q->Blend = 0; }
	}
}

// Poses the bones, for RenderD3D to find them so. After a change of clip they pass from the last pose to the new one
static void Passing( PET *q , PET_RES *r , float dt )
{
	smPAT3D *b = r->Bone;
	int n = b->nObj3d;
	b->TmLastFrame = -1;
	b->TmAnimation( q->Frame , r->Mesh->Angle.x , r->Mesh->Angle.y , r->Mesh->Angle.z );
	if ( (int)q->From.size()==n ) {
		q->Blend += dt/0.24f;
		if ( q->Blend>=1 ) q->From.clear();
		else {
			float k = q->Blend*q->Blend*( 3-2*q->Blend );
			for ( int i=0; i<n; i++ ) {
				smOBJ3D *o = b->obj3d[i];
				float *to = &o->TmResult._11; const float *from = &q->From[i]._11;
				for ( int row=0; row<4; row++ ) {
					float *t = to+row*4; const float *f = from+row*4;
					float was = sqrtf( t[0]*t[0] + t[1]*t[1] + t[2]*t[2] );
					for ( int j=0; j<3; j++ ) t[j] = f[j] + ( t[j]-f[j] )*k;
					if ( row==3 ) continue;
					float is = sqrtf( t[0]*t[0] + t[1]*t[1] + t[2]*t[2] );		// halfway between two directions is shorter
					if ( is>0.01f ) for ( int j=0; j<3; j++ ) t[j] *= was/is;
				}
				smMATRIX m;
				smMatrixFromFMatrix( m , o->TmResult );
				smMatrixMult( o->mWorld , m , o->mLocal );
			}
		}
	}
	q->Last.resize( n );
	for ( int i=0; i<n; i++ ) q->Last[i] = b->obj3d[i]->TmResult;
}

// Draws the body in the pose of now. FALSE: out of the picture
static int Show( PET *q , PET_RES *r , float dt , float size , POINT3D *cam , POINT3D *camAngle , POINT3D *pos , POINT3D *angle )
{
	r->Mesh->Frame = q->Frame;
	r->Mesh->SetPosi( pos , angle );
	Passing( q , r , dt );
	int oldScale = smRender.ObjectVertexScale, seen;
	smRender.ObjectVertexScale = (int)( r->Scale*size );
	if ( r->Parts.ModelNameCnt>0 ) {
		char *names[4] = { r->Parts.szModelName[0] , r->Parts.szModelName[1] , r->Parts.szModelName[2] , r->Parts.szModelName[3] };
		seen = r->Mesh->ChoiseRenderD3D( cam , camAngle , names , r->Parts.ModelNameCnt );
	}
	else seen = r->Mesh->RenderD3D( cam , camAngle );
	smRender.ObjectVertexScale = oldScale;
	return seen;
}

void PtPet_Draw( smCHAR *c )
{
	if ( c==lpCurPlayer && GameMode==2 ) WildDraw( GetCurrentTime() );
	if ( !nPet || !lpCurPlayer || GameMode!=2 || !c->MotionInfo || c->MotionInfo->State==CHRMOTION_STATE_DEAD ) return;
	if ( c!=lpCurPlayer && ( DispCharLimitMode || Drawn>=( Phone() ? PET_DRAWN_PHONE : InTown( c ) ? PET_DRAWN_TOWN : PET_DRAWN ) || c->PlayVanish>0 ) ) return;
	PET *q = NULL;
	for ( int i=0; i<nPet && !q; i++ ) if ( !lstrcmpi( Pet[i].Owner , c->smCharInfo.szName ) ) q = &Pet[i];
	if ( !q ) return;
	int fresh = FALSE;
	if ( q->Kind!=q->Now.Kind && PetRes[q->Now.Kind].Loaded ) {		// the one he called is ready to be seen
		q->Kind = q->Now.Kind;
		q->Clip = -1; q->Pop = 0; q->Last.clear(); q->From.clear();
		fresh = TRUE;
	}
	if ( !q->Kind || PetRes[q->Kind].Loaded<=0 ) return;
	PET_RES *r = &PetRes[q->Kind];
	const PET_INFO *p = &PetInfo[q->Kind];
	Drawn++;

	DWORD now = GetCurrentTime();
	float dt = ( now-q->dwLast )/1000.0f;
	if ( now-q->dwLast>3000 ) q->Here = FALSE;			// he was out of sight
	q->dwLast = now;
	if ( dt>0.1f ) dt = 0.1f;
	int stage = q->Now.Stage;
	float want = Body( r , q->Now , InTown( c ) );
	if ( fresh || q->Grown<=0 || !q->Here ) q->Grown = want;
	else q->Grown += ( want-q->Grown )*Near( dt , 0.5f );
	float grown = q->Grown, tall = r->High*grown;
	int flies = p->Fly>0;
	Walk( q , c , r , dt , tall , r->Wide*grown , flies , now );
	if ( Scene==SCENE_HIDDEN && c==lpCurPlayer ) return;
	if ( fresh ) Light( q );
	Play( q , r , dt , grown );
	if ( q->Pop<1 ) { q->Pop += dt/0.45f; if ( q->Pop>1 ) q->Pop = 1; }
	float u = q->Pop-1, pop = 1 + 2.4f*u*u*u + 1.4f*u*u;				// a little past its size, and back

	POINT3D cam, camAngle, pos, angle;
	cam.x = smCHAR_CameraX; cam.y = smCHAR_CameraY; cam.z = smCHAR_CameraZ;
	camAngle.x = smCHAR_CameraAngX; camAngle.y = smCHAR_CameraAngY; camAngle.z = smCHAR_CameraAngZ;
	pos.x = (int)( q->x*fONE ); pos.y = (int)( q->y*fONE ); pos.z = (int)( q->z*fONE );
	if ( flies ) pos.y += (int)( ( p->Fly*( tall>50 ? 0.55f : 0.8f ) + 2.2f*sinf( (float)( now%4189 )*0.0015f ) + 1.1f*sinf( (float)( now%2731 )*0.0023f ) )*fONE );
	if ( c==lpCurPlayer ) {
		float up = Scene ? (float)lpCurPlayer->pY/fONE - q->y : 0;
		SceneLift += ( ( up<0 ? 0 : up>60 ? 60 : up ) - SceneLift )*( dt<0.35f ? dt/0.35f : 1 );
		pos.y += (int)( SceneLift*fONE );
		SceneBody = (float)pos.y/fONE - q->y + tall*0.5f;
	}
	if ( Hops && c==lpCurPlayer ) {					// it jumps on the spot
		float t = ( now-dwHop )/(float)HOP_MS;
		if ( t>=Hops ) Hops = 0;
		else { t -= (int)t; pos.y += (int)( 4*t*( 1-t )*tall*0.45f*fONE ); }
	}
	angle.x = (int)( q->Pitch*ANGLE_360/6.2831853f ) & ANGCLIP;
	angle.z = (int)( q->Bank*ANGLE_360/6.2831853f ) & ANGCLIP;
	angle.y = ( ANGLE_180 - (int)( q->Turn*ANGLE_360/6.2831853f ) ) & ANGCLIP;

	if ( !Show( q , r , dt , grown*( pop>0.05f ? pop : 0.05f ) , &cam , &camAngle , &pos , &angle ) ) return;

	if ( ( stage>=3 || sinPetBonus[q->Kind].Rarity==PET_ULTIMATE ) && q->Moving ) Mount_DrawTrail( q , p->szTrail , pos );
	if ( q->Name[0] || c==lpCurPlayer ) {
		RECT rect; POINT at;
		smRender.SetCameraPosi( cam.x , cam.y , cam.z , camAngle.x , camAngle.y , camAngle.z );
		int z = smRender.GetRect2D( pos.x , pos.y+(int)( ( tall+8 )*fONE ) , pos.z , 16*fONE , 16*fONE , &rect , &at );
		if ( z>=32*fONE && z<7*64*fONE ) { q->LabelX = at.x; q->LabelY = at.y; q->dwLabel = now; }
	}
}

// ---- the lost ones ----
// Animals that the server puts on the map at fixed hours for each player to win the trust of ("#PTPET|+|part;kind;x;z",
// SrcServer\Captura.cpp, captura.md). They are only a picture here too: no monster, nobody can hit them. The page plays the
// try (captura.js in the site) and says how it goes with PtWeb_Wild; the animal comes nearer or backs off with it.
#define WILD_MAX	3
#define WILD_SEEN	1500.0f			// drawn no farther than this from him
#define WILD_BELL	240.0f			// it hears the bell from here (CP_NEAR in the server is a little more)
enum { WILD_IDLE, WILD_CALLED, WILD_SHY, WILD_WON, WILD_AWAY, WILD_GONE };
struct WILD { int Kind, Round, Act; float X, Z, Trust, Side; DWORD dwAct, dwLight; PET q; };
static WILD Wild[WILD_MAX];

static DWORD dwCalled = 0;			// a try is on since then: no blow takes his life meanwhile (sinSetLife), and the camera is behind him
int PtPet_Calling()	{ return dwCalled && GetCurrentTime()-dwCalled<90000; }
static void WildForget()	{ dwCalled = 0; for ( int i=0; i<WILD_MAX; i++ ) Wild[i].Kind = 0; }
static void WildSet( WILD *w , int act )	{ w->Act = act; w->dwAct = GetCurrentTime(); }

static void WildLine( const char *sz )
{
	int part, kind, x, z;
	if ( sscanf( sz , "%d;%d;%d;%d" , &part , &kind , &x , &z )!=4 || part<0 || part>=WILD_MAX || kind<=PET_STARTERS || kind>PET_KINDS ) return;
	WILD *w = &Wild[part];
	if ( w->Kind!=kind || w->X!=(float)x || w->Z!=(float)z ) {
		*w = WILD();
		w->Kind = kind; w->X = (float)x; w->Z = (float)z;
		w->q.Kind = kind; w->q.Clip = -1;
		w->q.Now.Kind = kind; w->q.Now.Level = 20; w->q.Now.Stage = 2;
		PetRes[kind].Asked = TRUE;
	}
	w->Round = Round;
}

// Those the last answer did not bring have left. One in the middle of a try stays until it is over
static void WildTick( DWORD now )
{
	if ( dwMyWait || now-dwAsked<3000 ) return;
	for ( int i=0; i<WILD_MAX; i++ ) {
		WILD *w = &Wild[i];
		if ( w->Kind && w->Round!=Round && ( w->Act==WILD_IDLE || w->Act==WILD_GONE ) ) w->Kind = 0;
	}
}

static float WildFar( WILD *w )
{
	float dx = w->q.x-(float)lpCurPlayer->pX/fONE, dz = w->q.z-(float)lpCurPlayer->pZ/fONE;
	return sqrtf( dx*dx + dz*dz );
}

static void WildWalk( WILD *w , float dt , int flies , DWORD now )
{
	PET *q = &w->q;
	float ox = (float)lpCurPlayer->pX/fONE, oz = (float)lpCurPlayer->pZ/fONE, him = atan2f( ox-q->x , oz-q->z ), far_ = WildFar( w );
	float tx = q->x, tz = q->z, top = 45, look = q->Look;
	DWORD age = now-w->dwAct;
	if ( w->Act==WILD_IDLE ) {
		if ( far_<300 ) look = him;					// it has seen him, and waits
		else {
			if ( (int)( now-q->dwStroll )>=0 ) {
				float a = ( rand()%628 )/100.0f, r = 15 + rand()%55;
				q->StrollX = sinf( a )*r; q->StrollZ = cosf( a )*r; q->Look = a;
				q->dwStroll = now + 4000 + rand()%5000;
			}
			tx = w->X+q->StrollX; tz = w->Z+q->StrollZ;
		}
	}
	else if ( w->Act==WILD_AWAY ) { tx = q->x-sinf( w->Side )*200; tz = q->z-cosf( w->Side )*200; top = 260; }
	else {										// it comes, as near as it trusts him
		float near_ = w->Act==WILD_WON ? 34 : 135 - w->Trust*0.85f + ( w->Act==WILD_SHY ? 60 : 0 );
		tx = ox - sinf( him )*near_; tz = oz - cosf( him )*near_;
		look = him; top = w->Act==WILD_SHY ? 230 : w->Act==WILD_WON ? 160 : 80;
		if ( w->Act==WILD_SHY && age>900 ) WildSet( w , WILD_CALLED );
		if ( PtPet_Calling() ) {				// he looks at it, and the camera over his shoulder
			float away = atan2f( q->x-ox , q->z-oz );
			lpCurPlayer->Angle.y = (int)( away*ANGLE_360/6.2831853f ) & ANGCLIP;
			any = ( any + (int)( Between( away-any*6.2831853f/ANGLE_360 )*Near( dt , 0.12f )*ANGLE_360/6.2831853f ) ) & ANGCLIP;
		}
	}
	float ex = tx-q->x, ez = tz-q->z, d = sqrtf( ex*ex + ez*ez ), wx = ex*3, wz = ez*3, v = sqrtf( wx*wx + wz*wz );
	if ( v>top ) { wx *= top/v; wz *= top/v; }
	if ( d<5 ) wx = wz = 0;
	float k = Near( dt , 0.15f );
	q->vx += ( wx-q->vx )*k; q->vz += ( wz-q->vz )*k;
	q->x += q->vx*dt; q->z += q->vz*dt;
	v = sqrtf( q->vx*q->vx + q->vz*q->vz );
	q->Moving = v>( q->Moving ? 7 : 15 );
	int back = w->Act==WILD_SHY || w->Act==WILD_CALLED;		// it does not take its eyes off him
	float turn = Limit( Between( ( q->Moving && !back ? atan2f( q->vx , q->vz ) : look )-q->Turn )*Near( dt , 0.18f ) , 7*dt );
	q->Turn = Between( q->Turn+turn );
	q->y += ( Ground( q->x , q->y , q->z )-q->y )*Near( dt , flies ? 0.18f : 0.07f );
}

static void WildDraw( DWORD now )
{
	for ( int i=0; i<WILD_MAX; i++ ) {
		WILD *w = &Wild[i]; PET *q = &w->q;
		if ( !w->Kind || w->Act==WILD_GONE || PetRes[w->Kind].Loaded<=0 ) continue;
		PET_RES *r = &PetRes[w->Kind]; const PET_INFO *p = &PetInfo[w->Kind];
		int stage = lpCurPlayer->OnStageField;
		if ( !q->Here ) {
			if ( stage<0 || !smGameStage[stage] ) continue;
			q->x = w->X; q->z = w->Z;
			q->y = (float)smGameStage[stage]->GetHeight( (int)( w->X*fONE ) , (int)( w->Z*fONE ) )/fONE;
			q->Here = TRUE; q->dwLast = now; q->Turn = q->Look = ( rand()%628 )/100.0f;
			q->Grown = Body( r , q->Now , FALSE );
		}
		float dt = ( now-q->dwLast )/1000.0f, far_ = WildFar( w );
		q->dwLast = now;
		if ( dt>0.1f ) dt = 0.1f;
		if ( far_>WILD_SEEN ) continue;
		int flies = p->Fly>0; DWORD age = now-w->dwAct;
		WildWalk( w , dt , flies , now );
		Play( q , r , dt , q->Grown );
		if ( w->Act==WILD_WON && age>2600 ) { Light( q ); WildSet( w , WILD_GONE ); continue; }		// it is his now: the one beside him comes from the server
		if ( w->Act==WILD_AWAY && age>2600 ) {
			q->Pop -= dt/0.5f;
			if ( q->Pop<=0 ) {				// for a new try it is back at its place
				q->Pop = 0; q->Here = FALSE;
				if ( w->Round==Round ) WildSet( w , WILD_IDLE ); else w->Kind = 0;
				continue;
			}
		}
		else if ( q->Pop<1 ) { q->Pop += dt/0.45f; if ( q->Pop>1 ) q->Pop = 1; }
		if ( w->Act==WILD_IDLE && now-w->dwLight>5000 ) { w->dwLight = now; Light( q ); }		// seen from afar
		float tall = r->High*q->Grown;
		POINT3D cam, camAngle, pos, angle;
		cam.x = smCHAR_CameraX; cam.y = smCHAR_CameraY; cam.z = smCHAR_CameraZ;
		camAngle.x = smCHAR_CameraAngX; camAngle.y = smCHAR_CameraAngY; camAngle.z = smCHAR_CameraAngZ;
		pos.x = (int)( q->x*fONE ); pos.y = (int)( q->y*fONE ); pos.z = (int)( q->z*fONE );
		if ( q->ovx>0 ) {					// (ovx: hops still to give, ovz: how far in this one)
			q->ovz += dt/0.36f;
			if ( q->ovz>=1 ) { q->ovz = 0; q->ovx -= 1; }
			pos.y += (int)( 4*q->ovz*( 1-q->ovz )*tall*0.4f*fONE );
		}
		angle.x = angle.z = 0;
		angle.y = ( ANGLE_180 - (int)( q->Turn*ANGLE_360/6.2831853f ) ) & ANGCLIP;
		if ( !Show( q , r , dt , q->Grown*( q->Pop>0.05f ? q->Pop : 0.05f ) , &cam , &camAngle , &pos , &angle ) ) continue;
		RECT rect; POINT at;
		smRender.SetCameraPosi( cam.x , cam.y , cam.z , camAngle.x , camAngle.y , camAngle.z );
		int z = smRender.GetRect2D( pos.x , pos.y+(int)( ( tall+10 )*fONE ) , pos.z , 16*fONE , 16*fONE , &rect , &at );
		if ( w->Act==WILD_IDLE && z>=32*fONE && z<18*64*fONE ) { q->LabelX = at.x; q->LabelY = at.y; q->dwLabel = now; }
	}
}

// The page. step 0 only asks; 1 he rang the bell; 2 a hit; 3 a miss; 4 it is his; 5 it ran off; 6 the page is done with it. trust: 0 to 100.
// Answers with the part (0 to 2) of the one near enough to hear the bell, or of the one in a try; -1 none.
// Module.ptWildFar: how far the nearest one is, -1 none here
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Wild( int step , int trust )
{
	int best = -1; float d = 1e9f;
	if ( step==6 ) dwCalled = 0;
	if ( lpCurPlayer && GameMode==2 )
		for ( int i=0; i<WILD_MAX; i++ ) {
			WILD *w = &Wild[i];
			if ( !w->Kind || !w->q.Here || w->Act==WILD_GONE || w->Act==WILD_AWAY ) continue;
			float f = w->Act!=WILD_IDLE ? 0 : WildFar( w );
			if ( f<d ) { d = f; best = i; }
		}
	EM_ASM( { Module['ptWildFar'] = $0; } , best<0 ? -1 : (int)d );
	if ( best<0 ) return -1;
	WILD *w = &Wild[best];
	if ( step>=1 && step<=5 ) {
		w->Trust = (float)( trust<0 ? 0 : trust>100 ? 100 : trust );
		if ( step==1 ) dwCalled = GetCurrentTime()|1;
		if ( step<=2 ) { w->q.ovx = 1; w->q.ovz = 0; }
		if ( step==4 ) { w->q.ovx = 5; w->q.ovz = 0; }
		if ( step==5 ) { w->Side = atan2f( (float)lpCurPlayer->pX/fONE-w->q.x , (float)lpCurPlayer->pZ/fONE-w->q.z ); w->q.ovx = 0; }
		static const int Act[6] = { 0 , WILD_CALLED , WILD_CALLED , WILD_SHY , WILD_WON , WILD_AWAY };
		WildSet( w , Act[step] );
	}
	return w->Act!=WILD_IDLE || d<WILD_BELL ? best : -1;
}

// ---- fetching ----
// Everything on the ground here, as this game saw it come
struct PET_SEEN { int Code, X, Z, Tries, Thrown; DWORD dwSince, dwNot; };	// dwNot: it leaves it alone until then
static PET_SEEN	Seen[DISP_ITEM_MAX];
static int		WantItem = -1;		// the one it goes for, in scItems
static DWORD	dwWant = 0, dwThere = 0, dwThrown = 0;

void PtPet_Thrown()	{ dwThrown = GetCurrentTime()|1; }		// he threw something away himself (netplay.cpp)

// About the level of each number of the item table ("WA124": 24)
static int ItemLevel( int n )
{
	static const unsigned char Level[39] = { 1, 1, 3, 6, 8, 10, 12, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 108, 112, 116, 120, 124, 128, 132, 135, 137, 140, 142, 144, 146 };
	return n<39 ? Level[n] : 150;
}

enum { THING_GOLD, THING_SMALL, THING_GEAR, THING_OTHER };
static int Thing( int code )
{
	DWORD two = (DWORD)code & sinITEM_MASK2, one = (DWORD)code & sinITEM_MASK1;
	if ( two==sinGG1 ) return THING_GOLD;
	if ( one==( sinPM1&sinITEM_MASK1 ) || two==sinOS1 ) return THING_SMALL;
	return one==( sinWA1&sinITEM_MASK1 ) || one==( sinDA1&sinITEM_MASK1 ) || one==( sinOR1&sinITEM_MASK1 ) ? THING_GEAR : THING_OTHER;
}

static int Rare( int code )
{
	static const unsigned char Sheltom[20] = { 1, 5, 12, 20, 30, 40, 45, 50, 55, 60, 70, 80, 90, 100, 100, 102, 104, 106, 106, 108 };
	int what = Thing( code ), n = ( code>>8 ) & 0xFF, mine = lpCurPlayer->smCharInfo.Level;
	if ( what==THING_GOLD || ( (DWORD)code & sinITEM_MASK1 )==( sinPM1&sinITEM_MASK1 ) ) return FALSE;
	if ( what==THING_OTHER ) return TRUE;
	if ( what==THING_SMALL ) return n>=20 || Sheltom[n]>=( mine>100 ? 100 : mine );
	return ItemLevel( n )>=( mine+5>135 ? 135 : mine+5 );
}

int PtLoot_Wants( int code , int mask )
{
	DWORD two = (DWORD)code & sinITEM_MASK2, one = (DWORD)code & sinITEM_MASK1;
	int what = Thing( code );
	if ( what==THING_GOLD ) return mask & LOOT_GOLD;
	if ( one==( sinPM1&sinITEM_MASK1 ) ) return mask & LOOT_POTION;
	if ( what==THING_OTHER || two==sinFO1 || two==sinSE1 || two==sinPR1 ) return mask & LOOT_OTHER;
	int bit = two==sinOS1 ? LOOT_SHELTOM : one==( sinWA1&sinITEM_MASK1 ) ? LOOT_WEAPON : one==( sinDA1&sinITEM_MASK1 ) ? LOOT_ARMOR : LOOT_JEWEL;
	return ( mask & bit ) && ( !( mask & LOOT_GOOD ) || Rare( code ) );
}

static int Gold( scITEM *lpItem )	{ return atoi( lpItem->szName ); }

// Would it go for this one? (AutoHunt.cpp asks too, to leave it to the pet)
static int Takes( int i , DWORD now )
{
	scITEM *t = &scItems[i]; PET_SEEN *e = &Seen[i];
	if ( !t->Flag || !t->ItemCode || e->Code!=t->ItemCode || e->X!=t->pX || e->Z!=t->pZ || e->Thrown || e->Tries>=PET_TRIES || ( e->dwNot && (int)( e->dwNot-now )>0 ) ) return FALSE;
	if ( !PtLoot_Wants( t->ItemCode , FetchMask ) ) return FALSE;
	float dx = (float)( t->pX-lpCurPlayer->pX )/fONE, dz = (float)( t->pZ-lpCurPlayer->pZ )/fONE, reach = PET_REACH*( 3+Mine.Stage )/3;
	if ( dx*dx + dz*dz>reach*reach || abs( t->pY-lpCurPlayer->pY )>110*fONE ) return FALSE;
	return Thing( t->ItemCode )!=THING_GOLD || sinChar->Money<=sinMoneyLimit()-Gold( t );
}

static int Working()		// the one beside him is up to it, and he lets it
{
	return Mine.Kind && FetchMask && !InTown( lpCurPlayer );
}

int PtPet_WillFetch( scITEM *lpItem )
{
	int i = (int)( lpItem-scItems );
	return GameMode==2 && i>=0 && i<DISP_ITEM_MAX && Working() && Takes( i , GetCurrentTime() );
}

int PtLoot_WasThrown( scITEM *lpItem )
{
	int i = (int)( lpItem-scItems );
	return i>=0 && i<DISP_ITEM_MAX && Seen[i].Code==lpItem->ItemCode && Seen[i].X==lpItem->pX && Seen[i].Z==lpItem->pZ && Seen[i].Thrown;
}

// Room and strength for it. When there is none it is left alone for 15 seconds; the others are not
static int Room( int i , DWORD now )
{
	if ( Thing( scItems[i].ItemCode )==THING_GOLD ) return TRUE;
	if ( sinChar->Weight[0]<sinChar->Weight[1] && PtWeb_BagRoom( (DWORD)scItems[i].ItemCode )==1 ) return TRUE;
	Seen[i].dwNot = ( now+15000 )|1;
	return FALSE;
}

static PET *MyPet()
{
	for ( int i=0; i<nPet; i++ ) if ( !lstrcmpi( Pet[i].Owner , lpCurPlayer->smCharInfo.szName ) ) return &Pet[i];
	return NULL;
}

static int Fetching( PET *q , float *x , float *z )		// Walk(): where to
{
	if ( !q->Fetch || WantItem<0 ) return FALSE;
	*x = (float)scItems[WantItem].pX/fONE; *z = (float)scItems[WantItem].pZ/fONE;
	return TRUE;
}

// He has just let another player's drop fall there? One that stands nearer to it has the first eight seconds
static int OthersOwn( scITEM *t , DWORD age )
{
	if ( age>8000 ) return FALSE;
	__int64 dx = ( t->pX-lpCurPlayer->pX )>>FLOATNS, dz = ( t->pZ-lpCurPlayer->pZ )>>FLOATNS, mine = dx*dx+dz*dz;
	for ( int i=0; i<OTHER_PLAYER_MAX; i++ ) {
		smCHAR *o = &chrOtherPlayer[i];
		if ( !o->Flag || o==lpCurPlayer || o->smCharInfo.State!=smCHAR_STATE_USER || o->PartyFlag ) continue;
		dx = ( t->pX-o->pX )>>FLOATNS; dz = ( t->pZ-o->pZ )>>FLOATNS;
		if ( dx*dx+dz*dz<mine && dx*dx+dz*dz<220*220 ) return TRUE;
	}
	return FALSE;
}

// The same request as his own click (playmain.cpp)
static DWORD dwBrings = 0;
int PtPet_Brings()		{ return dwBrings && GetCurrentTime()-dwBrings<3000; }

static void PickUp( int i )
{
	scITEM *t = &scItems[i];
	smTRANS_ACITON_ITEM a;
	a.code = smTRANSCODE_PUTITEM; a.size = sizeof(a);
	a.x = t->pX; a.y = t->pY; a.z = t->pZ;
	a.lpStgArea = t->lpStgArea;
	smWINSOCK *lpsmSock = GetServerSock( t->ServerCode );
	if ( lpsmSock ) lpsmSock->Send2( (char *)&a , a.size , TRUE );
	Seen[i].Tries++; Seen[i].dwNot = ( GetCurrentTime()+( Seen[i].Tries<2 ? 4000 : 15000 ) )|1;		// still there after that (two things lie on one spot, the bag was busy): again, and then his own click
}

// The character's own choice (AutoHunt.LootMask), with the hunt on or off: what of it lies at his feet he picks up standing
// or walking, one at a time. What the pet goes for is the pet's, and what he throws away stays there
static void HandsTick( DWORD now , int dead )
{
	static DWORD dwLook = 0;
	if ( !AutoHunt.Hands || !AutoHunt.LootMask || dead || now-dwLook<300 || now-dwEntered<3000 ) return;
	dwLook = now;
	if ( InTown( lpCurPlayer ) || cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag || CheckRecvTrnsItemQue()!=TRUE ) return;
	int best = -1; __int64 near_ = (__int64)HANDS_REACH*HANDS_REACH;
	for ( int i=0; i<DISP_ITEM_MAX; i++ ) {
		scITEM *t = &scItems[i]; PET_SEEN *e = &Seen[i];
		if ( !t->Flag || !t->ItemCode || e->Code!=t->ItemCode || e->X!=t->pX || e->Z!=t->pZ || e->Thrown || ( e->Tries>=PET_TRIES && e->Tries<9 ) || e->Tries>11 || ( e->dwNot && (int)( e->dwNot-now )>0 ) ) continue;		// 9: the pet could not get there
		if ( t==lpMsTraceItem || i==WantItem || !PtLoot_Wants( t->ItemCode , AutoHunt.LootMask ) || abs( t->pY-lpCurPlayer->pY )>110*fONE ) continue;
		__int64 dx = ( t->pX-lpCurPlayer->pX )>>FLOATNS, dz = ( t->pZ-lpCurPlayer->pZ )>>FLOATNS, d = dx*dx+dz*dz;
		if ( d>=near_ || PtPet_WillFetch( t ) || OthersOwn( t , now-e->dwSince ) ) continue;
		if ( Thing( t->ItemCode )==THING_GOLD && sinChar->Money>sinMoneyLimit()-Gold( t ) ) continue;
		near_ = d; best = i;
	}
	if ( best>=0 && Room( best , now ) ) PickUp( best );
}

static void FetchTick( DWORD now , int dead )
{
	static DWORD dwLook = 0, dwTold = 0;
	PET *q = MyPet();
	if ( now-dwLook>200 ) {
		dwLook = now;
		for ( int i=0; i<DISP_ITEM_MAX; i++ ) {
			scITEM *t = &scItems[i]; PET_SEEN *e = &Seen[i];
			if ( !t->Flag || !t->ItemCode ) { e->Code = 0; continue; }
			if ( e->Code==t->ItemCode && e->X==t->pX && e->Z==t->pZ ) continue;
			e->Code = t->ItemCode; e->X = t->pX; e->Z = t->pZ; e->Tries = e->Thrown = 0; e->dwSince = now; e->dwNot = 0;
			__int64 dx = ( t->pX-lpCurPlayer->pX )>>FLOATNS, dz = ( t->pZ-lpCurPlayer->pZ )>>FLOATNS;
			if ( dwThrown && now-dwThrown<4000 && dx*dx+dz*dz<110*110 ) e->Thrown = TRUE;		// he does not want it: it stays there
			else if ( Mine.Kind && now-dwEntered>8000 && !InTown( lpCurPlayer ) && dx*dx+dz*dz<500*500 && Rare( t->ItemCode ) && !OthersOwn( t , 0 ) ) {
				static DWORD dwRare = 0;
				if ( !dwRare || now-dwRare>20000 ) { dwRare = now|1; SayRare( t->szName ); }
			}
		}
	}
	if ( q ) q->Fetch = FALSE;
	if ( dead || !Working() ) { WantItem = -1; return; }
	if ( WantItem>=0 && ( !Takes( WantItem , now ) || now-dwWant>7000 ) ) {
		if ( now-dwWant>7000 ) Seen[WantItem].Tries = 9;			// it cannot get there
		WantItem = -1;
	}
	int seen = q && q->Here && now-q->dwLast<600;		// on the screen; otherwise only the time it would take
	if ( WantItem<0 ) {
		float x = seen ? q->x : (float)lpCurPlayer->pX/fONE, z = seen ? q->z : (float)lpCurPlayer->pZ/fONE, best = 1e12f;
		for ( int i=0; i<DISP_ITEM_MAX; i++ ) {
			scITEM *t = &scItems[i];
			if ( !Takes( i , now ) || t==lpMsTraceItem || OthersOwn( t , now-Seen[i].dwSince ) ) continue;
			float dx = (float)t->pX/fONE-x, dz = (float)t->pZ/fONE-z, d = dx*dx + dz*dz;
			if ( d<best ) { best = d; WantItem = i; }
		}
		if ( WantItem<0 ) return;
		dwWant = now; dwThere = 0;
		// one look in the bag, when it sets out
		if ( !Room( WantItem , now ) ) {
			WantItem = -1;
			if ( !dwTold || now-dwTold>180000 ) { dwTold = now|1; SayFull(); }
			return;
		}
	}
	if ( q ) q->Fetch = TRUE;
	scITEM *t = &scItems[WantItem];
	int there;
	if ( seen ) { float dx = (float)t->pX/fONE-q->x, dz = (float)t->pZ/fONE-q->z; there = dx*dx + dz*dz<14*14; }
	else there = now-dwWant>1800;
	if ( !there ) return;
	if ( !dwThere ) dwThere = now|1;
	if ( now-dwThere<160 || CheckRecvTrnsItemQue()!=TRUE ) return;		// it bends down; and one at a time
	dwBrings = now|1;
	PickUp( WantItem );
	WantItem = -1;
}

// The page's choice for the pet, when the server does not keep it (an older one)
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PetLoot( int mask )
{
	PageMask = mask<0 ? -1 : mask & 255;
	if ( mask>=0 ) FetchMask = PageMask;
}

// ---- talking ----
// The dragon talks; the others only make themselves understood. One balloon at a time, and never two in a row at once.
static char		szSay[2][160];			// waiting, and shown
static int		SayMs = 0;
static DWORD	dwSay = 0, dwSaid = 0;	// until when; when the last one ended

// The game's letters are one byte each
static void Letters( const char *s , char *out , int size )
{
	int n = 0;
	while ( *s && n<size-1 ) {
		unsigned char c = (unsigned char)*s++;
		if ( ( c&0xE0 )==0xC0 && ( (unsigned char)*s&0xC0 )==0x80 ) c = (unsigned char)( ( c&3 )<<6 | ( *s++&0x3F ) );
		out[n++] = (char)c;
	}
	out[n] = 0;
}

static void Say( const char *szUtf8 , int ms )
{
	Letters( szUtf8 , szSay[0] , sizeof(szSay[0]) );
	SayMs = ms;
}

static int Dragon()	{ return Mine.Kind && Mine.Kind<=PET_STARTERS; }

static void SayRare( const char *szItem )		// szItem: already in the game's letters
{
	char name[64];
	lstrcpyn( name , szItem , 40 );
	if ( Dragon() ) { Say( "Olha! Caiu coisa boa: " , 5000 ); lstrcat( szSay[0] , name ); }
	else { Say( "*fica agitado* " , 5000 ); lstrcat( szSay[0] , name ); }
}
static void SayFull()
{
	Say( Dragon() ? "Sua mochila está cheia. Parei de pegar, para não perder nada." : "*volta sem nada: a mochila está cheia*" , 6500 );
}
static void Smell( int degrees )
{
	PET *q = lpCurPlayer ? MyPet() : NULL;
	if ( !q || !Mine.Kind ) return;
	q->Smell = degrees*3.14159265f/180;
	q->dwSmell = ( GetCurrentTime()+14000 )|1;
	Say( Dragon() ? "Senti um cheiro estranho ali..." : "*para e fareja o ar*" , 6500 );
}

static const char *Reached( int level )		// what the dragon says at some levels (aventura.md)
{
	switch ( level ) {
	case 10:	return "Posso ficar? Eu já sei buscar ouro.";
	case 12:	return "O Santuário lembra de você.";
	case 20:	return "Você já é outro guerreiro.";
	case 25:	return "Alguém que corre mais que eu? Duvido.";
	case 40:	return "Agora você também voa.";
	case 45:	return "Uma casa para voltar.";
	case 60:	return "Sem o teste da sua classe, você para no 100.";
	case 80:	return "Em Navisko há sete pontos que são seus.";
	case 100:	return "Hoje quem ensina é você.";
	case 120:	return "Lá embaixo eu não consigo voar.";
	case 140:	return "Os melhores itens caem daqui para baixo.";
	case 145:	return "Voltamos ao nosso jardim.";
	case 150:	return "Esse ninguém vence sozinho. Nem eu.";
	}
	static const char *any[] = { "Subimos! Eu vi o golpe.", "Mais um nível! Eu contei.", "Você está mais forte. Eu também!", "Isso! E agora, para onde?" };
	return level<=20 || level%5==0 ? any[rand()%4] : NULL;		// not every time: it would tire him
}

static void TalkTick( DWORD now )
{
	static int level = 0, greeted = FALSE;
	static DWORD entered = 0;
	if ( entered!=dwEntered ) { entered = dwEntered; level = 0; greeted = FALSE; szSay[0][0] = 0; dwSay = 0; }		// another character, or in again
	int is = lpCurPlayer->smCharInfo.Level;
	if ( Mine.Kind && !greeted && !Scene && now-dwEntered>7000 ) {
		static const char *hi[] = { "Você voltou! Eu esperei aqui.", "Que bom que você voltou!", "Senti a sua falta. Vamos?", "Pronto para mais um dia?" };
		greeted = TRUE;
		if ( Dragon() ) Say( is==1 ? "Vamos marcar o nosso primeiro lugar?" : hi[rand()%4] , 6000 );
	}
	if ( level && is>level && Dragon() ) { const char *s = Reached( is ); if ( s ) Say( s , 6000 ); }
	level = is;
	if ( dwSay && (int)( dwSay-now )<=0 ) { dwSay = 0; dwSaid = now; }
	if ( !dwSay && szSay[0][0] && now-dwSaid>400 ) {
		lstrcpy( szSay[1] , szSay[0] ); szSay[0][0] = 0;
		dwSay = ( now+SayMs )|1;
	}
}

// The scene of the meeting, a step at a time (SCENE_). The first one looks for the side with the most room to come from and
// answers with it, in degrees; -1: there is no dragon to be seen yet. SCENE_OFF gives everything back.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_PetScene( int step )
{
	PET *q = lpCurPlayer && GameMode==2 ? MyPet() : NULL;
	if ( step<=SCENE_OFF || step>SCENE_BACK || !q || !Dragon() || PetRes[q->Now.Kind].Loaded<=0 ) {
		if ( Scene && q ) { q->dwStill = GetCurrentTime(); q->StrollX = q->StrollZ = 0; }
		if ( Scene && lpCurPlayer ) {
			// the game's own camera begins on a side with nothing before it, and he looks that way: the automatic camera
			// goes behind him
			float x = (float)lpCurPlayer->pX/fONE, y = (float)lpCurPlayer->pY/fONE + 30, z = (float)lpCurPlayer->pZ/fONE, best = -1;
			for ( int i=0; i<8; i++ ) {
				float to = SceneTo + ( i&1 ? -1 : 1 )*( ( i+1 )/2 )*0.7853982f, open = 0;
				for ( int k=0; k<3; k++ ) open += Open( x , y , z , x-sinf( to )*90*( k+1 ) , y+75*( k+1 )+( k==2 )*60 , z-cosf( to )*90*( k+1 ) );
				if ( open>best+0.05f ) { best = open; any = (int)( to*ANGLE_360/6.2831853f ) & ANGCLIP; }
			}
			lpCurPlayer->Angle.y = any;
		}
		Scene = SCENE_OFF; Hops = 0;
		return -1;
	}
	if ( !Scene ) {
		float face = Rad( lpCurPlayer->Angle.y & ANGCLIP ), best = -1000, to = face, away = 60;
		Scene = SCENE_NEAR;
		for ( int i=0; i<16; i++ ) {			// before him first, then more and more to his sides; where the camera sees them both
			float room = Clear( SceneTo = face + ( i&1 ? -1 : 1 )*( ( i+1 )/2 )*0.3926991f );
			SceneFar = room-10>140 ? 140 : room-10<60 ? 60 : room-10;
			float left = SceneView( SceneTo+1.19f , 0.14f , 108 , 24 , 0.5f ), right = SceneView( SceneTo-1.19f , 0.14f , 108 , 24 , 0.5f );
			float worth = ( room<100 ? room : 100 )*0.8f + SceneView( SceneTo+0.25f , 0.23f , 118 , 30 , 0.3f )*70 + ( left>right ? left : right )*90 - i*2;
			if ( worth>best ) { best = worth; to = SceneTo; away = SceneFar; }
		}
		SceneTo = to; SceneFar = away;
	}
	if ( step==SCENE_HIDDEN ) {
		q->Here = TRUE;
		q->x = (float)lpCurPlayer->pX/fONE + sinf( SceneTo )*SceneFar; q->z = (float)lpCurPlayer->pZ/fONE + cosf( SceneTo )*SceneFar;
		q->y = Ground( q->x , (float)lpCurPlayer->pY/fONE , q->z );
		q->vx = q->vz = 0; q->Turn = SceneTo+3.14159265f;
		q->dwSmell = 0;
	}
	SceneRound = 0;
	Scene = step;
	int degrees = (int)( SceneTo*57.29578f )%360;
	return degrees<0 ? degrees+360 : degrees;
}

// During the scene, before the camera goes to a place: how much of the way from there to them is free, 0 to 1 (the page tries
// another side, or comes nearer)
extern "C" EMSCRIPTEN_KEEPALIVE double PtWeb_PetSceneView( double yaw , double pitch , double dist , double height , double aim )
{
	if ( !Scene || !lpCurPlayer || GameMode!=2 ) return 1;
	return SceneView( (float)( yaw*0.017453293 ) , (float)( pitch*0.017453293 ) , (float)dist , (float)height , (float)aim );
}

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PetHop( int times )
{
	Hops = times<0 ? 0 : times>9 ? 9 : times;
	dwHop = GetCurrentTime();
}

// For the camera of the photo mode: where his companion is, fONE, so that the middle of its body is 24 over it, as his chest over his feet. FALSE: it has none on the screen
int PtPet_Spot( int *x , int *y , int *z )
{
	PET *q = MyPet();
	if ( !q || !q->Here ) return FALSE;
	*x = (int)( q->x*fONE ); *y = (int)( ( q->y+SceneBody-24 )*fONE ); *z = (int)( q->z*fONE );
	return TRUE;
}

// What the page wants the dragon to say in the world: Module.ptPetSays, up to 90 letters. 0: it is not a dragon, or not here
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_PetSay( int ms )
{
	char text[400];
	if ( !lpCurPlayer || GameMode!=2 || !Dragon() ) return 0;
	text[0] = 0;
	EM_ASM( { stringToUTF8( String( Module['ptPetSays'] || "" ).slice( 0 , 90 ) , $0 , $1 ); } , text , (int)sizeof(text) );
	if ( !text[0] ) return 0;
	Say( text , ms<1500 ? 1500 : ms>12000 ? 12000 : ms );
	return 1;
}

// The page, when he is about to leave (the window "Sair")
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_PetBye()
{
	if ( !lpCurPlayer || GameMode!=2 || !Dragon() ) return 0;
	Say( "Vou ficar aqui, esperando você voltar." , 9000 );
	dwSay = dwSaid = 0;
	return Mine.Kind;
}

static void Written( HDC hdc , int x , int y , char *text , int len , COLORREF color )
{
	static const int Edge[4][2] = { { 1 , 1 } , { -1 , 1 } , { 1 , -1 } , { -1 , -1 } };
	SetTextColor( hdc , RGB( 0 , 0 , 0 ) );
	for ( int i=0; i<4; i++ ) dsTextLineOut( hdc , x+Edge[i][0] , y+Edge[i][1] , text , len );
	SetTextColor( hdc , color );
	dsTextLineOut( hdc , x , y , text , len );
}

// The balloon: at most three lines, over the name
static void Balloon( HDC hdc , PET *q )
{
	char *line[3]; int len[3], n = 0; char *s = szSay[1];
	while ( *s && n<3 ) {
		int most = 34, l = lstrlen( s );
		if ( l>most && n<2 ) { int k = most; while ( k>12 && s[k]!=' ' ) k--; l = s[k]==' ' ? k : most; }
		line[n] = s; len[n++] = l;
		s += l; while ( *s==' ' ) s++;
	}
	for ( int i=0; i<n; i++ ) {
		SIZE size; size.cx = size.cy = 0;
		GetTextExtentPoint32( hdc , line[i] , len[i] , &size );
		Written( hdc , q->LabelX-( size.cx>>1 ) , q->LabelY-( size.cy+2 )*( n-i+( q->Name[0] ? 1 : 0 ) ) , line[i] , len[i] , RGB( 255 , 244 , 214 ) );
	}
}

void PtPet_Names()
{
	HDC hdc = NULL;
	DWORD now = GetCurrentTime();
	for ( int i=0; i<nPet; i++ ) {
		PET *q = &Pet[i];
		int talks = dwSay && szSay[1][0] && lpCurPlayer && !lstrcmpi( q->Owner , lpCurPlayer->smCharInfo.szName );
		if ( ( !q->Name[0] && !talks ) || !q->dwLabel || now-q->dwLabel>200 ) continue;
		if ( !hdc ) {
			lpDDSBack->GetDC( &hdc );
			if ( !hdc ) return;
			SelectObject( hdc , hFont );
			SetBkMode( hdc , TRANSPARENT );
		}
		if ( talks ) Balloon( hdc , q );
		if ( !q->Name[0] ) continue;
		int len = lstrlen( q->Name );
		SIZE size;
		size.cx = size.cy = 0;
		GetTextExtentPoint32( hdc , q->Name , len , &size );
		int x = q->LabelX-( size.cx>>1 ), y = q->LabelY-size.cy;
		SetTextColor( hdc , RGB( 0 , 0 , 0 ) );
		dsTextLineOut( hdc , x+1 , y+1 , q->Name , len );
		SetTextColor( hdc , RGB( 236 , 208 , 138 ) );
		dsTextLineOut( hdc , x , y , q->Name , len );
	}
	for ( int i=0; i<WILD_MAX; i++ ) {
		PET *q = &Wild[i].q;
		if ( !Wild[i].Kind || !q->dwLabel || now-q->dwLabel>200 ) continue;
		if ( !hdc ) {
			lpDDSBack->GetDC( &hdc );
			if ( !hdc ) return;
			SelectObject( hdc , hFont );
			SetBkMode( hdc , TRANSPARENT );
		}
		static char text[] = "Animal perdido";
		SIZE size;
		size.cx = size.cy = 0;
		GetTextExtentPoint32( hdc , text , (int)sizeof(text)-1 , &size );
		Written( hdc , q->LabelX-( size.cx>>1 ) , q->LabelY-size.cy , text , (int)sizeof(text)-1 , RGB( 140 , 226 , 255 ) );
	}
	if ( hdc ) lpDDSBack->ReleaseDC( hdc );
}

#else
void PtPet_Line( const char * )	{}
void PtPet_Frame()				{}
void PtPet_Draw( smCHAR * )		{}
void PtPet_Names()				{}
int  PtPet_My( sPETNOW * )		{ return 0; }
int  PtPet_Dragon()				{ return 0; }
int  PtPet_Brings()				{ return 0; }
int  PtPet_HidesGuide()			{ return 0; }
int  PtPet_Calling()				{ return 0; }
int  PtPet_WillFetch( scITEM * )	{ return 0; }
int  PtLoot_Wants( int , int )	{ return 1; }
int  PtLoot_WasThrown( scITEM * )	{ return 0; }
void PtPet_Thrown()				{}
#endif
