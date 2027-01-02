// Chefes.cpp - the bosses of the maps (the hours in each field's .spm): where each one will be born is decided
// beforehand, so that the page can mark the place on the minimap and walk there. Before, a boss was born beside
// whoever happened to be near, and with nobody near it was taken away again. Now it waits CH_STAY minutes. See
// cacadas.md. Server side; the page's part is cacadas.js in the site.
//
// Page lines, sent when a player changes map, when a boss of the map comes or falls, and with /cacadas_dados:
//   #PTDAILY|H|B|field;x;z;alive;life;hours;name     a boss of the player's map; alive 0 = still to come, 1 = there (life in %);
//                                                    hours = "2,6,10" (Brasilia), empty = every hour
//   #PTDAILY|H|K|minutes;name                       right after a B line: that boss fell so many minutes ago, and who hit it most.
//                                                    No line = nobody has killed it since the server began to write it down
//   #PTDAILY|H|P|n;x;z;life                         every 2 seconds while it moves or is hit: the boss of the n-th B line (from 0) is here now
//   #PTDAILY|H|G|kind;ms;radius;x;z;x;z...          a blow that falls in so many ms: kind 0 = on the circles, 1 = everywhere but in the
//                                                    circle. The game draws them on the ground (AutoHunt.cpp), the page warns
//   #PTDAILY|H|N|text                                to everybody: a WORLD BOSS was born ("Nome surgiu em Mapa!")
//   #PTDAILY|H|F|phase;what the boss says            the fight begins (1) or the boss changes (2, 3)
//   #PTDAILY|H|E|field;minute;tomorrow;now           end of the map's bosses; minute = the minute of the hour at which every
//                                                    boss comes today, tomorrow = the same for tomorrow, now = minutes since midnight
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <time.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\effectsnd.h"
#include "onserver.h"
#include "Ordem.h"
#include "Contratos.h"
#include "ChefesTamanho.h"

#define CH_STAY		60		// minutes that a boss waits with nobody near

struct sCH_PLACE {
	int set, x, z;				// where it is born next (map units)
	smCHAR *boss; DWORD serial, born;	// the last one, kept after it falls: its prizes ask Chefes_IsBoss seconds later
	int gone;					// it fell or left, and the players were told
	DWORD fell;					// when it was last killed (time()), 0 = not known...
	char by[32];				// ...and who hit it most
	int saidX, saidZ, saidLife;	// the last #PTDAILY|H|P|
};
static sCH_PLACE Place[STAGE_AREA_MAX][rsBOSS_MONSTER_MAX];
static struct { DWORD serial; int area; } Seen[CONNECTMAX];		// the map each player was last told about

extern int OpenBossTimeMin;		// OnSever.cpp: the minute of today at which bosses come
extern int OpenBossTimeNext;	// and of tomorrow
int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
void Conversa_Utf8( const char *in , char *out , int size );				// Conversa.cpp

// the bosses with a place of their own
static int OwnPlace( STG_AREA *a , smCHAR_INFO *m , int *x , int *z )
{
	int field = a->lpField ? a->lpField->FieldCode : -1;
	*x = *z = 0;
	switch ( m->dwCharSoundCode ) {
	case snCHAR_SOUND_BABEL:
		if ( field==rsBABEL_FIELD ) { *x = 50172; *z = 13193; } else { *x = 37086; *z = 26425; }
		return TRUE;
	case snCHAR_SOUND_DEATHKNIGHT:	if ( field==31 ) { *x = 34042; *z = 36709; } break;
	case snCHAR_SOUND_KELVEZU:		if ( field==rsKELVEZU_FIELD ) { *x = 33023; *z = 52608; } break;
	case snCHAR_SOUND_MOKOVA:		if ( field==rsMOKOVA_FIELD ) { *x = -12057; *z = 13225; } break;
	case snCHAR_SOUND_FURY:			if ( field==42 ) { *x = -872; *z = -45168; } break;
	}
	return *x || *z;
}

static int Alive( sCH_PLACE *p )
{
	return p->boss && p->boss->Flag && p->boss->dwObjectSerial==p->serial && p->boss->smCharInfo.Life[0]>0;
}

static sCH_PLACE *PlaceOf( STG_AREA *a , sBOSS_MONSTER *b )
{
	int i = (int)( a-StageArea ), n = (int)( b-a->rsMonsterList.sBossMonsters );
	return i>=0 && i<STAGE_AREA_MAX && n>=0 && n<rsBOSS_MONSTER_MAX ? &Place[i][n] : NULL;
}

static int Choose( STG_AREA *a , sBOSS_MONSTER *b , sCH_PLACE *p )
{
	int count = 0, pick;
	if ( p->set ) return TRUE;
	if ( !OwnPlace( a , b->MasterMonster , &p->x , &p->z ) ) {
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state ) count++;
		if ( !count ) return FALSE;
		pick = rand()%count;
		for ( int i=0; i<STG_START_POINT_MAX; i++ )
			if ( a->StartPoint[i].state && !pick-- ) { p->x = a->StartPoint[i].x; p->z = a->StartPoint[i].z; break; }
	}
	p->set = TRUE;
	return TRUE;
}

// rsOpenBossMonster (OnSever.cpp): where the boss is born now. FALSE = the last one is still there.
int Chefes_Point( STG_AREA *a , sBOSS_MONSTER *b , POINT3D *pos , int *known )
{
	sCH_PLACE *p = PlaceOf( a , b );
	*known = FALSE;
	if ( !p || !b->MasterMonster ) return TRUE;
	if ( Alive( p ) ) return FALSE;
	if ( Choose( a , b , p ) ) { pos->x = p->x*fONE; pos->y = 0; pos->z = p->z*fONE; *known = TRUE; }
	return TRUE;
}

// ---------- when each one fell: DataServer\\Chefes.txt, "field boss code time name" ----------
static const char *FellFile = "DataServer\\Chefes.txt";

static void FellSave()
{
	FILE *fp = fopen( FellFile , "w" );
	if ( !fp ) return;
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i];
		if ( !a->lpStage || !a->lpField ) continue;
		for ( int n=0; n<a->rsMonsterList.BossMonsterCount && n<rsBOSS_MONSTER_MAX; n++ )
			if ( Place[i][n].fell && a->rsMonsterList.sBossMonsters[n].MasterMonster )
				fprintf( fp , "%d %d %u %u %s\n" , a->lpField->FieldCode , n ,
					(unsigned)a->rsMonsterList.sBossMonsters[n].MasterMonster->dwCharSoundCode , (unsigned)Place[i][n].fell , Place[i][n].by );
	}
	fclose( fp );
}

