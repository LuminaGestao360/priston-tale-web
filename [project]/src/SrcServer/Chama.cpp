// Chama.cpp - the Chama do Cla: every week the clan has five goals, and three of them, with at least three people, light
// the Chama. Who did his share keeps the week forever, and the weeks give up to 4% in the Forca do Mundo while he is in a
// clan. And the Livro do Cla: what the clan lived, written by the server. See chama.md. The sums are in ChamaConta.h.
//
//   DataServer\Chama\cla-<clan>.txt		the week that runs, and how many were lit
//   DataServer\Chama\livro-<clan>.txt		the book: number, time, kind, a, b, by tab
//   DataServer\Chama\<nn>\<character>.txt	"weeks last"; "@account": the last week it was paid for
//
// To the site's page (cla.js), names in UTF-8:
//   #PTDAILY|CHA|O|on														with /diarias_dados: the page shows the two tabs
//   #PTDAILY|CHA|S|clan;seconds left;people;people needed;goals met;goals needed;lit;weeks lit;in a row;Lembrancas
//   #PTDAILY|CHA|G|goal;done;target;mine;my share						one for each goal
//   #PTDAILY|CHA|P|my weeks;tenths of a percent now;weeks of the next one (0: none);this week is mine
//   #PTDAILY|CHA|T|name;percent of a share of all goals					who helped the most, up to five
//   #PTDAILY|CHA|Z|
//   #PTDAILY|CHA|N|meta;goal;met;needed    #PTDAILY|CHA|N|acesa;weeks lit    #PTDAILY|CHA|N|minha;my weeks;tenths;Lembrancas
//   #PTDAILY|CHA|L|number;time;kind;a;b;in evidence						a page of the book, the newest first
//   #PTDAILY|CHA|E|there is more;may choose								the end of the page
// Kinds: F founded, L level, B first time on a boss, N member at a round level, C wedding, S week lit, E first Elo of the world
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <time.h>
#include <vector>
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
#include "ChamaConta.h"
#include "Chama.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Aura_IsGm( rsPLAYINFO *p );
int Jornada_IsBoss( smCHAR *lpChar );								// Jornada.cpp
void Oferenda_AddLemb( const char *szID , int add );
void Conversa_Utf8( const char *in , char *out , int size );
int Forca_ClanWeeks( int weeks , int *next );						// Forca.cpp: tenths of a percent for so many weeks

#define BOOK_MOST	400			// lines kept: past it, the oldest of the small ones (levels, weddings, weeks) leave
#define BOOK_PAGE	20

struct sCHAMA_WHO { char name[32], id[32]; int got[CHAMA_GOALS]; };
struct sCHAMA_LINE { int num; __int64 at; char kind, a[32], b[80]; };
struct sCHAMA_CLAN {
	int clan, week, members, got[CHAMA_GOALS], met, lit, weeks, row, lastLit, star, next, dirty;
	std::vector<sCHAMA_WHO> who;
	std::vector<sCHAMA_LINE> book;
};
static std::vector<sCHAMA_CLAN *> Clans;

struct sCHAMA_ME { char name[32]; int weeks, last, level; };
static sCHAMA_ME Me[CONNECTMAX];

static sCHAMA_CFG Cfg;
static int CfgLoaded = 0;
static DWORD dwCfg = 0;

