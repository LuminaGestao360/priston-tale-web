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
//   #PTDAILY|H|E|field;minute;tomorrow;now           end of the map's bosses; minute = the minute of the hour at which every
//                                                    boss comes today, tomorrow = the same for tomorrow, now = minutes since midnight
#include <windows.h>
#include <stdio.h>
#include <time.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\effectsnd.h"
#include "onserver.h"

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

// Once per timer tick, from OnSever.cpp beside Cacadas_Tick.
void Chefes_Tick()
{
	static DWORD dwLast = 0;
	static int loaded = FALSE;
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