static void FellLoad()
{
	char line[256];
	FILE *fp = fopen( FellFile , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int field, n; unsigned code, fell; char by[32] = "";
		if ( sscanf( line , "%d %d %u %u %31[^\r\n]" , &field , &n , &code , &fell , by )<4 || n<0 || n>=rsBOSS_MONSTER_MAX ) continue;
		for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
			STG_AREA *a = &StageArea[i];
			if ( !a->lpStage || !a->lpField || a->lpField->FieldCode!=field || n>=a->rsMonsterList.BossMonsterCount ) continue;
			smCHAR_INFO *m = a->rsMonsterList.sBossMonsters[n].MasterMonster;
			if ( m && (unsigned)m->dwCharSoundCode==code ) { Place[i][n].fell = fell; lstrcpy( Place[i][n].by , by ); }
		}
	}
	fclose( fp );
}

// ---------- how big they are seen ----------
static int GpSize = 100;		// "tamanho" in Golpes.txt: % of the growth below, 0 = as in the .inf
static void GpLoad();

// A boss of the whole map is seen from far and stands over everybody: its height follows its level, whatever the size of
// its model, and never comes down. Call right after it is born: whoever comes near is told its size then. Its strength
// does not change; it only strikes from the edge of its body instead of walking into who it fights.
void Chefes_Grand( smCHAR *c )
{
	if ( !c ) return;
	GpLoad();
	if ( GpSize<=0 ) return;
	smCHAR_INFO *m = &c->smCharInfo;
	const char *ini = m->szModelName;
	for ( const char *p=ini; *p; p++ ) if ( *p=='\\' || *p=='/' ) ini = p+1;
	float scale = m->wPlayClass[1] ? (float)m->wPlayClass[1]/fONE : 1, k = 1.35f, tall = 0;
	int color = 0;
	for ( int i=0; i<(int)( sizeof(ChefeSeen)/sizeof(ChefeSeen[0]) ); i++ ) {
		if ( lstrcmpi( ChefeSeen[i].szIni , ini ) ) continue;
		float wide = ChefeSeen[i].Wide*scale;
		int level = m->Level>200 ? 200 : m->Level;
		tall = ChefeSeen[i].Tall*scale;
		k = ( 105+0.8f*level )/tall;
		if ( k<1.25f ) k = tall<240 ? 1.25f : 1;				// already as big as it should be: a little more, but for the giants
		if ( wide*k>200 ) k = 200/wide;							// a wide one would not leave room to see anything else
		if ( k<1 ) k = 1;
		color = ChefeSeen[i].Color;
		break;
	}
	k = 1+( k-1 )*GpSize/100;
	m->wPlayClass[1] = (WORD)( scale*k*fONE );
	m->dwTemp[9] = rsWORLD_BOSS | color;
	int edge = (int)( tall*k*0.3f );
	if ( edge>80 ) edge = 80;
	if ( m->Shooting_Range>0 && m->Shooting_Range<( 50+edge )*fONE ) m->Shooting_Range = ( 50+edge )*fONE;
}

static void Tell( STG_AREA *a )
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Seen[i].area==a->lpField->FieldCode ) Seen[i].serial = 0;
}

// ---------- "WORLD BOSS": everybody online hears where one was born ----------
// The bosses of the maps come by the dozen every hour, so only the great ones are announced: those that come at most
// WB_HOURS times a day, Babel and Valento. The Grandes Cacadas announce theirs too (Cacadas.cpp).
#define WB_HOURS	6
static const struct { const char *key , *name; } WbMap[] = {		// the names of the game's map (atlas.js of the site)
	{ "village-2" , "Ricarten" },
	{ "pilai" , "Pillai" },
	{ "village-1" , "Navisko" },
	{ "ice_ura" , "Eura" },
	{ "castle" , "Bless Castle" },
	{ "sod-1" , "Bellatra" },
	{ "fore-1" , "Jardim da Liberdade" },
	{ "forever-fall-01" , "Estrada do Vento" },
	{ "fore-2" , "Floresta de Bambu" },
	{ "forever-fall-02" , "Vale da Tranquilidade" },
	{ "forever-fall-03" , "Terra do Crep\372sculo" },
	{ "fore-3" , "Floresta Ac\341cia" },
	{ "forever-fall-04" , "Floresta dos Esp\355ritos" },
	{ "ruin-4" , "Ref\372gio dos Anci\365es" },
	{ "ruin-3" , "Castelo dos Perdidos" },
	{ "ruin-2" , "Vila Ruinen" },
	{ "ruin-1" , "Terra Amaldi\347oada" },
	{ "de-1" , "Terra Esquecida" },
	{ "de-2" , "O\341sis" },
	{ "de-3" , "Campo de Batalha dos Anci\365es" },
	{ "de-4" , "Terra Proibida" },
	{ "dun-1" , "Pris\343o Antiga 1" },
	{ "dun-2" , "Pris\343o Antiga 2" },
	{ "dun-3" , "Pris\343o Antiga 3" },
	{ "tcave" , "Caverna dos Cogumelos" },
	{ "mcave" , "Caverna das Abelhas" },
	{ "dcave" , "Santu\341rio Sombrio" },
	{ "dun-4" , "Templo Maldito 1" },
	{ "greedy" , "Lago da Gan\342ncia" },
	{ "dun-5" , "Templo Maldito 2" },
	{ "dun-6a" , "Templo Maldito 3" },
	{ "dun-7" , "Torre Sem Fim 1" },
	{ "dun-8" , "Torre Sem Fim 2" },
	{ "iron-1" , "Trilhos do Caos" },
	{ "iron-2" , "Cora\347\343o de Perum" },
	{ "ice1" , "Vale de Gallubia" },
	{ "ice_2" , "Santu\341rio Congelado" },
	{ "boss" , "Covil de Kelvezu" },
	{ "lostisland" , "Ilha Perdida" },
	{ "dun-9" , "Torre Sem Fim 3" },
	{ "endless_4" , "Torre Sem Fim 4" },
	{ "lost_temple" , "Templo Perdido" },
	{ "slab" , "Laborat\363rio Secreto" },
	{ "ancientw" , "Arma Ancestral" },
	{ "mine-1" , "Mina de Gelo" },
	{ "seaa" , "Mar do Abismo" },
	{ "stemple" , "Templo do Abismo" },
	{ "heartoffire" , "Cora\347\343o de Fogo" },
	{ "crystalnest" , "Ninho de Cristal" },
	{ "landofnurwn" , "Terra de Nurwn" },
	{ "oblivion" , "Praia do Esquecimento" },
	{ "o_fore-1" , "Eco do Jardim da Liberdade" },
	{ "o_forever-fall-01" , "Eco da Estrada do Vento" },
	{ "llcave1" , "Ninho dos Lagartos" },
	{ "o_fore-2" , "Eco da Floresta de Bambu" },
	{ "o_forever-fall-02" , "Eco do Vale da Tranquilidade" },
	{ "llcave2" , "Covil das Feras" },
	{ "o_fore-3" , "Eco da Floresta Ac\341cia" },
	{ "o_forever-fall-03" , "Eco da Terra do Crep\372sculo" },
	{ "o_ruin-4" , "Sombra do Ref\372gio dos Anci\365es" },
	{ "o_forever-fall-04" , "Sombra da Floresta dos Esp\355ritos" },
	{ "o_ruin-3" , "Sombra do Castelo dos Perdidos" },
	{ "o_ruin-2" , "Sombra da Vila Ruinen" },
	{ "o_ruin-1" , "Sombra da Terra Amaldi\347oada" },
	{ "lldungeon1" , "Sal\365es dos Her\363is Esquecidos" },
	{ "o_de-1" , "F\372ria da Terra Esquecida" },
	{ "o_de-2" , "F\372ria do O\341sis" },
	{ "o_de-3" , "F\372ria do Campo de Batalha" },
	{ "o_de-4" , "F\372ria da Terra Proibida" },
	{ "lldungeon2" , "Trono de Eragon" },
};
static char WbText[1024] = "";		// born since the last tick, told together

