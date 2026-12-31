// Missoes.cpp - the contracts that are lived on the map (TIPO in Contratos.txt): reach places, follow the monsters' clues
// to a place, hold a place while they come, duel who waits there. And the Marcos: one strange place on each map of the
// Jornada, that is only found by looking around. See contratos.md.
//
// The places are where monsters are born (the ground is good there): which one is decided by the contract's number, so it
// is the same for everyone and friends go together, and nobody has to write coordinates.
//
// Marcos.txt (UTF-8, beside server.exe, read again every 5 minutes):
//   marco N | MAP | NAME | WHAT IT TELLS       N 1 to 64, never reused: the characters keep it
//   premio LEMBRANCAS EXP                      for each one found (EXP: % of the level)
//
// Page lines:
//   #PTDAILY|K|G|id;kind;have;need;field;x;z;radius;left;heat|...       what he carries, sent when it changes; empty = nothing.
//        x and z only on a map that is loaded and when it is no secret; left: seconds, -1 = not running (a duel: 0 = he is here);
//        heat 1 (cold) to 5 (here): how near a secret place is, 0 = not on its map
//   #PTDAILY|K|O|n|heat                        the Marco of this map: 0 nothing near, 1 far to 4 here ("/marco_olhar" finds it)
//   #PTDAILY|K|F|n|found|name|what it tells    one was just found
//   #PTDAILY|K|W|n|map|found|name|what it tells       answer to "/marcos_dados" (the last two empty when not found), then
//   #PTDAILY|K|WZ|found|how many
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
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"
#include "Ordem.h"
#include "Contratos.h"

extern smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );	// OnSever.cpp
int Masmorras_Running( rsPLAYINFO *p );				// Masmorras.cpp
int Pvp_IsField( int field );						// Pvp.cpp
extern int FieldLimitLevel_Table[];				// field.cpp
void Nomes_Latin( char *s );						// Nomes.cpp

#define MS_REACH	260			// how near is "there"
#define MS_CIRCLE	350			// of a place to hold
#define MS_CALL		350			// how near the one who waits wakes up
#define MS_AWAY		6			// seconds outside the circle that lose it
#define MS_REST		15			// seconds until it can start again
#define MS_DUEL		600			// seconds the one who waits stays
#define MS_MOBS		32
#define MS_TOUGH	8			// how many of his kind the one who waits is worth
#define MS_WAVE		9			// seconds between those who come
#define MK_LOOK		260			// how near "look around" finds a Marco

struct sMSLIVE {
	DWORD player;				// dwObjectSerial, 0 = free
	int run, away; DWORD start, wave, rest;		// the contract being held or fought, 0 = none
	smCHAR *mob[MS_MOBS]; DWORD serial[MS_MOBS]; int mobs;
	char said[250]; int heat;	// the last lines sent
	int heatOf;
};
static sMSLIVE Live[CONNECTMAX];

struct sMARCO { int n; char map[24]; char name[40]; char text[170]; };
static sMARCO Marcos[CT_MARKS]; static int MarcoCount = 0, MarcoLemb = 30, MarcoExp = 2;
static DWORD dwMarcos = 0;

static int IsMap( const char *szName , const char *map )
{
	const char *b = szName; int len = 0;
	for ( const char *p=b; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[len] && b[len]!='.' ) len++;
	return lstrlen( map )==len && !_strnicmp( map , b , len );
}

static char *Clean( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static void MarcosLoad()
{
	char line[400]; FILE *fp;
	if ( dwMarcos && GetTickCount()-dwMarcos<300000 ) return;
	dwMarcos = GetTickCount(); if ( !dwMarcos ) dwMarcos = 1;
	fp = fopen( "Marcos.txt" , "r" );
	if ( !fp ) return;
	MarcoCount = 0;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int a, b;
		if ( sscanf( line , "premio %d %d" , &a , &b )==2 ) { MarcoLemb = a<0 ? 0 : a; MarcoExp = b<0 ? 0 : b; continue; }
		if ( strncmp( line , "marco " , 6 ) || MarcoCount>=CT_MARKS ) continue;
		char *f[4]; int n = 0;
		f[n++] = line+6;
		for ( char *p=line+6; *p && n<4; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
		if ( n<4 ) continue;
		sMARCO *m = &Marcos[MarcoCount];
		m->n = atoi( f[0] );
		if ( m->n<1 || m->n>CT_MARKS ) continue;
		lstrcpyn( m->map , Clean( f[1] ) , sizeof(m->map) );
		lstrcpyn( m->name , Clean( f[2] ) , sizeof(m->name) );
		lstrcpyn( m->text , Clean( f[3] ) , sizeof(m->text) );
		MarcoCount++;
	}
	fclose( fp );
}

static STG_AREA *AreaOf( int field )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==field ) return &StageArea[i];
	return NULL;
}

