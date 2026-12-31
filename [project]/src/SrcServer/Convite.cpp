// Convite.cpp - the prize for inviting friends (/convidar on the site). See convite.md. Server side only.
//
// The site knows who invited whom; the game knows who really played. They meet through tools/contas/contas.py:
//   DataServer\contas\convites.txt		"friend inviter", one invite per line, those that do not count yet; from the site
//   DataServer\contas\nivel30\<id>.txt	this friend counts now: the site marks it and takes the line out of the list
//
// A friend is done at the level and with the days of Convites.txt. Everything is by ACCOUNT, so other characters give
// nothing more. While half or more of the friend's days come from an address where the inviter also plays, nobody wins.
//
//   DataServer\Convites\<nn>\<account>.txt	(only accounts that take part)
//       dia 20261225 9f3c...		a day with CONV_MINUTES of play, and a hash of the address (one line per address)
//       feito 1					as a friend: counted, and got his prize
//       amigo fulano				as an inviter: a friend that counted
//       cada 3						friends already paid with the "cada" prizes
//       pago 5						the last level of invites already paid
//   DataServer\Convites\registro.txt		every friend done and every prize
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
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
#include "Seguranca.h"
#include "Guarda.h"
#include "Titulo.h"

#define CONV_MINUTES	10			// of play, without leaving, for a day to count
#define CONV_PAIRS		5000		// invites waiting
#define CONV_DAYS		60			// day lines kept for each account, the newest
#define CONV_FRIENDS	200			// friends that count for one inviter
#define CONV_PRIZES		32
#define CONV_ID			20			// an ID of the site has at most 16 letters

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int Loja_AddGems( const char *szID , int amount );		// Loja.cpp
void Titulo_Refresh( rsPLAYINFO *p );					// Titulo.cpp
int Pets_Gift( rsPLAYINFO *p , int n );					// Pets.cpp

// ---- Convites.txt ------------------------------------------------------------------------------
#define FOR_FRIEND	-1				// "amigo": the friend's own prize
#define FOR_EACH	0				// "cada": the inviter's, for each friend; 1 and up: when he has that many friends
struct sCONV_PRIZE { int who; int gems; int pet; char code[16]; char title[40]; };
static sCONV_PRIZE Prize[CONV_PRIZES];
static int PrizeCount = 0, NeedLevel = 30, NeedDays = 5;

static void LoadPrizes()
{
	static DWORD dwLoaded = 0;
	char line[160], who[16], what[24], rest[40]; FILE *fp;
	if ( dwLoaded && GetTickCount()-dwLoaded<300000 ) return;
	dwLoaded = GetTickCount()|1;
	PrizeCount = 0; NeedLevel = 30; NeedDays = 5;
	fp = fopen( "Convites.txt" , "r" );
	if ( !fp ) return;				// without the file nobody wins anything, and nobody is marked as done
	while ( fgets( line , sizeof(line) , fp ) ) {
		rest[0] = 0;
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%15s %23s %39[^\r\n]" , who , what , rest )<2 ) continue;
		if ( !lstrcmpi( who , "nivel" ) ) { if ( atoi( what )>0 ) NeedLevel = atoi( what ); continue; }
		if ( !lstrcmpi( who , "dias" ) ) { if ( atoi( what )>0 ) NeedDays = atoi( what ); continue; }
		if ( PrizeCount>=CONV_PRIZES ) continue;
		sCONV_PRIZE *z = &Prize[PrizeCount];
		ZeroMemory( z , sizeof(*z) );
		if ( !lstrcmpi( who , "amigo" ) ) z->who = FOR_FRIEND;
		else if ( !lstrcmpi( who , "cada" ) ) z->who = FOR_EACH;
		else if ( ( z->who = atoi( who ) )<1 ) continue;
		if ( !lstrcmpi( what , "gemas" ) ) { z->gems = atoi( rest ); if ( z->gems<1 || z->gems>10000 ) continue; }
		else if ( !lstrcmpi( what , "pet" ) ) { if ( ( z->pet = atoi( rest ) )<1 ) continue; }
		else if ( !lstrcmpi( what , "titulo" ) ) { if ( z->who<1 || !rest[0] ) continue; lstrcpy( z->title , rest ); }
		else if ( lstrlen( what )<(int)sizeof(z->code) ) lstrcpy( z->code , what );
		else continue;
		PrizeCount++;
	}
	fclose( fp );
}

// ---- the invites that wait ---------------------------------------------------------------------
struct sCONV_PAIR { char friendId[CONV_ID]; char byId[CONV_ID]; };
static sCONV_PAIR Pair[CONV_PAIRS];
static int PairCount = 0;