static void Config()
{
	char line[160], word[40]; FILE *fp;
	if ( CfgLoaded && GetTickCount()-dwCfg<300000 ) return;
	CfgLoaded = 1; dwCfg = GetTickCount();
	sCHAMA_CFG c = Chama_Default();
	fp = fopen( "Chama.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int v[CHAMA_GOALS] = { 0 }, n;
			if ( line[0]=='/' || ( n = sscanf( line , "%39s %d %d %d %d %d" , word , &v[0] , &v[1] , &v[2] , &v[3] , &v[4] )-1 )<1 ) continue;
			if ( !lstrcmpi( word , "ligada" ) ) c.on = v[0];
			else if ( !lstrcmpi( word , "metas" ) && n==CHAMA_GOALS ) { for ( int g=0; g<CHAMA_GOALS; g++ ) if ( v[g]>=0 && v[g]<=1000 ) c.quota[g] = v[g]; }
			else if ( !lstrcmpi( word , "vezes" ) && v[0]>=1 && v[0]<=20 ) c.cap = v[0];
			else if ( !lstrcmpi( word , "precisa" ) && v[0]>=1 && v[0]<=CHAMA_GOALS ) c.need = v[0];
			else if ( !lstrcmpi( word , "pessoas" ) && v[0]>=1 && v[0]<=50 ) c.people = v[0];
			else if ( !lstrcmpi( word , "membros" ) && n==2 && v[0]>=1 && v[1]>=v[0] && v[1]<=500 ) { c.least = v[0]; c.most = v[1]; }
			else if ( !lstrcmpi( word , "lembrancas" ) && v[0]>=0 && v[0]<=1000 ) c.lemb = v[0];
		}
		fclose( fp );
	}
	Cfg = c;
}

static __int64 Now() { return (__int64)time( NULL )-10800; }		// Brasilia
static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

// ---- the character: his weeks ----
static void CharFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<33; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' || ( c=='@' && !n ) ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Chama" , NULL );
	wsprintf( szFile , "DataServer\\Chama\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Chama\\%02d\\%s.txt" , h%100 , name );
}

static void CharLoad( const char *szName , int *weeks , int *last )
{
	char file[160]; FILE *fp;
	*weeks = *last = 0;
	CharFile( szName , file );
	fp = fopen( file , "r" );
	if ( !fp ) return;
	if ( fscanf( fp , "%d %d" , weeks , last )!=2 || *weeks<0 ) *weeks = *last = 0;
	fclose( fp );
}

static int CharSave( const char *szName , int weeks , int last )
{
	char file[160]; FILE *fp;
	CharFile( szName , file );
	fp = Guarda_Abrir( file );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d\n" , weeks , last );
	return Guarda_Fechar( fp , file );
}

static sCHAMA_ME *Get( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	if ( i<0 || i>=CONNECTMAX || !p->smCharInfo.szName[0] ) return NULL;
	sCHAMA_ME *w = &Me[i];
	if ( !lstrcmpi( w->name , p->smCharInfo.szName ) ) return w;
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	CharLoad( w->name , &w->weeks , &w->last );
	return w;
}

void Chama_Forget( const char *szName )		// a deleted character (Guarda.cpp)
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Me[i].name , szName ) ) Me[i].name[0] = 0;
}

int Chama_Weeks( rsPLAYINFO *p )
{
	Config();
	if ( !Cfg.on || !p->dwClanCode ) return 0;
	sCHAMA_ME *w = Get( p );
	return w ? w->weeks : 0;
}

// ---- the clan ----
static void ClanFile( int clan , const char *what , char *szFile )
{
	CreateDirectory( "DataServer\\Chama" , NULL );
	wsprintf( szFile , "DataServer\\Chama\\%s-%d.txt" , what , clan );
}

static int Cut( char *line , char **f , int max )
{
	int n = 0;
	line[strcspn( line , "\r\n" )] = 0;
	for ( char *q=line; q && n<max; ) { f[n++] = q; q = strchr( q , '\t' ); if ( q ) *q++ = 0; }
	return n;
}

static void BookSave( sCHAMA_CLAN *k )
{
	char file[160]; FILE *fp;
	ClanFile( k->clan , "livro" , file );
	fp = Guarda_Abrir( file );
	if ( !fp ) return;
	for ( size_t i=0; i<k->book.size(); i++ ) {
		sCHAMA_LINE *l = &k->book[i];
		fprintf( fp , "%d\t%.0f\t%c\t%s\t%s\n" , l->num , (double)l->at , l->kind , l->a , l->b );
	}
	Guarda_Fechar( fp , file );
}