// ---------- where to hunt ----------
void Chefes_MapName( int field , char *name , int size );		// Chefes.cpp

int Missoes_MayEnter( rsPLAYINFO *p , sFIELD *f )
{
	int need = f->LimitLevel>FieldLimitLevel_Table[f->FieldCode] ? f->LimitLevel : FieldLimitLevel_Table[f->FieldCode];
	return need<=(int)p->smCharInfo.Level && !Pvp_IsField( f->FieldCode ) && f->FieldCode!=rsCASTLE_FIELD && f->FieldCode!=rsSOD_FIELD;
}

int Missoes_Best( rsPLAYINFO *p , int lvA , int lvB )
{
	int best = -1, score = 0, want = (int)p->smCharInfo.Level; char name[70];
	if ( want<lvA ) want = lvA;
	if ( want>lvB ) want = lvB;
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i]; int all = 0, in = 0, sum = 0;
		if ( !a->lpStage || !a->lpField || !Missoes_MayEnter( p , a->lpField ) ) continue;
		for ( int k=0; k<a->rsMonsterList.Counter; k++ ) {
			rsSTG_MONSTER *m = &a->rsMonsterList.rsMonster[k];
			if ( !m->lpCharInfo || m->lpCharInfo->wPlayClass[0]==MONSTER_CLASS_BOSS ) continue;
			all++;
			if ( (int)m->lpCharInfo->Level>=lvA && (int)m->lpCharInfo->Level<=lvB ) { in++; sum += m->lpCharInfo->Level; }
		}
		if ( !in || in*10<all*6 ) continue;						// most of the map has to count
		Chefes_MapName( a->lpField->FieldCode , name , sizeof(name) );
		if ( !name[0] ) continue;
		int off = abs( sum/in-want ), s = 1000-off*10+in*20/all;		// near his level, and with few that do not count
		if ( best<0 || s>score ) { best = a->lpField->FieldCode; score = s; }
	}
	return best;
}

int Missoes_Where( rsPLAYINFO *p , sCT *ct )
{
	int minutes;
	if ( ct->maps[0] || ct->kind!=CT_KILL ) return -1;
	if ( ct->boss ) return Chefes_Next( p , ct->lvA , ct->lvB , -1 , &minutes , NULL , 0 );
	return Missoes_Best( p , ct->lvA , ct->lvB );
}

static double Far( int x , int z , int x2 , int z2 ) { return sqrt( (double)( x-x2 )*( x-x2 )+(double)( z-z2 )*( z-z2 ) ); }

// Place number step (from 0) of contract id on this map: far from the one before it and from the map's entrance NPCs' crowd.
static int Place( int id , int step , STG_AREA *a , int *x , int *z )
{
	int px[16], pz[16];
	if ( step>15 ) step = 15;
	for ( int s=0; s<=step; s++ ) {
		int best = -1; unsigned low = 0xFFFFFFFF;
		for ( int need=1500; best<0 && need>=0; need-=300 )
			for ( int i=0; i<STG_START_POINT_MAX; i++ ) {
				STG_START_POINT *p = &a->StartPoint[i];
				if ( !p->state ) continue;
				int used = 0;
				for ( int k=0; k<s; k++ ) if ( Far( p->x , p->z , px[k] , pz[k] )<( k==s-1 ? need : need/2 ) ) used = 1;
				if ( used ) continue;
				// by where it is and not by its number: the same place after a point is closed (Ordem.cpp)
				unsigned h = (unsigned)id*2654435761u ^ (unsigned)( s+1 )*40503u*65537u ^ (unsigned)p->x*73856093u ^ (unsigned)p->z*19349663u;
				h ^= h>>15; h *= 2246822519u; h ^= h>>13;
				if ( best<0 || h<low ) { best = i; low = h; }
			}
		if ( best<0 ) return FALSE;
		px[s] = a->StartPoint[best].x; pz[s] = a->StartPoint[best].z;
	}
	*x = px[step]; *z = pz[step];
	return TRUE;
}