static void LoadPairs()
{
	char line[80]; FILE *fp = fopen( "DataServer\\contas\\convites.txt" , "r" );
	if ( !fp ) return;				// being replaced just now, or never came: what is known stays
	PairCount = 0;
	while ( PairCount<CONV_PAIRS && fgets( line , sizeof(line) , fp ) )
		if ( sscanf( line , "%19s %19s" , Pair[PairCount].friendId , Pair[PairCount].byId )==2 ) PairCount++;
	fclose( fp );
}

// ---- an account's file -------------------------------------------------------------------------
struct sCONV_DAY { int date; unsigned int ip[2]; };
struct sCONV_REC {
	int found, days, done, friends, each, paid;
	sCONV_DAY day[CONV_DAYS];
	char mate[CONV_FRIENDS][CONV_ID];
};

// The ID as the site writes it, in small letters: the player may type it in capitals. FALSE: not an ID of the site
static int SiteId( const char *szID , char *szOut )
{
	int n = 0;
	for ( ; szID[n]; n++ ) {
		if ( n>=CONV_ID-1 || !isalnum( (unsigned char)szID[n] ) ) return FALSE;
		szOut[n] = (char)tolower( (unsigned char)szID[n] );
	}
	szOut[n] = 0;
	return n>0;
}

static int RecFile( const char *szID , char *szFile )
{
	char id[CONV_ID]; unsigned h = 0;
	if ( !SiteId( szID , id ) ) return FALSE;
	for ( const char *q=id; *q; q++ ) h = h*31 + (unsigned char)*q;
	CreateDirectory( "DataServer\\Convites" , NULL );
	wsprintf( szFile , "DataServer\\Convites\\%02d" , (int)( h%100 ) );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Convites\\%02d\\%s.txt" , (int)( h%100 ) , id );
	return TRUE;
}

// FALSE: the file is there and could not be read (so it must not be written over)
static int RecLoad( const char *szID , sCONV_REC *r )
{
	char szFile[128], line[80], k[12], v[24]; FILE *fp; unsigned int a, b;
	ZeroMemory( r , sizeof(*r) );
	if ( !RecFile( szID , szFile ) ) return FALSE;
	fp = fopen( szFile , "r" );
	if ( !fp ) return GetFileAttributes( szFile )==0xFFFFFFFF;
	r->found = TRUE;
	while ( fgets( line , sizeof(line) , fp ) ) {
		a = b = 0;
		if ( sscanf( line , "%11s %23s %8x%8x" , k , v , &a , &b )<2 ) continue;
		if ( !strcmp( k , "dia" ) && r->days<CONV_DAYS ) {
			r->day[r->days].date = atoi( v ); r->day[r->days].ip[0] = a; r->day[r->days].ip[1] = b; r->days++;
		}
		else if ( !strcmp( k , "amigo" ) && r->friends<CONV_FRIENDS ) lstrcpyn( r->mate[r->friends++] , v , CONV_ID );
		else if ( !strcmp( k , "feito" ) ) r->done = atoi( v );
		else if ( !strcmp( k , "cada" ) ) r->each = atoi( v );
		else if ( !strcmp( k , "pago" ) ) r->paid = atoi( v );
	}
	int ok = !ferror( fp );
	fclose( fp );
	return ok;
}

static int RecSave( const char *szID , const sCONV_REC *r )
{
	char szFile[128]; FILE *fp; int i;
	if ( !RecFile( szID , szFile ) ) return FALSE;
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	for ( i=0; i<r->days; i++ ) fprintf( fp , "dia %d %08x%08x\n" , r->day[i].date , r->day[i].ip[0] , r->day[i].ip[1] );
	for ( i=0; i<r->friends; i++ ) fprintf( fp , "amigo %s\n" , r->mate[i] );
	fprintf( fp , "feito %d\ncada %d\npago %d\n" , r->done , r->each , r->paid );
	return Guarda_Fechar( fp , szFile );
}

