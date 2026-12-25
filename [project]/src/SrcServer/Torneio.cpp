// Torneio.cpp - "Torneio dos Campeoes": PvP with a purpose. See torneio.md. Server side only.
// Fights in the arena (the PK field, *PK_FIELD 83 = Rival Ground) give Pontos de Honra inside a daily
// window (default 21h to 23h, Torneio.txt). The season's ranking is kept per class. On the last Saturday of the
// month the Final runs by itself (see "the Final" below) and crowns the champion of each class, who has
// 30 days of: +15% EXP, +5% gold, a small bonus of Gems and the "Caixa dos Campeoes" gift box.
// Nobody can hurt anybody in the arena outside the window, and in the Final only the two of a duel can.
//
// Files (DataServer\Torneio\): rank-YYYYMM.txt (the month's ranking, one line per fighter) and
// campeoes.txt (the current champions), final-YYYYMM.txt (classes already crowned; "fim" = over). Torneio.txt beside server.exe: window and prizes (see below).
// Page lines (all with fewer than 8 '|' fields; the answer to /diarias_dados):
//   #PTDAILY|T|S|class|honor|rank|champion|daysLeft|windowOpen|minLevel   my state
//   #PTDAILY|T|C|class|name|level|daysLeft                               one champion
//   #PTDAILY|T|R|pos|name|level|honor                                   top of MY class (up to 10)
//   #PTDAILY|T|E|event|minutes|where|finalDate|finalTime|from|to|rehearsal   TOR_EV_*; where: 1 in the arena, 2 may enter; also sent when it changes
//   #PTDAILY|T|L|state|class|round|seconds|opponent                     my duel: 1 get ready, 2 fight, 3 won, 4 lost, 5 champion
//   #PTDAILY|T|B|running|rehearsal|matches                              start of the bracket (/torneio_chaves)
//   #PTDAILY|T|K|index|class|round|state|winner|nameA|nameB             one duel; class 0 = rehearsal, state 3 = over
// Commands: /torneio_entrar /torneio_sair /torneio_chaves; GM: /torneio_ensaio /torneio_final /torneio_parar /coroar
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
	int boxPending;			// 1 = the gift box, 2 = the Prime costume (TrajesDrop.cpp)
};
struct sTOR_CFG {
	int from, to;		// window hours [from, to)
	int exp, gold, gems;
	char box[32];
	int finalMin;		// the Final starts at this minute of the day
	int duel;			// seconds of a duel
};

extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp
extern rsPLAYINFO *FindUserFromName( char *szName );
extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Loja_AddGems( const char *szID , int amount );		// Loja.cpp
int Pvp_IsField( int field );							// Pvp.cpp

static const char *TorClass[TOR_CLASSES+1] = { "?", "Lutador", "Mecanico", "Arqueira", "Pikeman", "Atalanta",
	"Cavaleiro", "Mago", "Sacerdotisa", "Assassina", "Xama", "Artista Marcial" };

static int TorDayOf( int y , int m , int d )
{
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + d;
}

static int TorDay()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	return TorDayOf( st.wYear , st.wMonth , st.wDay );
}

// day number of the last Saturday of a month
static int TorFinalDay( int y , int m )
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	int last = ( m==12 ? TorDayOf( y+1 , 1 , 1 ) : TorDayOf( y , m+1 , 1 ) )-1;
	int wd = ( st.wDayOfWeek + last-TorDayOf( st.wYear , st.wMonth , st.wDay ) )%7;
	if ( wd<0 ) wd += 7;
	return last-(wd+1)%7;
}

static int TorClassOf( rsPLAYINFO *p )
{
	int c = (int)p->smCharInfo.JOB_CODE;
	return ( c>=1 && c<=TOR_CLASSES ) ? c : 0;
}

static void TorConfig( sTOR_CFG *c )
{
	static sTOR_CFG Cfg; static DWORD dwRead = 0; static int read = 0;
	FILE *fp; char line[160], k[32], v[64];
	if ( read && GetTickCount()-dwRead<5000 ) { *c = Cfg; return; }
	read = 1; dwRead = GetTickCount();
	ZeroMemory( c , sizeof(*c) );
	c->from = 21; c->to = 23; c->exp = 15; c->gold = 5; c->gems = 200; c->finalMin = 21*60; c->duel = 180;
	fp = fopen( "Torneio.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int a = 0, b = 0;
			if ( line[0]=='/' || line[0]=='#' ) continue;
			if ( sscanf( line , "%31s %63s" , k , v )<2 ) continue;
			if ( !lstrcmpi( k , "janela" ) && sscanf( line , "%*s %d %d" , &a , &b )==2 ) { c->from = a; c->to = b; }
			else if ( !lstrcmpi( k , "final" ) && sscanf( line , "%*s %d %d" , &a , &b )==2 && a>=0 && a<23 && b>=0 && b<60 ) c->finalMin = a*60+b;
			else if ( !lstrcmpi( k , "duelo" ) ) c->duel = atoi( v );
			else if ( !lstrcmpi( k , "exp" ) ) c->exp = atoi( v );
			else if ( !lstrcmpi( k , "ouro" ) ) c->gold = atoi( v );
			else if ( !lstrcmpi( k , "gemas" ) ) c->gems = atoi( v );
			else if ( !lstrcmpi( k , "caixa" ) ) lstrcpyn( c->box , v , sizeof(c->box) );
		}
		fclose( fp );
	}
	if ( c->exp<0 || c->exp>100 ) c->exp = 15;
	if ( c->gold<0 || c->gold>100 ) c->gold = 5;
	if ( c->gems<0 || c->gems>100000 ) c->gems = 200;
	if ( c->duel<30 || c->duel>900 ) c->duel = 180;
	Cfg = *c;
}

