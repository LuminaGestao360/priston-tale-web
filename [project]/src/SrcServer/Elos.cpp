// Elos.cpp - the Elos: two of the same group whose skills hit the same boss within a few seconds make a blow that only the
// pair of their classes has. There are 66. Who is with them learns it too, and the first pair of the server to make one
// stays written forever. See elos.md. The sums are in EloConta.h, the names in tools/elos/gerar.py.
//
//   DataServer\Elos\<nn>\<character>.txt	"number times" for each one he knows; "@account" has those already paid
//   DataServer\Elos\primeiros.txt			number, the two names and the day, by tab
//
// To the site's page (elos.js), names in UTF-8:
//   #PTDAILY|ELO|O|on																with /diarias_dados: the page shows the book
//   #PTDAILY|ELO|X|number;name;name;new to this player;first of the server;seconds
//   #PTDAILY|ELO|B|on;force;seconds;how many he knows;Lembrancas of each new one;class	the book: answers /elos_dados
//   #PTDAILY|ELO|L|number,times;number,times...
//   #PTDAILY|ELO|F|number;name;name;day											the first of the server
//   #PTDAILY|ELO|Z|
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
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
#include "EloConta.h"
#include "Elos.h"
#include "Titulo.h"
#include "Chama.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
extern int rsSetNoticeMessage( char *szMessage );
int Aura_IsGm( rsPLAYINFO *p );
void Oferenda_AddLemb( const char *szID , int add );
void Conversa_Utf8( const char *in , char *out , int size );

struct sELO_CFG { int on, window, gap, again, seconds, force, bar, lemb; };
static sELO_CFG Cfg;
static int CfgLoaded = 0;
static DWORD dwCfg = 0;

struct sELO_BOOK { int times[ELO_COUNT]; };
struct sELO_ME { char name[32]; sELO_BOOK book; int known, dirty; };
static sELO_ME Me[CONNECTMAX];

#define ELO_BOSSES	32
#define ELO_HITS	12
struct sELO_HIT { DWORD who, at; };
struct sELO_BOSS { DWORD serial, seen, tLast; sELO_HIT hit[ELO_HITS]; DWORD tPair[ELO_COUNT]; };
static sELO_BOSS Boss[ELO_BOSSES];

struct sELO_FIRST { char a[32], b[32], day[12]; };
static sELO_FIRST First[ELO_COUNT];
static int FirstLoaded = 0;

static void Config()
{
	char line[160], word[40]; FILE *fp;
	if ( CfgLoaded && GetTickCount()-dwCfg<300000 ) return;
	CfgLoaded = 1; dwCfg = GetTickCount();
	sELO_CFG c = { 1 , 3 , 5 , 20 , 8 , 100 , 4 , 5 };
	fp = fopen( "Elos.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int a = 0, b = 0, n;
			if ( line[0]=='/' || ( n = sscanf( line , "%39s %d %d" , word , &a , &b ) )<2 ) continue;
			if ( !lstrcmpi( word , "ligada" ) ) c.on = a;
			else if ( !lstrcmpi( word , "janela" ) && a>=1 && a<=10 ) c.window = a;
			else if ( !lstrcmpi( word , "espera" ) && a>=1 && a<=120 ) { c.gap = a; if ( n>2 && b>=a && b<=600 ) c.again = b; }
			else if ( !lstrcmpi( word , "dura" ) && a>=1 && a<=60 ) c.seconds = a;
			else if ( !lstrcmpi( word , "forca" ) && a>=0 && a<=300 ) c.force = a;
			else if ( !lstrcmpi( word , "barra" ) && a>=0 && a<=50 ) c.bar = a;
			else if ( !lstrcmpi( word , "lembrancas" ) && a>=0 && a<=100 ) c.lemb = a;
		}
		fclose( fp );
	}
	Cfg = c;
}

static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

// ---- the book of a character ----
static int BookFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<33; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' || ( c=='@' && !n ) ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Elos" , NULL );
	wsprintf( szFile , "DataServer\\Elos\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Elos\\%02d\\%s.txt" , h%100 , name );
	return n;
}

static int BookLoad( const char *szName , sELO_BOOK *b )		// how many
{
	char file[160]; int id, n, known = 0;
	ZeroMemory( b , sizeof(*b) );
	if ( !BookFile( szName , file ) ) return 0;
	FILE *fp = fopen( file , "r" );
	if ( !fp ) return 0;
	while ( fscanf( fp , "%d %d" , &id , &n )==2 ) {
		int i = Elo_FromId( id );
		if ( i>=0 && n>0 && !b->times[i] ) { b->times[i] = n; known++; }
	}
	fclose( fp );
	return known;
}

