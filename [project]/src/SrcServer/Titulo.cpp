// Titulo.cpp - the title shown under a character's name (small, in gold), seen by everyone on the map.
// See titulo.md. Titles come from the Jornada (chapter concluded / mastered), the Torneio (champion),
// the marriage (Casamento.cpp) and the secrets (Segredos.cpp), among others.
// The player picks which one to show in the page's "Meus titulos" window; the choice is a small file
// DataServer\Titulo\<hash>\<character>.txt: empty/absent = the newest earned title, "-" = none, otherwise the title.
//
// The game page asks with /diarias_dados and picks with "/titulo_usar N" (0 = automatic, -1 = none, 1.. = the list):
//   #PTDAILY|U|S|chosen|count        chosen: 0 automatic, -1 none, 1.. the list place
//   #PTDAILY|U|T|n|text              the n-th earned title
// The game itself (AutoHunt.cpp, PT_WEB) asks /titulos_mapa every few seconds and on a new map; the answer is
//   #PTTITLE|-|                      start (forget the old list)
//   #PTTITLE|character|title         one per titled player on the same map (netplay.cpp keeps them, playmain.cpp draws)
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
#include "Elos.h"
#include "Guarda.h"

#define TIT_MAX		60
#define TIT_CACHE	512

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *FindUserFromName( char *szName );
int Jornada_EarnedTitles( rsPLAYINFO *lpPlayInfo , char out[][48] , int max );		// Jornada.cpp
int Divino_Titles( rsPLAYINFO *p , char out[][48] , int max );						// Divino.cpp
void Ordem_Title( rsPLAYINFO *p , char *out , int size );		// Ordem.cpp
void Masmorras_Title( rsPLAYINFO *p , char *out , int size );		// Masmorras.cpp
void Casamento_Title( rsPLAYINFO *p , char *out , int size );		// Casamento.cpp
int Segredos_Titles( rsPLAYINFO *p , char out[][48] , int max );	// Segredos.cpp
void Torneio_ChampionTitle( rsPLAYINFO *p , char *out , int size );					// Torneio.cpp
void Pvp_Title( rsPLAYINFO *p , char *out , int size );		// Pvp.cpp
int Pvp_Wanted( rsPLAYINFO *p );
int Convite_Titles( rsPLAYINFO *p , char out[][48] , int max );	// Convite.cpp
int Torre_Titles( rsPLAYINFO *p , char out[][48] , int max );		// Torre.cpp

struct sTIT_CACHE { char name[32]; char text[48]; DWORD dwTime; };
static sTIT_CACHE Cache[TIT_CACHE];
static int CacheNext = 0;

static int Earned( rsPLAYINFO *p , char list[][48] )
{
	int n = 0;
	Casamento_Title( p , list[0] , 48 );		// first, so a newer conquest still wins in "automatic"
	if ( list[0][0] ) n = 1;
	n += Convite_Titles( p , list+n , 6 );
	n += Elos_Titles( p , list+n , 5 );
	n += Segredos_Titles( p , list+n , 12 );
	n += Jornada_EarnedTitles( p , list+n , TIT_MAX-1-n );
	char champ[48];
	Torneio_ChampionTitle( p , champ , sizeof(champ) );
	char ord[48];
	Ordem_Title( p , ord , sizeof(ord) );
	if ( ord[0] && n<TIT_MAX ) lstrcpy( list[n++] , ord );
	char dung[48];
	Masmorras_Title( p , dung , sizeof(dung) );
	if ( dung[0] && n<TIT_MAX ) lstrcpy( list[n++] , dung );
	char pvp[48];
	Pvp_Title( p , pvp , sizeof(pvp) );
	if ( pvp[0] && n<TIT_MAX ) lstrcpy( list[n++] , pvp );
	n += Divino_Titles( p , list+n , TIT_MAX-1-n );
	n += Torre_Titles( p , list+n , TIT_MAX-1-n );
	if ( champ[0] && n<TIT_MAX ) lstrcpy( list[n++] , champ );		// the champion's title goes last: it is the newest
	return n;
}