static void Log( const char *szWhat )
{
	SYSTEMTIME st; FILE *fp;
	CreateDirectory( "DataServer\\Convites" , NULL );
	fp = fopen( "DataServer\\Convites\\registro.txt" , "a" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%04d-%02d-%02d %02d:%02d %s\n" , st.wYear , st.wMonth , st.wDay , st.wHour , st.wMinute , szWhat );
	fclose( fp );
}

// ---- the days ----------------------------------------------------------------------------------
static void AddressOf( rsPLAYINFO *p , unsigned int *ip )
{
	const char *s = Seg_Ip( p );
	ip[0] = 2166136261u; ip[1] = 5381u;
	if ( !lstrcmp( s , "local" ) || s[0]=='?' ) { ip[0] = ip[1] = 0; return; }		// not known: equal to nobody
	for ( ; *s; s++ ) { ip[0] = ( ip[0]^(unsigned char)*s )*16777619u; ip[1] = ip[1]*33u + (unsigned char)*s; }
}

static int PlayedFrom( const sCONV_REC *r , const unsigned int *ip )
{
	if ( !ip[0] && !ip[1] ) return FALSE;
	for ( int i=0; i<r->days; i++ ) if ( r->day[i].ip[0]==ip[0] && r->day[i].ip[1]==ip[1] ) return TRUE;
	return FALSE;
}

// TRUE when there is something new to save
static int AddDay( sCONV_REC *r , int date , const unsigned int *ip )
{
	for ( int i=0; i<r->days; i++ )
		if ( r->day[i].date==date && r->day[i].ip[0]==ip[0] && r->day[i].ip[1]==ip[1] ) return FALSE;
	if ( r->days==CONV_DAYS ) { memmove( r->day , r->day+1 , sizeof(sCONV_DAY)*( CONV_DAYS-1 ) ); r->days--; }
	r->day[r->days].date = date; r->day[r->days].ip[0] = ip[0]; r->day[r->days].ip[1] = ip[1]; r->days++;
	return TRUE;
}

// How many different days; with an inviter, only those from an address of his
static int CountDays( const sCONV_REC *r , const sCONV_REC *by )
{
	int n = 0, last = 0;
	for ( int i=0; i<r->days; i++ ) {		// the lines of one day are together
		if ( r->day[i].date==last || ( by && !PlayedFrom( by , r->day[i].ip ) ) ) continue;
		last = r->day[i].date; n++;
	}
	return n;
}

// ---- prizes ------------------------------------------------------------------------------------
static void Give( rsPLAYINFO *p , int who )
{
	char msg[160]; int items = 0;
	for ( int i=0; i<PrizeCount; i++ ) {
		sCONV_PRIZE *z = &Prize[i];
		if ( z->who!=who ) continue;
		if ( z->gems ) {
			Loja_AddGems( p->szID , z->gems );
			wsprintf( msg , "> Convite: +%d gemas. Ja estao no seu saldo!" , z->gems );
			SendQuickMessage2( p , msg );
		}
		if ( z->code[0] && Premio_Dar( p , z->code , "Convite de amigos" ) ) items++;
		if ( z->title[0] ) {
			wsprintf( msg , "> Convite: voce ganhou o titulo %s! Escolha em Meus titulos." , z->title );
			SendQuickMessage2( p , msg );
		}
		if ( z->pet && !Pets_Gift( p , z->pet ) ) {
			wsprintf( msg , "%s NAO recebeu o pet %d (ja com 5 estrelas, ou nao gravou)" , p->szID , z->pet );
			Log( msg );
			continue;
		}
		wsprintf( msg , "%s (%s) recebeu (%d) %s%s gemas %d pet %d" , p->szID , p->smCharInfo.szName , who , z->code , z->title , z->gems , z->pet );
		Log( msg );
	}
	if ( items ) SendQuickMessage2( p , (char *)"> Convite: o premio esta no Distribuidor de Itens." );
}

struct sCONV_SLOT { char id[CONV_ID]; int minutes, date, friends; };
static sCONV_SLOT Slot[CONNECTMAX];

// The titles of the levels of invites he has reached (Titulo.cpp)
int Convite_Titles( rsPLAYINFO *p , char out[][48] , int max )
{
	int i = (int)( p-rsPlayInfo ), n = 0;
	if ( i<0 || i>=CONNECTMAX || lstrcmpi( Slot[i].id , p->szID ) ) return 0;
	for ( int k=0; k<PrizeCount && n<max; k++ )
		if ( Prize[k].title[0] && Prize[k].who<=Slot[i].friends ) lstrcpy( out[n++] , Prize[k].title );
	return n;
}

int Convite_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )		// Titulo.cpp
{
	int i = (int)( p-rsPlayInfo ), n = 0;
	if ( i<0 || i>=CONNECTMAX || lstrcmpi( Slot[i].id , p->szID ) ) return 0;
	for ( int k=0; k<PrizeCount && n<max; k++ ) if ( Prize[k].title[0] && Prize[k].who>Slot[i].friends ) {
		sTITLE_LEFT *t = &out[n++];
		lstrcpy( t->text , Prize[k].title ); t->src = TIT_CONVITE; t->tier = TIT_COMUM; t->have = Slot[i].friends>0 ? Slot[i].friends : 0; t->need = Prize[k].who;
	}
	return n;
}