static void ClanSave( sCHAMA_CLAN *k )
{
	char file[160]; FILE *fp;
	ClanFile( k->clan , "cla" , file );
	fp = Guarda_Abrir( file );
	if ( !fp ) return;
	fprintf( fp , "S\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n" , k->week , k->members , k->met , k->lit , k->weeks , k->row , k->lastLit , k->star );
	fprintf( fp , "G\t%d\t%d\t%d\t%d\t%d\n" , k->got[0] , k->got[1] , k->got[2] , k->got[3] , k->got[4] );
	for ( size_t i=0; i<k->who.size(); i++ ) {
		int *g = k->who[i].got;
		fprintf( fp , "W\t%s\t%s\t%d\t%d\t%d\t%d\t%d\n" , k->who[i].name , k->who[i].id , g[0] , g[1] , g[2] , g[3] , g[4] );
	}
	if ( Guarda_Fechar( fp , file ) ) k->dirty = 0;
}

static void Write( sCHAMA_CLAN *k , char kind , const char *a , const char *b , __int64 at )
{
	sCHAMA_LINE l;
	ZeroMemory( &l , sizeof(l) );
	l.num = ++k->next; l.at = at; l.kind = kind;
	lstrcpyn( l.a , a , sizeof(l.a) ); lstrcpyn( l.b , b , sizeof(l.b) );
	k->book.push_back( l );
	if ( k->book.size()>BOOK_MOST )
		for ( size_t i=0; i<k->book.size(); i++ ) if ( strchr( "NCS" , k->book[i].kind ) && k->book[i].num!=k->star ) { k->book.erase( k->book.begin()+i ); break; }
	BookSave( k );
}

static void Load( sCHAMA_CLAN *k )
{
	char file[160], line[260], *f[10]; FILE *fp; int n;
	ClanFile( k->clan , "cla" , file );
	if ( ( fp = fopen( file , "r" ) )!=NULL ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			n = Cut( line , f , 10 );
			if ( f[0][0]=='S' && n==9 ) {
				int *to[8] = { &k->week , &k->members , &k->met , &k->lit , &k->weeks , &k->row , &k->lastLit , &k->star };
				for ( int i=0; i<8; i++ ) *to[i] = atoi( f[i+1] );
			}
			else if ( f[0][0]=='G' && n==6 ) for ( int g=0; g<CHAMA_GOALS; g++ ) k->got[g] = atoi( f[g+1] );
			else if ( f[0][0]=='W' && n==8 ) {
				sCHAMA_WHO w;
				ZeroMemory( &w , sizeof(w) );
				lstrcpyn( w.name , f[1] , 32 ); lstrcpyn( w.id , f[2] , 32 );
				for ( int g=0; g<CHAMA_GOALS; g++ ) w.got[g] = atoi( f[g+3] );
				k->who.push_back( w );
			}
		}
		fclose( fp );
	}
	ClanFile( k->clan , "livro" , file );
	if ( ( fp = fopen( file , "r" ) )!=NULL ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			if ( Cut( line , f , 5 )!=5 ) continue;
			sCHAMA_LINE l;
			ZeroMemory( &l , sizeof(l) );
			l.num = atoi( f[0] ); l.at = (__int64)atof( f[1] ); l.kind = f[2][0];
			lstrcpyn( l.a , f[3] , sizeof(l.a) ); lstrcpyn( l.b , f[4] , sizeof(l.b) );
			if ( l.num>k->next ) k->next = l.num;
			k->book.push_back( l );
		}
		fclose( fp );
	}
	if ( k->book.empty() ) {			// the first page of every book
		char founder[32] = "", name[32] = ""; DWORD at = 0;
		if ( rsClan_Info( k->clan , name , NULL , founder , NULL , NULL , &at ) ) Write( k , 'F' , founder , name , (__int64)at );
	}
}

