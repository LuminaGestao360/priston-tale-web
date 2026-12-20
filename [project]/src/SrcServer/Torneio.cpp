// Torneio.cpp - "Torneio dos Campeoes": PvP with a purpose. See torneio.md. Server side only.
// Fights in the arena (the PK field, *PK_FIELD 83 = Rival Ground) give Pontos de Honra inside a daily
// window (default 21h to 23h, Torneio.txt). The month's ranking is kept per class. At the end of the
// month the Final decides the champion of each class (a GM crowns with /coroar); the champion has
// 30 days of: +15% EXP, +5% gold, a small bonus of Gems and the "Caixa dos Campeoes" gift box.
//
// Files (DataServer\Torneio\): rank-YYYYMM.txt (the month's ranking, one line per fighter) and
// campeoes.txt (the current champions). Torneio.txt beside server.exe: window and prizes (see below).
// Page lines (all with fewer than 8 '|' fields; the answer to /diarias_dados):
//   #PTDAILY|T|S|class|honor|rank|champion|daysLeft|windowOpen|minLevel   my state
//   #PTDAILY|T|C|class|name|level|daysLeft                               one champion
//   #PTDAILY|T|R|pos|name|level|honor                                   top of MY class (up to 10)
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

#define TOR_MIN_LEVEL		100
#define TOR_MAX_RANK		400
#define TOR_CLASSES			11
#define TOR_HONOR_WIN		10
#define TOR_HONOR_WEAK		2		// the victim was much weaker than you
#define TOR_HONOR_LOSS		3
#define TOR_PAIR_DAY		3		// points for the same opponent, per day
#define TOR_CHAMP_DAYS		30

struct sTOR_RANK {
	int cls;
	char acc[32];
	char name[32];
	int level, honor, wins, losses;
};
struct sTOR_CHAMP {
	int cls;
	char acc[32];
	char name[32];
	int level;
	int until;			// day number (inclusive)
	int boxPending;
};
struct sTOR_CFG {
	int from, to;		// window hours [from, to)
	int exp, gold, gems;
	char box[32];
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *FindUserFromName( char *szName );
int rsSetNoticeMessage( char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Loja_AddGems( const char *szID , int amount );		// Loja.cpp

static const char *TorClass[TOR_CLASSES+1] = { "?", "Lutador", "Mecanico", "Arqueira", "Pikeman", "Atalanta",
	"Cavaleiro", "Mago", "Sacerdotisa", "Assassina", "Xama", "Artista Marcial" };

static int TorDay()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth, d = st.wDay;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + d;
}

static int TorClassOf( rsPLAYINFO *p )
{
	int c = (int)p->smCharInfo.JOB_CODE;
	return ( c>=1 && c<=TOR_CLASSES ) ? c : 0;
}

static void TorConfig( sTOR_CFG *c )
{
	FILE *fp; char line[160], k[32], v[64];
	c->from = 21; c->to = 23; c->exp = 15; c->gold = 5; c->gems = 200; c->box[0] = 0;
	fp = fopen( "Torneio.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int a = 0, b = 0;
		if ( line[0]=='/' || line[0]=='#' ) continue;
		if ( sscanf( line , "%31s %63s" , k , v )<2 ) continue;
		if ( !lstrcmpi( k , "janela" ) && sscanf( line , "%*s %d %d" , &a , &b )==2 ) { c->from = a; c->to = b; }
		else if ( !lstrcmpi( k , "exp" ) ) c->exp = atoi( v );
		else if ( !lstrcmpi( k , "ouro" ) ) c->gold = atoi( v );
		else if ( !lstrcmpi( k , "gemas" ) ) c->gems = atoi( v );
		else if ( !lstrcmpi( k , "caixa" ) ) lstrcpyn( c->box , v , sizeof(c->box) );
	}
	fclose( fp );
	if ( c->exp<0 || c->exp>100 ) c->exp = 15;
	if ( c->gold<0 || c->gold>100 ) c->gold = 5;
	if ( c->gems<0 || c->gems>100000 ) c->gems = 200;
}

static int TorWindowOpen( sTOR_CFG *c )
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	return st.wHour>=c->from && st.wHour<c->to;
}

static int TorSafe( const char *s )
{
	if ( !s || !s[0] || lstrlen( s )>31 ) return FALSE;
	for ( ; *s; s++ ) if ( *s=='\t' || *s=='\n' || *s=='\r' ) return FALSE;
	return TRUE;
}

// ---- the month's ranking -------------------------------------------------------------------
static sTOR_RANK Rank[TOR_MAX_RANK];
static int RankCount = 0, RankMonth = 0;

static int TorMonth()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	return st.wYear*100 + st.wMonth;
}

static void TorRankFile( char *szFile )
{
	CreateDirectory( "DataServer\\Torneio" , NULL );
	wsprintf( szFile , "DataServer\\Torneio\\rank-%d.txt" , RankMonth );
}