// "forest\\fore-1.ase" is "fore-1"
static const char *WbMapName( const char *szName )
{
	char key[48]; const char *b = szName, *p; int n = 0;
	for ( p=szName; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<47 ) { key[n] = b[n]; n++; }
	key[n] = 0;
	for ( int i=0; i<(int)( sizeof(WbMap)/sizeof(WbMap[0]) ); i++ ) if ( !lstrcmpi( WbMap[i].key , key ) ) return WbMap[i].name;
	return NULL;
}

static void WbSend( const char *text )		// Latin-1
{
	char chat[250], page[250] , utf[220];
	wsprintf( chat , "WORLD BOSS> %.200s" , text );
	Conversa_Utf8( text , utf , sizeof(utf) );
	wsprintf( page , "#PTDAILY|H|N|%s" , utf );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !p->lpsmSock || !p->dwObjectSerial || !p->smCharInfo.szName[0] ) continue;
		SendQuickMessage2( p , chat );
		SendQuickMessage2( p , page );
	}
}

static void WbFlush()
{
	if ( WbText[0] ) WbSend( WbText );
	WbText[0] = 0;
}

// "Name surgiu em Map!" (Latin-1). Several born in the same moment go in one notice.
void Chefes_World( const char *name , const char *map )
{
	char one[120];
	wsprintf( one , "%.40s surgiu em %.60s!" , name , map );
	if ( WbText[0] && lstrlen( WbText )+lstrlen( one )>190 ) WbFlush();
	if ( WbText[0] ) lstrcat( WbText , " " );
	lstrcat( WbText , one );
}

static void WbBorn( STG_AREA *a , sBOSS_MONSTER *b )
{
	smCHAR_INFO *m = b->MasterMonster;
	DWORD mask = 0; int hours = 0;
	if ( !m || !a->lpField ) return;
	for ( int i=0; i<b->OpenTimeCount && i<32; i++ ) if ( b->bOpenTime[i]<24 ) mask |= 1<<b->bOpenTime[i];
	for ( int h=0; h<24; h++ ) if ( mask&(1<<h) ) hours++;
	if ( hours>WB_HOURS && m->dwCharSoundCode!=snCHAR_SOUND_BABEL && lstrcmpi( m->szName , "Valento" ) ) return;
	const char *map = WbMapName( a->lpField->szName );
	if ( map ) Chefes_World( m->szName , map );
}

void Chefes_Born( STG_AREA *a , sBOSS_MONSTER *b , smCHAR *c )
{
	sCH_PLACE *p = PlaceOf( a , b );
	if ( !p || !c || !a->lpField ) return;
	p->gone = FALSE;
	p->boss = c; p->serial = c->dwObjectSerial; p->born = dwPlayServTime;
	p->set = FALSE;
	Chefes_Grand( c );
	Tell( a );
	WbBorn( a , b );
}

// Is this monster one that a map's timetable brought (and not one of its helpers)? Also true just after it fell.
int Chefes_IsBoss( smCHAR *c )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		for ( int n=0; n<rsBOSS_MONSTER_MAX; n++ )
			if ( Place[i][n].boss==c && Place[i][n].serial==c->dwObjectSerial ) return TRUE;
	return FALSE;
}

// Call when a monster falls, before Jornada_OnDeath takes the list of who hit it. It is called again for as long as
// the monster lies there: only the first time counts.
void Chefes_OnDeath( smCHAR *c )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		for ( int n=0; n<rsBOSS_MONSTER_MAX; n++ ) {
			sCH_PLACE *p = &Place[i][n];
			if ( p->boss!=c || p->serial!=c->dwObjectSerial ) continue;
			if ( p->gone ) return;
			p->gone = TRUE;
			p->fell = (DWORD)time( NULL );
			p->by[0] = 0;
			int most = 0; DWORD user = 0;
			for ( int k=0; c->lpAttackDamageList && k<ATTACK_DAMAGE_LIST_MAX; k++ )
				if ( c->lpAttackDamageList[k].dwUserCode && c->lpAttackDamageList[k].DamageCount>most ) {
					most = c->lpAttackDamageList[k].DamageCount; user = c->lpAttackDamageList[k].dwUserCode;
				}
			for ( int k=0; user && k<CONNECTMAX; k++ )
				if ( rsPlayInfo[k].lpsmSock && rsPlayInfo[k].dwObjectSerial==user ) { lstrcpyn( p->by , rsPlayInfo[k].smCharInfo.szName , 32 ); break; }
			FellSave();
			if ( StageArea[i].lpField ) Tell( &StageArea[i] );
			return;
		}
}