// one that comes back every day is not always in the same place
static int Seed( sCT *ct ) { return ct->repeat ? ct->id+(int)( ( time( NULL )-10800 )/86400 )*1000 : ct->id; }

static void Stop( sMSLIVE *w , DWORD rest )
{
	Prova_Dismiss( w->mob , w->serial , w->mobs );
	w->mobs = 0; w->run = 0; w->away = 0;
	w->rest = dwPlayServTime+rest*1000;
}

static sMSLIVE *Of( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	if ( i<0 || i>=CONNECTMAX ) return NULL;
	sMSLIVE *w = &Live[i];
	if ( w->player!=p->dwObjectSerial ) {
		if ( w->player ) Stop( w , 0 );
		ZeroMemory( w , sizeof(*w) );
		w->player = p->dwObjectSerial; w->heat = -1; w->rest = dwPlayServTime;
		w->said[0] = '?'; w->said[1] = 0;
	}
	return w;
}

void Missoes_Forget( rsPLAYINFO *p )
{
	sMSLIVE *w = Of( p );
	if ( w ) { w->said[0] = '?'; w->said[1] = 0; w->heat = -1; }
}

// P% of the kills leave one, and nobody waits more than three times the usual
int Missoes_Clue( rsPLAYINFO *p , sCT *ct , int have )
{
	static struct { DWORD player; int id, dry; } Dry[256];
	int i = (int)( ( p->dwObjectSerial*31+ct->id )%256 );
	if ( Dry[i].player!=p->dwObjectSerial || Dry[i].id!=ct->id ) { Dry[i].player = p->dwObjectSerial; Dry[i].id = ct->id; Dry[i].dry = 0; }
	if ( rand()%100<ct->arg || ++Dry[i].dry>=300/ct->arg ) { Dry[i].dry = 0; return TRUE; }
	return FALSE;
}

static int SlotOf( sCTCHAR *c , int id )
{
	for ( int i=0; i<c->n; i++ ) if ( c->id[i]==id ) return c->state[i]==1 ? i : -1;
	return -1;
}

// the deed is done: for him, and for who is there with the same contract
static void Done( rsPLAYINFO *p , sCT *ct , int x , int z )
{
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( !Ordem_Playing( o ) || o->Position.Area!=p->Position.Area ) continue;
		if ( o!=p && Far( o->Position.x>>FLOATNS , o->Position.z>>FLOATNS , x , z )>1200 ) continue;
		sCTCHAR *c = Contratos_Get( o ); int s = SlotOf( c , ct->id );
		if ( s>=0 ) Contratos_Step( o , c , s , ct );
	}
}

static void Hold( rsPLAYINFO *p , sMSLIVE *w , sCT *ct , double d , int x , int z )
{
	if ( w->run!=ct->id ) {
		if ( w->run || d>MS_CIRCLE-80 || p->smCharInfo.Life[0]<=0 || (int)( dwPlayServTime-w->rest )<0 || Masmorras_Running( p ) ) return;
		w->run = ct->id; w->start = w->wave = dwPlayServTime; w->away = 0; w->mobs = 0;
		Contratos_Notice( p , u8"Eles vêm vindo! Fique no lugar até o tempo acabar." );
	}
	int gone = (int)( ( dwPlayServTime-w->start )/1000 );
	if ( p->smCharInfo.Life[0]<=0 ) { Stop( w , MS_REST ); Contratos_Notice( p , u8"Você caiu, e o lugar se perdeu. Volte e tente de novo." ); return; }
	if ( d>MS_CIRCLE ) { if ( ++w->away>MS_AWAY ) { Stop( w , MS_REST ); Contratos_Notice( p , u8"Você saiu, e o lugar se perdeu. Volte e tente de novo." ); return; } }
	else w->away = 0;
	if ( gone>=ct->goal ) { Stop( w , 0 ); Done( p , ct , x , z ); return; }
	if ( (int)( dwPlayServTime-w->wave )>=0 ) {
		w->wave = dwPlayServTime+MS_WAVE*1000;
		int alive = 0;
		for ( int i=0; i<w->mobs; i++ )				// who fell leaves his place in the list
			if ( w->mob[i]->Flag && w->mob[i]->dwObjectSerial==w->serial[i] && w->mob[i]->smCharInfo.Life[0]>0 ) { w->mob[alive] = w->mob[i]; w->serial[alive++] = w->serial[i]; }
		w->mobs = alive;
		if ( alive<8 ) w->mobs = Prova_Around( p , w->mob , w->serial , w->mobs , MS_MOBS , 2+( gone*2>ct->goal ) , ct->goal-gone+60 );
	}
}

