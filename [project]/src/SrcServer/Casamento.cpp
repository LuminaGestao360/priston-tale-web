// Casamento.cpp - marriage between two characters of different sex. See casamento.md.
// Server side only, looks and company only: never EXP, gold, drops, damage or defence.
//
// The sex comes from the class, the same split the costumes use (sinCostumeFits, sinInvenTory.cpp).
// One proposes, the other accepts; both online, near each other, in a town (the Sacerdote do Templo stands in
// Ricarten and Pillai). Each account pays an offering in Lembrancas (Oferenda.cpp). The couple gets a title
// (Titulo.cpp) and the whole server a notice. Either one may divorce alone; the one who asks waits some days.
//
// Settings: Casamento.txt beside server.exe (re-read every 5 minutes): ligado 0|1, nivel N, oferenda N, espera DAYS.
// Data: DataServer\Casamento\casais.txt, rewritten on each change (casais.tmp -> casais.txt, the old one kept as .bak):
//   CASAL  since  name  account  class  name  account  class
//   PESSOA name  account  waitUntil  blocked  ex        waiting after a divorce / proposals blocked / news not read yet
//
// Chat commands (the page, casamento.js, types them): /casamento_dados, /casar <name>, /casar_aceitar, /casar_recusar,
// /casar_cancelar, /casar_bloquear 0|1, /divorciar sim. Lines to the page:
//   #PTDAILY|W|S|on;level;offering;waitDays;lembrancas;blocked;daysToWait;inTown;female;married     answers /diarias_dados too
//   #PTDAILY|W|C|name;class;yyyy-mm-dd;days;online                              the spouse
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
struct sCASAL { __int64 since; sCASWHO who[2]; };
struct sCASPES { char name[32]; char id[32]; __int64 until; int blocked; char ex[32]; };
struct sCASASK { char from[32]; char to[32]; DWORD dwTime; int refused; };		// refused: kept to hold off a new proposal

static sCASAL *Casais = NULL;
static sCASPES *Pes = NULL;
static int CasCount = 0, PesCount = 0;
static sCASASK Ask[CAS_ASK_MAX];

static int On = 1, MinLevel = 40, Offering = 480, WaitDays = 7;
static DWORD dwConfig = 0; static int ConfigRead = 0;

// 1 = a woman. Archer, Atalanta, Priestess, Assassin and Martial Artist; the other classes are men.
int Casamento_Female( int job )
{
	return job==JOBCODE_ARCHER || job==JOBCODE_ATALANTA || job==JOBCODE_PRIESTESS || job==JOBCODE_ASSASSIN || job==JOBCODE_MARTIALARTIST;
}

static void Config()
{
	char line[160]; FILE *fp; int n;
	if ( ConfigRead && GetTickCount()-dwConfig<300000 ) return;
	ConfigRead = 1; dwConfig = GetTickCount();
	fp = fopen( "Casamento.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "ligado %d" , &n )==1 ) On = n!=0;
		else if ( sscanf( line , "nivel %d" , &n )==1 && n>=1 ) MinLevel = n;
		else if ( sscanf( line , "oferenda %d" , &n )==1 && n>=0 ) Offering = n;
		else if ( sscanf( line , "espera %d" , &n )==1 && n>=0 && n<=365 ) WaitDays = n;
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
	char line[320], *f[8]; FILE *fp; int n;
	if ( Casais ) return TRUE;
	Casais = new sCASAL[CAS_MAX]; Pes = new sCASPES[CAS_PES_MAX];
	ZeroMemory( Casais , sizeof(sCASAL)*CAS_MAX ); ZeroMemory( Pes , sizeof(sCASPES)*CAS_PES_MAX );
	fp = fopen( CAS_FILE , "r" );
	if ( !fp ) fp = fopen( CAS_FILE_BAK , "r" );		// stopped between the two renames of Save
	if ( !fp ) return TRUE;
	while ( fgets( line , sizeof(line) , fp ) ) {
		n = Fields( line , f , 8 );
		if ( n==8 && !lstrcmp( f[0] , "CASAL" ) && CasCount<CAS_MAX ) {
			sCASAL *c = &Casais[CasCount++];
			c->since = strtoll( f[1] , NULL , 10 );
			for ( int i=0; i<2; i++ ) {
				lstrcpyn( c->who[i].name , f[2+i*3] , 32 ); lstrcpyn( c->who[i].id , f[3+i*3] , 32 ); c->who[i].cls = atoi( f[4+i*3] );
			}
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
		fprintf( fp , "CASAL\t%I64d\t%s\t%s\t%d\t%s\t%s\t%d\n" , c->since , c->who[0].name , c->who[0].id , c->who[0].cls ,
			c->who[1].name , c->who[1].id , c->who[1].cls );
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
	Casais = NULL; Pes = NULL; CasCount = PesCount = 0;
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
	if ( c ) {
		sCASWHO *w = &c->who[1-me]; time_t t = (time_t)c->since; struct tm *d = localtime( &t );
		wsprintf( msg , "#PTDAILY|W|C|%s;%d;%04d-%02d-%02d;%d;%d" , w->name , w->cls , d ? d->tm_year+1900 : 0 , d ? d->tm_mon+1 : 0 , d ? d->tm_mday : 0 ,
			(int)( ( now-c->since )/CAS_DAY ) , Ready( FindUserFromName( w->name ) ) ? 1 : 0 );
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
	c->since = (__int64)time( NULL );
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
	*c = Casais[--CasCount];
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
	int ask = !strncmp( szChatCommand , "/casar " , 7 );
	if ( !ask && strncmp( szChatCommand , "/casar_" , 7 ) && lstrcmpi( szChatCommand , "/casar" ) && strncmp( szChatCommand , "/divorciar" , 10 ) ) return FALSE;
	Config();
	// leaving is always allowed, also with the weddings turned off
	if ( lstrcmpi( szChatCommand , "/divorciar sim" )==0 ) { Divorce( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/divorciar" , 10 ) ) { SendQuickMessage2( p , "> Para se divorciar digite: /divorciar sim" ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/casar_recusar" )==0 ) { Refuse( p , 0 ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/casar_cancelar" )==0 ) { Refuse( p , 1 ); return TRUE; }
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