static int BookSave( const char *szName , const sELO_BOOK *b )
{
	char file[160];
	if ( !BookFile( szName , file ) ) return FALSE;
	FILE *fp = Guarda_Abrir( file );
	if ( !fp ) return FALSE;
	for ( int i=0; i<ELO_COUNT; i++ ) if ( b->times[i] ) fprintf( fp , "%d %d\n" , Elo_Id( i ) , b->times[i] );
	return Guarda_Fechar( fp , file );
}

static void Keep( sELO_ME *w )
{
	if ( w->name[0] && w->dirty && BookSave( w->name , &w->book ) ) w->dirty = 0;
}

static sELO_ME *Get( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	if ( i<0 || i>=CONNECTMAX || !p->smCharInfo.szName[0] ) return NULL;
	sELO_ME *w = &Me[i];
	if ( !lstrcmpi( w->name , p->smCharInfo.szName ) ) return w;
	Keep( w );
	for ( int k=0; k<CONNECTMAX; k++ ) if ( k!=i && !lstrcmpi( Me[k].name , p->smCharInfo.szName ) ) { Keep( &Me[k] ); Me[k].name[0] = 0; }		// he came back in another place
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	w->known = BookLoad( w->name , &w->book );
	return w;
}

void Elos_Forget( const char *szName )		// a deleted character (Guarda.cpp)
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Me[i].name , szName ) ) ZeroMemory( &Me[i] , sizeof(Me[i]) );
}

// ---- the first of the server ----
#define ELO_FIRSTS	"DataServer\\Elos\\primeiros.txt"

static void Firsts()
{
	char line[160]; FILE *fp;
	if ( FirstLoaded ) return;
	FirstLoaded = 1;
	fp = fopen( ELO_FIRSTS , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		line[strcspn( line , "\r\n" )] = 0;
		char *a = strchr( line , '\t' ), *b = a ? strchr( a+1 , '\t' ) : NULL, *d = b ? strchr( b+1 , '\t' ) : NULL;
		int i = Elo_FromId( atoi( line ) );
		if ( !d || i<0 || First[i].a[0] ) continue;
		*a++ = 0; *b++ = 0; *d++ = 0;
		lstrcpyn( First[i].a , a , 32 ); lstrcpyn( First[i].b , b , 32 ); lstrcpyn( First[i].day , d , 12 );
	}
	fclose( fp );
}

static int SetFirst( int i , rsPLAYINFO *p , rsPLAYINFO *o )
{
	char msg[200]; time_t now = time( NULL )-10800; struct tm *t = gmtime( &now );
	Firsts();
	if ( First[i].a[0] || Aura_IsGm( p ) || Aura_IsGm( o ) ) return FALSE;
	CreateDirectory( "DataServer\\Elos" , NULL );
	FILE *fp = fopen( ELO_FIRSTS , "a" );
	if ( !fp ) return FALSE;
	sELO_FIRST f;
	lstrcpyn( f.a , p->smCharInfo.szName , 32 ); lstrcpyn( f.b , o->smCharInfo.szName , 32 );
	wsprintf( f.day , "%04d-%02d-%02d" , t->tm_year+1900 , t->tm_mon+1 , t->tm_mday );
	fprintf( fp , "%d\t%s\t%s\t%s\n" , Elo_Id( i ) , f.a , f.b , f.day );
	if ( fclose( fp ) ) return FALSE;
	First[i] = f;
	wsprintf( msg , "%s e %s descobriram o Elo %s, pela primeira vez no mundo!" , f.a , f.b , EloName[i].name );
	rsSetNoticeMessage( msg );
	char id[8]; wsprintf( id , "%d" , Elo_Id( i ) );
	int ca = rsClan_OfChar( f.a , NULL ), cb = rsClan_OfChar( f.b , NULL );
	char both[80]; wsprintf( both , "%s e %s" , f.a , f.b );
	if ( ca ) Chama_Note( ca , 'E' , id , both );
	if ( cb && cb!=ca ) Chama_Note( cb , 'E' , id , both );
	return TRUE;
}