static int TorArena() { return rsServerConfig.Enable_PKField>=0 ? rsServerConfig.Enable_PKField : 83; }
static int TorInArena( rsPLAYINFO *p ) { return (int)p->Position.Area==TorArena(); }

static int TorSafe( const char *s )
{
	if ( !s || !s[0] || lstrlen( s )>31 ) return FALSE;
	for ( ; *s; s++ ) if ( *s=='\t' || *s=='\n' || *s=='\r' ) return FALSE;
	return TRUE;
}

// ---- the season's ranking ------------------------------------------------------------------
static sTOR_RANK Rank[TOR_MAX_RANK];
static int RankCount = 0, RankMonth = 0;

// The season is named after the month of its Final and ends with that day: the days after it count for the next one.
static int TorMonth()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth;
	if ( TorDay()>TorFinalDay( y , m ) && ++m>12 ) { m = 1; y++; }
	return y*100 + m;
}

static void TorRankFile( char *szFile )
{
	CreateDirectory( "DataServer\\Torneio" , NULL );
	wsprintf( szFile , "DataServer\\Torneio\\rank-%d.txt" , RankMonth );
}

static void TorRankLoad( int m )
{
	char szFile[128], line[200]; FILE *fp;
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

static void TorRankLoad() { TorRankLoad( TorMonth() ); }

static void TorRankSave()
{
	char szFile[128]; FILE *fp;
	TorRankFile( szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	for ( int i=0; i<RankCount; i++ )
		fprintf( fp , "%d\t%s\t%s\t%d\t%d\t%d\t%d\n" , Rank[i].cls , Rank[i].acc , Rank[i].name , Rank[i].level , Rank[i].honor , Rank[i].wins , Rank[i].losses );
	Guarda_Fechar( fp , szFile );
}

static sTOR_RANK *TorRankFind( rsPLAYINFO *p , int create )
{
	TorRankLoad();
	for ( int i=0; i<RankCount; i++ )
		if ( !lstrcmpi( Rank[i].acc , p->szID ) && !lstrcmpi( Rank[i].name , p->smCharInfo.szName ) ) {
			if ( Rank[i].cls!=TorClassOf( p ) ) {		// deleted and made again with another class: what the old one won is not his
				Rank[i].cls = TorClassOf( p ); Rank[i].honor = Rank[i].wins = Rank[i].losses = 0;
			}
			return &Rank[i];
		}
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
	fp = Guarda_Abrir( "DataServer\\Torneio\\campeoes.txt" );
	if ( !fp ) return;
	for ( int i=1; i<=TOR_CLASSES; i++ )
		if ( Champ[i].cls ) fprintf( fp , "%d\t%s\t%s\t%d\t%d\t%d\n" , Champ[i].cls , Champ[i].acc , Champ[i].name , Champ[i].level , Champ[i].until , Champ[i].boxPending );
	Guarda_Fechar( fp , "DataServer\\Torneio\\campeoes.txt" );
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

// The last day of his 30 as champion (YYYYMMDD), 0 if he is not one now (Aura.cpp)
int Torneio_ChampionUntil( rsPLAYINFO *p )
{
	sTOR_CHAMP *c = p ? TorChampOf( p ) : NULL;
	if ( !c ) return 0;
	time_t now = time( NULL );
	struct tm t = *localtime( &now );
	t.tm_mday += c->until-TorDay(); t.tm_hour = 12; t.tm_isdst = -1;		// until is a day number (TorDayOf)
	mktime( &t );
	return ( t.tm_year+1900 )*10000+( t.tm_mon+1 )*100+t.tm_mday;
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
#define TOR_PAIRS	2048		// a full evening: with few, the oldest are forgotten and count again
static sPAIR Pairs[TOR_PAIRS];
static int PairNext = 0;

static int TorPairCount( const char *k , const char *v )
{
	int today = TorDay();
	for ( int i=0; i<TOR_PAIRS; i++ )
		if ( Pairs[i].day==today && !lstrcmpi( Pairs[i].k , k ) && !lstrcmpi( Pairs[i].v , v ) ) return ++Pairs[i].n;
	sPAIR *p = &Pairs[PairNext++ & ( TOR_PAIRS-1 )];
	lstrcpyn( p->k , k , sizeof(p->k) ); lstrcpyn( p->v , v , sizeof(p->v) );
	p->day = today; p->n = 1;
	return 1;
}

// Notices to the whole server, one at a time so that each can be read.
static char SayText[16][200];
static int SayIn = 0, SayOut = 0;
static void TorSay( const char *text )
{
	if ( SayIn-SayOut>=16 ) return;
	lstrcpyn( SayText[SayIn++ & 15] , text , 200 );
}
static void TorSayTick()
{
	static DWORD last = 0;
	if ( SayIn==SayOut || ( last && GetTickCount()-last<6000 ) ) return;
	last = GetTickCount();
	rsSetNoticeMessage( SayText[SayOut++ & 15] );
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
	c->boxPending = 1|2;
	TorChampSave();
	if ( cfg.gems>0 ) Loja_AddGems( acc , cfg.gems );
	wsprintf( msg , "Novo Campeao dos Campeoes: %s, %s! 30 dias de gloria." , name , TorClass[cls] );
	TorSay( msg );
}

// ---- the event of now --------------------------------------------------------------------------
#define TOR_EV_NONE			0
#define TOR_EV_SOON			1		// the daily arena opens within 10 minutes
#define TOR_EV_OPEN			2		// the daily arena is on
#define TOR_EV_FINAL_SOON	3
#define TOR_EV_FINAL		4

struct sDUEL {
	int cls, round;				// round 0 semifinal, 1 final; cls 0 = rehearsal
	int state, spot, winner;	// state 0 waiting, 1 get ready, 2 fight, 3 over
	int next, nextSlot;			// where the winner goes (-1 = he is the champion)
	DWORD since, gone[2];
	char acc[2][32], name[2][32];
	int level[2];
};
#define DUEL_MAX		(TOR_CLASSES*3)
#define DUEL_READY		15000	// "get ready"
#define DUEL_WAIT		20000	// more time for who is late (dead, loading)
#define DUEL_GONE		10000	// out of the arena or offline for this long: lost
struct sFINAL { int on; int rehearsal, season; DWORD start; };		// on: 1 counting down to start, 2 running
static sFINAL Fin;
static sDUEL Duels[DUEL_MAX];
static int DuelCount = 0;

static int TorEvent( sTOR_CFG *c , int *minutes )
{
	SYSTEMTIME st; int now, open, close, m = 0, ev = TOR_EV_NONE;
	GetLocalTime( &st );
	now = st.wHour*60+st.wMinute; open = c->from*60; close = c->to*60;
	int finalDay = TorDay()==TorFinalDay( st.wYear , st.wMonth );
	if ( Fin.on==2 ) ev = TOR_EV_FINAL;
	else if ( Fin.on==1 ) { ev = TOR_EV_FINAL_SOON; m = (int)( Fin.start-GetTickCount() )/60000+1; }
	else if ( finalDay && now>=c->finalMin-10 ) { if ( now<c->finalMin ) { ev = TOR_EV_FINAL_SOON; m = c->finalMin-now; } }
	else {
		if ( finalDay && close>c->finalMin-10 ) close = c->finalMin-10;
		if ( now>=open && now<close ) { ev = TOR_EV_OPEN; m = close-now; }
		else if ( now<open && now>=open-10 && open<close ) { ev = TOR_EV_SOON; m = open-now; }
	}
	if ( minutes ) *minutes = m;
	return ev;
}

static void TorSendEvent( rsPLAYINFO *p )
{
	sTOR_CFG c; char msg[160]; int minutes, ev, day, d;
	TorConfig( &c );
	ev = TorEvent( &c , &minutes );
	int season = TorMonth();
	day = TorFinalDay( season/100 , season%100 );
	int where = TorInArena( p ) ? 1 : ( ev>TOR_EV_OPEN || ( ev && p->smCharInfo.Level>=TOR_MIN_LEVEL ) ) ? 2 : 0;
	d = day-TorDayOf( season/100 , season%100 , 1 )+1;
	wsprintf( msg , "#PTDAILY|T|E|%d|%d|%d|%02d/%02d|%02d:%02d|%d|%d|%d" , ev , minutes , where , d , season%100 , c.finalMin/60 , c.finalMin%60 , c.from , c.to , Fin.on ? Fin.rehearsal : 0 );
	SendQuickMessage2( p , msg );
}

// ---- the arena's door --------------------------------------------------------------------------
// Where people arrive and duel (flat ground of Rival Ground; field.cpp has the same points for who falls there).
static const int Spots[7][2] = { { 44976 , -24000 } , { 44928 , -20400 } , { 44928 , -27696 } , { 42816 , -24000 } , { 46992 , -24000 } , { 41520 , -21696 } , { 48384 , -21696 } };
#define DUEL_SPOTS 5

static void TorWarp( rsPLAYINFO *p , int field , int x , int z )
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.code = smTRANSCODE_WARPFIELD;
	t.size = sizeof( smTRANS_COMMAND );
	t.WParam = field;
	t.SParam = x*fONE;
	t.LParam = z*fONE;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	p->Position.x = t.SParam;
	p->Position.z = t.LParam;
}

// NULL if p can be taken somewhere else now, else why not
static const char *TorCantMove( rsPLAYINFO *p )
{
	if ( p->smCharInfo.Life[0]<=0 ) return "> Torneio: levante-se antes de viajar.";
	if ( p->EventMode ) return "> Torneio: termine o evento em que voce esta antes de viajar.";
	// Bless Castle and the other arenas are left through their own ways only
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z );
	if ( a && a->lpField && ( a->lpField->State==FIELD_STATE_CASTLE || a->lpField->FieldCode==QUEST_ARENA_FIELD || rsIsSodField( a->lpField->FieldCode ) ) )
		return "> Torneio: volte a uma cidade antes de viajar.";
	return NULL;
}

static void TorEnter( rsPLAYINFO *p )
{
	sTOR_CFG c; char msg[120]; const char *why;
	TorConfig( &c );
	int ev = TorEvent( &c , NULL );
	if ( TorInArena( p ) ) { SendQuickMessage2( p , (char *)"> Torneio: voce ja esta na Arena." ); return; }
	if ( ev==TOR_EV_NONE ) {
		wsprintf( msg , "> Torneio: a Arena abre todo dia as %dh." , c.from );
		SendQuickMessage2( p , msg );
		return;
	}
	if ( ev<=TOR_EV_OPEN && p->smCharInfo.Level<TOR_MIN_LEVEL ) {		// anybody can watch the Final
		wsprintf( msg , "> Torneio: a Arena pede nivel %d." , TOR_MIN_LEVEL );
		SendQuickMessage2( p , msg );
		return;
	}
	why = Pvp_IsField( (int)p->Position.Area ) ? "> Torneio: saia primeiro do mapa de PVP em que voce esta." : TorCantMove( p );
	if ( why ) { SendQuickMessage2( p , (char *)why ); return; }
	int i = rand()%DUEL_SPOTS;		// (at the two corners the rocks hide the character)
	TorWarp( p , TorArena() , Spots[i][0]+rand()%200-100 , Spots[i][1]+rand()%200-100 );
	if ( ev==TOR_EV_OPEN && p->smCharInfo.Level>=TOR_MIN_LEVEL ) Cartas_On( p , "arena" , 0 );
}

static sDUEL *DuelOf( rsPLAYINFO *p , int *side );

static void TorLeave( rsPLAYINFO *p )
{
	const char *why;
	if ( !TorInArena( p ) ) return;
	if ( DuelOf( p , NULL ) ) { SendQuickMessage2( p , (char *)"> Torneio: termine o seu duelo antes de sair." ); return; }
	why = TorCantMove( p );
	if ( why ) { SendQuickMessage2( p , (char *)why ); return; }
	sFIELD *f = &sField[ JOB_IS_TEMPSKRON( p->smCharInfo.JOB_CODE ) ? START_FIELD_NUM : START_FIELD_MORYON ];
	if ( f->StartPointCnt>0 ) TorWarp( p , f->FieldCode , f->StartPoint[0].x , f->StartPoint[0].y );
	else TorWarp( p , f->FieldCode , f->cX , f->cZ );
}

// ---- the Final ---------------------------------------------------------------------------------
// The last Saturday of the month, by itself: of the ranked fighters of each class who are in the arena when it
// starts, the best 4 fight one against one (1st x 4th, 2nd x 3rd). The semifinals run side by side on five spots
// of the map, then the finals one by one in the middle, for everybody to watch. Who is missing loses his place to
// the next in the ranking; a class with one fighter there crowns him, with none it crowns the 1st of the ranking.
// A restart of the server in the middle goes on with the classes not crowned yet.
static void SendToArena( char *msg )
{
	for ( int i=0; i<CONNECTMAX; i++ )
		if ( rsPlayInfo[i].lpsmSock && rsPlayInfo[i].TransInfoFlag && TorInArena( &rsPlayInfo[i] ) ) SendQuickMessage2( &rsPlayInfo[i] , msg );
}

static void DuelLine( int i , char *msg )
{
	sDUEL *d = &Duels[i];
	wsprintf( msg , "#PTDAILY|T|K|%d|%d|%d|%d|%d|%s|%s" , i , d->cls , d->round , d->state , d->winner , d->name[0] , d->name[1] );
}

static void DuelChanged( int i )
{
	char msg[200];
	DuelLine( i , msg );
	SendToArena( msg );
}

static void SendBracket( rsPLAYINFO *p )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|T|B|%d|%d|%d" , Fin.on , Fin.rehearsal , DuelCount );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<DuelCount; i++ ) { DuelLine( i , msg ); SendQuickMessage2( p , msg ); }
}

static rsPLAYINFO *DuelPlayer( sDUEL *d , int side )
{
	rsPLAYINFO *p = d->name[side][0] ? FindUserFromName( d->name[side] ) : NULL;
	return ( p && p->lpsmSock && !lstrcmpi( p->szID , d->acc[side] ) ) ? p : NULL;
}

static void DuelTell( sDUEL *d , int side , int state , int seconds )
{
	char msg[160]; rsPLAYINFO *p = DuelPlayer( d , side );
	if ( !p ) return;
	wsprintf( msg , "#PTDAILY|T|L|%d|%d|%d|%d|%s" , state , d->cls , d->round , seconds , d->name[1-side] );
	SendQuickMessage2( p , msg );
}

// the duel p is called to or fighting
static sDUEL *DuelOf( rsPLAYINFO *p , int *side )
{
	if ( Fin.on!=2 ) return NULL;
	for ( int i=0; i<DuelCount; i++ ) {
		if ( Duels[i].state!=1 && Duels[i].state!=2 ) continue;
		for ( int k=0; k<2; k++ )
			if ( !lstrcmpi( Duels[i].name[k] , p->smCharInfo.szName ) ) { if ( side ) *side = k; return &Duels[i]; }
	}
	return NULL;
}

static void FinalFile( int season , char *szFile )
{
	CreateDirectory( "DataServer\\Torneio" , NULL );
	wsprintf( szFile , "DataServer\\Torneio\\final-%d.txt" , season );
}

// done[class] of a season's Final; returns TRUE when it is over
static int FinalLoad( int season , int *done )
{
	char szFile[128], line[80]; int over = FALSE;
	for ( int i=0; i<=TOR_CLASSES; i++ ) done[i] = 0;
	FinalFile( season , szFile );
	FILE *fp = fopen( szFile , "r" );
	if ( !fp ) return FALSE;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int c = atoi( line );
		if ( c>=1 && c<=TOR_CLASSES ) done[c] = 1;
		if ( !strncmp( line , "fim" , 3 ) ) over = TRUE;
	}
	fclose( fp );
	return over;
}

