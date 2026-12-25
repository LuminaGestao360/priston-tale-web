// Casamento.cpp - marriage between two characters of different sex. See casamento.md.
// Server side. Being together is what pays: some EXP while both are near and moving (never gold, drops, damage or
// defence), petals and light round both (Aura.cpp hands it to the game), and the hours together raise the Bodas
// (Papel, Cristal, Prata, Ouro, Diamante). Each may also travel to the other now and then.
//
// The sex comes from the class, the same split the costumes use (sinCostumeFits, sinInvenTory.cpp).
// One proposes, the other accepts; both online, near each other, in a town (the Sacerdote do Templo stands in
// Ricarten and Pillai). Each account pays an offering in Lembrancas (Oferenda.cpp). The couple gets a title
// (Titulo.cpp) and the whole server a notice. Either one may divorce alone; the one who asks waits some days.
//
// Settings: Casamento.txt beside server.exe (re-read every 5 minutes): ligado 0|1, nivel N, oferenda N, espera DAYS,
//   exp A B C D E (percent at each Bodas), horas B C D E (together, to reach the 2nd to the 5th), viagem MINUTES between travels.
// Data: DataServer\Casamento\casais.txt, rewritten on each change (casais.tmp -> casais.txt, the old one kept as .bak):
//   CASAL  since  name  account  class  name  account  class  secondsTogether  noEffect  noEffect
//   PESSOA name  account  waitUntil  blocked  ex        waiting after a divorce / proposals blocked / news not read yet
//
// Chat commands (the page, casamento.js, types them): /casamento_dados, /casar <name>, /casar_aceitar, /casar_recusar,
// /casar_cancelar, /casar_bloquear 0|1, /divorciar sim, /casar_ir (travel to the spouse), /casar_efeito 0|1, /casamento_casais. Lines to the page:
//   #PTDAILY|W|S|on;level;offering;waitDays;lembrancas;blocked;daysToWait;inTown;female;married     answers /diarias_dados too
//   #PTDAILY|W|C|name;class;yyyy-mm-dd;days;online;bodas;minutes together;exp now;near;effect;seconds to travel again    the spouse
//   #PTDAILY|W|B|exp,exp,exp,exp,exp;hours,hours,hours,hours,hours;travel minutes          what each Bodas gives
//   #PTDAILY|W|V|c or b;name;name;bodas;same map                                to everyone: a wedding, a couple's new Bodas
//   #PTDAILY|W|R|place;name;name;bodas;minutes together    #PTDAILY|W|Q         the couples longest together; end
//   #PTDAILY|W|P|in or out;name;class;level;seconds left                       a proposal waiting
//   #PTDAILY|W|K|name;class;level        #PTDAILY|W|Z                          who is near and may be asked; end
//   #PTDAILY|W|N|code;name               a notice (codes in Notice calls below, texts in the page)
//   #PTDAILY|W|A                         the priest was clicked: open the window
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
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
#include "Chama.h"
#include "../pvpfield.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern int rsSetNoticeMessage( char *szMessage );
extern rsPLAYINFO *FindUserFromName( char *szName );
int  Oferenda_GetLemb( const char *szID );				// Oferenda.cpp
int  Oferenda_SpendLemb( const char *szID , int price );
void Oferenda_AddLemb( const char *szID , int add );
void Titulo_Choose( rsPLAYINFO *p , const char *szTitle );		// Titulo.cpp
void Titulo_Refresh( rsPLAYINFO *p );

#define CAS_MAX			5000
#define CAS_PES_MAX		5000
#define CAS_ASK_MAX		64
#define CAS_ASK_MS		60000			// a proposal waits this long
#define CAS_REFUSED_MS	600000			// the same person can't be asked again by the one refused
#define CAS_NEAR_MAX	20
#define CAS_DAY			86400

#define CAS_FILE		"DataServer\\Casamento\\casais.txt"
#define CAS_FILE_TMP	"DataServer\\Casamento\\casais.tmp"
#define CAS_FILE_BAK	"DataServer\\Casamento\\casais.bak"

struct sCASWHO { char name[32]; char id[32]; int cls; };
#define CAS_BODAS	5
struct sCASAL { __int64 since; sCASWHO who[2]; int secs; int noGlow[2]; DWORD dwTravel[2]; };	// secs: together
struct sCASPES { char name[32]; char id[32]; __int64 until; int blocked; char ex[32]; };
struct sCASASK { char from[32]; char to[32]; DWORD dwTime; int refused; };		// refused: kept to hold off a new proposal

static sCASAL *Casais = NULL;
static sCASPES *Pes = NULL;
static int CasCount = 0, PesCount = 0;
static sCASASK Ask[CAS_ASK_MAX];

static int On = 1, MinLevel = 40, Offering = 480, WaitDays = 7;
static int BodasExp[CAS_BODAS] = { 5, 6, 7, 8, 10 }, BodasHours[CAS_BODAS] = { 0, 10, 40, 120, 300 }, TravelMin = 30;
static DWORD dwConfig = 0; static int ConfigRead = 0;
static int CoupleGen = 1;			// goes up when a couple begins or ends: the places in Casais[] changed
static const char *BodasName[CAS_BODAS] = { "Papel", "Cristal", "Prata", "Ouro", "Diamante" };