static void Turn( sCHAMA_CLAN *k )		// a new week
{
	int week = Chama_Week( Now() );
	if ( k->week==week ) return;
	k->week = week; k->met = k->lit = 0;
	k->who.clear();
	ZeroMemory( k->got , sizeof(k->got) );
	// who played since the start of last week. Worked out once: it never goes up in the middle of the week
	k->members = Chama_Members( Cfg , rsClan_Active( k->clan , (DWORD)( Chama_WeekStart( week-1 )+10800 ) ) );
	k->dirty = 1;
}

static sCHAMA_CLAN *Clan( int clan )
{
	sCHAMA_CLAN *k = NULL;
	Config();
	if ( clan<=0 ) return NULL;
	for ( size_t i=0; i<Clans.size() && !k; i++ ) if ( Clans[i]->clan==clan ) k = Clans[i];
	if ( !k ) {
		k = new sCHAMA_CLAN();
		k->clan = clan;
		Clans.push_back( k );
		Load( k );
	}
	Turn( k );
	return k;
}

static sCHAMA_CLAN *ClanOf( rsPLAYINFO *p ) { return p->dwClanCode ? Clan( rsClan_OfChar( p->smCharInfo.szName , NULL ) ) : NULL; }

static sCHAMA_WHO *Who( sCHAMA_CLAN *k , const char *szName )
{
	for ( size_t i=0; i<k->who.size(); i++ ) if ( !lstrcmpi( k->who[i].name , szName ) ) return &k->who[i];
	return NULL;
}

static int People( sCHAMA_CLAN *k )			// accounts, not characters
{
	int n = 0;
	for ( size_t i=0; i<k->who.size(); i++ ) {
		size_t j = 0;
		while ( j<i && lstrcmpi( k->who[j].id , k->who[i].id ) ) j++;
		if ( j==i ) n++;
	}
	return n;
}

static void TellPages( int clan , const char *line )
{
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( Ready( p ) && p->dwClanCode && rsClan_OfChar( p->smCharInfo.szName , NULL )==clan ) SendQuickMessage2( p , (char *)line );
	}
}

// ---- the week is lit ----
// Kept in the file of the character: he may be away, and it stays his whatever clan he goes to
static void Earn( sCHAMA_CLAN *k , sCHAMA_WHO *w )
{
	int weeks, last, paidWeeks, paid, lemb = 0; char id[40], msg[120];
	if ( !k->lit || !Chama_Earned( Cfg , w->got ) || rsClan_OfChar( w->name , NULL )!=k->clan ) return;
	CharLoad( w->name , &weeks , &last );
	if ( last>=k->week ) return;			// one week in each week, whatever the clans he went through
	if ( !CharSave( w->name , weeks+1 , k->week ) ) return;
	id[0] = '@'; lstrcpyn( id+1 , w->id , 32 );
	CharLoad( id , &paidWeeks , &paid );
	if ( Cfg.lemb>0 && paid<k->week && CharSave( id , paidWeeks+1 , k->week ) ) { lemb = Cfg.lemb; Oferenda_AddLemb( w->id , lemb ); }
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Me[i].name , w->name ) ) {
		Me[i].weeks = weeks+1; Me[i].last = k->week;
		if ( !Ready( &rsPlayInfo[i] ) || lstrcmpi( rsPlayInfo[i].smCharInfo.szName , w->name ) ) continue;
		wsprintf( msg , "#PTDAILY|CHA|N|minha;%d;%d;%d" , weeks+1 , Forca_ClanWeeks( weeks+1 , NULL ) , lemb );
		SendQuickMessage2( &rsPlayInfo[i] , msg );
	}
}