// "2,6,10", or "" for a boss that comes every hour. FALSE = it has no hour: it never comes.
static int HoursOf( sBOSS_MONSTER *b , char *out )
{
	DWORD mask = 0; int count = 0;
	*out = 0;
	for ( int i=0; i<b->OpenTimeCount && i<32; i++ ) if ( b->bOpenTime[i]<24 ) mask |= 1<<b->bOpenTime[i];
	if ( mask==0xFFFFFF ) return TRUE;
	for ( int h=0; h<24; h++ ) if ( mask&(1<<h) ) wsprintf( out+lstrlen( out ) , count++ ? ",%d" : "%d" , h );
	return count;
}

// Asas.cpp: minutes until the first boss in the list of that map comes. 0: it is there now; -1: no such map, or no hour
int Chefes_NextOf( const char *szMap )
{
	SYSTEMTIME st; char want[80]; int best = -1, now;
	GetLocalTime( &st ); now = st.wHour*60+st.wMinute;
	wsprintf( want , "\\%s." , szMap );			// with both ends, so that "ruin-1" is not "o_ruin-1"
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i]; char file[128];
		if ( !a->lpStage || !a->lpField || a->rsMonsterList.BossMonsterCount<1 ) continue;
		lstrcpyn( file , a->lpField->szName , sizeof(file) );
		_strlwr( file ); _strlwr( want );
		if ( !strstr( file , want ) ) continue;
		sBOSS_MONSTER *b = &a->rsMonsterList.sBossMonsters[0];
		if ( !b->MasterMonster ) return -1;
		if ( Alive( PlaceOf( a , b ) ) ) return 0;
		for ( int k=0; k<b->OpenTimeCount; k++ ) {
			int at = b->bOpenTime[k]*60+OpenBossTimeMin, wait = at-now;
			if ( wait<=0 ) wait = 24*60+b->bOpenTime[k]*60+OpenBossTimeNext-now;
			if ( best<0 || wait<best ) best = wait;
		}
		return best;
	}
	return -1;
}

// ---------- hunting spots ----------
// Why: the .spp of a map spreads up to 200 birth places all over it, 2 monsters in each, so a hunter walked more than
// he hit. On a hunting map only the birth places around a few spots are used, and each takes more monsters. Nothing is
// written to the .spp: the other places stay (bosses, missions) and hold no monsters, but for a few far from every spot:
// a player only receives monsters within about 1448 units (DIST_TRANSLEVEL_CONNECT), so without them whoever stood at the
// arrival of many maps saw an empty map.
#define PT_RED		3		// many monsters
#define PT_ORANGE	3		// a middle number
#define PT_YELLOW	4		// few
#define PT_ALL		( PT_RED+PT_ORANGE+PT_YELLOW )
#define PT_APART	1400	// map units between two spots (27 = a metre)
#define PT_FILL		700		// no birth place is farther than this from one with monsters
#define PT_FILL_CAP	2		// monsters in each birth place used only to fill
#define PT_SEE		1448	// how far a player sees a monster
static struct sPT_MAP {
	int built, count;					// count 0 = a map left as it was (town, castle, arena...)
	struct { int x, z, size; } spot[PT_ALL];		// size 3 red, 2 orange, 1 yellow
	BYTE cap[STG_START_POINT_MAX];
	BYTE fill[STG_START_POINT_MAX];				// 1 = outside the spots, used only so that no part is empty
} Pt[STAGE_AREA_MAX];

static int PtNear( STG_START_POINT *a , STG_START_POINT *b , int r )
{
	int dx = a->x-b->x, dz = a->z-b->z;
	return abs( dx )<=r && abs( dz )<=r && dx*dx+dz*dz<=r*r;
}

// a few monsters in sight of (x,z), where players arrive. returns how many were added
static int PtSee( STG_START_POINT *s , sPT_MAP *m , int x , int z )
{
	STG_START_POINT at; int best = -1; double near2 = (double)PT_SEE*PT_SEE;
	at.x = x; at.z = z;
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) {
		if ( !s[i].state ) continue;
		if ( m->cap[i] && PtNear( &at , &s[i] , 1000 ) ) return 0;
		double dx = s[i].x-x, dz = s[i].z-z;
		if ( !m->cap[i] && dx*dx+dz*dz<near2 ) { near2 = dx*dx+dz*dz; best = i; }
	}
	if ( best<0 ) return 0;			// the map never had monsters there
	m->cap[best] = PT_FILL_CAP; m->fill[best] = 1;
	return PT_FILL_CAP;
}

static void PtBuild( STG_AREA *a , sPT_MAP *m )
{
	static const char *volatile szMark = "PONTOS-PERTO-1"; (void)szMark;		// mark in server.exe (tools/cidades/arquivos.txt)
	STG_START_POINT *s = a->StartPoint;
	int dens[STG_START_POINT_MAX], n = 0, level = 0, state = a->lpField->State;
	ZeroMemory( m , sizeof(*m) );
	m->built = TRUE;
	if ( state==FIELD_STATE_VILLAGE || state==FIELD_STATE_CASTLE || state==FIELD_STATE_ROOM ||
		rsIsSodField( a->lpField->FieldCode ) || a->lpField->FieldCode==QUEST_ARENA_FIELD || a->rsMonsterList.LimitMax<50 ) return;
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) {
		dens[i] = 0;
		if ( !s[i].state ) continue;
		n++;
		for ( int k=0; k<STG_START_POINT_MAX; k++ ) if ( ( s[k].x || s[k].z ) && PtNear( &s[i] , &s[k] , 350 ) ) dens[i]++;
	}
	if ( n<30 ) return;
	for ( int i=0; i<a->rsMonsterList.Counter; i++ ) {
		smCHAR_INFO *c = a->rsMonsterList.rsMonster[i].lpCharInfo;
		if ( c && c->Level>level ) level = c->Level;
	}
	int center[PT_ALL], count = 0, total = 0;
	while ( count<PT_ALL ) {
		int best = -1;
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) {
			if ( !s[i].state || ( best>=0 && dens[i]<=dens[best] ) ) continue;
			int k = 0;
			while ( k<count && !PtNear( &s[i] , &s[center[k]] , PT_APART ) ) k++;
			if ( k==count ) best = i;
		}
		if ( best<0 ) break;
		center[count++] = best;
	}
	if ( count<3 ) return;
	for ( int k=0; k<count; k++ ) {
		int size = k<PT_RED ? 3 : k<PT_RED+PT_ORANGE ? 2 : 1, members = 0;
		int want = size==3 ? ( level<20 ? 10 : 14 ) : size==2 ? ( level<20 ? 7 : 9 ) : ( level<20 ? 4 : 5 );		// the first maps: softer
		int radius = size==3 ? 350 : size==2 ? 300 : 250;
		total += want;
		STG_START_POINT *c = &s[center[k]];
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( ( s[i].x || s[i].z ) && PtNear( c , &s[i] , radius ) ) members++;
		int cap = ( want+members-1 )/members;
		if ( cap>6 ) cap = 6;
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( ( s[i].x || s[i].z ) && PtNear( c , &s[i] , radius ) ) m->cap[i] = (BYTE)cap;
		m->spot[k].x = c->x; m->spot[k].z = c->z; m->spot[k].size = size;
	}
	m->count = count;
	// the rest of the map: a few monsters, so that no walkable part and no arrival is empty
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) {
		if ( !s[i].state || m->cap[i] ) continue;
		int k = 0;
		while ( k<STG_START_POINT_MAX && !( s[k].state && m->cap[k] && PtNear( &s[i] , &s[k] , PT_FILL ) ) ) k++;
		if ( k==STG_START_POINT_MAX ) { m->cap[i] = PT_FILL_CAP; m->fill[i] = 1; total += PT_FILL_CAP; }
	}
	sFIELD *f = a->lpField;
	if ( !f->StartPointCnt ) total += PtSee( s , m , f->cX , f->cZ );
	for ( int i=0; i<f->StartPointCnt; i++ ) total += PtSee( s , m , f->StartPoint[i].x , f->StartPoint[i].y );
	for ( int i=0; i<f->GateCount; i++ ) total += PtSee( s , m , f->FieldGate[i].x , f->FieldGate[i].z );
	// no more monsters on the map than these ask for, nor than the .spm allows: the load on the server never grows
	if ( a->rsMonsterList.LimitMax>total ) a->rsMonsterList.LimitMax = total;
}