// 1 = a woman. Archer, Atalanta, Priestess, Assassin and Martial Artist; the other classes are men.
int Casamento_Female( int job )
{
	return job==JOBCODE_ARCHER || job==JOBCODE_ATALANTA || job==JOBCODE_PRIESTESS || job==JOBCODE_ASSASSIN || job==JOBCODE_MARTIALARTIST;
}

static void Config()
{
	char line[160]; FILE *fp; int n, v[CAS_BODAS];
	if ( ConfigRead && GetTickCount()-dwConfig<300000 ) return;
	ConfigRead = 1; dwConfig = GetTickCount();
	fp = fopen( "Casamento.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "ligado %d" , &n )==1 ) On = n!=0;
		else if ( sscanf( line , "nivel %d" , &n )==1 && n>=1 ) MinLevel = n;
		else if ( sscanf( line , "oferenda %d" , &n )==1 && n>=0 ) Offering = n;
		else if ( sscanf( line , "espera %d" , &n )==1 && n>=0 && n<=365 ) WaitDays = n;
		else if ( sscanf( line , "viagem %d" , &n )==1 && n>=0 ) TravelMin = n;
		else if ( sscanf( line , "exp %d %d %d %d %d" , &v[0] , &v[1] , &v[2] , &v[3] , &v[4] )==5 ) {
			for ( int i=0; i<CAS_BODAS; i++ ) BodasExp[i] = v[i]<0 ? 0 : v[i]>100 ? 100 : v[i];
		}
		else if ( sscanf( line , "horas %d %d %d %d" , &v[1] , &v[2] , &v[3] , &v[4] )==4 && v[1]>0 && v[2]>v[1] && v[3]>v[2] && v[4]>v[3] && v[4]<100000 )
			for ( int i=1; i<CAS_BODAS; i++ ) BodasHours[i] = v[i];
	}
	fclose( fp );
}

// splits at tabs, empty fields kept; returns how many
static int Fields( char *line , char **f , int max )
{
	int n = 0;
	line[strcspn( line , "\r\n" )] = 0;
	while ( n<max ) {
		f[n++] = line;
		line = strchr( line , '\t' );
		if ( !line ) break;
		*line++ = 0;
	}
	return n;
}

static int Load()
{
	char line[320], *f[11]; FILE *fp; int n;
	if ( Casais ) return TRUE;
	Casais = new sCASAL[CAS_MAX]; Pes = new sCASPES[CAS_PES_MAX];
	ZeroMemory( Casais , sizeof(sCASAL)*CAS_MAX ); ZeroMemory( Pes , sizeof(sCASPES)*CAS_PES_MAX );
	fp = fopen( CAS_FILE , "r" );
	if ( !fp ) fp = fopen( CAS_FILE_BAK , "r" );		// stopped between the two renames of Save
	if ( !fp ) return TRUE;
	while ( fgets( line , sizeof(line) , fp ) ) {
		n = Fields( line , f , 11 );
		if ( ( n==8 || n==11 ) && !lstrcmp( f[0] , "CASAL" ) && CasCount<CAS_MAX ) {
			sCASAL *c = &Casais[CasCount++];
			c->since = strtoll( f[1] , NULL , 10 );
			for ( int i=0; i<2; i++ ) {
				lstrcpyn( c->who[i].name , f[2+i*3] , 32 ); lstrcpyn( c->who[i].id , f[3+i*3] , 32 ); c->who[i].cls = atoi( f[4+i*3] );
				if ( n==11 ) c->noGlow[i] = atoi( f[9+i] );
			}
			if ( n==11 ) c->secs = atoi( f[8] );
		}
		else if ( n==6 && !lstrcmp( f[0] , "PESSOA" ) && PesCount<CAS_PES_MAX ) {
			sCASPES *s = &Pes[PesCount++];
			lstrcpyn( s->name , f[1] , 32 ); lstrcpyn( s->id , f[2] , 32 );
			s->until = strtoll( f[3] , NULL , 10 ); s->blocked = atoi( f[4] ); lstrcpyn( s->ex , f[5] , 32 );
		}
	}
	fclose( fp );
	return TRUE;
}

static int Save()
{
	__int64 now = (__int64)time( NULL ); FILE *fp; int i, bad;
	CreateDirectory( "DataServer\\Casamento" , NULL );
	for ( i=0; i<PesCount; )		// nothing left to remember about this one
		if ( Pes[i].until<=now && !Pes[i].blocked && !Pes[i].ex[0] ) Pes[i] = Pes[--PesCount]; else i++;
	fp = fopen( CAS_FILE_TMP , "w" );
	if ( !fp ) return FALSE;
	for ( i=0; i<CasCount; i++ ) {
		sCASAL *c = &Casais[i];
		fprintf( fp , "CASAL\t%I64d\t%s\t%s\t%d\t%s\t%s\t%d\t%d\t%d\t%d\n" , c->since , c->who[0].name , c->who[0].id , c->who[0].cls ,
			c->who[1].name , c->who[1].id , c->who[1].cls , c->secs , c->noGlow[0] , c->noGlow[1] );
	}
	for ( i=0; i<PesCount; i++ )
		fprintf( fp , "PESSOA\t%s\t%s\t%I64d\t%d\t%s\n" , Pes[i].name , Pes[i].id , Pes[i].until , Pes[i].blocked , Pes[i].ex );
	bad = ferror( fp );
	if ( fclose( fp ) || bad ) return FALSE;
	remove( CAS_FILE_BAK );
	rename( CAS_FILE , CAS_FILE_BAK );
	if ( rename( CAS_FILE_TMP , CAS_FILE ) ) { rename( CAS_FILE_BAK , CAS_FILE ); return FALSE; }
	return TRUE;
}

