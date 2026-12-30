// Titulo.cpp - the title shown under a character's name (small, in the colour of how rare it is), seen by everyone on the map.
// See titulo.md. Titles come from the Jornada (chapter concluded / mastered), the Torneio (champion),
// the marriage (Casamento.cpp) and the secrets (Segredos.cpp), among others.
// The player picks which one to show in the page's "Meus titulos" window. The character's book is a small file
// DataServer\Titulo\<hash>\<character>.txt:
//   line 1            the choice: empty = the newest earned title, "-" = none, otherwise the title
//   V 1               the titles below are complete (without it, what he has now was won before the book existed: no notice)
//   T yyyymmdd title  every title he ever had, in the order he won them (day 0: before the book)
//
// The game page asks with /diarias_dados and picks with "/titulo_usar N" (0 = automatic, -1 = none, 1.. = the list,
// 999 = the whole book, with what is missing; a server from before the book answers 999 with nothing):
//   #PTDAILY|U|S|chosen|count                      chosen: 0 automatic, -1 none, 1.. the list place
//   #PTDAILY|U|T|n|text                            the n-th earned title (UTF-8, as every text for the page)
//   #PTDAILY|U|I|n;source;tier;day;param;auto      more about it; auto 1: the one "automatic" shows
//   #PTDAILY|U|F|source;tier;have;need;param;text;what     a title still missing (999 only)
//   #PTDAILY|U|Z                                   end (999 only)
//   #PTDAILY|U|N|source;tier;n;text                he has just won it
// The game itself (AutoHunt.cpp, PT_WEB) asks /titulos_mapa every few seconds and on a new map; the answer is
//   #PTTITLE|-|                      start (forget the old list)
//   #PTTITLE|character|title         one per titled player on the same map (netplay.cpp keeps them, playmain.cpp draws)
//   #PTTITLE|:tier|character         the colour of it. No name has ":", so a game from before the colours draws nothing for it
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
#include "Titulo.h"

#define TIT_MAX		60
#define TIT_CACHE	512
#define TIT_BOOK	120
#define TIT_ALL		999			// "/titulo_usar 999": the whole book
#define TIT_FRESH	120000		// ms a title found stays good: a new one without a Titulo_Refresh is seen by then

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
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
void Conversa_Utf8( const char *in , char *out , int size );		// Conversa.cpp

struct sTIT_CACHE { char name[32]; char text[48]; int tier; DWORD dwTime; };
static sTIT_CACHE Cache[TIT_CACHE];
static int CacheNext = 0;

struct sTIT { char text[48]; int src, tier, param, day; };
struct sTIT_LINE { int day; char text[48]; };
struct sTIT_BOOK { char choice[48]; int complete, count; sTIT_LINE line[TIT_BOOK]; };

// ---- how a title is written --------------------------------------------------------------------
// The modules and the files keep the titles in plain letters. For the eye the accents come back, word by word, in cp1252
// (the game's names are drawn in it; the page gets it as UTF-8). Octal: this source is compiled as Korean.
static void Accents( const char *in , char *out , int size )
{
	static const char *word[][2] = {
		{ "Guardiao" , "Guardi\343o" } , { "Mare" , "Mar\351" } , { "Memoria" , "Mem\363ria" } , { "Naufrago" , "N\341ufrago" } ,
		{ "Nevoa" , "N\351voa" } , { "Silencio" , "Sil\352ncio" } , { "Ultima" , "\332ltima" } , { "Ultimo" , "\332ltimo" } ,
		{ "Campeao" , "Campe\343o" } , { "Heroi" , "Her\363i" } , { "Mecanico" , "Mec\342nico" } , { "Xama" , "Xam\343" } ,
		{ "Sabio" , "S\341bio" } , { "Santuario" , "Santu\341rio" } , { "Caidos" , "Ca\355dos" } , { "Dragao" , "Drag\343o" } ,
		{ "Coracao" , "Cora\347\343o" } , { "Escuridao" , "Escurid\343o" } , { "Cacador" , "Ca\347ador" } , { "Cacadora" , "Ca\347adora" } ,
		{ "Misterio" , "Mist\351rio" } , { "Misterios" , "Mist\351rios" } , { "Historia" , "Hist\363ria" } , { "Historias" , "Hist\363rias" } ,
		{ "Lampiao" , "Lampi\343o" } , { "Reliquia" , "Rel\355quia" } , { "Reliquias" , "Rel\355quias" } , { "Lencol" , "Len\347ol" } };
	int n = 0;
	while ( *in && n<size-1 ) {
		int len = 0;
		while ( isalnum( (unsigned char)in[len] ) ) len++;
		if ( !len ) { out[n++] = *in++; continue; }
		const char *put = in; int plen = len, digits = 0;
		for ( int i=0; i<(int)( sizeof(word)/sizeof(word[0]) ); i++ )
			if ( lstrlen( word[i][0] )==len && !strncmp( word[i][0] , in , len ) ) { put = word[i][1]; plen = lstrlen( put ); break; }
		while ( digits<len && isdigit( (unsigned char)in[digits] ) ) digits++;
		for ( int i=0; i<plen && n<size-1; i++ ) out[n++] = put[i];
		if ( digits && digits==len-1 && in[digits]=='o' ) out[n-1] = '\272';		// "3o Andar"
		in += len;
	}
	out[n] = 0;
}