static void ChoiceFile( rsPLAYINFO *p , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0; char *q;
	for ( q=p->smCharInfo.szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Titulo" , NULL );
	wsprintf( szFile , "DataServer\\Titulo\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Titulo\\%02d\\%s.txt" , h%100 , name );
}

static void ChoiceLoad( rsPLAYINFO *p , char *choice )
{
	char szFile[128]; FILE *fp;
	choice[0] = 0;
	ChoiceFile( p , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return;
	if ( fgets( choice , 48 , fp ) ) for ( char *q=choice; *q; q++ ) if ( *q=='\r' || *q=='\n' ) *q = 0;
	fclose( fp );
}

static void ChoiceSave( rsPLAYINFO *p , const char *choice )
{
	char szFile[128]; FILE *fp;
	ChoiceFile( p , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	fprintf( fp , "%s\n" , choice );
	Guarda_Fechar( fp , szFile );
}

// the title to show now ("" = none)
static void Effective( rsPLAYINFO *p , char *out )
{
	char list[TIT_MAX][48], choice[48]; int n = Earned( p , list );
	out[0] = 0;
	ChoiceLoad( p , choice );
	if ( !lstrcmp( choice , "-" ) || !n ) return;
	if ( choice[0] ) for ( int i=0; i<n; i++ ) if ( !lstrcmpi( list[i] , choice ) ) { lstrcpy( out , choice ); return; }
	lstrcpy( out , list[n-1] );		// automatic (or a title no longer earned): the newest
}

static void CacheSet( rsPLAYINFO *p )
{
	char text[48]; int i;
	Effective( p , text );
	if ( Pvp_Wanted( p ) ) lstrcpy( text , "PROCURADO" );		// whatever title he chose
	for ( i=0; i<TIT_CACHE; i++ ) if ( !lstrcmpi( Cache[i].name , p->smCharInfo.szName ) ) break;
	if ( i==TIT_CACHE ) { i = CacheNext++ % TIT_CACHE; lstrcpyn( Cache[i].name , p->smCharInfo.szName , sizeof(Cache[i].name) ); }
	lstrcpy( Cache[i].text , text );
	Cache[i].dwTime = GetTickCount();
}

// Guarda.cpp: the character was deleted
void Titulo_Forget( const char *szName )
{
	for ( int i=0; i<TIT_CACHE; i++ ) if ( !lstrcmpi( Cache[i].name , szName ) ) ZeroMemory( &Cache[i] , sizeof(Cache[i]) );
}

static sTIT_CACHE *CacheGet( const char *name )
{
	for ( int i=0; i<TIT_CACHE; i++ ) if ( Cache[i].name[0] && !lstrcmpi( Cache[i].name , name ) ) return &Cache[i];
	return NULL;
}

static void SendState( rsPLAYINFO *p )
{
	char list[TIT_MAX][48], choice[48], msg[160]; int n = Earned( p , list ), chosen = 0;
	ChoiceLoad( p , choice );
	if ( !lstrcmp( choice , "-" ) ) chosen = -1;
	else if ( choice[0] ) for ( int i=0; i<n; i++ ) if ( !lstrcmpi( list[i] , choice ) ) chosen = i+1;
	wsprintf( msg , "#PTDAILY|U|S|%d|%d" , chosen , n );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<n; i++ ) {
		wsprintf( msg , "#PTDAILY|U|T|%d|%s" , i+1 , list[i] );
		SendQuickMessage2( p , msg );
	}
}

static void SendMapTitles( rsPLAYINFO *p )
{
	char msg[120]; int sent = 0;
	sTIT_CACHE *mine = CacheGet( p->smCharInfo.szName );
	if ( !mine || (GetTickCount()-mine->dwTime)>300000 ) CacheSet( p );
	SendQuickMessage2( p , "#PTTITLE|-|" );
	for ( int i=0; i<CONNECTMAX && sent<48; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( !o->lpsmSock || !o->TransInfoFlag || o->Position.Area!=p->Position.Area ) continue;
		sTIT_CACHE *c = CacheGet( o->smCharInfo.szName );
		if ( !c || !c->text[0] ) continue;
		wsprintf( msg , "#PTTITLE|%s|%s" , o->smCharInfo.szName , c->text );
		SendQuickMessage2( p , msg );
		sent++;
	}
}

// the wedding (Casamento.cpp) shows its title at once; Refresh: a title came or went
void Titulo_Refresh( rsPLAYINFO *p ) { CacheSet( p ); SendState( p ); SendMapTitles( p ); }
void Titulo_Choose( rsPLAYINFO *p , const char *szTitle ) { ChoiceSave( p , szTitle ); Titulo_Refresh( p ); }

int Titulo_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/titulos_mapa" )==0 ) { SendMapTitles( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { CacheSet( p ); SendState( p ); return FALSE; }
	if ( !strncmp( szChatCommand , "/titulo_usar " , 13 ) ) {
		char list[TIT_MAX][48]; int n = Earned( p , list ), v = atoi( szChatCommand+13 );
		if ( v==0 ) ChoiceSave( p , "" );
		else if ( v==-1 ) ChoiceSave( p , "-" );
		else if ( v>=1 && v<=n ) ChoiceSave( p , list[v-1] );
		else return TRUE;
		CacheSet( p );
		SendState( p );
		SendMapTitles( p );
		if ( v>=1 ) Cartas_On( p , "titulo" , 0 );
		return TRUE;
	}
	return FALSE;
}