// ---- the Elo ----
static void Learn( rsPLAYINFO *p , int i , const char *line , int first )
{
	char msg[220], id[40]; sELO_ME *w = Get( p ); int isNew;
	if ( !w ) return;
	isNew = !w->book.times[i];
	if ( w->book.times[i]<1000000 ) w->book.times[i]++;
	w->dirty = 1;
	if ( isNew ) {
		w->known++;
		Keep( w );
		if ( Cfg.lemb>0 ) {			// Lembrancas are of the account: a new character does not earn them again
			sELO_BOOK paid;
			id[0] = '@'; lstrcpyn( id+1 , p->szID , 32 );
			BookLoad( id , &paid );
			if ( !paid.times[i] ) { paid.times[i] = 1; if ( BookSave( id , &paid ) ) Oferenda_AddLemb( p->szID , Cfg.lemb ); }
		}
	}
	wsprintf( msg , "#PTDAILY|ELO|X|%s;%d;%d;%d" , line , isNew , first , Cfg.seconds );
	SendQuickMessage2( p , msg );
}

static void Make( rsPLAYINFO *p , rsPLAYINFO *o , smCHAR *c , int i )
{
	rsPLAYINFO *who[PARTY_PLAYER_MAX]; char line[160], a[70], b[70];
	int ja = (int)p->smCharInfo.JOB_CODE, jb = (int)o->smCharInfo.JOB_CODE;
	int n = Classes_Elo( p , o , c , Elo_Effect( ja , jb , Cfg.bar , Cfg.force ) , Cfg.seconds , who );
	int first = SetFirst( i , p , o );
	Conversa_Utf8( p->smCharInfo.szName , a , sizeof(a) );
	Conversa_Utf8( o->smCharInfo.szName , b , sizeof(b) );
	wsprintf( line , "%d;%s;%s" , Elo_Id( i ) , a , b );
	for ( int k=0; k<n; k++ ) if ( Ready( who[k] ) ) Learn( who[k] , i , line , first );
	Chama_Add( p , CH_ELO , 1 );
	Chama_Add( o , CH_ELO , 1 );
}

static sELO_BOSS *BossOf( DWORD serial )
{
	int old = 0;
	for ( int i=0; i<ELO_BOSSES; i++ ) {
		if ( Boss[i].serial==serial ) return &Boss[i];
		if ( Elo_Older( Boss[i].seen , Boss[old].seen ) ) old = i;
	}
	ZeroMemory( &Boss[old] , sizeof(sELO_BOSS) );
	Boss[old].serial = serial;
	return &Boss[old];
}

static int Known( rsPLAYINFO *p , int i ) { sELO_ME *w = Get( p ); return w && w->book.times[i]>0; }

// A skill of p, that the server accepted, hit the boss c. Classes.cpp already saw that Elos may happen here
void Elos_Hit( rsPLAYINFO *p , smCHAR *c )
{
	static const char *volatile szMark = "ELOS-1";		// lets the update script check that this server.exe has it
	DWORD now = dwPlayServTime|1; int best = -1, bestScore = -1, slot = 0; rsPLAYINFO *with = NULL;
	(void)szMark;
	Config();
	if ( !Cfg.on || !Ready( p ) || !c || !p->dwPartyInfo || !p->lpPartyMaster ) return;
	sELO_BOSS *b = BossOf( c->dwObjectSerial );
	b->seen = now;
	for ( int k=0; k<ELO_HITS; k++ ) {
		if ( b->hit[k].who==p->dwObjectSerial ) { slot = k; break; }
		if ( Elo_Older( b->hit[k].at , b->hit[slot].at ) ) slot = k;
	}
	b->hit[slot].who = p->dwObjectSerial; b->hit[slot].at = now;
	if ( b->tLast && now-b->tLast<(DWORD)Cfg.gap*1000 ) return;
	for ( int s=0; s<PARTY_PLAYER_MAX; s++ ) {
		rsPLAYINFO *o = p->lpPartyMaster->lpPartyPlayers[s];
		if ( !o || o==p || !Ready( o ) || o->lpPartyMaster!=p->lpPartyMaster || o->Position.Area!=p->Position.Area || o->smCharInfo.Life[0]<=0 ) continue;
		int i = Elo_Index( (int)p->smCharInfo.JOB_CODE , (int)o->smCharInfo.JOB_CODE ), at = -1;
		if ( i<0 || ( b->tPair[i] && now-b->tPair[i]<(DWORD)Cfg.again*1000 ) ) continue;
		for ( int k=0; k<ELO_HITS; k++ ) if ( b->hit[k].who==o->dwObjectSerial && now-b->hit[k].at<=(DWORD)Cfg.window*1000 ) at = k;
		if ( at<0 ) continue;
		// what is still to be discovered comes first; then the one that waited the longest
		int score = ( Known( p , i ) ? 0 : 2000000 )+( Known( o , i ) ? 0 : 2000000 )+( b->tPair[i] ? (int)( ( now-b->tPair[i] )/1000 ) : 1000000 );
		if ( score>bestScore ) { bestScore = score; best = i; with = o; }
	}
	if ( best<0 ) return;
	b->tLast = now; b->tPair[best] = now;
	Make( p , with , c , best );
}