// a change that did not reach the disk: back to what the disk has
static void Forget()
{
	delete [] Casais; delete [] Pes;
	Casais = NULL; Pes = NULL; CasCount = PesCount = 0; CoupleGen++;
}

// the couple of this character, me = its place (0/1). The account must match: a name may be used again after a deletion.
static sCASAL *Couple( const char *szName , const char *szID , int *me )
{
	Load();
	for ( int i=0; i<CasCount; i++ ) for ( int k=0; k<2; k++ )
		if ( !lstrcmpi( Casais[i].who[k].name , szName ) && !lstrcmpi( Casais[i].who[k].id , szID ) ) { if ( me ) *me = k; return &Casais[i]; }
	return NULL;
}
static sCASAL *CoupleOf( rsPLAYINFO *p , int *me ) { return Couple( p->smCharInfo.szName , p->szID , me ); }

rsPLAYINFO *Casamento_Spouse( rsPLAYINFO *p )		// the spouse of this player, when online (Segredos.cpp)
{
	int me; sCASAL *c = CoupleOf( p , &me );
	rsPLAYINFO *o = c ? FindUserFromName( c->who[1-me].name ) : NULL;
	return o && !lstrcmpi( o->szID , c->who[1-me].id ) ? o : NULL;
}

static sCASPES *Person( const char *szName , const char *szID , int create )
{
	Load();
	for ( int i=0; i<PesCount; i++ ) if ( !lstrcmpi( Pes[i].name , szName ) && !lstrcmpi( Pes[i].id , szID ) ) return &Pes[i];
	if ( !create || PesCount>=CAS_PES_MAX ) return NULL;
	sCASPES *s = &Pes[PesCount++];
	ZeroMemory( s , sizeof(*s) );
	lstrcpyn( s->name , szName , 32 ); lstrcpyn( s->id , szID , 32 );
	return s;
}

static int DaysToWait( rsPLAYINFO *p )
{
	sCASPES *s = Person( p->smCharInfo.szName , p->szID , 0 ); __int64 now = (__int64)time( NULL );
	return s && s->until>now ? (int)( ( s->until-now+CAS_DAY-1 )/CAS_DAY ) : 0;
}
static int Blocked( rsPLAYINFO *p ) { sCASPES *s = Person( p->smCharInfo.szName , p->szID , 0 ); return s && s->blocked; }

static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }
static int InTown( rsPLAYINFO *p )
{
	int a = (int)p->Position.Area;
	return a>=0 && a<FIELD_MAX && sField[a].State==FIELD_STATE_VILLAGE;
}
static int Near( rsPLAYINFO *a , rsPLAYINFO *b )
{
	if ( a->Position.Area!=b->Position.Area ) return FALSE;
	__int64 x = ( a->Position.x-b->Position.x )>>FLOATNS, z = ( a->Position.z-b->Position.z )>>FLOATNS;
	return x*x+z*z<PARTY_GETTING_DIST;
}

static void Notice( rsPLAYINFO *p , const char *szCode , const char *szName )
{
	char msg[160];
	if ( !p || !p->lpsmSock ) return;
	wsprintf( msg , "#PTDAILY|W|N|%s;%s" , szCode , szName ? szName : "" );
	SendQuickMessage2( p , msg );
}

// ---- together ----
// What the last Together() saw of each connected player. Near: beside the spouse, on the same map. Active: near, and
// both have walked in the last minutes, so a character left standing earns nothing.
struct sCASTOG { char name[32]; int gen, couple, me, mate, near_, active; int x, z; DWORD dwMoved; };
static sCASTOG Tog[CONNECTMAX];
#define CAS_IDLE_MS		300000

static int Slot( rsPLAYINFO *p ) { int i = p ? (int)( p-rsPlayInfo ) : -1; return i>=0 && i<CONNECTMAX ? i : -1; }
static sCASTOG *TogOf( rsPLAYINFO *p )		// NULL: single, or not seen yet
{
	int i = Slot( p );
	return i>=0 && Casais && Tog[i].gen==CoupleGen && Tog[i].couple>=0 && Tog[i].couple<CasCount && !lstrcmpi( Tog[i].name , p->smCharInfo.szName ) ? &Tog[i] : NULL;
}

static int Bodas( const sCASAL *c )		// 1 to CAS_BODAS
{
	int n = 1;
	while ( n<CAS_BODAS && c->secs>=BodasHours[n]*3600 ) n++;
	return n;
}

static void Everyone( const char *kind , const sCASAL *c , rsPLAYINFO *at )		// the page of each player shows it
{
	char msg[200];
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( !Ready( o ) ) continue;
		wsprintf( msg , "#PTDAILY|W|V|%s;%s;%s;%d;%d" , kind , c->who[0].name , c->who[1].name , Bodas( c ) , o->Position.Area==at->Position.Area ? 1 : 0 );
		SendQuickMessage2( o , msg );
	}
}