static void FinalMark( int season , const char *text )
{
	char szFile[128];
	FinalFile( season , szFile );
	FILE *fp = fopen( szFile , "a" );
	if ( !fp ) return;
	fprintf( fp , "%s\n" , text );
	fclose( fp );
}

static void FinalCrown( int cls , const char *acc , const char *name , int level )
{
	char t[64];
	wsprintf( t , "%d\t%s" , cls , name );
	FinalMark( Fin.season , t );		// before the prizes: a crash here must not pay twice
	TorCrown( cls , acc , name , level );
}

// best of a class in the loaded ranking, leaving out the ones in "used"
static int RankBest( int cls , const int *used , int nUsed )
{
	int best = -1;
	for ( int i=0; i<RankCount; i++ ) {
		if ( Rank[i].cls!=cls || Rank[i].honor<=0 ) continue;
		int taken = 0;
		for ( int u=0; u<nUsed; u++ ) if ( used[u]==i ) taken = 1;
		if ( !taken && ( best<0 || Rank[i].honor>Rank[best].honor ) ) best = i;
	}
	return best;
}

static void DuelSeat( int i , int side , const char *acc , const char *name , int level )
{
	lstrcpyn( Duels[i].acc[side] , acc , 32 );
	lstrcpyn( Duels[i].name[side] , name , 32 );
	Duels[i].level[side] = level;
}