// Who waits is worth MS_TOUGH of his kind, so that a duel is a fight and one player still wins it. (Life is a short.)
static void Champion( smCHAR_INFO *i )
{
	int soft = 100-(int)i->Absorption;
	if ( soft<20 ) return;							// a boss is already one
	int worth = i->Life[1]*MS_TOUGH, life = worth>30000 ? 30000 : worth;
	soft = (int)( (double)soft*life/worth );
	if ( soft<8 ) soft = 8;
	i->Life[0] = i->Life[1] = (short)life;
	i->Absorption = 100-soft;
	for ( int k=0; k<2; k++ ) i->Attack_Damage[k] = i->Attack_Damage[k]*5/4;
}

static void Duel( rsPLAYINFO *p , sMSLIVE *w , sCT *ct , double d , int x , int z , STG_AREA *a )
{
	if ( w->run!=ct->id ) {
		if ( w->run || d>MS_CALL || p->smCharInfo.Life[0]<=0 || (int)( dwPlayServTime-w->rest )<0 || Masmorras_Running( p ) ) return;
		int fx = x<<FLOATNS, fz = z<<FLOATNS;
		smCHAR *c = OpenMonsterFromName( ct->foe , fx , a->lpStage->GetHeight( fx , fz ) , fz , NULL );
		if ( !c ) { w->rest = dwPlayServTime+MS_REST*1000; return; }
		if ( ct->foeName[0] ) {
			lstrcpyn( c->smCharInfo.szName , ct->foeName , sizeof(c->smCharInfo.szName) );
			Nomes_Latin( c->smCharInfo.szName );
		}
		Champion( &c->smCharInfo );
		c->smMonsterInfo.FallItemCount = 0;			// the prize is the contract's
		c->ReopenCount = 1000;
		c->dwUpdateCharInfoTime = dwPlayServTime+( MS_DUEL+60 )*1000;
		w->run = ct->id; w->start = dwPlayServTime; w->away = 0;
		w->mob[0] = c; w->serial[0] = c->dwObjectSerial; w->mobs = 1;
		char t[120];
		wsprintf( t , "%s apareceu!" , ct->foeName[0] ? ct->foeName : u8"Quem você procura" );
		Contratos_Notice( p , t );
		return;
	}
	smCHAR *c = w->mob[0];
	if ( c->Flag && c->dwObjectSerial==w->serial[0] ) {
		if ( c->smCharInfo.Life[0]<=0 ) { Stop( w , 0 ); Done( p , ct , x , z ); return; }
		c->ReopenCount = 1000; c->dwLastTransTime = dwPlayServTime;		// (else the server takes away one that nobody hits)
		if ( dwPlayServTime-w->start<MS_DUEL*1000 ) return;
	}
	Stop( w , MS_REST );
	Contratos_Notice( p , u8"Ele voltou para a névoa. Volte ao lugar para chamá-lo de novo." );
}

static int Heat( double d ) { return d<=MS_REACH ? 5 : d<=500 ? 4 : d<=1000 ? 3 : d<=2000 ? 2 : 1; }