static void SendState( rsPLAYINFO *p );
void Aura_SendMap( rsPLAYINFO *p );		// Aura.cpp
void Casamento_Tick()		// WM_TIMER, OnSever.cpp
{
	static DWORD last = 0, saved = 0; static int dirty = 0;
	DWORD now = GetTickCount(), dt = now-last; int i;
	if ( dt<3000 ) return;
	if ( !last ) { last = saved = now; return; }
	last = now;
	if ( dt>10000 ) dt = 10000;
	Config(); Load();
	for ( i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i]; sCASTOG *t = &Tog[i];
		if ( !Ready( p ) ) { t->name[0] = 0; t->gen = 0; t->near_ = t->active = 0; continue; }
		int fresh = lstrcmpi( t->name , p->smCharInfo.szName )!=0;
		if ( fresh || t->gen!=CoupleGen ) {
			sCASAL *c = CoupleOf( p , &t->me );
			lstrcpyn( t->name , p->smCharInfo.szName , 32 );
			t->gen = CoupleGen; t->couple = c ? (int)( c-Casais ) : -1; t->near_ = t->active = 0;
			if ( fresh ) { t->dwMoved = now; t->x = p->Position.x; t->z = p->Position.z; }
			if ( fresh && c ) {
				rsPLAYINFO *o = FindUserFromName( c->who[1-t->me].name );
				if ( Ready( o ) && !lstrcmpi( o->szID , c->who[1-t->me].id ) ) { Notice( o , "chegou" , t->name ); Notice( p , "aqui" , o->smCharInfo.szName ); }
			}
		}
		if ( t->x!=p->Position.x || t->z!=p->Position.z ) { t->x = p->Position.x; t->z = p->Position.z; t->dwMoved = now; }
	}
	for ( i=0; i<CONNECTMAX; i++ ) {			// each couple once, from its first member
		sCASTOG *t = &Tog[i]; rsPLAYINFO *p = &rsPlayInfo[i], *o; int k;
		if ( !t->gen || t->couple<0 ) continue;
		sCASAL *c = &Casais[t->couple];
		o = FindUserFromName( c->who[1-t->me].name );
		k = Ready( o ) && !lstrcmpi( o->szID , c->who[1-t->me].id ) ? Slot( o ) : -1;
		if ( k<0 || Tog[k].gen!=CoupleGen || Tog[k].couple!=t->couple ) {
			if ( t->near_ ) { t->near_ = t->active = 0; SendState( p ); }
			continue;
		}
		if ( t->me ) continue;
		int was = t->near_, near_ = Near( p , o );
		int act = On && near_ && now-t->dwMoved<CAS_IDLE_MS && now-Tog[k].dwMoved<CAS_IDLE_MS;
		t->mate = k; Tog[k].mate = i;
		if ( act!=t->active || near_!=was ) {
			t->near_ = Tog[k].near_ = near_; t->active = Tog[k].active = act;
			SendState( p ); SendState( o );
			if ( near_!=was ) { Aura_SendMap( p ); Aura_SendMap( o ); }
		}
		if ( act && !InTown( p ) ) {			// the hours count out in the world
			int b = Bodas( c ); static DWORD rest[CONNECTMAX];
			rest[i] += dt; c->secs += rest[i]/1000; rest[i] %= 1000; dirty = 1;
			if ( Bodas( c )>b ) {
				char msg[200];
				b = Bodas( c );
				Save(); dirty = 0;
				wsprintf( msg , "Bodas de %s! %s e %s seguem juntos contra a nevoa." , BodasName[b-1] , c->who[0].name , c->who[1].name );
				rsSetNoticeMessage( msg );
				Everyone( "b" , c , p );
				SendState( p ); SendState( o );
				Aura_SendMap( p ); Aura_SendMap( o );
			}
		}
	}
	if ( dirty && now-saved>=120000 ) { saved = now; if ( Save() ) dirty = 0; }
}

// EXP percent p gets now for being with the spouse (OnSever.cpp; inside the auras' cap, Aura.cpp)
int Casamento_ExpPercent( rsPLAYINFO *p )
{
	sCASTOG *t = TogOf( p );
	return t && On && t->active ? BodasExp[ Bodas( &Casais[t->couple] )-1 ] : 0;
}

// The Bodas (1 to 5) while the spouse is on the same map, 0 none (Forca.cpp)
int Casamento_Bodas( rsPLAYINFO *p )
{
	sCASTOG *t = On ? TogOf( p ) : NULL;
	if ( !t ) return 0;
	sCASAL *c = &Casais[t->couple];
	rsPLAYINFO *o = FindUserFromName( c->who[1-t->me].name );
	return Ready( o ) && !lstrcmpi( o->szID , c->who[1-t->me].id ) && o->Position.Area==p->Position.Area ? Bodas( c ) : 0;
}

// The light round p: the Bodas (1 to 5) while the spouse is near, 0 none; *mate: the spouse's name (Aura.cpp)
int Casamento_Glow( rsPLAYINFO *p , const char **mate )
{
	sCASTOG *t = TogOf( p );
	if ( !t || !t->near_ ) return 0;
	sCASAL *c = &Casais[t->couple];
	if ( c->noGlow[t->me] ) return 0;
	*mate = c->who[1-t->me].name;
	return Bodas( c );
}