static int DuelNew( int cls , int round , int next , int nextSlot )
{
	if ( DuelCount>=DUEL_MAX ) return -1;
	sDUEL *d = &Duels[DuelCount];
	ZeroMemory( d , sizeof(*d) );
	d->cls = cls; d->round = round; d->next = next; d->nextSlot = nextSlot; d->spot = -1;
	return DuelCount++;
}

// the duels of a class, for its n (1 to 4) fighters, best first
static void FinalBracket( int cls , sTOR_RANK *f , int n )
{
	int last = DuelNew( cls , 1 , -1 , 0 );
	if ( last<0 ) return;
	if ( n<=2 ) {
		for ( int k=0; k<n; k++ ) DuelSeat( last , k , f[k].acc , f[k].name , f[k].level );
		if ( n==1 ) Duels[last].state = 3;
		return;
	}
	if ( n==3 ) DuelSeat( last , 0 , f[0].acc , f[0].name , f[0].level );
	else {
		int a = DuelNew( cls , 0 , last , 0 );
		DuelSeat( a , 0 , f[0].acc , f[0].name , f[0].level );
		DuelSeat( a , 1 , f[3].acc , f[3].name , f[3].level );
	}
	int b = DuelNew( cls , 0 , last , 1 );
	DuelSeat( b , 0 , f[1].acc , f[1].name , f[1].level );
	DuelSeat( b , 1 , f[2].acc , f[2].name , f[2].level );
}

