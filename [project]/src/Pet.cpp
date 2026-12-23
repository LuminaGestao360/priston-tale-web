// Pet.cpp - the companions ("Pets", pets.md): who has one on this map, and drawing it beside its owner.
//
// The server decides (SrcServer\Pets.cpp). The game asks "/pets_mapa" when the map changes and every 20 seconds, as
// for the auras (auravisual.cpp); the answer is "#PTPET|-|" and a line "#PTPET|player|kind|level;stage;star;hearts;hungry|name" for each.
// Nothing about them is on the server but that: each game walks them by itself, behind the owner it sees. Nobody
// can hurt them. When the owner strikes, they strike with him: what an Ataque pet adds is in his own blow (Pets_Damage).
//
// The bodies are the monsters' own, in copies of ours (a monster's skeleton is shared by all of its kind on the map),
// and the little dragons of the old beginner's guide. They are drawn from smCHAR::Draw, so the map's light and the
// shadows on the ground are the owner's.

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "field.h"
#include "fileread.h"
#include "drawsub.h"
#include "Mount.h"
#include "Pet.h"
#include "sinbaram\\sinLinkHeader.h"
#include "sinbaram\\sinPetBonus.h"

#ifdef PT_WEB
#include "hobaram\\HoNewParticleLinkHeader.h"

int sinCostumeBonus_Here();										// sinInvenTory.cpp: FALSE in the Torneio
short sinGetLife();												// sinSubMain.cpp
void sinSetLife( short Life );
int SendChatMessageToServer( char *szChatMessage );				// netplay.cpp
smPAT3D *smReadModel( char *file , char *szModelName );
smPAT3D *smReadModel_Bip( char *file );
extern int DispCharLimitMode;									// playmain.cpp: crowded, only the near ones are drawn
extern HFONT hFont;
extern int smCHAR_CameraAngX, smCHAR_CameraAngY, smCHAR_CameraAngZ;

#define PET_MAX			64			// known on the map
#define PET_DRAWN		12			// in one picture, at most...
#define PET_DRAWN_TOWN	8			// ...and in a town, where everybody meets
#define PET_WIDE		44.0f		// world units, from the middle to the tip of a wing
#define PET_WIDE_ULTIMATE	58.0f
#define PET_ASK_MS		20000
#define PET_WAIT_MS		4000		// until the first answer, so often...
#define PET_TRIES		15			// ...and so many times; then every PET_ASK_MS like the rest
#define PET_NEAR		34.0f		// world units: where it stands beside him
#define PET_FOLLOW		62.0f		// farther than this from its owner, it comes
#define PET_LOST		520.0f		// farther than this, it is simply there again

// Clips: from the monster's own table (szModel is its .ini), or written here (dragons: x160 later)
struct PET_INFO {
	const char	*szModel;
	float		Tall;				// world units when grown up; a person is about 60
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

enum { CLIP_STAND, CLIP_MOVE, CLIP_STRIKE, CLIPS };

struct PET_RES {
	int			Loaded;				// 0 not tried, 1 ok, -1 failed
	smPAT3D		*Bone, *Mesh;		// Bone may be the mesh itself
	_MODELGROUP	Parts;				// of the mesh, the ones to draw (0: all)
	int			Start[CLIPS], End[CLIPS];		// x160
	int			Scale;				// grown up: fONE is the model's own size
};
static PET_RES	PetRes[PET_KINDS+1];

struct PET {
	char	Owner[32], Name[16];
	sPETNOW	Now;
	int		Round;					// the answer it last came in
	int		Here;					// it has a place in the world
	float	x, y, z;				// world units
	float	Turn;					// degrees
	int		Moving, Clip, Frame;
	DWORD	dwLast;					// last drawn
	int		LabelX, LabelY; DWORD dwLabel;
};
static PET		Pet[PET_MAX];
static int		nPet = 0, Round = 0, Drawn = 0;
static DWORD	dwAsked = 0;
static int		Known = FALSE, Tries = 0;		// Known: the server has answered since he entered

// The player's own, for its bonus (sinInvenTory.cpp). An answer without his line takes it off, a moment later
static sPETNOW	Mine;				// Kind 0: none
static DWORD	dwMyWait = 0;

int PtPet_My( sPETNOW *lpNow )
{
	*lpNow = Mine;
	return Mine.Kind;
}

void PtPet_Line( const char *szLine )
{
	const char *p = szLine+7, *bar = strchr( p , '|' );
	char name[32];
	if ( !bar || bar==p || bar-p>=(int)sizeof(name) ) return;
	memcpy( name , p , bar-p ); name[bar-p] = 0;
	if ( name[0]=='-' && !name[1] ) { Known = TRUE; Round++; dwMyWait = GetCurrentTime() | 1; return; }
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
		memset( q , 0 , sizeof(*q) );
		lstrcpy( q->Owner , name );
	}
	else if ( q->Here && ( q->Now.Kind!=now.Kind || q->Now.Level<now.Level || q->Now.Stage<now.Stage || q->Now.Star<now.Star ) ) {			// another one called, or it has just grown
		POINT3D pos;
		pos.x = (int)( q->x*fONE ); pos.y = (int)( q->y*fONE ); pos.z = (int)( q->z*fONE );
		g_NewParticleMgr.Start( "MontariaMontar" , pos );
	}
	if ( q->Now.Kind!=now.Kind ) q->Clip = -1;
	q->Now = now; q->Round = Round;
	lstrcpyn( q->Name , bar3 ? bar3+1 : "" , sizeof(q->Name) );
}