static void Written( const char *title , int src , char *out , int size )		// cp1252; a name inside stays as it is
{
	if ( src==TIT_CASAMENTO ) lstrcpyn( out , title , size ); else Accents( title , out , size );
}
static void ForPage( const char *title , int src , char *out , int size )
{
	char t[48];
	Written( title , src , t , sizeof(t) );
	Conversa_Utf8( t , out , size );
}

// ---- what he has -------------------------------------------------------------------------------
static int TierOf( int src , const char *t )
{
	switch ( src ) {
	case TIT_ELOS: return !lstrcmpi( t , "Elo Eterno" ) || !lstrcmpi( t , "Primeiro Elo" ) ? TIT_EPICO : !lstrcmpi( t , "Mestre dos Elos" ) ? TIT_RARO : TIT_COMUM;
	case TIT_ORDEM:
		if ( !strncmp( t , "Lenda" , 5 ) || !strncmp( t , "Eterno" , 6 ) ) return TIT_LENDARIO;
		if ( !strncmp( t , "Cronista" , 8 ) || !strncmp( t , "Sabio" , 5 ) ) return TIT_EPICO;
		return !strncmp( t , "Mestre" , 6 ) || !strncmp( t , "Arauto" , 6 ) ? TIT_RARO : TIT_COMUM;
	case TIT_SEGREDO: return TIT_RARO;
	case TIT_MASMORRA: case TIT_PVP: return TIT_EPICO;
	case TIT_DIVINO: return !lstrcmpi( t , "Escolhido dos Deuses" ) ? TIT_LENDARIO : TIT_EPICO;
	case TIT_TORRE: return !strncmp( t , "Conquistador" , 12 ) ? TIT_LENDARIO : TIT_EPICO;
	case TIT_TORNEIO: return TIT_LENDARIO;
	}
	return TIT_COMUM;
}

static int Earned( rsPLAYINFO *p , sTIT *list )
{
	static char in[TIT_MAX][48];
	int n = 0;
	#define TAKE( from , got ) { int g = got; for ( int i=0; i<g && n<TIT_MAX; i++ ) if ( in[i][0] ) { \
		sTIT *t = &list[n++]; ZeroMemory( t , sizeof(*t) ); lstrcpyn( t->text , in[i] , sizeof(t->text) ); t->src = from; t->tier = TierOf( from , t->text ); } }
	#define TAKE_ONE( from , call ) { in[0][0] = 0; call( p , in[0] , 48 ); TAKE( from , 1 ) }
	TAKE_ONE( TIT_CASAMENTO , Casamento_Title )
	TAKE( TIT_CONVITE , Convite_Titles( p , in , 6 ) )
	TAKE( TIT_ELOS , Elos_Titles( p , in , 5 ) )
	TAKE( TIT_SEGREDO , Segredos_Titles( p , in , 12 ) )
	int at = n;
	TAKE( TIT_JORNADA , Jornada_EarnedTitles( p , in , 32 ) )
	for ( ; at<n; at++ ) { int gold = 0, chapter = Jornada_TitleChapter( list[at].text , &gold , &list[at].tier ); list[at].param = chapter*2+gold; }
	TAKE_ONE( TIT_ORDEM , Ordem_Title )
	TAKE_ONE( TIT_MASMORRA , Masmorras_Title )
	TAKE_ONE( TIT_PVP , Pvp_Title )
	TAKE( TIT_DIVINO , Divino_Titles( p , in , 4 ) )
	TAKE( TIT_TORRE , Torre_Titles( p , in , 4 ) )
	TAKE_ONE( TIT_TORNEIO , Torneio_ChampionTitle )
	#undef TAKE_ONE
	#undef TAKE
	return n;
}