void Elos_Tick()		// WM_TIMER, OnSever.cpp
{
	static DWORD last = 0; DWORD now = GetTickCount();
	if ( now-last<60000 ) return;
	last = now;
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Me[i].name[0] ) {
		Keep( &Me[i] );
		if ( !Ready( &rsPlayInfo[i] ) && !Me[i].dirty ) Me[i].name[0] = 0;
	}
}

// ---- the window and the titles ----
int Elos_Titles( rsPLAYINFO *p , char out[][48] , int max )
{
	static const char *name[ELO_TITLES] = { "Boa Companhia" , "Tecedor de Elos" , "Mestre dos Elos" , "Elo Eterno" };
	sELO_ME *w = Get( p ); int n = 0;
	if ( !w ) return 0;
	Firsts();
	for ( int i=0; i<ELO_COUNT && n<max; i++ ) if ( First[i].a[0] && ( !lstrcmpi( First[i].a , w->name ) || !lstrcmpi( First[i].b , w->name ) ) ) { lstrcpy( out[n++] , "Primeiro Elo" ); break; }
	for ( int i=0; i<ELO_TITLES && n<max; i++ ) if ( w->known>=Elo_TitleAt( i ) ) lstrcpy( out[n++] , name[i] );
	return n;
}

int Elos_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )		// Titulo.cpp
{
	static const char *name[ELO_TITLES] = { "Boa Companhia" , "Tecedor de Elos" , "Mestre dos Elos" , "Elo Eterno" };
	static const int tier[ELO_TITLES] = { TIT_COMUM , TIT_COMUM , TIT_RARO , TIT_EPICO };
	sELO_ME *w = Get( p ); int n = 0;
	if ( !w || !Cfg.on ) return 0;
	for ( int i=0; i<ELO_TITLES && n<max; i++ ) if ( w->known<Elo_TitleAt( i ) ) {
		sTITLE_LEFT *t = &out[n++];
		lstrcpy( t->text , name[i] ); t->src = TIT_ELOS; t->tier = tier[i]; t->have = w->known; t->need = Elo_TitleAt( i );
	}
	return n;
}

static void SendBook( rsPLAYINFO *p )
{
	char msg[240], a[70], b[70]; sELO_ME *w = Get( p ); int n = 0;
	if ( !w ) return;
	Firsts();
	wsprintf( msg , "#PTDAILY|ELO|B|%d;%d;%d;%d;%d;%d" , Cfg.on ? 1 : 0 , Cfg.force , Cfg.seconds , w->known , Cfg.lemb , (int)p->smCharInfo.JOB_CODE );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<ELO_COUNT; i++ ) {
		if ( w->book.times[i] ) {
			if ( !n ) lstrcpy( msg , "#PTDAILY|ELO|L|" );
			wsprintf( msg+lstrlen( msg ) , n ? ";%d,%d" : "%d,%d" , Elo_Id( i ) , w->book.times[i] );
			n++;
		}
		if ( n==15 || ( n && i==ELO_COUNT-1 ) ) { SendQuickMessage2( p , msg ); n = 0; }
	}
	for ( int i=0; i<ELO_COUNT; i++ ) if ( First[i].a[0] ) {
		Conversa_Utf8( First[i].a , a , sizeof(a) );
		Conversa_Utf8( First[i].b , b , sizeof(b) );
		wsprintf( msg , "#PTDAILY|ELO|F|%d;%s;%s;%s" , Elo_Id( i ) , a , b , First[i].day );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , (char *)"#PTDAILY|ELO|Z|" );
}

int Elos_ChatCommand( rsPLAYINFO *p , char *s )
{
	int data = !lstrcmpi( s , "/diarias_dados" );
	if ( !data && lstrcmpi( s , "/elos_dados" ) ) return FALSE;
	Config();
	if ( data ) { SendQuickMessage2( p , (char *)( Cfg.on ? "#PTDAILY|ELO|O|1" : "#PTDAILY|ELO|O|0" ) ); return FALSE; }		// the others answer it too
	if ( Ready( p ) ) SendBook( p );
	return TRUE;
}