// The friend has the level and the days. The inviter's file first: said twice, the friend is still there only once.
static int FriendDone( rsPLAYINFO *p , sCONV_REC *r , const char *szBy )
{
	static sCONV_REC by;
	char msg[120]; int i;
	if ( !RecLoad( szBy , &by ) ) return FALSE;
	if ( CountDays( r , &by )*2>=CountDays( r , NULL ) ) return TRUE;		// the same address: not yet
	for ( i=0; i<by.friends; i++ ) if ( !lstrcmpi( by.mate[i] , p->szID ) ) break;
	if ( i==by.friends && i<CONV_FRIENDS ) {
		lstrcpyn( by.mate[by.friends++] , p->szID , CONV_ID );
		if ( !RecSave( szBy , &by ) ) return FALSE;
	}
	r->done = 1;
	if ( !RecSave( p->szID , r ) ) { r->done = 0; return FALSE; }
	wsprintf( msg , "%s chegou, convite de %s" , p->szID , szBy );
	Log( msg );
	Give( p , FOR_FRIEND );
	return TRUE;
}

static void TellSite( const char *szID )
{
	char szFile[100], id[CONV_ID]; FILE *fp;
	if ( !SiteId( szID , id ) ) return;
	wsprintf( szFile , "DataServer\\contas\\nivel30\\%s.txt" , id );
	fp = fopen( szFile , "w" );			// no folder: contas.py is not there yet, and it is tried again
	if ( fp ) fclose( fp );
}

static void Minute( rsPLAYINFO *p , sCONV_SLOT *s , int date )
{
	static sCONV_REC r;
	unsigned int ip[2]; const char *szBy = NULL; int inviter = FALSE, i;
	for ( i=0; i<PairCount; i++ ) {
		if ( !lstrcmpi( Pair[i].friendId , p->szID ) ) szBy = Pair[i].byId;
		if ( !lstrcmpi( Pair[i].byId , p->szID ) ) inviter = TRUE;
	}
	if ( !RecLoad( p->szID , &r ) || ( !szBy && !inviter && !r.found ) ) return;
	if ( s->date!=date ) { s->date = date; s->minutes = 0; }
	if ( ++s->minutes>=CONV_MINUTES ) {
		AddressOf( p , ip );
		if ( AddDay( &r , date , ip ) && !RecSave( p->szID , &r ) ) return;
	}
	if ( szBy && !r.done && (int)p->smCharInfo.Level>=NeedLevel && CountDays( &r , NULL )>=NeedDays && !FriendDone( p , &r , szBy ) ) return;
	if ( szBy && r.done ) TellSite( p->szID );

	// as an inviter: marked as paid before the prize, so a server that falls in between never pays twice
	while ( r.each<r.friends ) {
		char msg[120];
		r.each++;
		if ( !RecSave( p->szID , &r ) ) return;
		wsprintf( msg , "> Convite: seu amigo %s chegou ao nivel %d!" , r.mate[r.each-1] , NeedLevel );
		SendQuickMessage2( p , msg );
		Give( p , FOR_EACH );
	}
	int won = s->friends<0 ? FALSE : r.friends>s->friends;
	s->friends = r.friends;
	for ( ;; ) {
		int next = 0;
		for ( i=0; i<PrizeCount; i++ )
			if ( Prize[i].who>r.paid && Prize[i].who<=r.friends && ( !next || Prize[i].who<next ) ) next = Prize[i].who;
		if ( !next ) break;
		r.paid = next;
		if ( !RecSave( p->szID , &r ) ) return;
		Give( p , next );
		won = TRUE;
	}
	if ( won ) Titulo_Refresh( p );
}

// WM_TIMER, OnSever.cpp: works once a minute
void Convite_Tick()
{
	static const char *volatile szMark = "CONVITE-1";		// lets the update script check that this server.exe has it
	static DWORD dwLast = 0;
	SYSTEMTIME st;
	(void)szMark;
	if ( dwLast && GetTickCount()-dwLast<60000 ) return;
	dwLast = GetTickCount()|1;
	LoadPrizes();
	if ( !PrizeCount ) return;
	LoadPairs();
	GetLocalTime( &st );
	int date = st.wYear*10000+st.wMonth*100+st.wDay;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i]; sCONV_SLOT *s = &Slot[i];
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->szID[0] || !p->smCharInfo.szName[0] || lstrlen( p->szID )>=CONV_ID ) { s->id[0] = 0; continue; }
		if ( lstrcmpi( s->id , p->szID ) ) { ZeroMemory( s , sizeof(*s) ); lstrcpy( s->id , p->szID ); s->friends = -1; }
		Minute( p , s , date );
	}
}