// ---- travelling to the spouse ----
extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp
int Masmorras_FieldLevel( int field );					// Masmorras.cpp
static int Closed( STG_AREA *a )		// castle, arenas and rooms are entered and left through their own ways only
{
	if ( !a || !a->lpField ) return TRUE;
	int f = a->lpField->FieldCode, s = a->lpField->State;
	return s==FIELD_STATE_CASTLE || s==FIELD_STATE_ROOM || s==FIELD_STATE_ACTION || f==rsCASTLE_FIELD || f==QUEST_ARENA_FIELD || PVP_IS_FIELD( f ) || rsIsSodField( f ) ||
		( rsServerConfig.Enable_PKField && f==rsServerConfig.Enable_PKField );
}
static int TravelWait( const sCASAL *c , int me )		// seconds
{
	DWORD all = (DWORD)TravelMin*60000, gone = GetTickCount()-c->dwTravel[me];
	return c->dwTravel[me] && gone<all ? (int)( ( all-gone+999 )/1000 ) : 0;
}
static void Travel( rsPLAYINFO *p )
{
	int me, level; char t[16]; sCASAL *c = CoupleOf( p , &me ); STG_AREA *a; smTRANS_COMMAND w;
	if ( !c ) { Notice( p , "solteiro" , "" ); return; }
	char *name = c->who[1-me].name; rsPLAYINFO *o = FindUserFromName( name );
	if ( !Ready( o ) || lstrcmpi( o->szID , c->who[1-me].id ) ) { Notice( p , "parfora" , name ); return; }
	if ( TravelWait( c , me ) ) { wsprintf( t , "%d" , ( TravelWait( c , me )+59 )/60 ); Notice( p , "viagemespera" , t ); return; }
	if ( p->smCharInfo.Life[0]<=0 ) { Notice( p , "viagemmorto" , "" ); return; }
	if ( p->EventMode || Closed( FindStageField( p->Position.x , p->Position.z ) ) ) { Notice( p , "viagemdaqui" , "" ); return; }
	a = FindStageField( o->Position.x , o->Position.z );
	if ( o->EventMode || Closed( a ) ) { Notice( p , "viagemla" , name ); return; }
	level = a->lpField->LimitLevel;
	if ( Masmorras_FieldLevel( a->lpField->FieldCode )>level ) level = Masmorras_FieldLevel( a->lpField->FieldCode );
	if ( level>p->smCharInfo.Level ) { wsprintf( t , "%d" , level ); Notice( p , "viagemnivel" , t ); return; }
	if ( Near( p , o ) ) { Notice( p , "viagemperto" , name ); return; }
	c->dwTravel[me] = GetTickCount();
	if ( !c->dwTravel[me] ) c->dwTravel[me] = 1;		// 0: never travelled
	ZeroMemory( &w , sizeof(w) );
	w.code = smTRANSCODE_WARPFIELD; w.size = sizeof( smTRANS_COMMAND );
	w.WParam = a->lpField->FieldCode; w.SParam = o->Position.x; w.LParam = o->Position.z;
	p->lpsmSock->Send2( (char *)&w , w.size , TRUE );
	p->Position.x = w.SParam; p->Position.z = w.LParam;
	Notice( p , "viajou" , name ); Notice( o , "veio" , p->smCharInfo.szName );
	SendState( p );
}

static void SendCouples( rsPLAYINFO *p )		// the ten longest together
{
	char msg[200]; int best[10], n = 0;
	Load();
	for ( int i=0; i<CasCount; i++ ) {
		int k = n<10 ? n++ : 9;
		if ( k==9 && n==10 && i>9 && Casais[best[9]].secs>=Casais[i].secs ) continue;
		for ( ; k>0 && Casais[best[k-1]].secs<Casais[i].secs; k-- ) best[k] = best[k-1];
		best[k] = i;
	}
	for ( int i=0; i<n; i++ ) {
		sCASAL *c = &Casais[best[i]];
		wsprintf( msg , "#PTDAILY|W|R|%d;%s;%s;%d;%d" , i+1 , c->who[0].name , c->who[1].name , Bodas( c ) , c->secs/60 );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , "#PTDAILY|W|Q" );
}

// ---- proposals ----
static sCASASK *AskOf( const char *from , const char *to , int refused )		// NULL = anyone; drops the old ones
{
	sCASASK *hit = NULL; DWORD now = GetTickCount();
	for ( int i=0; i<CAS_ASK_MAX; i++ ) {
		sCASASK *a = &Ask[i];
		if ( !a->from[0] ) continue;
		if ( now-a->dwTime>=(DWORD)( a->refused ? CAS_REFUSED_MS : CAS_ASK_MS ) ) { a->from[0] = 0; continue; }
		if ( a->refused==refused && ( !from || !lstrcmpi( a->from , from ) ) && ( !to || !lstrcmpi( a->to , to ) ) ) hit = a;
	}
	return hit;
}
static void AskForget( const char *name )		// married: nothing else waits
{
	for ( int i=0; i<CAS_ASK_MAX; i++ ) if ( !lstrcmpi( Ask[i].from , name ) || !lstrcmpi( Ask[i].to , name ) ) Ask[i].from[0] = 0;
}

