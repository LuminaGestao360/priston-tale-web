// Torre.cpp - "Aeternum, a Torre do Infinito": ten floors, each with its rooms and its boss, harder and harder. A floor opens for the
// whole server when somebody beats the boss of the one below. See torre.md. The rooms, the lives and the boss's bars are run by
// Masmorras.cpp (a floor is dungeon 200+N there); here are the open floors, the Mural dos Herois and the prizes.
// Config dist/server/Torre.txt (UTF-8, re-read every 5 minutes), written by tools/torre/gerar.py.
// Files in DataServer\Torre:
//   torre.txt           "aberto N", then per conquered floor: floor TAB yyyy-mm-dd TAB ms TAB victories TAB Golpe Final TAB name:class,name:class
//   contas\<hash>\<account>.txt     day, prizes used that day, floors already beaten (one bit each)
// Page protocol ("/torre_dados", "/masmorra_desafio 200+N" to go up, "/torre_abrir N" for a GM):
//   #PTDAILY|TOR|S|open floor|prizes left today|level|1 for a GM|first prize base|first prize per floor|prize of the others
//   #PTDAILY|TOR|I|floor|min level|levels|lives|minutes|bars of the boss|1 already beaten by this account|name|boss
//   #PTDAILY|TOR|T|floor|text      TOR|L|floor|drops      TOR|M|floor|memory (only after beating it)
//   #PTDAILY|TOR|H|floor|date|ms|victories|Golpe Final|name:class,...          who opened the next one, for ever
//   #PTDAILY|TOR|E
//   #PTDAILY|TOR|A                                          the guardian was clicked: open the window      TOR|A|1 the crystal: open it at the names
//   #PTDAILY|TOR|X|text                                     notice
//   #PTDAILY|TOR|N|floor|next floor or 0|Golpe Final|names       to everybody: a floor was conquered
//   #PTDAILY|TOR|W|floor|ms|Golpe Final|Lembrancas|first     to who won: 1 the first time of this account; Lembrancas 0: no prize left
#include <windows.h>
#include <stdio.h>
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
#include "Guarda.h"
#include "Titulo.h"
#include "Torre.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
extern int rsPostBoxAging , rsPostBoxSpecJob , rsPostBoxKit;		// record.cpp, for the next item only
extern char *rsPostBoxCharName;
void Oferenda_AddLemb( const char *szID , int add );	// Oferenda.cpp
void Titulo_Refresh( rsPLAYINFO *p );					// Titulo.cpp
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp
int Asas_GivePlumes( rsPLAYINFO *p , int n , int loose , const char *why );		// Asas.cpp

#define TORRE_FILE "DataServer\\Torre\\torre.txt"
struct sHERO { char date[12], last[32], names[170]; int ms, wins; };		// names: "Name:class,Name:class"; a message holds 255 letters
static sHERO Hero[TORRE_FLOORS+1];
static int Open = 1, Loaded = 0;
static int CfgPrizes = 2, CfgFirst = 20, CfgPerFloor = 10, CfgAfter = 10, CfgPlume[3] = { 10 , 3 , 3 };		// Plumas: see Torre.txt

void Torre_Line( const char *line )
{
	sscanf( line , "premios %d" , &CfgPrizes );
	sscanf( line , "primeira %d %d" , &CfgFirst , &CfgPerFloor );
	sscanf( line , "depois %d" , &CfgAfter );
	sscanf( line , "plumas %d %d %d" , CfgPlume , CfgPlume+1 , CfgPlume+2 );
}

static int Floors()
{
	int n = 0; sTORRE_INFO i;
	while ( n<TORRE_FLOORS && Masmorras_TorreInfo( n+1 , &i ) ) n++;
	return n;
}