// ---- the book ----------------------------------------------------------------------------------
static void BookFile( rsPLAYINFO *p , char *szFile )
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

static void BookLoad( rsPLAYINFO *p , sTIT_BOOK *b )
{
	char szFile[128], line[96]; FILE *fp;
	ZeroMemory( b , sizeof(*b) );
	BookFile( p , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return;
	for ( int first=1; fgets( line , sizeof(line) , fp ); first=0 ) {
		line[strcspn( line , "\r\n" )] = 0;
		if ( first ) { lstrcpyn( b->choice , line , sizeof(b->choice) ); continue; }
		if ( line[0]=='V' ) b->complete = 1;
		sTIT_LINE *t = &b->line[b->count];
		if ( line[0]=='T' && b->count<TIT_BOOK && sscanf( line+1 , "%d %47[^\r\n]" , &t->day , t->text )==2 ) b->count++;
	}
	fclose( fp );
}

static int BookSave( rsPLAYINFO *p , sTIT_BOOK *b )
{
	char szFile[128]; FILE *fp;
	BookFile( p , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "%s\n" , b->choice );
	if ( b->complete ) fprintf( fp , "V 1\n" );
	for ( int i=0; i<b->count; i++ ) fprintf( fp , "T %d %s\n" , b->line[i].day , b->line[i].text );
	return Guarda_Fechar( fp , szFile );
}

static int BookPlace( sTIT_BOOK *b , const char *title )
{
	for ( int i=0; i<b->count; i++ ) if ( !lstrcmpi( b->line[i].text , title ) ) return i;
	return -1;
}

static int Today()
{
	time_t now = time( NULL ); struct tm *t = localtime( &now );
	return ( t->tm_year+1900 )*10000+( t->tm_mon+1 )*100+t->tm_mday;
}

// Everything about his titles now: the list, the book (a title not in it yet goes in, and he is told) and the one that
// shows (its place in the list, -1: none).
static int State( rsPLAYINFO *p , sTIT *list , sTIT_BOOK *b , int *shown , int *newest )
{
	int n = Earned( p , list ), fresh[TIT_MAX], news = 0, last = -1;
	BookLoad( p , b );
	int old = !b->complete;
	for ( int i=0; i<n; i++ ) {
		if ( BookPlace( b , list[i].text )>=0 ) continue;
		if ( b->count==TIT_BOOK ) { memmove( &b->line[0] , &b->line[1] , sizeof(b->line[0])*( TIT_BOOK-1 ) ); b->count--; }
		sTIT_LINE *t = &b->line[b->count++];
		t->day = old ? 0 : Today();
		lstrcpy( t->text , list[i].text );
		fresh[news++] = i;
	}
	*newest = -1;
	for ( int i=0; i<n; i++ ) {
		int at = BookPlace( b , list[i].text );
		if ( at>=0 ) list[i].day = b->line[at].day;
		if ( at>last ) { last = at; *newest = i; }
	}
	*shown = *newest;
	if ( !lstrcmp( b->choice , "-" ) ) *shown = -1;
	else if ( b->choice[0] ) for ( int i=0; i<n; i++ ) if ( !lstrcmpi( list[i].text , b->choice ) ) *shown = i;
	if ( !news && !old ) return n;
	b->complete = 1;
	if ( !BookSave( p , b ) || old ) return n;		// not written down: he is told when it is
	for ( int k=0; k<news; k++ ) {
		char msg[200], text[110]; sTIT *t = &list[fresh[k]];
		ForPage( t->text , t->src , text , sizeof(text) );
		wsprintf( msg , "#PTDAILY|U|N|%d;%d;%d;%s" , t->src , t->tier , fresh[k]+1 , text );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "> Novo titulo: %s! Escolha qual mostrar em Meus titulos." , t->text );
		SendQuickMessage2( p , msg );
	}
	return n;
}