static sPT_MAP *PtOf( STG_AREA *a )
{
	int i = (int)( a-StageArea );
	if ( i<0 || i>=STAGE_AREA_MAX || !a->lpField ) return NULL;
	if ( !Pt[i].built ) PtBuild( a , &Pt[i] );
	return &Pt[i];
}

// how many monsters the birth place may hold (OnSever.cpp)
int Pontos_Cap( STG_AREA *a , int point )
{
	sPT_MAP *m = PtOf( a );
	return m && m->count ? m->cap[point] : a->rsMonsterList.OpenLimit;
}

// a birth place worth walking to for a hunt: one of a spot, not one of the few that fill the rest (Jornada.cpp)
int Pontos_Cacar( STG_AREA *a , int point )
{
	sPT_MAP *m = PtOf( a );
	return !m || !m->count || ( m->cap[point] && !m->fill[point] );
}

// the GM added or removed a birth place
void Pontos_Reset( STG_AREA *a )
{
	int i = (int)( a-StageArea );
	if ( i>=0 && i<STAGE_AREA_MAX ) Pt[i].built = 0;
}

void Chefes_Send( rsPLAYINFO *p )
{
	char msg[250], hours[80], name[70]; SYSTEMTIME st; STG_AREA *a = NULL;
	if ( !p || !p->lpsmSock ) return;
	for ( int i=0; i<STAGE_AREA_MAX && !a; i++ )
		if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==p->Position.Area ) a = &StageArea[i];
	int field = a ? (int)( a->lpField-sField ) : -1;
	for ( int i=0; a && i<a->rsMonsterList.BossMonsterCount && i<rsBOSS_MONSTER_MAX; i++ ) {
		sBOSS_MONSTER *b = &a->rsMonsterList.sBossMonsters[i];
		sCH_PLACE *c = PlaceOf( a , b );
		int alive = Alive( c ), x, z, life = 100;
		if ( !b->MasterMonster || !HoursOf( b , hours ) || ( !alive && !Choose( a , b , c ) ) ) continue;
		if ( alive ) {
			x = c->boss->pX>>FLOATNS; z = c->boss->pZ>>FLOATNS;
			if ( c->boss->smCharInfo.Life[1]>0 ) life = (int)( (__int64)c->boss->smCharInfo.Life[0]*100/c->boss->smCharInfo.Life[1] );
			if ( life<1 ) life = 1;
		}
		else { x = c->x; z = c->z; }
		Conversa_Utf8( b->MasterMonster->szName , name , sizeof(name) );		// the page reads UTF-8, the game Latin-1
		wsprintf( msg , "#PTDAILY|H|B|%d;%d;%d;%d;%d;%s;%s" , field , x , z , alive , life , hours , name );
		SendQuickMessage2( p , msg );
		if ( c->fell ) {
			int ago = (int)( ( (DWORD)time( NULL )-c->fell )/60 );
			wsprintf( msg , "#PTDAILY|H|K|%d;%s" , ago<0 ? 0 : ago , c->by );
			SendQuickMessage2( p , msg );
		}
	}
	// "#PTDAILY|H|C|x;z;size": a hunting spot of this map (3, 2, 1), for the dots of the maps
	sPT_MAP *m = a ? PtOf( a ) : NULL;
	for ( int i=0; m && i<m->count; i++ ) {
		wsprintf( msg , "#PTDAILY|H|C|%d;%d;%d" , m->spot[i].x , m->spot[i].z , m->spot[i].size );
		SendQuickMessage2( p , msg );
	}
	GetLocalTime( &st );
	wsprintf( msg , "#PTDAILY|H|E|%d;%d;%d;%d" , field , OpenBossTimeMin , OpenBossTimeNext , st.wHour*60+st.wMinute );
	SendQuickMessage2( p , msg );
}

// where the bosses of a map are now, to everyone on it: they walk, and the cross stayed where they were born
static void Follow( STG_AREA *a , int area )
{
	char msg[80], hours[80]; int line = 0;
	for ( int n=0; n<a->rsMonsterList.BossMonsterCount && n<rsBOSS_MONSTER_MAX; n++ ) {
		sBOSS_MONSTER *b = &a->rsMonsterList.sBossMonsters[n];
		sCH_PLACE *c = &Place[area][n];
		int alive = Alive( c );
		if ( !b->MasterMonster || !HoursOf( b , hours ) || ( !alive && !Choose( a , b , c ) ) ) continue;	// the same lines as Chefes_Send
		int mine = line++;
		if ( !alive ) continue;
		int x = c->boss->pX>>FLOATNS, z = c->boss->pZ>>FLOATNS, life = 100;
		if ( c->boss->smCharInfo.Life[1]>0 ) life = (int)( (__int64)c->boss->smCharInfo.Life[0]*100/c->boss->smCharInfo.Life[1] );
		if ( life<1 ) life = 1;
		if ( abs( x-c->saidX )<16 && abs( z-c->saidZ )<16 && life==c->saidLife ) continue;
		c->saidX = x; c->saidZ = z; c->saidLife = life;
		wsprintf( msg , "#PTDAILY|H|P|%d;%d;%d;%d" , mine , x , z , life );
		for ( int i=0; i<CONNECTMAX; i++ ) {
			rsPLAYINFO *p = &rsPlayInfo[i];
			if ( p->lpsmSock && p->dwObjectSerial && Seen[i].serial==p->dwObjectSerial && Seen[i].area==a->lpField->FieldCode &&
				p->Position.Area==a->lpField->FieldCode ) SendQuickMessage2( p , msg );
		}
	}
}