static void Load()
{
	char line[400]; FILE *fp;
	if ( Loaded ) return;
	Loaded = 1;
	CreateDirectory( "DataServer\\Torre" , NULL );
	CreateDirectory( "DataServer\\Torre\\contas" , NULL );
	fp = fopen( TORRE_FILE , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *f[6]; int n = 0;
		line[strcspn( line , "\r\n" )] = 0;
		if ( !strncmp( line , "aberto " , 7 ) ) { Open = atoi( line+7 ); continue; }
		for ( char *q=line; q && n<6; ) { f[n++] = q; q = strchr( q , '\t' ); if ( q ) *q++ = 0; }
		int d = atoi( line );
		if ( n<6 || d<1 || d>TORRE_FLOORS ) continue;
		sHERO *h = &Hero[d];
		lstrcpyn( h->date , f[1] , sizeof(h->date) ); h->ms = atoi( f[2] ); h->wins = atoi( f[3] );
		lstrcpyn( h->last , f[4] , sizeof(h->last) ); lstrcpyn( h->names , f[5] , sizeof(h->names) );
	}
	fclose( fp );
	if ( Open<1 ) Open = 1;
	if ( Open>TORRE_FLOORS ) Open = TORRE_FLOORS;
}

static void Save()
{
	FILE *fp = Guarda_Abrir( TORRE_FILE );
	if ( !fp ) return;
	fprintf( fp , "aberto %d\n" , Open );
	for ( int d=1; d<=TORRE_FLOORS; d++ ) if ( Hero[d].date[0] )
		fprintf( fp , "%d\t%s\t%d\t%d\t%s\t%s\n" , d , Hero[d].date , Hero[d].ms , Hero[d].wins , Hero[d].last , Hero[d].names );
	Guarda_Fechar( fp , TORRE_FILE );
}

// ---- the account: Lembrancas and chests belong to it, so a new character does not earn them again ----
struct sACC { int day, used, won; };
static int Day() { return (int)( ( time( NULL )-10800 )/86400 ); }		// Brasilia

static void AccFile( const char *szID , char *szFile )
{
	unsigned h = 0; char id[80]; int n = 0;
	for ( const char *q=szID; *q && n<72; q++ ) {			// two different IDs never share a file
		unsigned char c = (unsigned char)tolower( (unsigned char)*q );
		h = h*31 + c;
		if ( isalnum( c ) && c<128 ) id[n++] = (char)c;
		else { wsprintf( id+n , "_%02x" , (int)c ); n += 3; }
	}
	id[n] = 0;
	wsprintf( szFile , "DataServer\\Torre\\contas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Torre\\contas\\%02d\\%s.txt" , h%100 , id );
}

static void AccLoad( rsPLAYINFO *p , sACC *a )
{
	char file[160]; FILE *fp;
	Load();
	ZeroMemory( a , sizeof(*a) );
	AccFile( p->szID , file );
	fp = fopen( file , "r" );
	if ( fp ) { fscanf( fp , "%d %d %d" , &a->day , &a->used , &a->won ); fclose( fp ); }
	if ( a->day!=Day() ) { a->day = Day(); a->used = 0; }
}

static int AccSave( rsPLAYINFO *p , sACC *a )
{
	char file[160]; FILE *fp;
	AccFile( p->szID , file );
	fp = Guarda_Abrir( file );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d %d\n" , a->day , a->used , a->won );
	return Guarda_Fechar( fp , file );
}

int Torre_Prize( rsPLAYINFO *p , int floor )
{
	sACC a;
	AccLoad( p , &a );
	return a.used<CfgPrizes || !( a.won&( 1<<floor ) );
}

// The page reads UTF-8: a text with accents needs u8"" (Masmorras.cpp, Notice)
static void Say( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|TOR|X|%s" , text );
	SendQuickMessage2( p , msg );
}