void PtPet_Frame()
{
	static int lastField = -2;
	Drawn = 0;
	if ( !lpCurPlayer || GameMode!=2 ) { lastField = -2; nPet = 0; Known = FALSE; Tries = 0; Mine.Kind = 0; dwMyWait = 0; return; }
	DWORD now = GetCurrentTime();
	if ( dwMyWait && now-dwMyWait>2000 ) {			// the whole answer is in: who was not in it has none
		Mine.Kind = 0; dwMyWait = 0;
	}
	// the beginner's little guide goes home when he has one of his own
	if ( Mine.Kind && sinChar->Level<10 && cHelpPet.PetShow ) cHelpPet.ClosePet();
	// he falls: the one beside him is hurt too
	static int Fallen = FALSE;
	int dead = lpCurPlayer->MotionInfo && lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_DEAD;
	if ( dead && !Fallen && Mine.Kind && sinCostumeBonus_Here() ) {
		char szFell[16] = "/pet_caiu";
		SendChatMessageToServer( szFell );
	}
	Fallen = dead;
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
}

// ---- the bodies ----
static void SetClip( PET_RES *r , int n , int start , int end )
{
	r->Start[n] = start*160;
	r->End[n] = end>start ? end*160 : start*160+1;
}

// "char\monster\x\x.ASE" -> the .smd or .smb beside it: those are the files we ship
static smPAT3D *LoadPart( const char *szFile , int bones )
{
	char sz[MAX_PATH];
	lstrcpyn( sz , szFile , sizeof(sz)-4 );
	char *dot = strrchr( sz , '.' );
	if ( dot && !strchr( dot , '\\' ) ) *dot = 0;
	lstrcat( sz , bones ? ".smb" : ".smd" );
	smPAT3D *p = bones ? smReadModel_Bip( sz ) : smReadModel( sz , 0 );
	if ( !p ) printf( "[pet] could not read %s\n" , sz );
	return p;
}

