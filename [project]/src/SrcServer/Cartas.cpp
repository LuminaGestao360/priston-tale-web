// Cartas.cpp - "Cartas do Dragao": the little dragon that walks with a new character leaves at level 10. From then on it
// writes: one letter at a time introduces one mechanic of the game, at the level where it starts to matter, and pays a
// small prize when the character has done it once. See cartas.md. Config dist/server/Cartas.txt (UTF-8, every 5 minutes):
//   portas ID nome,nome      the doors of the Menu that open when that letter comes      frente ID   it goes ahead of the queue
//   carta ID | LEVEL | TRIGGER | TITLE | WHAT THE DRAGON SAYS | WHAT TO DO | PAGE ACTION | PRIZE TEXT | CODES | EXP %
// Character file DataServer\Cartas\<hash>\<name>.txt: "id state" per letter.
//   state 0 open, 1 put aside ("Depois"), 2 done, 3 done but not paid yet (done before its level, or the mailbox was full)
// A letter put aside still pays when the thing is done.
//   #PTDAILY|C|S|current id|done|total                               (answer to /diarias_dados, with the current letter)
//   #PTDAILY|C|L|id|state|level|action|title|prize      #PTDAILY|C|F|id|text      #PTDAILY|C|D|id|what to do
//   #PTDAILY|C|E                                                     end of the list (/cartas_dados)
//   #PTDAILY|C|OK|id|title|prize                                     done and paid
// Commands: /cartas_dados [the character's dragon, 1-4], /carta_depois ID, /carta_abrir ID (back to the front), /carta_lida ID (trigger "lida").
#include <windows.h>
#include <stdio.h>
#include <string.h>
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
#include "NovidadesFila.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern void Plain( const char *in , char *out , int max );		// Masmorras.cpp
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
void Oferenda_AddLemb( const char *szID , int add );			// Oferenda.cpp
int Mare_Percent( smCHAR *lpChar , int kind );				// Mare.cpp
int Ordem_Joined( rsPLAYINFO *p );						// Ordem.cpp
int Novidades_Got( rsPLAYINFO *p , int id );				// Novidades.cpp: the letter came, one at a time
int Novidades_Order( rsPLAYINFO *p , int id );

#define CA_MAX		48
#define CA_CACHE	256
#define CA_VETERAN	10			// first login: letters this many levels behind the character start put aside
#define CA_EXP_OVER	15			// a letter's EXP is at most that of its own level + this
enum { CS_OPEN , CS_LATER , CS_DONE , CS_OWED };

struct sCARTA { int id, level, exp, front; char doors[48], trigger[24], title[48], text[220], todo[180], action[24], prize[80], codes[80]; };
static sCARTA Ca[CA_MAX];
static int CaCount = 0, Loaded = 0;
static DWORD dwLoaded = 0;

struct sCACHAR { char name[32]; int id[CA_MAX], state[CA_MAX], n, dragon; };		// dragon: 1-4, told by the page
static sCACHAR Cache[CA_CACHE];
static int CacheNext = 0;

static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static void CheckLoad()
{
	char line[1000]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	fp = fopen( "Cartas.txt" , "r" );
	if ( !fp ) { CaCount = 0; return; }
	CaCount = 0;
	ZeroMemory( Ca , sizeof(Ca) );
	while ( fgets( line , sizeof(line) , fp ) && CaCount<CA_MAX ) {
		char *f[10]; int n = 0, id, at = 0;
		if ( !strncmp( line , "portas " , 7 ) || !strncmp( line , "frente " , 7 ) ) {		// after its letter
			if ( sscanf( line+7 , "%d%n" , &id , &at )<1 ) continue;
			for ( int i=0; i<CaCount; i++ ) {
				if ( Ca[i].id!=id ) continue;
				if ( line[0]=='f' ) Ca[i].front = 1;
				else lstrcpyn( Ca[i].doors , Trim( line+7+at ) , sizeof(Ca[i].doors) );
			}
			continue;
		}
		if ( strncmp( line , "carta " , 6 ) ) continue;
		f[n++] = line+6;
		for ( char *p=line+6; *p && n<10; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
		if ( n<10 ) continue;
		for ( int i=0; i<10; i++ ) f[i] = Trim( f[i] );
		sCARTA *c = &Ca[CaCount];
		c->id = atoi( f[0] ); c->level = atoi( f[1] ); c->exp = atoi( f[9] );
		if ( c->id<1 ) continue;
		lstrcpyn( c->trigger , f[2] , sizeof(c->trigger) ); lstrcpyn( c->title , f[3] , sizeof(c->title) );
		lstrcpyn( c->text , f[4] , sizeof(c->text) ); lstrcpyn( c->todo , f[5] , sizeof(c->todo) );
		lstrcpyn( c->action , f[6] , sizeof(c->action) ); lstrcpyn( c->prize , f[7] , sizeof(c->prize) );
		lstrcpyn( c->codes , f[8] , sizeof(c->codes) );
		CaCount++;
	}
	fclose( fp );
}

static void CharFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Cartas" , NULL );
	wsprintf( szFile , "DataServer\\Cartas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Cartas\\%02d\\%s.txt" , h%100 , name );
}