static void SendState( rsPLAYINFO *p )
{
	char msg[200]; int me; sCASAL *c = CoupleOf( p , &me ); sCASASK *a; rsPLAYINFO *o;
	__int64 now = (__int64)time( NULL );
	Config();
	wsprintf( msg , "#PTDAILY|W|S|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , On , MinLevel , Offering , WaitDays , Oferenda_GetLemb( p->szID ) ,
		Blocked( p ) , DaysToWait( p ) , InTown( p ) , Casamento_Female( p->smCharInfo.JOB_CODE ) , c ? 1 : 0 );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|W|B|%d,%d,%d,%d,%d;%d,%d,%d,%d,%d;%d" , BodasExp[0] , BodasExp[1] , BodasExp[2] , BodasExp[3] , BodasExp[4] ,
		BodasHours[0] , BodasHours[1] , BodasHours[2] , BodasHours[3] , BodasHours[4] , TravelMin );
	SendQuickMessage2( p , msg );
	if ( c ) {
		sCASTOG *g = TogOf( p );
		sCASWHO *w = &c->who[1-me]; time_t t = (time_t)c->since; struct tm *d = localtime( &t );
		wsprintf( msg , "#PTDAILY|W|C|%s;%d;%04d-%02d-%02d;%d;%d;%d;%d;%d;%d;%d;%d" , w->name , w->cls , d ? d->tm_year+1900 : 0 , d ? d->tm_mon+1 : 0 , d ? d->tm_mday : 0 ,
			(int)( ( now-c->since )/CAS_DAY ) , Ready( FindUserFromName( w->name ) ) ? 1 : 0 ,
			Bodas( c ) , c->secs/60 , Casamento_ExpPercent( p ) , g && g->near_ ? 1 : 0 , c->noGlow[me] ? 0 : 1 , TravelWait( c , me ) );
		SendQuickMessage2( p , msg );
		return;
	}
	for ( int in=0; in<2; in++ ) {
		a = in ? AskOf( NULL , p->smCharInfo.szName , 0 ) : AskOf( p->smCharInfo.szName , NULL , 0 );
		if ( !a ) continue;
		o = FindUserFromName( in ? a->from : a->to );
		if ( !Ready( o ) ) { a->from[0] = 0; continue; }
		wsprintf( msg , "#PTDAILY|W|P|%s;%s;%d;%d;%d" , in ? "in" : "out" , o->smCharInfo.szName , (int)o->smCharInfo.JOB_CODE , (int)o->smCharInfo.Level ,
			(int)( ( CAS_ASK_MS-( GetTickCount()-a->dwTime ) )/1000 ) );
		SendQuickMessage2( p , msg );
	}
}

// why p can't marry now, NULL = it can (the code goes to the page)
static const char *Problem( rsPLAYINFO *p )
{
	if ( CoupleOf( p , NULL ) ) return "casado";
	if ( p->smCharInfo.Level<MinLevel ) return "nivel";
	if ( DaysToWait( p ) ) return "espera";
	return NULL;
}
static const char *PairProblem( rsPLAYINFO *a , rsPLAYINFO *b )
{
	if ( !lstrcmpi( a->szID , b->szID ) ) return "conta";
	if ( Casamento_Female( a->smCharInfo.JOB_CODE )==Casamento_Female( b->smCharInfo.JOB_CODE ) ) return "sexo";
	if ( !InTown( a ) ) return "cidade";
	if ( !Near( a , b ) ) return "longe";
	return NULL;
}

static void SendNear( rsPLAYINFO *p )
{
	char msg[160]; int n = 0;
	if ( On && !Problem( p ) && InTown( p ) )
		for ( int i=0; i<CONNECTMAX && n<CAS_NEAR_MAX; i++ ) {
			rsPLAYINFO *o = &rsPlayInfo[i];
			if ( o==p || !Ready( o ) || PairProblem( p , o ) || Problem( o ) || Blocked( o ) ) continue;
			wsprintf( msg , "#PTDAILY|W|K|%s;%d;%d" , o->smCharInfo.szName , (int)o->smCharInfo.JOB_CODE , (int)o->smCharInfo.Level );
			SendQuickMessage2( p , msg );
			n++;
		}
	SendQuickMessage2( p , "#PTDAILY|W|Z" );
}

static void Propose( rsPLAYINFO *p , char *szName )
{
	char msg[200]; const char *why; sCASASK *a = NULL;
	while ( *szName==' ' ) szName++;
	rsPLAYINFO *o = szName[0] ? FindUserFromName( szName ) : NULL;
	if ( ( why = Problem( p ) )!=NULL ) { Notice( p , why , "" ); return; }
	if ( !Ready( o ) || o==p ) { Notice( p , "ausente" , "" ); return; }
	char *name = o->smCharInfo.szName;
	if ( ( why = PairProblem( p , o ) )!=NULL ) { Notice( p , why , name ); return; }
	if ( Problem( o ) ) { Notice( p , "par" , name ); return; }
	if ( Blocked( o ) ) { Notice( p , "bloqueado" , name ); return; }
	if ( AskOf( p->smCharInfo.szName , name , 1 ) ) { Notice( p , "jarecusou" , name ); return; }
	if ( AskOf( p->smCharInfo.szName , NULL , 0 ) ) { Notice( p , "jafez" , "" ); return; }
	if ( AskOf( NULL , name , 0 ) || AskOf( name , NULL , 0 ) ) { Notice( p , "ocupado" , name ); return; }		// also when the other has just asked p: accept that one
	if ( Oferenda_GetLemb( p->szID )<Offering ) { Notice( p , "lembrancas" , "" ); return; }
	for ( int i=0; i<CAS_ASK_MAX && !a; i++ ) if ( !Ask[i].from[0] ) a = &Ask[i];
	if ( !a ) { Notice( p , "ocupado" , name ); return; }
	lstrcpyn( a->from , p->smCharInfo.szName , 32 ); lstrcpyn( a->to , name , 32 );
	a->dwTime = GetTickCount(); a->refused = 0;
	Notice( p , "pedido" , name );
	Notice( o , "recebido" , p->smCharInfo.szName );
	wsprintf( msg , "> %s quer se casar com voce! Aceite na janela Casamento ou digite /casar_aceitar (ou /casar_recusar)." , p->smCharInfo.szName );
	SendQuickMessage2( o , msg );
	SendState( p ); SendState( o );
}