static void FinalOpen( int rehearsal , int seconds )
{
	if ( Fin.on ) return;
	Fin.on = 1; Fin.rehearsal = rehearsal; Fin.season = TorMonth();
	Fin.start = GetTickCount()+seconds*1000;
	DuelCount = 0;
}

static int StopDay = 0;			// a GM stopped the Final of this day: it does not open again by itself
static void FinalStop()
{
	if ( !Fin.on ) return;
	if ( !Fin.rehearsal ) StopDay = TorDay();
	Fin.on = 0;
	TorSay( Fin.rehearsal ? "O ensaio do Torneio terminou." : "A Final do Torneio dos Campeoes foi interrompida." );
}

static void FinalStart()
{
	sTOR_RANK f[4]; int n;
	Fin.on = 2;
	DuelCount = 0;
	if ( Fin.rehearsal ) {
		// whoever is in the arena, of any class; nobody is crowned
		n = 0;
		for ( int i=0; i<CONNECTMAX && n<4; i++ ) {
			rsPLAYINFO *p = &rsPlayInfo[i];
			if ( !p->lpsmSock || !p->TransInfoFlag || !p->smCharInfo.szName[0] || !TorInArena( p ) ) continue;
			lstrcpyn( f[n].acc , p->szID , 32 ); lstrcpyn( f[n].name , p->smCharInfo.szName , 32 );
			f[n++].level = p->smCharInfo.Level;
		}
		if ( n ) FinalBracket( 0 , f , n );
		return;
	}
	int done[TOR_CLASSES+1], used[TOR_MAX_RANK];
	FinalLoad( Fin.season , done );
	TorRankLoad( Fin.season );
	for ( int cls=1; cls<=TOR_CLASSES; cls++ ) {
		if ( done[cls] ) continue;
		int nUsed = 0, first = RankBest( cls , used , 0 );
		if ( first<0 ) continue;			// nobody of this class fought this season
		if ( !DuelCount ) TorSay( "A Final do Torneio dos Campeoes comecou! Primeiro as semifinais, depois a decisao de cada classe no centro da Arena." );
		n = 0;
		while ( n<4 ) {
			int i = RankBest( cls , used , nUsed );
			if ( i<0 ) break;
			used[nUsed++] = i;
			rsPLAYINFO *p = FindUserFromName( Rank[i].name );
			if ( p && p->lpsmSock && !lstrcmpi( p->szID , Rank[i].acc ) && TorInArena( p ) ) { f[n] = Rank[i]; f[n++].level = p->smCharInfo.Level; }
		}
		if ( !n ) { f[0] = Rank[first]; n = 1; }
		FinalBracket( cls , f , n );
		if ( n==1 ) FinalCrown( cls , f[0].acc , f[0].name , f[0].level );
	}
	if ( !DuelCount ) TorSay( "A Final do Torneio terminou: ninguem marcou Honra nesta temporada." );
}