static int Save( sCACHAR *c )
{
	char szFile[128]; FILE *fp;
	CharFile( c->name , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "0 0\n" );				// never empty: the file itself says "not the first time"
	for ( int i=0; i<c->n; i++ ) if ( c->state[i] ) fprintf( fp , "%d %d\n" , c->id[i] , c->state[i] );
	return Guarda_Fechar( fp , szFile );
}

static int *State( sCACHAR *c , int id )
{
	for ( int i=0; i<c->n; i++ ) if ( c->id[i]==id ) return &c->state[i];
	if ( c->n>=CA_MAX ) return NULL;
	c->id[c->n] = id; c->state[c->n] = CS_OPEN;
	return &c->state[c->n++];
}

// Guarda.cpp: the character was deleted
void Cartas_Forget( const char *szName )
{
	for ( int i=0; i<CA_CACHE; i++ ) if ( !lstrcmpi( Cache[i].name , szName ) ) ZeroMemory( &Cache[i] , sizeof(Cache[i]) );
}

static sCACHAR *Get( rsPLAYINFO *p )
{
	char szFile[128]; FILE *fp; int id, st;
	for ( int i=0; i<CA_CACHE; i++ ) if ( Cache[i].name[0] && !lstrcmpi( Cache[i].name , p->smCharInfo.szName ) ) return &Cache[i];
	sCACHAR *c = &Cache[CacheNext]; CacheNext = ( CacheNext+1 )%CA_CACHE;		// every change is saved at once: nothing to write here
	ZeroMemory( c , sizeof(sCACHAR) );
	lstrcpyn( c->name , p->smCharInfo.szName , sizeof(c->name) );
	CharFile( c->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		while ( fscanf( fp , "%d %d" , &id , &st )==2 ) if ( id>0 && st>=CS_OPEN && st<=CS_OWED ) { int *s = State( c , id ); if ( s ) *s = st; }
		fclose( fp );
		return c;
	}
	// who was already far when the letters came is not sent back to the first steps
	for ( int i=0; i<CaCount; i++ ) if ( Ca[i].level+CA_VETERAN<(int)p->smCharInfo.Level ) { int *s = State( c , Ca[i].id ); if ( s ) *s = CS_LATER; }
	Save( c );
	return c;
}

static sCARTA *Find( int id )
{
	for ( int i=0; i<CaCount; i++ ) if ( Ca[i].id==id ) return &Ca[i];
	return NULL;
}

// its level is reached and its turn in the queue came (Novidades.cpp)
static int Came( rsPLAYINFO *p , const sCARTA *l ) { return l->level<=(int)p->smCharInfo.Level && Novidades_Got( p , l->id ); }

// the letters for the queue
int Cartas_List( sNVITEM *it , const char **doors , int max )
{
	CheckLoad();
	int n = CaCount<max ? CaCount : max;
	for ( int i=0; i<n; i++ ) { it[i].id = Ca[i].id; it[i].level = Ca[i].level; it[i].front = Ca[i].front; doors[i] = Ca[i].doors; }
	return n;
}

// the one shown: the last that came among those still open
static sCARTA *Current( rsPLAYINFO *p , sCACHAR *c )
{
	sCARTA *best = NULL; int at = -1;
	for ( int i=0; i<CaCount; i++ ) {
		int *s = State( c , Ca[i].id );
		if ( !s || *s!=CS_OPEN || !Came( p , &Ca[i] ) ) continue;
		int o = Novidades_Order( p , Ca[i].id );
		if ( !best || o>at ) { best = &Ca[i]; at = o; }
	}
	return best;
}