static void TitleText( const sCASWHO *me , const sCASWHO *spouse , char *out )
{
	wsprintf( out , "Casad%s com %s" , Casamento_Female( me->cls ) ? "a" : "o" , spouse->name );
}

static void Accept( rsPLAYINFO *p )
{
	char msg[200], title[80]; const char *why; sCASASK *a = AskOf( NULL , p->smCharInfo.szName , 0 );
	rsPLAYINFO *o = a ? FindUserFromName( a->from ) : NULL;
	if ( !a || !Ready( o ) ) { if ( a ) a->from[0] = 0; Notice( p , "sempedido" , "" ); SendState( p ); return; }
	// everything again: a minute may have passed. The proposal stays, so they can walk back and try once more
	if ( ( why = Problem( p ) )!=NULL ) { Notice( p , why , "" ); return; }
	if ( Problem( o ) ) { Notice( p , "par" , o->smCharInfo.szName ); return; }
	if ( ( why = PairProblem( p , o ) )!=NULL ) { Notice( p , why , o->smCharInfo.szName ); return; }
	if ( CasCount>=CAS_MAX ) { Notice( p , "falha" , "" ); return; }
	if ( Oferenda_GetLemb( p->szID )<Offering ) { Notice( p , "lembrancas" , "" ); return; }
	if ( Oferenda_GetLemb( o->szID )<Offering ) { Notice( p , "lembrancaspar" , o->smCharInfo.szName ); return; }
	if ( Offering>0 ) {
		if ( !Oferenda_SpendLemb( p->szID , Offering ) ) { Notice( p , "lembrancas" , "" ); return; }
		if ( !Oferenda_SpendLemb( o->szID , Offering ) ) { Oferenda_AddLemb( p->szID , Offering ); Notice( p , "lembrancaspar" , o->smCharInfo.szName ); return; }
	}
	sCASAL *c = &Casais[CasCount++]; rsPLAYINFO *two[2] = { o , p };
	ZeroMemory( c , sizeof(*c) );		// hours of an older couple may be here
	c->since = (__int64)time( NULL );
	CoupleGen++;
	for ( int i=0; i<2; i++ ) {
		lstrcpyn( c->who[i].name , two[i]->smCharInfo.szName , 32 ); lstrcpyn( c->who[i].id , two[i]->szID , 32 );
		c->who[i].cls = (int)two[i]->smCharInfo.JOB_CODE;
	}
	if ( !Save() ) {		// not on disk: no wedding, the offering goes back
		Forget();
		Oferenda_AddLemb( p->szID , Offering ); Oferenda_AddLemb( o->szID , Offering );
		Notice( p , "falha" , "" ); Notice( o , "falha" , "" );
		return;
	}
	AskForget( p->smCharInfo.szName ); AskForget( o->smCharInfo.szName );
	for ( int i=0; i<2; i++ ) {
		TitleText( &c->who[i] , &c->who[1-i] , title );
		Titulo_Choose( two[i] , title );
		Notice( two[i] , "casados" , c->who[1-i].name );
		SendState( two[i] );
	}
	wsprintf( msg , "Viva os noivos! %s e %s se casaram diante do Sacerdote do Templo!" , c->who[0].name , c->who[1].name );
	rsSetNoticeMessage( msg );
	Everyone( "c" , c , p );
	int c0 = rsClan_OfChar( c->who[0].name , NULL ), c1 = rsClan_OfChar( c->who[1].name , NULL );		// the book of the clan
	if ( c0 ) Chama_Note( c0 , 'C' , c->who[0].name , c->who[1].name );
	if ( c1 && c1!=c0 ) Chama_Note( c1 , 'C' , c->who[1].name , c->who[0].name );
}

static void Refuse( rsPLAYINFO *p , int mine )		// mine: the one who asked gives up
{
	sCASASK *a = mine ? AskOf( p->smCharInfo.szName , NULL , 0 ) : AskOf( NULL , p->smCharInfo.szName , 0 );
	if ( !a ) { Notice( p , "sempedido" , "" ); SendState( p ); return; }
	rsPLAYINFO *o = FindUserFromName( mine ? a->to : a->from );
	a->refused = 1; a->dwTime = GetTickCount();		// asking and giving up again and again is held off too
	Notice( p , mine ? "cancelou" : "recusou" , mine ? a->to : a->from );
	SendState( p );
	if ( Ready( o ) ) { Notice( o , mine ? "cancelado" : "recusado" , p->smCharInfo.szName ); SendState( o ); }
}