static void DuelEnd( int i , int winner )
{
	sDUEL *d = &Duels[i]; char msg[200];
	d->state = 3; d->winner = winner;
	DuelTell( d , 1-winner , 4 , 0 );
	DuelTell( d , winner , d->next<0 ? 5 : 3 , 0 );
	DuelChanged( i );
	if ( d->next>=0 ) {
		DuelSeat( d->next , d->nextSlot , d->acc[winner] , d->name[winner] , d->level[winner] );
		DuelChanged( d->next );
	}
	else if ( d->cls ) FinalCrown( d->cls , d->acc[winner] , d->name[winner] , d->level[winner] );
	else { wsprintf( msg , "Ensaio do Torneio: %s venceu!" , d->name[winner] ); TorSay( msg ); }
}

static void DuelCall( int i , int spot )
{
	sDUEL *d = &Duels[i]; char msg[200];
	d->state = 1; d->spot = spot; d->since = GetTickCount();
	for ( int k=0; k<2; k++ ) {
		rsPLAYINFO *p = DuelPlayer( d , k );
		if ( p && !TorCantMove( p ) ) TorWarp( p , TorArena() , Spots[spot][0] , Spots[spot][1]+( k ? 140 : -140 ) );
		DuelTell( d , k , 1 , DUEL_READY/1000 );
	}
	DuelChanged( i );
	if ( d->round==1 ) {
		if ( d->cls ) wsprintf( msg , "Torneio dos Campeoes, decisao de %s: %s contra %s!" , TorClass[d->cls] , d->name[0] , d->name[1] );
		else wsprintf( msg , "Ensaio do Torneio: %s contra %s!" , d->name[0] , d->name[1] );
		TorSay( msg );
	}
}

static int LifePercent( rsPLAYINFO *p )
{
	int max = p->smCharInfo.Life[1];
	return max>0 ? p->smCharInfo.Life[0]*1000/max : 0;
}

static void DuelTick( int i , sTOR_CFG *cfg )
{
	sDUEL *d = &Duels[i]; rsPLAYINFO *p[2]; int ok[2];
	DWORD now = GetTickCount(), t = now-d->since;
	for ( int k=0; k<2; k++ ) {
		p[k] = DuelPlayer( d , k );
		ok[k] = p[k] && TorInArena( p[k] );
	}
	if ( d->state==1 ) {
		if ( t<DUEL_READY ) return;
		for ( int k=0; k<2; k++ ) if ( ok[k] && p[k]->smCharInfo.Life[0]<=0 ) ok[k] = 0;
		if ( ok[0] && ok[1] ) {
			d->state = 2; d->since = now; d->gone[0] = d->gone[1] = now;
			DuelTell( d , 0 , 2 , cfg->duel ); DuelTell( d , 1 , 2 , cfg->duel );
			DuelChanged( i );
		}
		else if ( t>=DUEL_READY+DUEL_WAIT ) DuelEnd( i , ( ok[1] && !ok[0] ) ? 1 : 0 );
		return;
	}
	for ( int k=0; k<2; k++ ) {
		if ( ok[k] ) d->gone[k] = now;
		else if ( now-d->gone[k]>DUEL_GONE ) { DuelEnd( i , 1-k ); return; }
	}
	// the page refills both as the duel starts: a life of 0 in the first instants is still the old one
	if ( t>2000 ) for ( int k=0; k<2; k++ ) if ( ok[k] && p[k]->smCharInfo.Life[0]<=0 ) { DuelEnd( i , 1-k ); return; }
	if ( t>=(DWORD)cfg->duel*1000 && ok[0] && ok[1] ) DuelEnd( i , LifePercent( p[1] )>LifePercent( p[0] ) ? 1 : 0 );
}

static void DuelDeath( rsPLAYINFO *victim , rsPLAYINFO *killer )
{
	int a, b; sDUEL *d = DuelOf( victim , &a );
	if ( d && d->state==2 && DuelOf( killer , &b )==d && a!=b ) DuelEnd( (int)( d-Duels ) , b );
}