static void Look( sCHAMA_CLAN *k )			// is it lit now?
{
	char msg[160], n[12];
	if ( k->lit || Chama_Bits( k->met )<Cfg.need || People( k )<Cfg.people ) return;
	k->row = k->lastLit==k->week-1 ? k->row+1 : 1;
	k->lit = 1; k->weeks++; k->lastLit = k->week;
	wsprintf( n , "%d" , k->weeks );
	Write( k , 'S' , n , "" , (__int64)time( NULL ) );
	wsprintf( msg , "> A Chama do Cl\343 est\341 acesa! Quem fez a sua parte ganhou esta semana." );
	rsClan_Tell( k->clan , msg );
	wsprintf( msg , "#PTDAILY|CHA|N|acesa;%d" , k->weeks );
	TellPages( k->clan , msg );
	for ( size_t i=0; i<k->who.size(); i++ ) Earn( k , &k->who[i] );
	ClanSave( k );
}

void Chama_Add( rsPLAYINFO *p , int goal , int n )
{
	static const char *volatile szMark = "CHAMA-1";		// lets the update script check that this server.exe has it
	static const char *name[CHAMA_GOALS] = { "Selos" , "Elos" , "Masmorras juntos" , "Chefes" , "Ajuda aos novatos" };
	char msg[200]; int met, was;
	(void)szMark;
	Config();
	if ( !Cfg.on || !Ready( p ) || !p->dwClanCode || goal<0 || goal>=CHAMA_GOALS || Cfg.quota[goal]<=0 || Aura_IsGm( p ) ) return;
	sCHAMA_CLAN *k = ClanOf( p );
	if ( !k ) return;
	sCHAMA_WHO *w = Who( k , p->smCharInfo.szName );
	n = Chama_Counts( Cfg , goal , w ? w->got[goal] : 0 , n );
	if ( n<=0 ) return;
	if ( !w ) {
		sCHAMA_WHO x;
		ZeroMemory( &x , sizeof(x) );
		lstrcpyn( x.name , p->smCharInfo.szName , 32 ); lstrcpyn( x.id , p->szID , 32 );
		k->who.push_back( x );
		w = &k->who.back();
	}
	was = Chama_Earned( Cfg , w->got );
	w->got[goal] += n; k->got[goal] += n;
	k->dirty = 1;
	met = Chama_Met( Cfg , k->got , k->members ) & ~k->met;
	if ( met ) {
		k->met |= met;				// a goal met stays met
		wsprintf( msg , "> Chama do Cl\343: meta cumprida, %s! %d de %d para acender." , name[goal] , Chama_Bits( k->met ) , Cfg.need );
		rsClan_Tell( k->clan , msg );
		wsprintf( msg , "#PTDAILY|CHA|N|meta;%d;%d;%d" , goal , Chama_Bits( k->met ) , Cfg.need );
		TellPages( k->clan , msg );
	}
	Look( k );
	if ( k->lit && !was ) Earn( k , w );
}

// ---- what happens in the world ----
void Chama_OnKill( rsPLAYINFO *p , smCHAR *c )
{
	int help = 0; sCHAMA_CLAN *k;
	Config();
	if ( !Cfg.on || !Ready( p ) || !c || !p->dwClanCode || c->lpMasterPlayInfo || !Jornada_IsBoss( c ) || Aura_IsGm( p ) || ( k = ClanOf( p ) )==NULL ) return;
	size_t i = 0;
	while ( i<k->book.size() && ( k->book[i].kind!='B' || lstrcmpi( k->book[i].a , c->smCharInfo.szName ) ) ) i++;
	if ( i==k->book.size() ) Write( k , 'B' , c->smCharInfo.szName , p->smCharInfo.szName , (__int64)time( NULL ) );
	if ( (int)c->smCharInfo.Level+40>=(int)p->smCharInfo.Level ) Chama_Add( p , CH_CHEFE , 1 );		// not one far below him
	if ( p->dwPartyInfo && p->lpPartyMaster ) for ( int s=0; s<PARTY_PLAYER_MAX; s++ ) {
		rsPLAYINFO *o = p->lpPartyMaster->lpPartyPlayers[s];
		if ( !o || o==p || !Ready( o ) || o->lpPartyMaster!=p->lpPartyMaster || o->Position.Area!=p->Position.Area ) continue;
		INT64 x = ( p->Position.x-o->Position.x )>>FLOATNS , z = ( p->Position.z-o->Position.z )>>FLOATNS;
		if ( x*x+z*z<PARTY_GETTING_DIST && o->smCharInfo.Level+10<=p->smCharInfo.Level && (int)c->smCharInfo.Level+10>=(int)o->smCharInfo.Level ) help = 1;
	}
	if ( help ) Chama_Add( p , CH_AJUDA , 1 );
}