int Torre_CanEnter( rsPLAYINFO *p , int floor )
{
	char t[160]; sTORRE_INFO i;
	Load();
	if ( !Masmorras_TorreInfo( floor , &i ) ) { Say( p , u8"Este andar ainda não existe." ); return FALSE; }
	if ( floor>Open && !Aura_IsGm( p ) ) {
		wsprintf( t , u8"O %dº Andar está fechado. Ele abre para todos quando alguém vencer o chefe do %dº." , floor , floor-1 );
		Say( p , t );
		return FALSE;
	}
	if ( p->smCharInfo.Level<i.minLevel ) {
		wsprintf( t , u8"O %dº Andar pede nível %d." , floor , i.minLevel );
		Say( p , t );
		return FALSE;
	}
	return TRUE;
}

// the weapon of the character's class, aged, for him alone. With the mailbox full it waits as a plain one (Guarda.cpp)
static void GiveRelic( rsPLAYINFO *p , sTORRE *t , int floor )
{
	char doc[48]; int c = p->smCharInfo.JOB_CODE-1;
	if ( c<0 || c>=TORRE_CLASSES || !t->relic[c][0] ) return;
	wsprintf( doc , "Golpe Final do %do Andar" , floor );
	if ( rsPostBoxFree( p )<1 ) { Premio_Dar( p , t->relic[c] , doc ); return; }
	rsPostBoxSpecJob = p->smCharInfo.JOB_CODE; rsPostBoxAging = t->aging;
	rsPostBoxCharName = p->smCharInfo.szName; rsPostBoxKit = 1;
	rsAddPostBoxItem( p , t->relic[c] , doc );
}

static void GiveCodes( rsPLAYINFO *p , const char *list , int one , const char *doc )
{
	char codes[120], *c[12]; int n = 0;
	lstrcpyn( codes , list , sizeof(codes) );
	for ( char *q=strtok( codes , " " ); q && n<12; q=strtok( NULL , " " ) ) c[n++] = q;
	if ( one && n ) { Premio_Dar( p , c[rand()%n] , doc ); return; }
	for ( int i=0; i<n; i++ ) Premio_Dar( p , c[i] , doc );
}