static void FinalTick( sTOR_CFG *cfg )
{
	int busy[DUEL_SPOTS] = { 0 }, semis = 0, open = 0;
	if ( Fin.on==1 ) { if ( (int)( GetTickCount()-Fin.start )>=0 ) FinalStart(); else return; }
	for ( int i=0; i<DuelCount; i++ ) if ( Duels[i].state==1 || Duels[i].state==2 ) DuelTick( i , cfg );
	for ( int i=0; i<DuelCount; i++ ) {
		if ( Duels[i].state==3 ) continue;
		open++;
		if ( Duels[i].round==0 ) semis++;
		if ( Duels[i].state ) busy[Duels[i].spot] = 1;
	}
	if ( !open ) {
		if ( !Fin.rehearsal ) {
			FinalMark( Fin.season , "fim" );
			if ( DuelCount ) TorSay( "A Final terminou. Gloria aos novos Campeoes! A nova temporada de Honra comeca amanha." );
		}
		Fin.on = 0;
		return;
	}
	for ( int i=0; i<DuelCount; i++ ) {
		if ( Duels[i].state || ( Duels[i].round==1 && ( semis || busy[0] ) ) ) continue;
		for ( int s=0; s<DUEL_SPOTS; s++ ) if ( !busy[s] ) { DuelCall( i , s ); busy[s] = 1; break; }
	}
}

// A Final that never happened (the server was off that night): the ranking decides.
static void FinalMissed()
{
	static int checked = 0; int done[TOR_CLASSES+1], used[1];
	SYSTEMTIME st; int day = TorDay();
	if ( checked==day || Fin.on ) return;
	checked = day;
	GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth;
	if ( day<=TorFinalDay( y , m ) && --m<1 ) { m = 12; y--; }
	Fin.season = y*100+m;
	if ( FinalLoad( Fin.season , done ) ) return;
	TorRankLoad( Fin.season );
	for ( int c=1; c<=TOR_CLASSES; c++ ) {
		int i = done[c] ? -1 : RankBest( c , used , 0 );
		if ( i>=0 ) FinalCrown( c , Rank[i].acc , Rank[i].name , Rank[i].level );
	}
	FinalMark( Fin.season , "fim" );
	TorRankLoad();
}

// every server timer (OnSever.cpp, beside Mare_Tick)
// Who went in or out hears it at once (the bar on the screen), and nobody is left behind: the map has no gate,
// so a minute after the event is over the ones still there go home.
static void TorDoorTick( int ev )
{
	static struct { char in; DWORD id, since; } Seen[CONNECTMAX];
	DWORD now = GetTickCount();
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		int on = p->lpsmSock && p->TransInfoFlag && p->smCharInfo.szName[0];
		int in = on && TorInArena( p );
		if ( in!=Seen[i].in || ( in && Seen[i].id!=p->dwObjectSerial ) ) {
			Seen[i].in = (char)in; Seen[i].id = p->dwObjectSerial; Seen[i].since = now;
			if ( on ) TorSendEvent( p );
		}
		if ( !in ) continue;
		if ( ev!=TOR_EV_NONE ) Seen[i].since = now;
		else if ( now-Seen[i].since>=60000 ) { Seen[i].since = now-50000; TorLeave( p ); }		// (again in 10 s if he could not go)
	}
}

void Torneio_Tick()
{
	static DWORD last = 0; static int lastEv = TOR_EV_NONE;
	sTOR_CFG c; SYSTEMTIME st; char msg[200]; int minutes, ev, done[TOR_CLASSES+1];
	if ( GetTickCount()-last<500 ) return;
	last = GetTickCount();
	if ( rsServerConfig.Enable_PKField<0 ) rsServerConfig.Enable_PKField = 83;		// Rival Ground
	TorConfig( &c );
	TorSayTick();
	FinalMissed();
	GetLocalTime( &st );
	if ( !Fin.on && StopDay!=TorDay() && TorDay()==TorFinalDay( st.wYear , st.wMonth ) && st.wHour*60+st.wMinute>=c.finalMin && !FinalLoad( TorMonth() , done ) )
		FinalOpen( FALSE , st.wHour*60+st.wMinute>c.finalMin ? 180 : 0 );		// late = the server was restarted: time to come back
	if ( Fin.on ) FinalTick( &c );

	ev = TorEvent( &c , &minutes );
	TorDoorTick( ev );
	if ( ev==lastEv ) return;
	msg[0] = 0;
	if ( ev==TOR_EV_SOON ) wsprintf( msg , "Torneio dos Campeoes: a Arena abre em %d min! Nivel %d ou mais: entre pelo aviso no topo da tela." , minutes , TOR_MIN_LEVEL );
	else if ( ev==TOR_EV_OPEN ) wsprintf( msg , "A Arena do Torneio esta aberta ate as %dh! Venca adversarios e ganhe Pontos de Honra." , c.to );
	else if ( ev==TOR_EV_FINAL_SOON && !Fin.rehearsal ) wsprintf( msg , "A FINAL do Torneio dos Campeoes comeca em %d min! Os 4 melhores de cada classe que estiverem na Arena lutam pelo titulo." , minutes );
	else if ( lastEv==TOR_EV_OPEN ) lstrcpy( msg , "A Arena do Torneio fechou por hoje. Sua Honra esta guardada." );
	if ( msg[0] ) TorSay( msg );
	lastEv = ev;
	for ( int i=0; i<CONNECTMAX; i++ )
		if ( rsPlayInfo[i].lpsmSock && rsPlayInfo[i].TransInfoFlag && rsPlayInfo[i].smCharInfo.szName[0] ) TorSendEvent( &rsPlayInfo[i] );
}