// low: the lowest level of who finished it; people: how many; counts: not a training
void Chama_OnDungeon( rsPLAYINFO *p , int low , int people , int counts )
{
	if ( counts && people>1 ) Chama_Add( p , CH_MASMORRA , 1 );
	if ( people>1 && low+10<=(int)p->smCharInfo.Level ) Chama_Add( p , CH_AJUDA , 1 );
}

void Chama_Note( int clan , char kind , const char *a , const char *b )
{
	sCHAMA_CLAN *k = Clan( clan );
	if ( k && Cfg.on ) Write( k , kind , a , b , (__int64)time( NULL ) );
}

void Chama_NoteOf( const char *szName , char kind , const char *a , const char *b )
{
	int clan = rsClan_OfChar( szName , NULL );
	if ( clan ) Chama_Note( clan , kind , a , b );
}

void Chama_Tick()		// WM_TIMER, OnSever.cpp
{
	static DWORD last = 0, save = 0; DWORD now = GetTickCount(); char n[12];
	if ( now-last<2000 ) return;
	last = now;
	Config();
	for ( int i=0; i<CONNECTMAX; i++ ) {			// a round level is an event of the clan
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) ) { Me[i].name[0] = 0; continue; }
		sCHAMA_ME *w = Get( p ); int level = (int)p->smCharInfo.Level;
		if ( !w || w->level==level ) continue;
		if ( w->level && level==w->level+1 && ( level==100 || level==150 || level==200 ) && p->dwClanCode && !Aura_IsGm( p ) ) {
			wsprintf( n , "%d" , level );
			Chama_NoteOf( p->smCharInfo.szName , 'N' , p->smCharInfo.szName , n );
		}
		w->level = level;
	}
	if ( now-save<30000 ) return;
	save = now;
	for ( size_t i=0; i<Clans.size(); i++ ) if ( Clans[i]->dirty ) ClanSave( Clans[i] );
}

// ---- the window ----
static int Score( const sCHAMA_WHO *w )
{
	int s = 0;
	for ( int g=0; g<CHAMA_GOALS; g++ ) if ( Cfg.quota[g]>0 ) s += w->got[g]*100/Cfg.quota[g];
	return s;
}

static void SendWeek( rsPLAYINFO *p )
{
	char msg[240], name[70]; sCHAMA_ME *me = Get( p ); sCHAMA_CLAN *k = ClanOf( p ); int next = 0, tenths;
	if ( !me ) return;
	if ( !Cfg.on ) { SendQuickMessage2( p , (char *)"#PTDAILY|CHA|Z|0" ); return; }
	if ( k ) {
		sCHAMA_WHO *w = Who( k , p->smCharInfo.szName );
		wsprintf( msg , "#PTDAILY|CHA|S|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , k->clan , (int)( Chama_WeekStart( k->week+1 )-Now() ) , People( k ) , Cfg.people ,
			Chama_Bits( k->met ) , Cfg.need , k->lit , k->weeks , k->lastLit>=k->week-1 ? k->row : 0 , Cfg.lemb );
		SendQuickMessage2( p , msg );
		for ( int g=0; g<CHAMA_GOALS; g++ ) if ( Cfg.quota[g]>0 ) {
			wsprintf( msg , "#PTDAILY|CHA|G|%d;%d;%d;%d;%d" , g , k->got[g] , Chama_Target( Cfg , g , k->members ) , w ? w->got[g] : 0 , Cfg.quota[g] );
			SendQuickMessage2( p , msg );
		}
		std::vector<char> told( k->who.size() , 0 );
		for ( int n=0; n<5; n++ ) {
			int best = -1;
			for ( size_t i=0; i<k->who.size(); i++ ) if ( !told[i] && ( best<0 || Score( &k->who[i] )>Score( &k->who[best] ) ) ) best = (int)i;
			if ( best<0 ) break;
			told[best] = 1;
			Conversa_Utf8( k->who[best].name , name , sizeof(name) );
			wsprintf( msg , "#PTDAILY|CHA|T|%s;%d" , name , Score( &k->who[best] ) );
			SendQuickMessage2( p , msg );
		}
	}
	tenths = Forca_ClanWeeks( me->weeks , &next );
	wsprintf( msg , "#PTDAILY|CHA|P|%d;%d;%d;%d" , me->weeks , tenths , next , me->last==Chama_Week( Now() ) );
	SendQuickMessage2( p , msg );
	SendQuickMessage2( p , (char *)"#PTDAILY|CHA|Z|1" );
}