void Torre_Won( rsPLAYINFO **who , int n , int floor , int ms , const char *last , int training )
{
	char msg[400], names[220] = "", list[220] = "", doc[48]; sTORRE_INFO i;
	Load();
	if ( n<1 || training || !Masmorras_TorreInfo( floor , &i ) ) {
		for ( int k=0; k<n; k++ ) { wsprintf( msg , "#PTDAILY|TOR|W|%d|%d|%s|-1|0" , floor , ms , last ); SendQuickMessage2( who[k] , msg ); }
		return;
	}
	sHERO *h = &Hero[floor];
	int conquest = !h->date[0];			// also a floor a GM opened before: its heroes are the first who beat it
	h->wins++;
	if ( conquest ) {
		SYSTEMTIME st; GetLocalTime( &st );
		wsprintf( h->date , "%04d-%02d-%02d" , st.wYear , st.wMonth , st.wDay );
		h->ms = ms; lstrcpyn( h->last , last , sizeof(h->last) ); h->names[0] = 0;
		for ( int k=0; k<n; k++ ) {
			char one[48]; wsprintf( one , "%s%s:%d" , k ? "," : "" , who[k]->smCharInfo.szName , (int)who[k]->smCharInfo.JOB_CODE );
			if ( lstrlen( h->names )+lstrlen( one )<(int)sizeof(h->names) ) lstrcat( h->names , one );
			if ( k ) { lstrcat( names , ", " ); lstrcat( list , "," ); }
			lstrcat( names , who[k]->smCharInfo.szName ); lstrcat( list , who[k]->smCharInfo.szName );
		}
		if ( Open<=floor && floor<Floors() ) Open = floor+1;
	}
	Save();										// before the prizes: a server that falls in between must not give the conquest twice
	wsprintf( doc , "%do Andar da Aeternum" , floor );
	for ( int k=0; k<n; k++ ) {
		rsPLAYINFO *p = who[k]; sACC a; int lemb = 0;
		AccLoad( p , &a );
		int first = !( a.won&( 1<<floor ) ), prize = first || a.used<CfgPrizes, mine = !lstrcmpi( p->smCharInfo.szName , last );
		if ( prize ) {
			lemb = first ? CfgFirst+CfgPerFloor*floor : CfgAfter;
			if ( !first ) a.used++;
			a.won |= 1<<floor;
			if ( AccSave( p , &a ) ) {
				Oferenda_AddLemb( p->szID , lemb );
				const char *d = strchr( i.levels , '-' );
				Aventura_Prize( p , AV_DUNGEON , d ? atoi( d+1 ) : i.minLevel , "Andar da Aeternum" );
				GiveCodes( p , i.chest , FALSE , doc );
				int plumes = first ? CfgPlume[0]+CfgPlume[1]*floor : CfgPlume[2] ? CfgPlume[2]+floor : 0;
				if ( plumes>0 ) Asas_GivePlumes( p , plumes , FALSE , "andar da torre vencido" );
				if ( mine && !conquest ) GiveCodes( p , i.t->last , TRUE , "Golpe Final" );
			} else lemb = 0;
		}
		if ( mine && conquest ) GiveRelic( p , i.t , floor );
		wsprintf( msg , "#PTDAILY|TOR|W|%d|%d|%s|%d|%d" , floor , ms , last , lemb , first );
		SendQuickMessage2( p , msg );
		if ( conquest ) Titulo_Refresh( p );
	}
	if ( !conquest ) return;
	int next = floor<Floors() ? floor+1 : 0;
	wsprintf( msg , "#PTDAILY|TOR|N|%d|%d|%s|%s" , floor , next , last , list );
	for ( int c=0; c<CONNECTMAX; c++ ) if ( rsPlayInfo[c].lpsmSock && rsPlayInfo[c].TransInfoFlag && rsPlayInfo[c].smCharInfo.szName[0] ) SendQuickMessage2( &rsPlayInfo[c] , msg );
	// the game's own notice: no accents, and it shows about 180 letters
	if ( lstrlen( names )>70 ) lstrcpy( names+67 , "..." );
	wsprintf( msg , "AETERNUM: o %do Andar caiu diante de %s! Golpe Final: %s." , floor , names , last );
	if ( next ) wsprintf( msg+lstrlen( msg ) , " O %do Andar esta aberto." , next );
	else lstrcat( msg , " A torre foi conquistada!" );
	msg[180] = 0;
	rsSetNoticeMessage( msg );
}

// is this name in "Name:class,Name:class"?
static int IsHero( const char *names , const char *name )
{
	int len = lstrlen( name );
	for ( const char *q=names; q && *q; ) {
		if ( !_strnicmp( q , name , len ) && q[len]==':' ) return TRUE;
		q = strchr( q , ',' );
		if ( q ) q++;
	}
	return FALSE;
}

// the highest floor he helped to open and the highest whose boss fell by his hand
int Torre_Titles( rsPLAYINFO *p , char out[][48] , int max )
{
	int hero = 0, last = 0, n = 0, top = Floors();
	Load();
	for ( int d=1; d<=TORRE_FLOORS; d++ ) if ( Hero[d].date[0] ) {
		if ( IsHero( Hero[d].names , p->smCharInfo.szName ) ) hero = d;
		if ( !lstrcmpi( Hero[d].last , p->smCharInfo.szName ) ) last = d;
	}
	if ( last && n<max ) wsprintf( out[n++] , "Golpe Final do %do Andar" , last );
	if ( hero && n<max ) {
		if ( hero==top ) lstrcpy( out[n++] , "Conquistador da Aeternum" );
		else wsprintf( out[n++] , "Heroi do %do Andar" , hero );
	}
	return n;
}