// ---- who shows what ----------------------------------------------------------------------------
static sTIT_CACHE *CacheGet( const char *name )
{
	for ( int i=0; i<TIT_CACHE; i++ ) if ( Cache[i].name[0] && !lstrcmpi( Cache[i].name , name ) ) return &Cache[i];
	return NULL;
}

static void CacheSet( rsPLAYINFO *p , sTIT *list , int shown )
{
	sTIT_CACHE *c = CacheGet( p->smCharInfo.szName );
	if ( !c ) { c = &Cache[CacheNext++ % TIT_CACHE]; lstrcpyn( c->name , p->smCharInfo.szName , sizeof(c->name) ); }
	c->text[0] = 0; c->tier = 0;
	if ( shown>=0 ) { Written( list[shown].text , list[shown].src , c->text , sizeof(c->text) ); c->tier = list[shown].tier; }
	if ( Pvp_Wanted( p ) ) { lstrcpy( c->text , "PROCURADO" ); c->tier = TIT_PROCURADO; }		// whatever title he chose
	c->dwTime = GetTickCount();
}

// Guarda.cpp: the character was deleted
void Titulo_Forget( const char *szName )
{
	for ( int i=0; i<TIT_CACHE; i++ ) if ( !lstrcmpi( Cache[i].name , szName ) ) ZeroMemory( &Cache[i] , sizeof(Cache[i]) );
}

static void SendState( rsPLAYINFO *p , sTIT *list , int n , sTIT_BOOK *b , int newest )
{
	char msg[200], text[110]; int chosen = 0;
	if ( !lstrcmp( b->choice , "-" ) ) chosen = -1;
	else if ( b->choice[0] ) for ( int i=0; i<n; i++ ) if ( !lstrcmpi( list[i].text , b->choice ) ) chosen = i+1;
	wsprintf( msg , "#PTDAILY|U|S|%d|%d" , chosen , n );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<n; i++ ) {
		ForPage( list[i].text , list[i].src , text , sizeof(text) );
		wsprintf( msg , "#PTDAILY|U|T|%d|%s" , i+1 , text );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|U|I|%d;%d;%d;%d;%d;%d" , i+1 , list[i].src , list[i].tier , list[i].day , list[i].param , i==newest ? 1 : 0 );
		SendQuickMessage2( p , msg );
	}
}

// the titles he does not have, each with how far he is
static void SendLeft( rsPLAYINFO *p , sTIT *list , int n )
{
	static sTITLE_LEFT left[TIT_MAX];
	int k = 0; char msg[250], text[110];
	ZeroMemory( left , sizeof(left) );
	#define LEFT( from ) k += from( p , left+k , TIT_MAX-k );
	LEFT( Jornada_TitlesLeft ) LEFT( Ordem_TitlesLeft ) LEFT( Elos_TitlesLeft ) LEFT( Masmorras_TitlesLeft )
	LEFT( Torre_TitlesLeft ) LEFT( Divino_TitlesLeft ) LEFT( Convite_TitlesLeft )
	#undef LEFT
	for ( int i=0; i<k; i++ ) {
		ForPage( left[i].text , left[i].src , text , sizeof(text) );
		wsprintf( msg , "#PTDAILY|U|F|%d;%d;%d;%d;%d;%s;%s" , left[i].src , left[i].tier , left[i].have , left[i].need , left[i].param , text , left[i].what );
		SendQuickMessage2( p , msg );
	}
	// these have no list of their own: the page tells what each asks for
	static const struct { int src, tier; } other[] = { { TIT_TORNEIO , TIT_LENDARIO } , { TIT_PVP , TIT_EPICO } , { TIT_SEGREDO , TIT_RARO } , { TIT_CASAMENTO , TIT_COMUM } };
	for ( int i=0; i<4; i++ ) {
		int has = 0;
		if ( other[i].src!=TIT_SEGREDO ) for ( int j=0; j<n; j++ ) if ( list[j].src==other[i].src ) has = 1;
		if ( has ) continue;
		wsprintf( msg , "#PTDAILY|U|F|%d;%d;0;0;0;;" , other[i].src , other[i].tier );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , (char *)"#PTDAILY|U|Z" );
}