static void SendLine( rsPLAYINFO *p , sCHAMA_CLAN *k , sCHAMA_LINE *l )
{
	char msg[260], a[90], b[180];
	Conversa_Utf8( l->a , a , sizeof(a) );
	Conversa_Utf8( l->b , b , sizeof(b) );
	b[110] = 0;
	sprintf( msg , "#PTDAILY|CHA|L|%d;%.0f;%c;%s;%s;%d" , l->num , (double)l->at , l->kind , a , b , l->num==k->star ? 1 : 0 );
	SendQuickMessage2( p , msg );
}

static void SendBook( rsPLAYINFO *p , int before )		// 0: from the newest
{
	sCHAMA_CLAN *k = ClanOf( p ); int n = 0, more = 0, rank = 0; char msg[60];
	if ( !k ) return;
	rsClan_OfChar( p->smCharInfo.szName , &rank );
	if ( !before ) for ( size_t i=0; i<k->book.size(); i++ ) if ( k->book[i].num==k->star ) SendLine( p , k , &k->book[i] );
	for ( size_t i=k->book.size(); i>0; i-- ) {
		sCHAMA_LINE *l = &k->book[i-1];
		if ( before && l->num>=before ) continue;
		if ( n==BOOK_PAGE ) { more = 1; break; }
		SendLine( p , k , l );
		n++;
	}
	wsprintf( msg , "#PTDAILY|CHA|E|%d;%d" , more , rank>0 ? 1 : 0 );
	SendQuickMessage2( p , msg );
}

int Chama_ChatCommand( rsPLAYINFO *p , char *s )
{
	int rank = 0; sCHAMA_CLAN *k;
	if ( !lstrcmpi( s , "/diarias_dados" ) ) { Config(); SendQuickMessage2( p , (char *)( Cfg.on ? "#PTDAILY|CHA|O|1" : "#PTDAILY|CHA|O|0" ) ); return FALSE; }		// the others answer it too
	if ( !lstrcmpi( s , "/chama_dados" ) ) { Config(); if ( Ready( p ) ) SendWeek( p ); return TRUE; }
	if ( !_strnicmp( s , "/livro_cla" , 10 ) && ( !s[10] || s[10]==' ' ) ) { if ( Ready( p ) ) SendBook( p , atoi( s+10 ) ); return TRUE; }
	if ( _strnicmp( s , "/livro_destaque " , 16 ) ) return FALSE;
	if ( !Ready( p ) || ( k = ClanOf( p ) )==NULL ) return TRUE;
	rsClan_OfChar( p->smCharInfo.szName , &rank );
	if ( rank<1 ) return TRUE;			// the leaders and the vices choose
	int num = atoi( s+16 );
	for ( size_t i=0; i<k->book.size(); i++ ) if ( k->book[i].num==num ) { k->star = k->star==num ? 0 : num; ClanSave( k ); break; }
	SendBook( p , 0 );
	return TRUE;
}