static void TorRankLoad()
{
	char szFile[128], line[200]; FILE *fp;
	int m = TorMonth();
	if ( m==RankMonth ) return;
	RankMonth = m; RankCount = 0;
	TorRankFile( szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return;
	while ( RankCount<TOR_MAX_RANK && fgets( line , sizeof(line) , fp ) ) {
		sTOR_RANK *r = &Rank[RankCount];
		ZeroMemory( r , sizeof(*r) );
		if ( sscanf( line , "%d\t%31[^\t]\t%31[^\t]\t%d\t%d\t%d\t%d" , &r->cls , r->acc , r->name , &r->level , &r->honor , &r->wins , &r->losses )==7 ) RankCount++;
	}
	fclose( fp );
}

static void TorRankSave()
{
	char szFile[128]; FILE *fp;
	TorRankFile( szFile );
	fp = fopen( szFile , "w" );
	if ( !fp ) return;
	for ( int i=0; i<RankCount; i++ )
		fprintf( fp , "%d\t%s\t%s\t%d\t%d\t%d\t%d\n" , Rank[i].cls , Rank[i].acc , Rank[i].name , Rank[i].level , Rank[i].honor , Rank[i].wins , Rank[i].losses );
	fclose( fp );
}

static sTOR_RANK *TorRankFind( rsPLAYINFO *p , int create )
{
	TorRankLoad();
	for ( int i=0; i<RankCount; i++ )
		if ( !lstrcmpi( Rank[i].acc , p->szID ) && !lstrcmpi( Rank[i].name , p->smCharInfo.szName ) ) return &Rank[i];
	if ( !create || RankCount>=TOR_MAX_RANK ) return NULL;
	sTOR_RANK *r = &Rank[RankCount++];
	ZeroMemory( r , sizeof(*r) );
	r->cls = TorClassOf( p );
	lstrcpyn( r->acc , p->szID , sizeof(r->acc) );
	lstrcpyn( r->name , p->smCharInfo.szName , sizeof(r->name) );
	return r;
}

// position of a fighter in his class this month (1 = first), 0 if not ranked
static int TorPosition( sTOR_RANK *me )
{
	int pos = 1;
	for ( int i=0; i<RankCount; i++ )
		if ( Rank[i].cls==me->cls && ( Rank[i].honor>me->honor ) ) pos++;
	return pos;
}

// ---- champions ------------------------------------------------------------------------------
static sTOR_CHAMP Champ[TOR_CLASSES+1];
static int ChampLoaded = 0;
static DWORD dwChampLoad = 0;

static void TorChampLoad( int force )
{
	char line[200]; FILE *fp;
	if ( !force && ChampLoaded && (GetTickCount()-dwChampLoad)<30000 ) return;
	ChampLoaded = 1; dwChampLoad = GetTickCount();
	ZeroMemory( Champ , sizeof(Champ) );
	fp = fopen( "DataServer\\Torneio\\campeoes.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		sTOR_CHAMP c;
		ZeroMemory( &c , sizeof(c) );
		if ( sscanf( line , "%d\t%31[^\t]\t%31[^\t]\t%d\t%d\t%d" , &c.cls , c.acc , c.name , &c.level , &c.until , &c.boxPending )==6 && c.cls>=1 && c.cls<=TOR_CLASSES )
			Champ[c.cls] = c;
	}
	fclose( fp );
}

static void TorChampSave()
{
	FILE *fp;
	CreateDirectory( "DataServer\\Torneio" , NULL );
	fp = fopen( "DataServer\\Torneio\\campeoes.txt" , "w" );
	if ( !fp ) return;
	for ( int i=1; i<=TOR_CLASSES; i++ )
		if ( Champ[i].cls ) fprintf( fp , "%d\t%s\t%s\t%d\t%d\t%d\n" , Champ[i].cls , Champ[i].acc , Champ[i].name , Champ[i].level , Champ[i].until , Champ[i].boxPending );
	fclose( fp );
	dwChampLoad = GetTickCount();
}

static sTOR_CHAMP *TorChampOf( rsPLAYINFO *p )
{
	TorChampLoad( 0 );
	int today = TorDay();
	for ( int i=1; i<=TOR_CLASSES; i++ )
		if ( Champ[i].cls && Champ[i].until>=today && !lstrcmpi( Champ[i].acc , p->szID ) && !lstrcmpi( Champ[i].name , p->smCharInfo.szName ) ) return &Champ[i];
	return NULL;
}

// Percent of extra EXP / gold for the current champions (called from OnSever.cpp's kill credit).
int Torneio_ExpPercent( rsPLAYINFO *p )
{
	sTOR_CFG c;
	if ( !p || !TorChampOf( p ) ) return 0;
	TorConfig( &c );
	return c.exp;
}
int Torneio_GoldPercent( rsPLAYINFO *p )
{
	sTOR_CFG c;
	if ( !p || !TorChampOf( p ) ) return 0;
	TorConfig( &c );
	return c.gold;
}

// The champion's title for Titulo.cpp ("Campeao de Mago"), empty if p is not a champion now.
void Torneio_ChampionTitle( rsPLAYINFO *p , char *out , int size )
{
	sTOR_CHAMP *c = p ? TorChampOf( p ) : NULL;
	out[0] = 0;
	if ( c ) wsprintf( out , "Campeao de %s" , TorClass[c->cls] );
	if ( lstrlen( out )>=size ) out[size-1] = 0;
}

// ---- fights -----------------------------------------------------------------------------------
struct sPAIR { char k[32], v[32]; int day, n; };
static sPAIR Pairs[256];
static int PairNext = 0;

static int TorPairCount( const char *k , const char *v )
{
	int today = TorDay();
	for ( int i=0; i<256; i++ )
		if ( Pairs[i].day==today && !lstrcmpi( Pairs[i].k , k ) && !lstrcmpi( Pairs[i].v , v ) ) return ++Pairs[i].n;
	sPAIR *p = &Pairs[PairNext++ & 255];
	lstrcpyn( p->k , k , sizeof(p->k) ); lstrcpyn( p->v , v , sizeof(p->v) );
	p->day = today; p->n = 1;
	return 1;
}

// A player reported that he was killed by another player (smTRANSCODE_PLAYERKILLING, OnSever.cpp).
void Torneio_OnPK( rsPLAYINFO *victim , rsPLAYINFO *killer )
{
	sTOR_CFG cfg; char msg[200];
	if ( !victim || !killer || victim==killer || !victim->szID[0] || !killer->szID[0] ) return;
	if ( rsServerConfig.Enable_PKField<0 || victim->Position.Area!=rsServerConfig.Enable_PKField || killer->Position.Area!=rsServerConfig.Enable_PKField ) return;		// only in the arena
	if ( !lstrcmpi( victim->szID , killer->szID ) ) return;			// two characters of the same account
	if ( victim->smCharInfo.Level<TOR_MIN_LEVEL || killer->smCharInfo.Level<TOR_MIN_LEVEL ) return;
	if ( TorClassOf( victim )==0 || TorClassOf( killer )==0 ) return;
	TorConfig( &cfg );
	if ( !TorWindowOpen( &cfg ) ) return;

	int n = TorPairCount( killer->szID , victim->szID );
	sTOR_RANK *k = TorRankFind( killer , TRUE ), *v = TorRankFind( victim , TRUE );
	if ( !k || !v ) return;
	k->level = killer->smCharInfo.Level; v->level = victim->smCharInfo.Level;
	k->wins++; v->losses++;
	if ( n<=TOR_PAIR_DAY ) {
		int gain = ( victim->smCharInfo.Level+10<killer->smCharInfo.Level ) ? TOR_HONOR_WEAK : TOR_HONOR_WIN;
		k->honor += gain;
		v->honor -= TOR_HONOR_LOSS; if ( v->honor<0 ) v->honor = 0;
		wsprintf( msg , "> Torneio: +%d Pontos de Honra! Total: %d (voce e o %do da sua classe)" , gain , k->honor , TorPosition( k ) );
		SendQuickMessage2( killer , msg );
		wsprintf( msg , "> Torneio: -%d Pontos de Honra. Total: %d" , TOR_HONOR_LOSS , v->honor );
		SendQuickMessage2( victim , msg );
	}
	else SendQuickMessage2( killer , "> Torneio: voce ja venceu este adversario 3 vezes hoje. Busque outros!" );
	TorRankSave();
}

// ---- crowning ---------------------------------------------------------------------------------
static void TorCrown( int cls , const char *acc , const char *name , int level )
{
	sTOR_CFG cfg; char msg[200];
	TorConfig( &cfg );
	TorChampLoad( 1 );
	sTOR_CHAMP *c = &Champ[cls];
	ZeroMemory( c , sizeof(*c) );
	c->cls = cls; c->level = level;
	lstrcpyn( c->acc , acc , sizeof(c->acc) ); lstrcpyn( c->name , name , sizeof(c->name) );
	c->until = TorDay() + TOR_CHAMP_DAYS;
	c->boxPending = 1;
	TorChampSave();
	if ( cfg.gems>0 ) Loja_AddGems( acc , cfg.gems );
	wsprintf( msg , "Novo Campeao dos Campeoes: %s, %s! 30 dias de gloria." , name , TorClass[cls] );
	rsSetNoticeMessage( msg );
}

// the gift box is delivered when the champion is online (pending until then)
static void TorGiveBox( rsPLAYINFO *p )
{
	sTOR_CFG cfg; sTOR_CHAMP *c = TorChampOf( p );
	if ( !c || !c->boxPending ) return;
	TorConfig( &cfg );
	if ( cfg.box[0] && !rsAddPostBoxItem( p , cfg.box , "Caixa dos Campeoes" ) ) return;		// mailbox full: try again later
	c->boxPending = 0;
	TorChampSave();
	char msg[120];
	lstrcpy( msg , cfg.box[0] ? "> Torneio: a Caixa dos Campeoes esta no Distribuidor de Itens!" : "> Torneio: parabens, Campeao! Suas vantagens de 30 dias estao ativas." );
	SendQuickMessage2( p , msg );
}

static void TorSendData( rsPLAYINFO *p )
{
	sTOR_CFG cfg; char msg[200];
	TorConfig( &cfg );
	TorRankLoad();
	TorChampLoad( 0 );
	int cls = TorClassOf( p ), today = TorDay();
	sTOR_RANK *me = TorRankFind( p , FALSE );
	sTOR_CHAMP *mine = TorChampOf( p );
	wsprintf( msg , "#PTDAILY|T|S|%d|%d|%d|%d|%d|%d|%d" , cls , me ? me->honor : 0 , me ? TorPosition( me ) : 0 , mine ? 1 : 0 ,
		mine ? mine->until-today : 0 , TorWindowOpen( &cfg ) ? 1 : 0 , TOR_MIN_LEVEL );
	SendQuickMessage2( p , msg );
	for ( int i=1; i<=TOR_CLASSES; i++ ) {
		if ( !Champ[i].cls || Champ[i].until<today ) continue;
		wsprintf( msg , "#PTDAILY|T|C|%d|%s|%d|%d" , i , Champ[i].name , Champ[i].level , Champ[i].until-today );
		SendQuickMessage2( p , msg );
	}
	// top 10 of my class
	int used[10], nUsed = 0;
	for ( int pos=1; pos<=10; pos++ ) {
		int best = -1;
		for ( int i=0; i<RankCount; i++ ) {
			if ( Rank[i].cls!=cls || Rank[i].honor<=0 ) continue;
			int taken = 0;
			for ( int u=0; u<nUsed; u++ ) if ( used[u]==i ) taken = 1;
			if ( !taken && ( best<0 || Rank[i].honor>Rank[best].honor ) ) best = i;
		}
		if ( best<0 ) break;
		used[nUsed++] = best;
		wsprintf( msg , "#PTDAILY|T|R|%d|%s|%d|%d" , pos , Rank[best].name , Rank[best].level , Rank[best].honor );
		SendQuickMessage2( p , msg );
	}
	TorGiveBox( p );
}

// /coroar <classe 1-11> <conta> <personagem> [nivel]  (GM)   or   /coroar auto  (the #1 of each class by Honra)
static void TorCrownCommand( rsPLAYINFO *gm , char *args )
{
	char acc[64] = { 0 }, name[64] = { 0 }, msg[200]; int cls = 0, level = 0;
	while ( *args==' ' ) args++;
	if ( !lstrcmpi( args , "auto" ) ) {
		TorRankLoad();
		int n = 0;
		for ( int c=1; c<=TOR_CLASSES; c++ ) {
			int best = -1;
			for ( int i=0; i<RankCount; i++ )
				if ( Rank[i].cls==c && Rank[i].honor>0 && ( best<0 || Rank[i].honor>Rank[best].honor ) ) best = i;
			if ( best>=0 ) { TorCrown( c , Rank[best].acc , Rank[best].name , Rank[best].level ); n++; }
		}
		wsprintf( msg , "> Torneio: %d campeoes coroados pela Honra do mes." , n );
		SendQuickMessage2( gm , msg );
		return;
	}
	if ( sscanf( args , "%d %63s %63s %d" , &cls , acc , name , &level )<3 || cls<1 || cls>TOR_CLASSES || !TorSafe( acc ) || !TorSafe( name ) ) {
		SendQuickMessage2( gm , "> Uso: /coroar <classe 1-11> <conta> <personagem>   ou   /coroar auto" );
		return;
	}
	if ( !level ) level = TOR_MIN_LEVEL;
	TorCrown( cls , acc , name , level );
	wsprintf( msg , "> Torneio: %s coroado Campeao de %s." , name , TorClass[cls] );
	SendQuickMessage2( gm , msg );
}

int Torneio_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { TorSendData( p ); return FALSE; }
	if ( !strncmp( szChatCommand , "/coroar" , 7 ) && ( szChatCommand[7]==' ' || !szChatCommand[7] ) ) {
		if ( p->AdminMode<2 ) return FALSE;
		TorCrownCommand( p , szChatCommand+7 );
		return TRUE;
	}
	return FALSE;
}