// ---------- the blows that the boss of each chapter announces: Golpes.txt (the format is at its top) ----------
int rsSendPlainBlow( smCHAR *from , rsPLAYINFO *to , int power , int rating );		// OnSever.cpp
int rsOpenBossMonster( STG_AREA *lpStgArea , sBOSS_MONSTER *lpBossMonster );

#define GP_MAX		32
#define GP_SPOTS	4
#define GP_SEE		1400		// who is this near the boss is in the fight
#define GP_LATE		300			// ms given to who left at the last moment: his place comes late
#define GP_MOBS		12

struct sGP_BOSS { char map[40]; int level; char plan[3][8]; char say[3][150]; };
static sGP_BOSS Gp[GP_MAX]; static int GpCount = 0;
static int GpRadius = 170, GpWait = 3, GpEvery[3] = { 14 , 11 , 8 }, GpPower = 200, GpMost = 60;
static DWORD dwGp = 0;

struct sGP_FIGHT {
	DWORD serial;				// of the boss, 0 = none yet
	sGP_BOSS *of; int phase, turn;
	int kind, n, r, x[GP_SPOTS], z[GP_SPOTS]; DWORD at, next;		// the blow in the air (at 0 = none), when the next one is announced
	smCHAR *mob[GP_MOBS]; DWORD mobSerial[GP_MOBS]; int mobs;
};
static sGP_FIGHT Fight[STAGE_AREA_MAX][rsBOSS_MONSTER_MAX];
#define GP_HUNTS	5
static sGP_FIGHT Hunt[GP_HUNTS+1];		// the bosses of the Grandes Cacadas: by name ("chefe @Name"), as they change maps
smCHAR *Cacadas_Boss( int band , STG_AREA **area , const char **name );		// Cacadas.cpp

static char *Clean( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static void GpLoad()
{
	char line[700]; FILE *fp;
	if ( dwGp && GetTickCount()-dwGp<300000 ) return;
	dwGp = GetTickCount(); if ( !dwGp ) dwGp = 1;
	fp = fopen( "Golpes.txt" , "r" );
	if ( !fp ) return;
	GpCount = 0;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int v[7];
		if ( sscanf( line , "ajuste %d | %d | %d | %d | %d | %d | %d" , &v[0] , &v[1] , &v[2] , &v[3] , &v[4] , &v[5] , &v[6] )==7 ) {
			if ( v[0]>=60 && v[0]<=500 ) GpRadius = v[0];
			if ( v[1]>=1 && v[1]<=15 ) GpWait = v[1];
			for ( int i=0; i<3; i++ ) if ( v[2+i]>=3 ) GpEvery[i] = v[2+i];
			if ( v[5]>=0 && v[5]<=1000 ) GpPower = v[5];
			if ( v[6]>=1 && v[6]<=100 ) GpMost = v[6];
			continue;
		}
		if ( sscanf( line , "tamanho %d" , &v[0] )==1 ) { if ( v[0]>=0 && v[0]<=200 ) GpSize = v[0]; continue; }
		if ( strncmp( line , "chefe " , 6 ) || GpCount>=GP_MAX ) continue;
		char *f[6]; int n = 0;
		f[n++] = line+6;
		for ( char *p=line+6; *p && n<6; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
		if ( n<6 ) continue;
		sGP_BOSS *b = &Gp[GpCount];
		ZeroMemory( b , sizeof(*b) );
		lstrcpyn( b->map , Clean( f[0] ) , sizeof(b->map) );
		b->level = atoi( f[1] );
		if ( sscanf( f[2] , "%7s %7s %7s" , b->plan[0] , b->plan[1] , b->plan[2] )!=3 ) continue;
		for ( int i=0; i<3; i++ ) lstrcpyn( b->say[i] , Clean( f[3+i] ) , sizeof(b->say[i]) );
		GpCount++;
	}
	fclose( fp );
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) for ( int n=0; n<rsBOSS_MONSTER_MAX; n++ ) Fight[i][n].of = NULL;		// looked for again
	for ( int b=0; b<=GP_HUNTS; b++ ) Hunt[b].of = NULL;
}

static sGP_BOSS *GpOf( STG_AREA *a , smCHAR *boss , const char *name )
{
	if ( name ) {
		for ( int i=0; i<GpCount; i++ ) if ( Gp[i].map[0]=='@' && !lstrcmpi( Gp[i].map+1 , name ) ) return &Gp[i];
		return NULL;
	}
	const char *b = a->lpField->szName; int len = 0;
	for ( const char *p=b; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[len] && b[len]!='.' ) len++;
	for ( int i=0; i<GpCount; i++ )
		if ( Gp[i].level==(int)boss->smCharInfo.Level && lstrlen( Gp[i].map )==len && !_strnicmp( Gp[i].map , b , len ) ) return &Gp[i];
	return NULL;
}

static double GpFar( rsPLAYINFO *p , int x , int z )
{
	double dx = ( p->Position.x>>FLOATNS )-x, dz = ( p->Position.z>>FLOATNS )-z;
	return sqrt( dx*dx+dz*dz );
}

// who is in the fight: alive and near the boss
static int GpFighters( STG_AREA *a , smCHAR *boss , rsPLAYINFO **list , int max )
{
	int n = 0;
	for ( int i=0; i<CONNECTMAX && n<max; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( Ordem_Playing( p ) && !SalaDe( p ) && p->Position.Area==a->lpField->FieldCode && p->smCharInfo.Life[0]>0 &&
			GpFar( p , boss->pX>>FLOATNS , boss->pZ>>FLOATNS )<=GP_SEE ) list[n++] = p;
	}
	return n;
}

