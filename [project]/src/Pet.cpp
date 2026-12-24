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
// the same. What it can carry grows with its phase; what it may touch is his choice ("/pet_buscar").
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
#define PET_REACH		260.0f		// it goes for an item no farther from him than this; an awakened one, twice

// Clips: from the monster's own table (szModel is its .ini), or written here (dragons: x160 later)
struct PET_INFO {
	const char	*szModel;
	float		Tall;				// world units, as read; the size it is seen at comes from Body(). A person is about 60
	float		Fly;				// how high over the ground it hovers
	const char	*szTrail;			// behind it when it has awakened (level 30)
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

// What it may pick up, and which dragon he met first ("#PTPET|=|fetch;dragon")
static int		FetchMode = PET_FETCH_ALL, MyDragon = 0;
static int		NoDragon = FALSE, Met = FALSE;		// "#PTPET|*|0": he has none yet; Met: the server was told so
static DWORD	dwEntered = 0;

static void Say( const char *szUtf8 , int ms );
static void Smell( int degrees );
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
	if ( !name[1] && ( name[0]=='=' || name[0]=='*' || name[0]=='!' ) ) {
		int a = 0, b = 0;
		sscanf( bar+1 , "%d;%d" , &a , &b );
		if ( name[0]=='=' ) { FetchMode = a<PET_FETCH_NONE || a>PET_FETCH_ALL ? PET_FETCH_ALL : a; MyDragon = b<0 || b>PET_STARTERS ? 0 : b; NoDragon = FALSE; if ( MyDragon && cHelpPet.PetKind ) cHelpPet.PetKind = MyDragon; }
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
	if ( !lpCurPlayer || GameMode!=2 ) { lastField = -2; nPet = 0; Known = FALSE; Tries = 0; Mine.Kind = 0; dwMyWait = 0; NoDragon = Met = FALSE; MyDragon = 0; dwEntered = 0; return; }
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
	TalkTick( now );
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
	if ( tall<8 ) tall = 8;
	float scale = PetInfo[n].Tall/tall;
	r->Scale = (int)( scale*fONE );
	r->High = tall*scale;
	r->Wide = wide*scale;
	for ( int c=0; c<CLIPS; c++ ) Measure( r , c , scale );
	return TRUE;
}

// How big it is seen, as times its table size. The young one fits in his lap; the jovem comes to his waist, the adulto
// over his shoulder, and the desperto is bigger than he is. Between two phases it grows a little with every level. In a
// town, in a crowd and on a phone the big ones shrink, or nobody would see the picture.
static float Body( PET_RES *r , const sPETNOW &n , int town )
{
	static const float High[4][2] = { { 26 , 32 } , { 36 , 45 } , { 54 , 62 } , { 76 , 76 } };
	static const float Wide[4] = { 26 , 36 , 48 , 62 };
	int stage = n.Stage;
	float high = High[stage][0] + ( High[stage][1]-High[stage][0] )*( n.Level%10 )/9.0f;
	float wide = Wide[stage]*( sinPetBonus[n.Kind].Rarity==PET_ULTIMATE ? 1.15f : 1 );
	float most = DispCharLimitMode || ( town && Phone() ) ? 34.0f : town ? 46.0f : Phone() ? 58.0f : 99.0f;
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
	float near_ = PET_NEAR + ( wide<60 ? wide : 60 )*0.6f;		// the big ones a little farther
	if ( c==lpCurPlayer ? Mount_Riding()>=0 : c->MountIdx>0 ) near_ += 20;
	float dx = ox-q->x, dz = oz-q->z, far_ = sqrtf( dx*dx + dz*dz );
	if ( !q->Here || far_>( q->Fetch ? PET_LOST*2 : PET_LOST ) || fabsf( oy-q->y )>220 ) {
		q->Head = q->Turn = q->Look = face;
		q->x = ox + cosf( face )*near_ - sinf( face )*near_*0.45f; q->z = oz - sinf( face )*near_ - cosf( face )*near_*0.45f; q->y = oy;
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

	// where to: at his right, half a step behind
	float s = sinf( q->Head ), h = cosf( q->Head );
	float tx = ox + h*near_ - s*near_*0.45f, tz = oz - s*near_ - h*near_*0.45f, look = q->Head;
	float gain = 2.6f, top = sqrtf( q->ovx*q->ovx + q->ovz*q->ovz )*1.5f + 90 + far_*0.7f, quick = 0.18f, ax = 0, az = 0;
	int looking = FALSE;
	float ix, iz;
	int fetching = Fetching( q , &ix , &iz );
	smCHAR *foe = Foe( q , c , state , now );
	if ( fetching ) { foe = NULL; q->dwSmell = 0; }
	if ( !foe ) q->Act = ACT_NONE;
	if ( fetching ) {								// something on the ground, for its owner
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
	if ( !foe && !fetching && far_<near_*0.6f && far_>0.1f ) { wx -= dx/far_*60; wz -= dz/far_*60; }		// not through him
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

void PtPet_Draw( smCHAR *c )
{
	if ( !nPet || !lpCurPlayer || GameMode!=2 || !c->MotionInfo || c->MotionInfo->State==CHRMOTION_STATE_DEAD ) return;
	if ( c!=lpCurPlayer && ( DispCharLimitMode || Drawn>=( Phone() ? PET_DRAWN_PHONE : c->OnStageFieldState==FIELD_STATE_VILLAGE ? PET_DRAWN_TOWN : PET_DRAWN ) || c->PlayVanish>0 ) ) return;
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
	float want = Body( r , q->Now , c->OnStageFieldState==FIELD_STATE_VILLAGE );
	if ( fresh || q->Grown<=0 || !q->Here ) q->Grown = want;
	else q->Grown += ( want-q->Grown )*Near( dt , 0.5f );
	float grown = q->Grown, tall = r->High*grown;
	int flies = p->Fly>0;
	Walk( q , c , r , dt , tall , r->Wide*grown , flies , now );
	if ( fresh ) Light( q );
	Play( q , r , dt , grown );
	if ( q->Pop<1 ) { q->Pop += dt/0.45f; if ( q->Pop>1 ) q->Pop = 1; }
	float u = q->Pop-1, pop = 1 + 2.4f*u*u*u + 1.4f*u*u;				// a little past its size, and back

	POINT3D cam, camAngle, pos, angle;
	cam.x = smCHAR_CameraX; cam.y = smCHAR_CameraY; cam.z = smCHAR_CameraZ;
	camAngle.x = smCHAR_CameraAngX; camAngle.y = smCHAR_CameraAngY; camAngle.z = smCHAR_CameraAngZ;
	pos.x = (int)( q->x*fONE ); pos.y = (int)( q->y*fONE ); pos.z = (int)( q->z*fONE );
	if ( flies ) pos.y += (int)( ( p->Fly*( tall>50 ? 0.55f : 0.8f ) + 2.2f*sinf( (float)( now%4189 )*0.0015f ) + 1.1f*sinf( (float)( now%2731 )*0.0023f ) )*fONE );
	angle.x = (int)( q->Pitch*ANGLE_360/6.2831853f ) & ANGCLIP;
	angle.z = (int)( q->Bank*ANGLE_360/6.2831853f ) & ANGCLIP;
	angle.y = ( ANGLE_180 - (int)( q->Turn*ANGLE_360/6.2831853f ) ) & ANGCLIP;

	r->Mesh->Frame = q->Frame;
	r->Mesh->SetPosi( &pos , &angle );
	Passing( q , r , dt );
	int oldScale = smRender.ObjectVertexScale;
	smRender.ObjectVertexScale = (int)( r->Scale*grown*( pop>0.05f ? pop : 0.05f ) );
	int seen;
	if ( r->Parts.ModelNameCnt>0 ) {
		char *names[4] = { r->Parts.szModelName[0] , r->Parts.szModelName[1] , r->Parts.szModelName[2] , r->Parts.szModelName[3] };
		seen = r->Mesh->ChoiseRenderD3D( &cam , &camAngle , names , r->Parts.ModelNameCnt );
	}
	else seen = r->Mesh->RenderD3D( &cam , &camAngle );
	smRender.ObjectVertexScale = oldScale;
	if ( !seen ) return;

	if ( stage>=3 && q->Moving ) Mount_DrawTrail( q , p->szTrail , pos );
	if ( q->Name[0] || c==lpCurPlayer ) {
		RECT rect; POINT at;
		smRender.SetCameraPosi( cam.x , cam.y , cam.z , camAngle.x , camAngle.y , camAngle.z );
		int z = smRender.GetRect2D( pos.x , pos.y+(int)( ( tall+8 )*fONE ) , pos.z , 16*fONE , 16*fONE , &rect , &at );
		if ( z>=32*fONE && z<7*64*fONE ) { q->LabelX = at.x; q->LabelY = at.y; q->dwLabel = now; }
	}
}

// ---- fetching ----
// Everything on the ground here, as this game saw it come
struct PET_SEEN { int Code, X, Z, Tries; DWORD dwSince, dwNot; };	// dwNot: it leaves it alone until then
static PET_SEEN	Seen[DISP_ITEM_MAX];
static int		WantItem = -1;		// the one it goes for, in scItems
static DWORD	dwWant = 0, dwThere = 0, dwThrown = 0, dwNoRoom = 0;

void PtPet_Thrown()	{ dwThrown = GetCurrentTime()|1; }		// he threw something away himself (netplay.cpp)

// About the level of each number of the item table ("WA124": 24)
static int ItemLevel( int n )
{
	static const unsigned char Level[39] = { 1, 1, 3, 6, 8, 10, 12, 15, 20, 25, 30, 35, 40, 45, 50, 55, 60, 65, 70, 75, 80, 85, 90, 95, 100, 105, 108, 112, 116, 120, 124, 128, 132, 135, 137, 140, 142, 144, 146 };
	return n<39 ? Level[n] : 150;
}

enum { THING_GOLD, THING_SMALL, THING_GEAR, THING_OTHER };		// each phase carries one more of them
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

static int Gold( scITEM *lpItem )	{ return atoi( lpItem->szName ); }

// Would it go for this one? (AutoHunt.cpp asks too, to leave it to the pet)
static int Takes( int i , DWORD now )
{
	scITEM *t = &scItems[i]; PET_SEEN *e = &Seen[i];
	if ( !t->Flag || !t->ItemCode || e->Code!=t->ItemCode || e->X!=t->pX || e->Z!=t->pZ || e->Tries>=2 || ( e->dwNot && (int)( e->dwNot-now )>0 ) ) return FALSE;
	int what = Thing( t->ItemCode );
	if ( what>Mine.Stage || ( FetchMode==PET_FETCH_RARE && !Rare( t->ItemCode ) ) ) return FALSE;
	float dx = (float)( t->pX-lpCurPlayer->pX )/fONE, dz = (float)( t->pZ-lpCurPlayer->pZ )/fONE, reach = PET_REACH*( Mine.Stage>=3 ? 2 : 1 );
	if ( dx*dx + dz*dz>reach*reach || abs( t->pY-lpCurPlayer->pY )>110*fONE ) return FALSE;
	if ( what==THING_GOLD ) return sinChar->Money<=sinMoneyLimit()-Gold( t );
	return !dwNoRoom || now-dwNoRoom>15000;
}

static int Working()		// the one beside him is up to it, and he lets it
{
	return Mine.Kind && FetchMode!=PET_FETCH_NONE && lpCurPlayer->OnStageFieldState!=FIELD_STATE_VILLAGE;
}

int PtPet_WillFetch( scITEM *lpItem )
{
	int i = (int)( lpItem-scItems );
	return GameMode==2 && i>=0 && i<DISP_ITEM_MAX && Working() && Takes( i , GetCurrentTime() );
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
	dwBrings = GetCurrentTime()|1;
	scITEM *t = &scItems[i];
	smTRANS_ACITON_ITEM a;
	a.code = smTRANSCODE_PUTITEM; a.size = sizeof(a);
	a.x = t->pX; a.y = t->pY; a.z = t->pZ;
	a.lpStgArea = t->lpStgArea;
	smWINSOCK *lpsmSock = GetServerSock( t->ServerCode );
	if ( lpsmSock ) lpsmSock->Send2( (char *)&a , a.size , TRUE );
	Seen[i].Tries++; Seen[i].dwNot = ( GetCurrentTime()+6000 )|1;		// still there after that: once more, and then his own hands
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
			e->Code = t->ItemCode; e->X = t->pX; e->Z = t->pZ; e->Tries = 0; e->dwSince = now; e->dwNot = 0;
			__int64 dx = ( t->pX-lpCurPlayer->pX )>>FLOATNS, dz = ( t->pZ-lpCurPlayer->pZ )>>FLOATNS;
			if ( dwThrown && now-dwThrown<4000 && dx*dx+dz*dz<110*110 ) e->Tries = 9;		// he does not want it: it stays there
			else if ( Mine.Kind && now-dwEntered>8000 && lpCurPlayer->OnStageFieldState!=FIELD_STATE_VILLAGE && dx*dx+dz*dz<500*500 && Rare( t->ItemCode ) && !OthersOwn( t , 0 ) ) {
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
		if ( Thing( scItems[WantItem].ItemCode )!=THING_GOLD && ( sinChar->Weight[0]>=sinChar->Weight[1] || PtWeb_BagRoom( (DWORD)scItems[WantItem].ItemCode )!=1 ) ) {
			dwNoRoom = now|1; WantItem = -1;
			if ( !dwTold || now-dwTold>180000 ) { dwTold = now|1; SayFull(); }
			return;
		}
		dwNoRoom = 0;
	}
	if ( q ) q->Fetch = TRUE;
	scITEM *t = &scItems[WantItem];
	int there;
	if ( seen ) { float dx = (float)t->pX/fONE-q->x, dz = (float)t->pZ/fONE-q->z; there = dx*dx + dz*dz<14*14; }
	else there = now-dwWant>1800;
	if ( !there ) return;
	if ( !dwThere ) dwThere = now|1;
	if ( now-dwThere<160 || CheckRecvTrnsItemQue()!=TRUE ) return;		// it bends down; and one at a time
	PickUp( WantItem );
	WantItem = -1;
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
	if ( Mine.Kind && !greeted && now-dwEntered>7000 ) {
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
int  PtPet_WillFetch( scITEM * )	{ return 0; }
void PtPet_Thrown()				{}
#endif
