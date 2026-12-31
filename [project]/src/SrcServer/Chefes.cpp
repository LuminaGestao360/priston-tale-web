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

void Chefes_Born( STG_AREA *a , sBOSS_MONSTER *b , smCHAR *c )
{
	sCH_PLACE *p = PlaceOf( a , b );
	if ( !p || !c || !a->lpField ) return;
	p->gone = FALSE;
	p->boss = c; p->serial = c->dwObjectSerial; p->born = dwPlayServTime;
	p->set = FALSE;
	Chefes_Grand( c );
	Tell( a );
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

// ---------- hunting spots ----------
// Why: the .spp of a map spreads up to 200 birth places all over it, 2 monsters in each, so a hunter walked more than
// he hit. On a hunting map only the birth places around a few spots are used, and each takes more monsters. Nothing is
// written to the .spp: the other places stay (bosses, missions) and only have no monsters of their own.
#define PT_RED		3		// many monsters
#define PT_ORANGE	3		// a middle number
#define PT_YELLOW	4		// few
#define PT_ALL		( PT_RED+PT_ORANGE+PT_YELLOW )
#define PT_APART	1400	// map units between two spots (27 = a metre)
static struct sPT_MAP {
	int built, count;					// count 0 = a map left as it was (town, castle, arena...)
	struct { int x, z, size; } spot[PT_ALL];		// size 3 red, 2 orange, 1 yellow
	BYTE cap[STG_START_POINT_MAX];
} Pt[STAGE_AREA_MAX];

static int PtNear( STG_START_POINT *a , STG_START_POINT *b , int r )
{
	int dx = a->x-b->x, dz = a->z-b->z;
	return abs( dx )<=r && abs( dz )<=r && dx*dx+dz*dz<=r*r;
}

static void PtBuild( STG_AREA *a , sPT_MAP *m )
{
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
	// no more monsters on the map than the spots ask for: the load on the server never grows (the birth rate is the .spm's)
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

struct sGP_BOSS { char map[24]; int level; char plan[3][8]; char say[3][150]; };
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
}

static sGP_BOSS *GpOf( STG_AREA *a , smCHAR *boss )
{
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

static void GpTick( STG_AREA *a , sCH_PLACE *p , sGP_FIGHT *f )
{
	rsPLAYINFO *who[64]; char msg[200];
	smCHAR *boss = p->boss;
	if ( f->serial!=p->serial ) { ZeroMemory( f , sizeof(*f) ); f->serial = p->serial; }
	if ( !f->of && !( f->of = GpOf( a , boss ) ) ) return;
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
	SendQuickMessage2( p , (char *)"> Este mapa nao tem chefe." );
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
			for ( int n=0; n<rsBOSS_MONSTER_MAX; n++ ) if ( !Place[i][n].gone && Alive( &Place[i][n] ) ) GpTick( &StageArea[i] , &Place[i][n] , &Fight[i][n] );
		}
	}
	if ( (dwPlayServTime-dwLast)<2000 ) return;
	dwLast = dwPlayServTime;
	if ( !loaded ) { loaded = TRUE; FellLoad(); }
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