// the Marco of the map he is on and has not found yet
static sMARCO *MarcoHere( rsPLAYINFO *p , sCTCHAR *c , STG_AREA *a )
{
	if ( !a ) return NULL;
	for ( int i=0; i<MarcoCount; i++ ) {
		int b = Marcos[i].n-1;
		if ( IsMap( a->lpField->szName , Marcos[i].map ) ) return ( c->marks[b/32]>>( b%32 ) )&1 ? NULL : &Marcos[i];
	}
	return NULL;
}

static double MarcoFar( rsPLAYINFO *p , sMARCO *m , STG_AREA *a )
{
	int x, z;
	if ( !Place( 90000+m->n , 0 , a , &x , &z ) ) return 1e9;
	return Far( p->Position.x>>FLOATNS , p->Position.z>>FLOATNS , x , z );
}

static void Follow( rsPLAYINFO *p , sMSLIVE *w , int send )			// once a second
{
	char line[250]; int len = 0, running = 0;
	sCTCHAR *c = Contratos_Get( p );
	STG_AREA *a = AreaOf( (int)p->Position.Area );
	int px = p->Position.x>>FLOATNS, pz = p->Position.z>>FLOATNS;
	line[0] = 0;
	for ( int i=0; i<c->n; i++ ) {
		if ( c->state[i]!=1 ) continue;
		sCT *ct = Contratos_Find( c->id[i] );
		if ( !ct ) continue;
		int step = ct->kind==CT_FIND ? c->kills[i] : 0, x = 0, z = 0, sx = 0, sz = 0, heat = 0, left = -1, radius = 0;
		int here = ct->maps[0] && a && Contratos_InMaps( ct , a ), on = c->kills[i]<ct->goal;
		if ( ct->kind==CT_CLUE && c->kills[i]<ct->goal-1 ) on = 0;			// no place yet
		int placed = ct->kind!=CT_KILL && ct->kind!=CT_CARRY && on;
		if ( placed && here && Place( Seed( ct ) , step , a , &x , &z ) ) {
			double d = Far( px , pz , x , z );
			if ( w->run==ct->id ) running = 1;
			if ( ct->kind==CT_HOLD ) Hold( p , w , ct , d , x , z );
			else if ( ct->kind==CT_DUEL ) Duel( p , w , ct , d , x , z , a );
			else if ( d<=MS_REACH && p->smCharInfo.Life[0]>0 ) {
				Contratos_Step( p , c , i , ct );
				if ( ct->kind==CT_FIND && c->kills[i]<ct->goal ) Place( Seed( ct ) , c->kills[i] , a , &x , &z );
			}
			if ( ct->kind==CT_CLUE ) heat = Heat( d );			// a secret: only how near
			else if ( c->kills[i]<ct->goal ) { sx = x; sz = z; radius = ct->kind==CT_HOLD ? MS_CIRCLE : MS_REACH; }
			if ( w->run==ct->id && ct->kind==CT_HOLD ) { left = ct->goal-(int)( ( dwPlayServTime-w->start )/1000 ); if ( left<0 ) left = 0; }
			if ( w->run==ct->id && ct->kind==CT_DUEL ) left = 0;			// he is here
		}
		int field = here ? (int)p->Position.Area : ct->maps[0] ? Missoes_Field( ct ) : on ? Missoes_Where( p , ct ) : -1;
		if ( len<170 ) {
			wsprintf( line+len , "%s%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , len ? "|" : "" , ct->id , ct->kind , c->kills[i] , ct->goal , field , sx , sz , radius , left , heat );
			len = lstrlen( line );
		}
	}
	if ( w->run && !running && dwPlayServTime-w->start>1500 ) {			// he left the map, or let the contract go
		Stop( w , MS_REST );
		Contratos_Notice( p , u8"Você saiu do mapa. O lugar espera a sua volta." );
	}
	if ( ( send || running ) && lstrcmp( line , w->said ) ) {
		char msg[300];
		lstrcpyn( w->said , line , sizeof(w->said) );
		wsprintf( msg , "#PTDAILY|K|G|%s" , line );
		SendQuickMessage2( p , msg );
	}
	if ( !send ) return;
	sMARCO *m = MarcoHere( p , c , a );
	int heat = 0;
	if ( m ) { double d = MarcoFar( p , m , a ); heat = d<=MK_LOOK ? 4 : d<=500 ? 3 : d<=1000 ? 2 : d<=1700 ? 1 : 0; }
	int of = m ? m->n : 0;
	if ( heat!=w->heat || of!=w->heatOf ) {
		char msg[60];
		w->heat = heat; w->heatOf = of;
		wsprintf( msg , "#PTDAILY|K|O|%d|%d" , of , heat );
		SendQuickMessage2( p , msg );
	}
}

// Once per timer tick, from OnSever.cpp beside Novidades_Tick.
void Missoes_Tick()
{
	static DWORD dwLast = 0, dwSave = 0; static int turn = 0;
	static const char *volatile szMark = "Eles vem vindo! CACADAS-MISSOES-2";		// lets the update scripts check what this server.exe has
	(void)szMark;
	if ( ( dwPlayServTime-dwLast )<1000 ) return;
	dwLast = dwPlayServTime; turn = !turn;
	Contratos_CheckLoad();
	MarcosLoad();
	if ( ( dwPlayServTime-dwSave )>=60000 ) { dwSave = dwPlayServTime; Contratos_SaveAll(); }		// a restart loses a minute of hunting at most
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ordem_Playing( p ) || !p->TransInfoFlag ) { if ( Live[i].player ) { Stop( &Live[i] , 0 ); Live[i].player = 0; } continue; }
		Follow( p , Of( p ) , turn );
	}
}