int Torre_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )		// Titulo.cpp: of the first floor nobody has beaten yet
{
	int top = Floors(), d = 1;
	Load();
	while ( d<=top && Hero[d].date[0] ) d++;
	if ( d>top || max<2 ) return 0;
	if ( d==top ) lstrcpy( out[0].text , "Conquistador da Aeternum" );
	else wsprintf( out[0].text , "Heroi do %do Andar" , d );
	wsprintf( out[1].text , "Golpe Final do %do Andar" , d );
	out[0].src = out[1].src = TIT_TORRE; out[0].param = out[1].param = d;
	out[0].tier = d==top ? TIT_LENDARIO : TIT_EPICO; out[1].tier = TIT_EPICO; out[1].have = 0;
	lstrcpy( out[0].what , "h" ); lstrcpy( out[1].what , "g" );
	return 2;
}

// The character was deleted and its name is free again: he stays on the wall, but the new owner of the name is no hero
void Torre_Forget( const char *szName )
{
	int any = 0, len = lstrlen( szName );
	Load();
	for ( int d=1; d<=TORRE_FLOORS; d++ ) {
		sHERO *h = &Hero[d];
		if ( !lstrcmpi( h->last , szName ) && len<30 ) { lstrcat( h->last , "*" ); any = 1; }
		if ( !IsHero( h->names , szName ) || lstrlen( h->names )+2>(int)sizeof(h->names) ) continue;
		for ( char *q=h->names; q && *q; q=strchr( q , ',' ) ? strchr( q , ',' )+1 : NULL ) if ( !_strnicmp( q , szName , len ) && q[len]==':' ) {
			memmove( q+len+1 , q+len , lstrlen( q+len )+1 ); q[len] = '*'; any = 1;
			break;
		}
	}
	if ( any ) Save();
}

void Torre_OnGuardian( rsPLAYINFO *p , int wall ) { SendQuickMessage2( p , (char *)( wall ? "#PTDAILY|TOR|A|1" : "#PTDAILY|TOR|A" ) ); }

static void SendAll( rsPLAYINFO *p )
{
	char msg[400]; sACC a; sTORRE_INFO i;
	AccLoad( p , &a );
	wsprintf( msg , "#PTDAILY|TOR|S|%d|%d|%d|%d|%d|%d|%d" , Open , a.used<CfgPrizes ? CfgPrizes-a.used : 0 , p->smCharInfo.Level , Aura_IsGm( p ) ? 1 : 0 , CfgFirst , CfgPerFloor , CfgAfter );
	SendQuickMessage2( p , msg );
	for ( int d=1; d<=TORRE_FLOORS && Masmorras_TorreInfo( d , &i ); d++ ) {
		int won = ( a.won>>d )&1; sHERO *h = &Hero[d];
		wsprintf( msg , "#PTDAILY|TOR|I|%d|%d|%s|%d|%d|%d|%d|%s|%s" , d , i.minLevel , i.levels , i.lives , i.minutes , i.t->bars , won , i.name , i.boss );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|TOR|T|%d|%s" , d , i.text ); SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|TOR|L|%d|%s" , d , i.drops ); SendQuickMessage2( p , msg );
		if ( won ) { wsprintf( msg , "#PTDAILY|TOR|M|%d|%s" , d , i.memory ); SendQuickMessage2( p , msg ); }
		if ( !h->date[0] ) continue;
		wsprintf( msg , "#PTDAILY|TOR|H|%d|%s|%d|%d|%s|%s" , d , h->date , h->ms , h->wins , h->last , h->names );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , (char *)"#PTDAILY|TOR|E" );
}

int Torre_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->lpsmSock || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/torre_dados" ) ) { SendAll( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/torre_abrir " , 13 ) && Aura_IsGm( p ) ) {		// the open floors go up to N; the heroes on the wall stay
		int n = atoi( szChatCommand+13 );
		Load();
		if ( n>=1 && n<=Floors() ) { Open = n; Save(); SendAll( p ); }
		return TRUE;
	}
	return FALSE;
}