static void GpAnnounce( sGP_FIGHT *f , smCHAR *boss , rsPLAYINFO **who , int count )
{
	const char *plan = f->of->plan[f->phase-1];
	char what = plan[f->turn++%lstrlen( plan )], msg[200];
	f->kind = what=='L'; f->r = what=='A' || what=='B' ? GpRadius : what=='L' ? GpRadius*3/2 : GpRadius*2;
	f->n = what=='B' ? ( count<GP_SPOTS ? count : GP_SPOTS ) : 1;
	int first = rand()%count;
	for ( int k=0; k<f->n; k++ ) {
		rsPLAYINFO *p = who[( first+k )%count];
		int self = what=='A' || what=='B';
		f->x[k] = ( self ? p->Position.x : boss->pX )>>FLOATNS;
		f->z[k] = ( self ? p->Position.z : boss->pZ )>>FLOATNS;
	}
	f->at = dwPlayServTime+GpWait*1000; if ( !f->at ) f->at = 1;
	wsprintf( msg , "#PTDAILY|H|G|%d;%d;%d" , f->kind , GpWait*1000 , f->r );
	for ( int k=0; k<f->n; k++ ) wsprintf( msg+lstrlen( msg ) , ";%d;%d" , f->x[k] , f->z[k] );
	for ( int i=0; i<count; i++ ) SendQuickMessage2( who[i] , msg );
}

static void GpFall( sGP_FIGHT *f , smCHAR *boss , rsPLAYINFO **who , int count )
{
	int power = boss->smMonsterInfo.SkillDamage[1]>boss->smCharInfo.Attack_Damage[1] ? boss->smMonsterInfo.SkillDamage[1] : boss->smCharInfo.Attack_Damage[1];
	power = (int)( (__int64)power*GpPower/100 );
	for ( int i=0; i<count; i++ ) {
		int in = 0;
		for ( int k=0; k<f->n; k++ ) if ( GpFar( who[i] , f->x[k] , f->z[k] )<=f->r+( f->kind ? 25 : -25 ) ) in = 1;
		if ( in==f->kind ) continue;
		int most = who[i]->smCharInfo.Life[1]*GpMost/100;			// one mistake never kills who had his life full
		rsSendPlainBlow( boss , who[i] , most>0 && power>most ? most : power , rsBLOW_NOW );
	}
}

static void GpTick( STG_AREA *a , smCHAR *boss , DWORD serial , const char *name , sGP_FIGHT *f )
{
	rsPLAYINFO *who[64]; char msg[200];
	if ( f->serial!=serial ) { ZeroMemory( f , sizeof(*f) ); f->serial = serial; }
	if ( !f->of && !( f->of = GpOf( a , boss , name ) ) ) return;
	if ( boss->smCharInfo.Life[1]<=0 ) return;
	int life = (int)( (__int64)boss->smCharInfo.Life[0]*100/boss->smCharInfo.Life[1] );
	if ( !f->phase && life>=100 ) return;
	int count = GpFighters( a , boss , who , 64 );
	if ( f->at ) {
		if ( (int)( dwPlayServTime-f->at )<GP_LATE ) return;
		f->at = 0; f->next = dwPlayServTime+( GpEvery[f->phase-1]-GpWait )*1000;
		if ( count ) GpFall( f , boss , who , count );
		return;
	}
	if ( !count ) return;
	int phase = life<=33 ? 3 : life<=66 ? 2 : 1;
	if ( phase>f->phase ) {
		f->phase = phase; f->turn = 0; f->next = dwPlayServTime+4000;
		wsprintf( msg , "#PTDAILY|H|F|%d;%s" , phase , f->of->say[phase-1] );
		for ( int i=0; i<count; i++ ) SendQuickMessage2( who[i] , msg );
		if ( phase>1 ) {
			f->mobs = Prova_Around( who[rand()%count] , f->mob , f->mobSerial , 0 , GP_MOBS , phase+1 , 90 );
		}
		return;
	}
	if ( (int)( dwPlayServTime-f->next )>=0 ) GpAnnounce( f , boss , who , count );
}

// ---------- who helped to bring a boss down ----------
// The game credits a kill to one player and his party. For the daily missions and the contracts a boss counts for everyone
// who took CH_HELP percent of its life or hit it CH_HELPHITS times, and for their parties (the priestess who healed). The
// list of who hit it is thrown away as it falls, before the kill is credited (OnSever.cpp), so a copy is kept here.
#define CH_HELP		2
#define CH_HELPHITS	10
#define CH_FALLEN	32
int Jornada_IsBoss( smCHAR *lpChar );							// Jornada.cpp
void Daily_OnKill( rsPLAYINFO *p , smCHAR *lpChar );			// Daily.cpp
void Contratos_OnKill( rsPLAYINFO *p , smCHAR *lpChar );		// Contratos.cpp
struct sCH_FALL { smCHAR *boss; DWORD serial; int count; DWORD user[ATTACK_DAMAGE_LIST_MAX]; };
static sCH_FALL Fallen[CH_FALLEN];
static int FallenNext = 0;

static sCH_FALL *FallOf( smCHAR *c )
{
	for ( int i=0; i<CH_FALLEN; i++ ) if ( Fallen[i].boss==c && Fallen[i].serial==c->dwObjectSerial ) return &Fallen[i];
	return NULL;
}

// Called for every monster that lies dead, while it lies there: the first time counts.
void Chefes_Helpers( smCHAR *c )
{
	if ( !c || !c->lpAttackDamageList || c->lpMasterPlayInfo || !Jornada_IsBoss( c ) || FallOf( c ) ) return;
	sCH_FALL *f = &Fallen[FallenNext];
	FallenNext = ( FallenNext+1 )%CH_FALLEN;
	f->boss = c; f->serial = c->dwObjectSerial; f->count = 0;
	int need = c->smCharInfo.Life[1]*CH_HELP/100;
	for ( int k=0; k<ATTACK_DAMAGE_LIST_MAX; k++ ) {
		ATTACK_DAMAGE_LIST *d = &c->lpAttackDamageList[k];
		if ( d->dwUserCode && ( d->DamageCount>=need || d->Count>=CH_HELPHITS ) ) f->user[f->count++] = d->dwUserCode;
	}
}

static int Near( rsPLAYINFO *a , rsPLAYINFO *b )		// of one party and close enough to share it, as in Grupo_OnKill
{
	if ( !a->dwPartyInfo || !b->dwPartyInfo || !a->lpPartyMaster || a->lpPartyMaster!=b->lpPartyMaster ) return FALSE;
	__int64 x = ( a->Position.x-b->Position.x )>>FLOATNS , z = ( a->Position.z-b->Position.z )>>FLOATNS;
	return x*x+z*z<PARTY_GETTING_DIST;
}