// Ends the couple c; its member "me" asked for it. The other one hears of it now or at the next visit.
static int Separate( sCASAL *c , int me , int wait )
{
	sCASAL old = *c; sCASPES *s;
	rsPLAYINFO *o = FindUserFromName( old.who[1-me].name );
	int here = Ready( o ) && !lstrcmpi( o->szID , old.who[1-me].id );
	if ( wait && ( s = Person( old.who[me].name , old.who[me].id , 1 ) )!=NULL ) s->until = (__int64)time( NULL )+(__int64)WaitDays*CAS_DAY;
	if ( !here && ( s = Person( old.who[1-me].name , old.who[1-me].id , 1 ) )!=NULL ) lstrcpyn( s->ex , old.who[me].name , 32 );
	*c = Casais[--CasCount]; CoupleGen++;
	if ( !Save() ) { Forget(); return FALSE; }
	if ( here ) { Notice( o , "divorciado" , old.who[me].name ); Titulo_Refresh( o ); SendState( o ); }
	return TRUE;
}

static void Divorce( rsPLAYINFO *p )
{
	int me; char ex[32]; sCASAL *c = CoupleOf( p , &me );
	if ( !c ) { Notice( p , "solteiro" , "" ); return; }
	Config();
	lstrcpy( ex , c->who[1-me].name );
	if ( !Separate( c , me , 1 ) ) { Notice( p , "falha" , "" ); return; }
	Notice( p , "divorciou" , ex );
	Titulo_Refresh( p );
	SendState( p );
}

// ---- for the other files ----
// the title under the name ("" = single), Titulo.cpp
void Casamento_Title( rsPLAYINFO *p , char *out , int size )
{
	char t[80]; int me; sCASAL *c;
	out[0] = 0;
	if ( !p || !p->smCharInfo.szName[0] || !( c = CoupleOf( p , &me ) ) ) return;
	TitleText( &c->who[me] , &c->who[1-me] , t );
	lstrcpyn( out , t , size );
}

// a character is being deleted by its account (OnSever.cpp): the marriage ends with it
void Casamento_OnDelete( const char *szID , const char *szName )
{
	int me; sCASAL *c = Couple( szName , szID , &me );
	if ( c ) Separate( c , me , 0 );
	sCASPES *s = Person( szName , szID , 0 );
	if ( s ) { s->until = 0; s->blocked = 0; s->ex[0] = 0; Save(); }
}

// the Sacerdote do Templo was clicked (Svr_Damge.cpp): the page opens its window
void Casamento_OnPriest( rsPLAYINFO *p )
{
	SendQuickMessage2( p , "#PTDAILY|W|A" );
}

int Casamento_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !Ready( p ) ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) {
		SendState( p );
		sCASPES *s = Person( p->smCharInfo.szName , p->szID , 0 );
		if ( s && s->ex[0] ) { Notice( p , "divorciado" , s->ex ); s->ex[0] = 0; Save(); }
		return FALSE;
	}
	if ( lstrcmpi( szChatCommand , "/casamento_dados" )==0 ) { SendState( p ); SendNear( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/casamento_casais" )==0 ) { Config(); SendCouples( p ); return TRUE; }
	int ask = !strncmp( szChatCommand , "/casar " , 7 );
	if ( !ask && strncmp( szChatCommand , "/casar_" , 7 ) && lstrcmpi( szChatCommand , "/casar" ) && strncmp( szChatCommand , "/divorciar" , 10 ) ) return FALSE;
	Config();
	// leaving is always allowed, also with the weddings turned off
	if ( lstrcmpi( szChatCommand , "/divorciar sim" )==0 ) { Divorce( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/divorciar" , 10 ) ) { SendQuickMessage2( p , "> Para se divorciar digite: /divorciar sim" ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/casar_recusar" )==0 ) { Refuse( p , 0 ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/casar_cancelar" )==0 ) { Refuse( p , 1 ); return TRUE; }
	if ( !strncmp( szChatCommand , "/casar_efeito " , 14 ) ) {
		int me; sCASAL *c = CoupleOf( p , &me );
		if ( !c ) { Notice( p , "solteiro" , "" ); return TRUE; }
		c->noGlow[me] = atoi( szChatCommand+14 )==0;
		Save(); SendState( p ); Aura_SendMap( p );
		return TRUE;
	}
	if ( lstrcmpi( szChatCommand , "/casar_ir" )==0 && On ) { Travel( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/casar_bloquear " , 16 ) ) {
		int v = atoi( szChatCommand+16 )!=0; sCASPES *s = Person( p->smCharInfo.szName , p->szID , v );
		if ( s ) { s->blocked = v; Save(); }
		SendState( p );
		return TRUE;
	}
	if ( !On ) { Notice( p , "desligado" , "" ); return TRUE; }
	if ( ask ) { Propose( p , szChatCommand+7 ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/casar_aceitar" )==0 ) { Accept( p ); return TRUE; }
	SendQuickMessage2( p , "> Para pedir em casamento digite: /casar <nome>. Os dois na cidade, perto um do outro." );
	return TRUE;
}