static void SendTitle( rsPLAYINFO *p , const char *name , sTIT_CACHE *c )
{
	char msg[120];
	wsprintf( msg , "#PTTITLE|%s|%s" , name , c->text );
	SendQuickMessage2( p , msg );
	if ( c->tier<=TIT_COMUM ) return;
	wsprintf( msg , "#PTTITLE|:%d|%s" , c->tier , name );
	SendQuickMessage2( p , msg );
}

static void SendMapTitles( rsPLAYINFO *p )
{
	int sent = 0;
	SendQuickMessage2( p , (char *)"#PTTITLE|-|" );
	sTIT_CACHE *mine = CacheGet( p->smCharInfo.szName );		// his own first: a crowd never leaves it out
	if ( mine && mine->text[0] ) SendTitle( p , p->smCharInfo.szName , mine );
	for ( int i=0; i<CONNECTMAX && sent<44; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( o==p || !o->lpsmSock || !o->TransInfoFlag || o->Position.Area!=p->Position.Area ) continue;
		sTIT_CACHE *c = CacheGet( o->smCharInfo.szName );
		if ( !c || !c->text[0] ) continue;
		SendTitle( p , o->smCharInfo.szName , c );
		sent++;
	}
}

// ---- asked from outside ------------------------------------------------------------------------
static sTIT List[TIT_MAX];
static sTIT_BOOK Book;

static int Look( rsPLAYINFO *p , int send )		// how many titles he has, in List; Book is his
{
	int shown, newest, n = State( p , List , &Book , &shown , &newest );
	CacheSet( p , List , shown );
	if ( send ) SendState( p , List , n , &Book , newest );
	return n;
}

// the wedding (Casamento.cpp) shows its title at once; Refresh: a title came or went
void Titulo_Refresh( rsPLAYINFO *p )
{
	if ( !p || !p->lpsmSock || !p->smCharInfo.szName[0] ) return;
	Look( p , TRUE );
	SendMapTitles( p );
}
void Titulo_Choose( rsPLAYINFO *p , const char *szTitle )
{
	Look( p , FALSE );
	lstrcpyn( Book.choice , szTitle , sizeof(Book.choice) );
	BookSave( p , &Book );
	Titulo_Refresh( p );
}

int Titulo_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/titulos_mapa" )==0 ) {
		sTIT_CACHE *mine = CacheGet( p->smCharInfo.szName );
		if ( !mine || ( GetTickCount()-mine->dwTime )>TIT_FRESH ) Look( p , FALSE );
		SendMapTitles( p );
		return TRUE;
	}
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { Look( p , TRUE ); return FALSE; }
	if ( !strncmp( szChatCommand , "/titulo_usar " , 13 ) ) {
		int v = atoi( szChatCommand+13 );
		if ( v==TIT_ALL ) { int n = Look( p , TRUE ); SendLeft( p , List , n ); return TRUE; }
		int n = Look( p , FALSE );
		if ( v<-1 || v>n ) return TRUE;
		lstrcpy( Book.choice , v==0 ? "" : v==-1 ? "-" : List[v-1].text );
		BookSave( p , &Book );
		Titulo_Refresh( p );
		if ( v>=1 ) Cartas_On( p , "titulo" , 0 );
		return TRUE;
	}
	return FALSE;
}