// The kill was credited to killer and to his party (OnSever.cpp, Grupo.cpp): now the others.
void Chefes_HelpKill( rsPLAYINFO *killer , smCHAR *c )
{
	static char took[CONNECTMAX];
	sCH_FALL *f = killer && c && c->lpExt1 ? FallOf( c ) : NULL;
	if ( !f ) return;
	int field = ((STG_AREA *)c->lpExt1)->lpField->FieldCode;
	ZeroMemory( took , sizeof(took) );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !p->lpsmSock || !p->dwObjectSerial || p->Position.Area!=field ) continue;
		for ( int k=0; k<f->count; k++ ) if ( f->user[k]==p->dwObjectSerial ) { took[i] = 1; break; }
	}
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( took[i] || !p->lpsmSock || !p->dwObjectSerial || p->Position.Area!=field ) continue;
		for ( int k=0; k<CONNECTMAX; k++ ) if ( took[k]==1 && Near( &rsPlayInfo[k] , p ) ) { took[i] = 2; break; }
	}
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !took[i] || p==killer || Near( killer , p ) || !p->smCharInfo.szName[0] ) continue;
		Daily_OnKill( p , c );
		Contratos_OnKill( p , c );
	}
	f->boss = NULL;
}

// ---------- where to look for a boss ----------
// The map with the next boss between two levels that the character may enter, -1 = none: minutes 0 = it is there now.
// skip: a map already told (-1 = none). name: the map's, in UTF-8.
int Chefes_Next( rsPLAYINFO *p , int lvA , int lvB , int skip , int *minutes , char *name , int size )
{
	SYSTEMTIME st; int best = -1;
	GetLocalTime( &st );
	int now = st.wHour*60+st.wMinute;
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i];
		if ( !a->lpStage || !a->lpField || a->lpField->FieldCode==skip || !Missoes_MayEnter( p , a->lpField ) ) continue;
		const char *map = WbMapName( a->lpField->szName );
		if ( !map ) continue;
		for ( int n=0; n<a->rsMonsterList.BossMonsterCount && n<rsBOSS_MONSTER_MAX; n++ ) {
			sBOSS_MONSTER *b = &a->rsMonsterList.sBossMonsters[n];
			if ( !b->MasterMonster || (int)b->MasterMonster->Level<lvA || (int)b->MasterMonster->Level>lvB ) continue;
			int wait = Alive( &Place[i][n] ) ? 0 : 9999;
			for ( int h=0; wait && h<b->OpenTimeCount && h<32; h++ ) {
				if ( b->bOpenTime[h]>=24 ) continue;
				int t = b->bOpenTime[h]*60+OpenBossTimeMin;
				if ( t<=now ) t = 1440+b->bOpenTime[h]*60+OpenBossTimeNext;
				if ( t-now<wait ) wait = t-now;
			}
			if ( wait==9999 || ( best>=0 && wait>=*minutes ) ) continue;
			best = a->lpField->FieldCode; *minutes = wait;
			if ( name ) Conversa_Utf8( map , name , size );
		}
	}
	return best;
}

// the name of a map of the world in UTF-8, "" when it has none there
void Chefes_MapName( int field , char *name , int size )
{
	const char *map = field>=0 && field<FIELD_MAX ? WbMapName( sField[field].szName ) : NULL;
	name[0] = 0;
	if ( map ) Conversa_Utf8( map , name , size );
}

// GM: "/chefe_gm" brings the map's first boss now
int Chefes_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( lstrcmpi( szChatCommand , "/chefe_gm" ) ) return FALSE;
	if ( !( p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) ) ) ) return FALSE;
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i];
		if ( !a->lpStage || !a->lpField || a->lpField->FieldCode!=(int)p->Position.Area || a->rsMonsterList.BossMonsterCount<1 ) continue;
		rsOpenBossMonster( a , &a->rsMonsterList.sBossMonsters[0] );
		return TRUE;
	}
	SendQuickMessage2( p , (char *)"> Este mapa n\343o tem chefe." );
	return TRUE;
}

// Once per timer tick, from OnSever.cpp beside Cacadas_Tick.
void Chefes_Tick()
{
	static DWORD dwLast = 0, dwBlow = 0;
	static int loaded = FALSE;
	if ( (dwPlayServTime-dwBlow)>=200 ) {
		dwBlow = dwPlayServTime;
		GpLoad();
		for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
			if ( !StageArea[i].lpStage || !StageArea[i].lpField ) continue;
			for ( int n=0; n<rsBOSS_MONSTER_MAX; n++ ) if ( !Place[i][n].gone && Alive( &Place[i][n] ) ) GpTick( &StageArea[i] , Place[i][n].boss , Place[i][n].serial , NULL , &Fight[i][n] );
		}
		for ( int b=1; b<=GP_HUNTS; b++ ) {
			STG_AREA *a; const char *name; smCHAR *c = Cacadas_Boss( b , &a , &name );
			if ( c ) GpTick( a , c , c->dwObjectSerial , name , &Hunt[b] );
		}
	}
	if ( (dwPlayServTime-dwLast)<2000 ) return;
	dwLast = dwPlayServTime;
	if ( !loaded ) { loaded = TRUE; FellLoad(); }
	WbFlush();
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		if ( !StageArea[i].lpStage || !StageArea[i].lpField ) continue;
		for ( int n=0; n<rsBOSS_MONSTER_MAX; n++ ) {
			sCH_PLACE *p = &Place[i][n];
			if ( !p->boss || p->gone ) continue;
			if ( !Alive( p ) ) {
				if ( p->boss->Flag && p->boss->dwObjectSerial==p->serial ) continue;		// Chefes_OnDeath is about to be called
				p->gone = TRUE; Tell( &StageArea[i] );
			}
			else if ( (dwPlayServTime-p->born)<CH_STAY*60000 ) {
				p->boss->ReopenCount = 1000;				// (else a monster with nobody near is removed)
				p->boss->dwLastTransTime = dwPlayServTime;	// (else srAutoCharMain removes one that nobody fought for 5 minutes, just as the first player comes near)
			}
		}
		Follow( &StageArea[i] , i );
	}
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !p->lpsmSock || !p->dwObjectSerial || !p->smCharInfo.szName[0] ) continue;
		if ( Seen[i].serial==p->dwObjectSerial && Seen[i].area==p->Position.Area ) continue;
		Seen[i].serial = p->dwObjectSerial; Seen[i].area = p->Position.Area;
		Chefes_Send( p );
	}
}