int Marcos_Count( rsPLAYINFO *p )
{
	int n = 0;
	if ( !p || !p->smCharInfo.szName[0] ) return 0;
	sCTCHAR *c = Contratos_Get( p );
	for ( int k=0; k<2; k++ ) for ( unsigned b=c->marks[k]; b; b&=b-1 ) n++;
	return n;
}

int Marcos_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char msg[260];
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/marcos_dados" ) ) {
		MarcosLoad();
		sCTCHAR *c = Contratos_Get( p );
		for ( int i=0; i<MarcoCount; i++ ) {
			sMARCO *m = &Marcos[i]; int b = m->n-1, got = ( c->marks[b/32]>>( b%32 ) )&1;
			wsprintf( msg , "#PTDAILY|K|W|%d|%s|%d|%s|%s" , m->n , m->map , got , got ? m->name : "" , got ? m->text : "" );
			SendQuickMessage2( p , msg );
		}
		wsprintf( msg , "#PTDAILY|K|WZ|%d|%d" , Marcos_Count( p ) , MarcoCount );
		SendQuickMessage2( p , msg );
		return TRUE;
	}
	if ( lstrcmpi( szChatCommand , "/marco_olhar" ) ) return FALSE;
	MarcosLoad();
	sCTCHAR *c = Contratos_Get( p );
	STG_AREA *a = AreaOf( (int)p->Position.Area );
	sMARCO *m = MarcoHere( p , c , a );
	if ( !m || p->smCharInfo.Life[0]<=0 ) { Contratos_Notice( p , u8"Você olha em volta, e nada chama a atenção." ); return TRUE; }
	if ( MarcoFar( p , m , a )>MK_LOOK ) { Contratos_Notice( p , u8"Ainda não é aqui. Chegue mais perto." ); return TRUE; }
	int b = m->n-1;
	c->marks[b/32] |= 1u<<( b%32 );
	Contratos_Save( c );
	wsprintf( msg , "#PTDAILY|K|F|%d|%d|%s|%s" , m->n , Marcos_Count( p ) , m->name , m->text );
	SendQuickMessage2( p , msg );
	if ( MarcoLemb>0 ) Oferenda_AddLemb( p->szID , MarcoLemb );
	if ( MarcoExp>0 ) {
		int top = 0;			// going back to an easy map is worth little
		for ( int k=0; k<a->rsMonsterList.Counter; k++ ) if ( a->rsMonsterList.rsMonster[k].lpCharInfo && (int)a->rsMonsterList.rsMonster[k].lpCharInfo->Level>top ) top = a->rsMonsterList.rsMonster[k].lpCharInfo->Level;
		Aventura_Give( p , MarcoExp , top , "marco" );
	}
	return TRUE;
}