static int LoadPet( int n )
{
	PET_RES *r = &PetRes[n];
	if ( r->Loaded ) return r->Loaded>0;
	r->Loaded = -1;
	static smMODELINFO info;		// large: not on the stack
	int dragon = n<=PET_STARTERS;
	char szMesh[MAX_PATH], szBone[MAX_PATH];
	if ( dragon ) {
		wsprintf( szMesh , "%s.ASE" , PetInfo[n].szModel );
		lstrcpy( szBone , "Effect\\LowLevelPet\\Pet_motion.ASE" );
	}
	else {
		char szIni[MAX_PATH];
		lstrcpy( szIni , PetInfo[n].szModel );
		if ( !smModelDecode( szIni , &info ) || !info.szModelFile[0] ) { printf( "[pet] no model %s\n" , szIni ); return FALSE; }
		lstrcpy( szMesh , info.szModelFile );
		lstrcpy( szBone , info.szMotionFile );
	}
	smPAT3D *lpOldPhysique = smASE_GetPhysique();
	if ( szBone[0] && !( r->Bone = LoadPart( szBone , TRUE ) ) ) return FALSE;
	smASE_SetPhysique( r->Bone );
	r->Mesh = LoadPart( szMesh , FALSE );
	smASE_SetPhysique( lpOldPhysique );
	if ( !r->Mesh ) return FALSE;
	if ( !r->Bone ) r->Bone = r->Mesh;
	ReadTextures();

	if ( dragon ) {
		SetClip( r , CLIP_STAND , 80 , 230 );
		SetClip( r , CLIP_MOVE , 10 , 70 );
		if ( n<=2 ) SetClip( r , CLIP_STRIKE , 240 , 300 );
		else SetClip( r , CLIP_STRIKE , 310 , 370 );
	}
	else {
		static const DWORD Want[CLIPS][2] = {
			{ CHRMOTION_STATE_STAND, CHRMOTION_STATE_WALK }, { CHRMOTION_STATE_WALK, CHRMOTION_STATE_RUN }, { CHRMOTION_STATE_ATTACK, CHRMOTION_STATE_STAND } };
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
	// the big monsters come down to the size of a companion: neither tall nor wide enough to be in the way
	float tall = (float)r->Mesh->SizeHeight/fONE, wide = (float)r->Mesh->SizeWidth/fONE;
	if ( tall<8 ) tall = 8;
	float scale = PetInfo[n].Tall/tall;
	float most = sinPetBonus[n].Rarity==PET_ULTIMATE ? PET_WIDE_ULTIMATE : PET_WIDE;
	if ( wide*scale>most ) scale = most/wide;
	r->Scale = (int)( scale*fONE );
	printf( "[pet] %d: tall %d wide %d scale %d, clips %d-%d %d-%d %d-%d\n" , n , (int)tall , r->Mesh->SizeWidth/fONE , r->Scale ,
		r->Start[0]/160 , r->End[0]/160 , r->Start[1]/160 , r->End[1]/160 , r->Start[2]/160 , r->End[2]/160 );
	r->Loaded = 1;
	return TRUE;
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

static void Walk( PET *q , smCHAR *c , float dt , float size )
{
	float ox = (float)c->pX/fONE, oy = (float)c->pY/fONE, oz = (float)c->pZ/fONE;
	float a = Rad( c->Angle.y & ANGCLIP ), s = sinf( a ), k = cosf( a );
	float near_ = PET_NEAR + size*0.35f;				// the big ones a little farther
	if ( c==lpCurPlayer ? Mount_Riding()>=0 : c->MountIdx>0 ) near_ += 22;
	// its place: at his right, half a step behind
	float tx = ox + k*near_ - s*near_*0.45f, tz = oz - s*near_ - k*near_*0.45f;
	float dx = ox-q->x, dz = oz-q->z, far_ = sqrtf( dx*dx + dz*dz );
	if ( !q->Here || far_>PET_LOST || fabsf( oy-q->y )>220 ) {
		q->x = tx; q->z = tz; q->y = oy; q->Turn = a; q->Here = TRUE; q->Moving = FALSE;
	}
	int state = c->MotionInfo ? c->MotionInfo->State : 0;
	int going = state==CHRMOTION_STATE_WALK || state==CHRMOTION_STATE_RUN;
	dx = tx-q->x; dz = tz-q->z;
	float d = sqrtf( dx*dx + dz*dz );
	if ( !q->Moving && ( far_>PET_FOLLOW+near_-PET_NEAR || far_<near_*0.45f || ( going && d>14 ) ) ) q->Moving = TRUE;
	if ( q->Moving ) {
		float v = 70 + d*3.2f;							// hurries when left behind, slows as it arrives
		if ( v>620 ) v = 620;
		float step = v*dt;
		if ( d<=step || d<3 ) { q->x = tx; q->z = tz; if ( !going ) q->Moving = FALSE; }
		else { q->x += dx/d*step; q->z += dz/d*step; }
	}
	float want = q->Turn;
	if ( q->Moving && d>4 ) want = atan2f( dx , dz );
	else if ( Striking( state ) || q->Moving ) want = a;
	float turn = want-q->Turn;
	while ( turn>3.14159265f ) turn -= 6.2831853f;
	while ( turn<-3.14159265f ) turn += 6.2831853f;
	q->Turn += turn*( dt*9<1 ? dt*9 : 1 );
	float g = Ground( q->x , oy , q->z );
	q->y += ( g-q->y )*( dt*12<1 ? dt*12 : 1 );
}

void PtPet_Draw( smCHAR *c )
{
	if ( !nPet || !lpCurPlayer || GameMode!=2 || !c->MotionInfo || c->MotionInfo->State==CHRMOTION_STATE_DEAD ) return;
	if ( c!=lpCurPlayer && ( DispCharLimitMode || Drawn>=( c->OnStageFieldState==FIELD_STATE_VILLAGE ? PET_DRAWN_TOWN : PET_DRAWN ) || c->PlayVanish>0 ) ) return;
	PET *q = NULL;
	for ( int i=0; i<nPet && !q; i++ ) if ( !lstrcmpi( Pet[i].Owner , c->smCharInfo.szName ) ) q = &Pet[i];
	if ( !q || !LoadPet( q->Now.Kind ) ) return;
	PET_RES *r = &PetRes[q->Now.Kind];
	const PET_INFO *p = &PetInfo[q->Now.Kind];
	Drawn++;

	DWORD now = GetCurrentTime();
	float dt = ( now-q->dwLast )/1000.0f;
	if ( now-q->dwLast>3000 ) q->Here = FALSE;			// he was out of sight
	q->dwLast = now;
	if ( dt>0.1f ) dt = 0.1f;
	// every evolution makes it bigger, and it grows a little from one to the next
	static const float Size[4] = { 0.68f , 0.82f , 0.98f , 1.12f };
	float grown = Size[q->Now.Stage] + 0.012f*( q->Now.Level%10 );
	if ( q->Now.Stage>=3 ) grown = Size[3];
	Walk( q , c , dt , p->Tall*grown );

	int state = c->MotionInfo->State;
	int clip = q->Moving ? CLIP_MOVE : Striking( state ) || ( q->Clip==CLIP_STRIKE && q->Frame<r->End[CLIP_STRIKE] ) ? CLIP_STRIKE : CLIP_STAND;
	if ( clip!=q->Clip ) { q->Clip = clip; q->Frame = r->Start[clip]; }
	else {
		int rate = clip==CLIP_MOVE ? 38 : 30;
		q->Frame += (int)( dt*rate*160 );
		if ( q->Frame>=r->End[clip] ) {
			if ( clip==CLIP_STRIKE && !Striking( state ) ) { q->Clip = CLIP_STAND; clip = CLIP_STAND; }
			q->Frame = r->Start[clip];
		}
	}

	POINT3D cam, camAngle, pos, angle;
	cam.x = smCHAR_CameraX; cam.y = smCHAR_CameraY; cam.z = smCHAR_CameraZ;
	camAngle.x = smCHAR_CameraAngX; camAngle.y = smCHAR_CameraAngY; camAngle.z = smCHAR_CameraAngZ;
	pos.x = (int)( q->x*fONE ); pos.y = (int)( q->y*fONE ); pos.z = (int)( q->z*fONE );
	if ( p->Fly>0 ) pos.y += (int)( ( p->Fly + 2.5f*sinf( (float)( now%6283 )/500 ) )*fONE );
	angle.x = angle.z = 0;
	angle.y = ( ANGLE_180 - (int)( q->Turn*ANGLE_360/6.2831853f ) ) & ANGCLIP;

	r->Mesh->Frame = q->Frame;
	r->Bone->TmLastFrame = -1;
	r->Mesh->SetPosi( &pos , &angle );
	int oldScale = smRender.ObjectVertexScale;
	smRender.ObjectVertexScale = (int)( r->Scale*grown );
	int seen;
	if ( r->Parts.ModelNameCnt>0 ) {
		char *names[4] = { r->Parts.szModelName[0] , r->Parts.szModelName[1] , r->Parts.szModelName[2] , r->Parts.szModelName[3] };
		seen = r->Mesh->ChoiseRenderD3D( &cam , &camAngle , names , r->Parts.ModelNameCnt );
	}
	else seen = r->Mesh->RenderD3D( &cam , &camAngle );
	smRender.ObjectVertexScale = oldScale;
	if ( !seen ) return;

	if ( q->Now.Stage>=3 && q->Moving ) Mount_DrawTrail( q , p->szTrail , pos );
	if ( q->Name[0] ) {
		RECT rect; POINT at;
		smRender.SetCameraPosi( cam.x , cam.y , cam.z , camAngle.x , camAngle.y , camAngle.z );
		int z = smRender.GetRect2D( pos.x , pos.y+(int)( ( p->Tall*grown+8 )*fONE ) , pos.z , 16*fONE , 16*fONE , &rect , &at );
		if ( z>=32*fONE && z<7*64*fONE ) { q->LabelX = at.x; q->LabelY = at.y; q->dwLabel = now; }
	}
}

void PtPet_Names()
{
	HDC hdc = NULL;
	DWORD now = GetCurrentTime();
	for ( int i=0; i<nPet; i++ ) {
		PET *q = &Pet[i];
		if ( !q->Name[0] || !q->dwLabel || now-q->dwLabel>200 ) continue;
		if ( !hdc ) {
			lpDDSBack->GetDC( &hdc );
			if ( !hdc ) return;
			SelectObject( hdc , hFont );
			SetBkMode( hdc , TRANSPARENT );
		}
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
#endif