// Who p can fight in the arena: -1 nobody, 0 everybody but his party and clan, else his opponent's serial.
int Torneio_PkMode( rsPLAYINFO *p )
{
	sTOR_CFG c; int side; sDUEL *d; rsPLAYINFO *q;
	if ( Fin.on==2 ) {
		d = DuelOf( p , &side );
		q = ( d && d->state==2 ) ? DuelPlayer( d , 1-side ) : NULL;
		return q ? (int)q->dwObjectSerial : -1;
	}
	TorConfig( &c );
	return ( p->smCharInfo.Level>=TOR_MIN_LEVEL && TorEvent( &c , NULL )==TOR_EV_OPEN ) ? 0 : -1;
}

// Svr_Damge.cpp asks before any blow of a player on another one.
int Torneio_CanHit( rsPLAYINFO *a , rsPLAYINFO *b )
{
	if ( !TorInArena( a ) && !TorInArena( b ) ) return TRUE;
	if ( !TorInArena( a ) || !TorInArena( b ) ) return FALSE;
	int m = Torneio_PkMode( a );
	return m==0 ? Torneio_PkMode( b )==0 : m==(int)b->dwObjectSerial;
}

// A player reported that he was killed by another player (smTRANSCODE_PLAYERKILLING, OnSever.cpp).
int Aura_IsGm( rsPLAYINFO *p );		// Aura.cpp
void Torneio_OnPK( rsPLAYINFO *victim , rsPLAYINFO *killer )
{
	sTOR_CFG cfg; char msg[200];
	if ( !victim || !killer || victim==killer || !victim->szID[0] || !killer->szID[0] ) return;
	if ( !TorInArena( victim ) || !TorInArena( killer ) ) return;
	if ( Fin.on==2 ) { DuelDeath( victim , killer ); return; }
	if ( !lstrcmpi( victim->szID , killer->szID ) ) return;			// two characters of the same account
	if ( Aura_IsGm( victim ) || Aura_IsGm( killer ) ) return;		// GM accounts stay out of the ranking (Aura.cpp)
	if ( victim->smCharInfo.Level<TOR_MIN_LEVEL || killer->smCharInfo.Level<TOR_MIN_LEVEL ) return;
	if ( TorClassOf( victim )==0 || TorClassOf( killer )==0 ) return;
	TorConfig( &cfg );
	if ( TorEvent( &cfg , NULL )!=TOR_EV_OPEN ) return;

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

const char *TrajesDrop_Prime( rsPLAYINFO *p );		// TrajesDrop.cpp

// the gift box is delivered when the champion is online (pending until then)
static void TorGiveBox( rsPLAYINFO *p )
{
	sTOR_CFG cfg; sTOR_CHAMP *c = TorChampOf( p );
	if ( !c || !c->boxPending ) return;
	TorConfig( &cfg );
	// a full mailbox: what did not fit is tried again later
	if ( ( c->boxPending&2 ) && rsAddPostBoxItem( p , (char *)TrajesDrop_Prime( p ) , "Traje Prime de Campeao" ) ) { c->boxPending &= ~2; TorChampSave(); }
	if ( c->boxPending&2 ) return;
	if ( cfg.box[0] && !rsAddPostBoxItem( p , cfg.box , "Caixa dos Campeoes" ) ) return;
	c->boxPending = 0;
	TorChampSave();
	char msg[120];
	lstrcpy( msg , cfg.box[0] ? "> Torneio: a Caixa dos Campeoes e um Traje Prime estao no Distribuidor de Itens!" : "> Torneio: parabens, Campeao! Suas vantagens de 30 dias estao ativas." );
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
		mine ? mine->until-today : 0 , TorEvent( &cfg , NULL )==TOR_EV_OPEN ? 1 : 0 , TOR_MIN_LEVEL );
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
	TorSendEvent( p );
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

// Who may run the GM commands: level 2 up, or the plain level 1 of a server that names its GM
// accounts (*GM_ACCOUNT) or is a test server (*GM_CHEATS). Without either, anybody can be level 1.
static int TorGm( rsPLAYINFO *p )
{
	return p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) );
}

int Torneio_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { TorSendData( p ); return FALSE; }
	if ( !strncmp( szChatCommand , "/torneio_" , 9 ) ) {
		char *c = szChatCommand+9;
		if ( !strncmp( c , "entrar" , 6 ) ) { TorEnter( p ); return TRUE; }
		if ( !strncmp( c , "sair" , 4 ) ) { TorLeave( p ); return TRUE; }
		if ( !strncmp( c , "chaves" , 6 ) ) { SendBracket( p ); return TRUE; }
		if ( !TorGm( p ) ) return FALSE;
		if ( !strncmp( c , "ensaio" , 6 ) ) { FinalOpen( TRUE , 60 ); return TRUE; }
		if ( !strncmp( c , "final" , 5 ) ) { FinalOpen( FALSE , 60 ); return TRUE; }
		if ( !strncmp( c , "parar" , 5 ) ) { FinalStop(); return TRUE; }
		return FALSE;
	}
	if ( !strncmp( szChatCommand , "/coroar" , 7 ) && ( szChatCommand[7]==' ' || !szChatCommand[7] ) ) {
		if ( !TorGm( p ) ) return FALSE;
		TorCrownCommand( p , szChatCommand+7 );
		return TRUE;
	}
	return FALSE;
}