// pays a letter. FALSE: the mailbox is full, it stays owed.
static int Pay( rsPLAYINFO *p , sCACHAR *c , sCARTA *l , int *state )
{
	char codes[80], doc[80], msg[250], plain[120], *tok; int given = 0, was = *state, lemb = 0;
	Plain( l->title , plain , sizeof(plain) );			// the Distributor does not show accents
	wsprintf( doc , "Carta - %s" , plain );
	lstrcpyn( codes , l->codes , sizeof(codes) );
	for ( tok=strtok( codes , " " ); tok; tok=strtok( NULL , " " ) ) {
		char code[16]; int qty = 1; char *colon = strchr( tok , ':' );
		if ( colon ) { qty = atoi( colon+1 ); *colon = 0; }
		if ( tok[0]=='-' ) continue;			// no item
		if ( !lstrcmpi( tok , "LEMBRANCAS" ) ) { lemb += qty; continue; }
		if ( !lstrcmpi( tok , "DRAGAO" ) ) wsprintf( code , "BI%d" , 168+( c->dragon ? c->dragon : 1 ) );		// his own dragon, for 1 day
		else lstrcpyn( code , tok , sizeof(code) );
		for ( int q=0; q<qty && q<20; q++ ) {
			if ( Premio_Dar( p , code , doc ) ) { given++; continue; }		// a full Distributor: it waits (Guarda.cpp)
			if ( given ) continue;
			if ( was!=CS_OWED ) { *state = CS_OWED; Save( c ); SendQuickMessage2( p , "> Carta do Dragao: nao consegui entregar o premio. Ele fica guardado para depois." ); }
			return FALSE;
		}
	}
	*state = CS_DONE;
	int saved = Save( c );
	if ( saved && lemb>0 ) Oferenda_AddLemb( p->szID , lemb );
	wsprintf( msg , "#PTDAILY|C|OK|%d|%s|%s" , l->id , l->title , l->prize );
	SendQuickMessage2( p , msg );
	Plain( l->title , plain , sizeof(plain) );
	wsprintf( msg , "> Carta do Dragao cumprida: %s.%s" , plain , given ? " Premio no Distribuidor de Itens." : "" );
	SendQuickMessage2( p , msg );
	if ( saved && l->exp>0 ) Aventura_Give( p , l->exp , l->level+CA_EXP_OVER , "Carta do Dragao" );
	return TRUE;
}

static void SendLetter( rsPLAYINFO *p , sCARTA *l , int state )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|C|L|%d|%d|%d|%s|%s|%s" , l->id , state , l->level , l->action , l->title , l->prize );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|C|F|%d|%s" , l->id , l->text );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|C|D|%d|%s" , l->id , l->todo );
	SendQuickMessage2( p , msg );
}

static void SendState( rsPLAYINFO *p , int all )
{
	char msg[100]; int done = 0, *s; sCACHAR *c; sCARTA *cur;
	if ( !CaCount || !p->lpsmSock ) return;
	c = Get( p ); cur = Current( p , c );
	for ( int i=0; i<CaCount; i++ ) if ( ( s = State( c , Ca[i].id ) )!=NULL && *s==CS_DONE ) done++;
	wsprintf( msg , "#PTDAILY|C|S|%d|%d|%d" , cur ? cur->id : 0 , done , CaCount );
	SendQuickMessage2( p , msg );
	if ( !all ) { if ( cur ) SendLetter( p , cur , CS_OPEN ); return; }
	for ( int i=0; i<CaCount; i++ )		// the letters still to come stay a surprise
		if ( ( s = State( c , Ca[i].id ) )!=NULL && ( Came( p , &Ca[i] ) || *s==CS_DONE ) ) SendLetter( p , &Ca[i] , *s );
	SendQuickMessage2( p , "#PTDAILY|C|E" );
}

// The character did something a letter may ask for: "contrato", or with a number "contrato:131".
void Cartas_On( rsPLAYINFO *p , const char *what , int n )
{
	char full[32]; int changed = 0;
	if ( !p || !p->lpsmSock || !p->smCharInfo.szName[0] ) return;
	CheckLoad();
	if ( !CaCount ) return;
	wsprintf( full , "%s:%d" , what , n );
	sCACHAR *c = Get( p );
	for ( int i=0; i<CaCount; i++ ) {
		if ( lstrcmpi( Ca[i].trigger , what ) && lstrcmpi( Ca[i].trigger , full ) ) continue;
		int *s = State( c , Ca[i].id );
		if ( !s || *s==CS_DONE || *s==CS_OWED ) continue;
		// paid when its turn comes; and what comes from the mailbox itself, at the page's next question: the list is in use now
		if ( !Came( p , &Ca[i] ) || !lstrcmpi( what , "distribuidor" ) ) { *s = CS_OWED; Save( c ); continue; }
		Pay( p , c , &Ca[i] , s );
		changed = 1;
	}
	if ( changed ) SendState( p , FALSE );
}

// what a character simply is, whenever it became so
static void CheckStanding( rsPLAYINFO *p , sCACHAR *c )
{
	int rank = p->smCharInfo.ChangeJob;
	for ( int i=0; i<CaCount; i++ ) {
		int *s = State( c , Ca[i].id ), ok = 0;
		if ( !s || *s==CS_DONE || !Came( p , &Ca[i] ) ) continue;
		if ( *s==CS_OWED ) ok = 1;
		else if ( !strncmp( Ca[i].trigger , "classe:" , 7 ) ) ok = rank>=atoi( Ca[i].trigger+7 );
		else if ( !lstrcmpi( Ca[i].trigger , "cla" ) ) ok = p->dwClanCode!=0;
		else if ( !lstrcmpi( Ca[i].trigger , "ordem" ) ) ok = Ordem_Joined( p );
		if ( ok ) Pay( p , c , &Ca[i] , s );
	}
}

// a letter's turn came: shown now, and paid if he had done it before
void Cartas_Came( rsPLAYINFO *p )
{
	if ( !CaCount || !p->lpsmSock ) return;
	SendState( p , FALSE );
	CheckStanding( p , Get( p ) );
	SendState( p , FALSE );
}

void Cartas_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	STG_AREA *lpArea;
	if ( !p || !lpChar || lpChar->lpMasterPlayInfo ) return;
	if ( p->dwPartyInfo ) Cartas_On( p , "grupo" , 0 );
	if ( Mare_Percent( lpChar , 0 )>0 ) Cartas_On( p , "mare" , 0 );
	lpArea = (STG_AREA *)lpChar->lpExt1;
	if ( lpArea && lpArea->lpField ) {
		const char *b = lpArea->lpField->szName;
		for ( const char *q=b; *q; q++ ) if ( *q=='\\' || *q=='/' ) b = q+1;
		if ( !strncmp( b , "o_" , 2 ) ) Cartas_On( p , "novojogo" , 0 );
	}
}

int Cartas_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	int *s; sCARTA *l; sCACHAR *c;
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	int data = lstrcmpi( szChatCommand , "/diarias_dados" )==0;
	if ( !data && strncmp( szChatCommand , "/carta" , 6 ) ) return FALSE;
	CheckLoad();
	if ( !CaCount ) return !data;
	c = Get( p );
	if ( data ) { CheckStanding( p , c ); SendState( p , FALSE ); return FALSE; }
	if ( !strncmp( szChatCommand , "/cartas_dados" , 13 ) ) {
		int k = atoi( szChatCommand+13 );
		if ( k>=1 && k<=4 ) c->dragon = k;
		CheckStanding( p , c ); SendState( p , TRUE );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/carta_depois " , 14 ) ) {
		if ( ( l = Find( atoi( szChatCommand+14 ) ) )!=NULL && ( s = State( c , l->id ) )!=NULL && *s==CS_OPEN ) { *s = CS_LATER; Save( c ); }
	}
	else if ( !strncmp( szChatCommand , "/carta_abrir " , 13 ) ) {
		if ( ( l = Find( atoi( szChatCommand+13 ) ) )!=NULL && ( s = State( c , l->id ) )!=NULL && *s==CS_LATER ) { *s = CS_OPEN; Save( c ); }
	}
	else if ( !strncmp( szChatCommand , "/carta_lida " , 12 ) ) {
		if ( ( l = Find( atoi( szChatCommand+12 ) ) )!=NULL && !lstrcmpi( l->trigger , "lida" ) && Came( p , l ) &&
			( s = State( c , l->id ) )!=NULL && *s!=CS_DONE ) Pay( p , c , l , s );
	}
	else return FALSE;
	SendState( p , TRUE );
	return TRUE;
}
