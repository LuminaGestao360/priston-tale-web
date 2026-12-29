// Pvp.cpp - PvP for honor: the duel, the Arena by level range, the Zona de Guerra and its Procurados. See pvp.md.
// Server side; the page's window is pvp.js in the site. The Torneio dos Campeoes has its own file (Torneio.cpp).
//
//   Duel    /duelo asks another player, anywhere. Both are taken to the PVP arena (field 94, a copy of Rival Ground),
//           fight, and go back to where they were. Gold may be bet (each side pays before, the winner takes both).
//   Arena   a queue by level range, 1 against 1 or 3 against 3, on the same map. Points, 30-day season, four ranks.
//   Guerra  at fixed hours two maps open where everybody can hurt everybody: more EXP, drops and gold, and a boss.
//           Who kills 5 without falling becomes Procurado: a price on his head and his place on everybody's map.
// Nobody loses EXP, gold or items by falling on these maps (IsPkField, netplay.cpp), and the bonus of pets, wings,
// auras and costumes is off there (sinCostumeBonus_Here, sinInvenTory.cpp).
//
// Pvp.txt beside server.exe (read again every minute) has the levels, hours and prizes. Data, in DataServer\Pvp:
//   temporada-YYYYMM.txt  one fighter per line      campeoes.txt  the last season's champions
//   apostas.txt           gold paid for a duel that is not over: given back when the server starts again
//
// Page lines (';' between the values; the answer to /pvp_dados, some also when they change):
//   #PTDAILY|PVP|S|band;min;max;points;rank;place;wins;losses;duelW;duelL;war;kills;deaths;bounties;daysLeft;betMax;duelLevel;arenaLevel;blocked
//   #PTDAILY|PVP|Q|kind;seconds;waiting 1x1;waiting 3x3          my queue: 0 none, 1 = 1x1, 3 = 3x3 (waiting = of my range)
//   #PTDAILY|PVP|D|way;name;class;level;bet;seconds              an invitation: in, out, or none
//   #PTDAILY|PVP|L|kind;state;seconds;side;scoreA;scoreB;bet;names A;names B;result;points
//        my match. kind 0 duel, 1, 3; state 0 none, 1 paying the bet, 2 called, 3 get ready, 4 fight, 5 over;
//        names with ','; result 1 won, 2 lost, 3 called off
//   #PTDAILY|PVP|W|zone;state;minutes;where;min;max;name;next hour;exp;drop;gold     state 0 closed, 1 soon, 2 open; where 1 = inside
//   #PTDAILY|PVP|P|name;field;x;z;streak;price                   the Procurados of my zone, then "P|"
//   #PTDAILY|PVP|B|field;x;z;alive;life;name                     the boss of my zone; alive 0 not yet, 1 there, 2 fell
//   #PTDAILY|PVP|C|kind;band;name;class;points                   last season's champions (kind 1 arena, 2 war)
//   #PTDAILY|PVP|R|kind;band;place;name;class;level;points;rank  /pvp_ranking, then "R|"
//   #PTDAILY|PVP|K|name;class;level                              players near me who may be challenged, then "K|"
//   #PTDAILY|PVP|N|text                                          a notice for the window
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
#include "..\\pvpfield.h"
#include "onserver.h"
#include "Guarda.h"

extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp
extern rsPLAYINFO *FindUserFromName( char *szName );
void Chefes_Grand( smCHAR *c );			// Chefes.cpp: as big as a boss of the whole map
extern smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );
extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );
int rsSendMoneyToUser( rsPLAYINFO *lpPlayInfo , int Money );
void Oferenda_AddLemb( const char *szID , int add );	// Oferenda.cpp
void Titulo_Refresh( rsPLAYINFO *p );					// Titulo.cpp
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp
int Torneio_CanHit( rsPLAYINFO *a , rsPLAYINFO *b );	// Torneio.cpp

#define PVP_BANDS		8
#define PVP_HOURS		8
#define PVP_CLASSES		11
#define PVP_REC_MAX		4000
#define PVP_PAIR_DAY	3			// times a day that beating the same account counts
#define PVP_TEAM		3
#define PVP_RANK_SILVER	200
#define PVP_RANK_GOLD	500
#define PVP_WANTED		5			// kills in a row that make a Procurado
#define PVP_DAY			86400

static const char *Dir = "DataServer\\Pvp";

// ---- settings ----------------------------------------------------------------------------------
struct sPVP_CFG {
	int duelOn, duelLevel, betMax;
	int arenaOn, bandMin[PVP_BANDS], bandMax[PVP_BANDS], bands;
	int warOn, hours[PVP_HOURS], hourCount, warLength, warExp, warDrop, warGold;
	int zoneMin[2], zoneMax[2];
	int damage, attack[PVP_CLASSES+1], defense[PVP_CLASSES+1];		// percent
	int prize[4];		// Lembrancas at the end of a season: bronze, silver, gold, champion
	int bossPrize, priceBase, priceStep, priceMax;
};
static sPVP_CFG Cfg;

static const struct { int field, x, z; const char *name, *boss; } Zone[2] = {
	{ PVP_FIELD_WAR1 , -128020 , -17355 , "Ricarten Esquecida" , "Carrasco Sombrio" },
	{ PVP_FIELD_WAR2 , -96528 , -23568 , "Castelo Esquecido" , "Rei Sem Nome" },
};

static void Config()
{
	static DWORD last = 0; static int read = 0;
	char line[200], k[32]; FILE *fp; int a, b, c;
	if ( read && GetTickCount()-last<60000 ) return;
	read = 1; last = GetTickCount();
	sPVP_CFG n;
	ZeroMemory( &n , sizeof(n) );
	n.duelOn = n.arenaOn = n.warOn = 1; n.duelLevel = 10; n.betMax = 1000000;
	n.warLength = 40; n.warExp = 40; n.warDrop = 50; n.warGold = 30;
	n.zoneMin[0] = 40; n.zoneMax[0] = 99; n.zoneMin[1] = 100; n.zoneMax[1] = 999;
	n.damage = 100;
	for ( a=0; a<=PVP_CLASSES; a++ ) n.attack[a] = n.defense[a] = 100;
	n.prize[0] = 30; n.prize[1] = 100; n.prize[2] = 250; n.prize[3] = 500;
	n.bossPrize = 30; n.priceBase = 50; n.priceStep = 10; n.priceMax = 150;
	fp = fopen( "Pvp.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			char *s = line;
			if ( (unsigned char)s[0]==0xEF ) s += 3;		// UTF-8 mark
			if ( s[0]=='/' || s[0]=='#' || sscanf( s , "%31s" , k )!=1 ) continue;
			int got = sscanf( s , "%*s %d %d %d" , &a , &b , &c );
			if ( !lstrcmpi( k , "guerra_horas" ) ) {
				n.hourCount = 0;
				for ( char *t=strtok( s+12 , " \t\r\n" ); t && n.hourCount<PVP_HOURS; t=strtok( NULL , " \t\r\n" ) ) {
					a = atoi( t );
					if ( a>=0 && a<=23 ) n.hours[n.hourCount++] = a;
				}
				continue;
			}
			if ( got<1 || a<0 ) continue;
			if ( !lstrcmpi( k , "duelo" ) ) n.duelOn = a;
			else if ( !lstrcmpi( k , "duelo_nivel" ) ) n.duelLevel = a;
			else if ( !lstrcmpi( k , "aposta_max" ) ) n.betMax = a>50000000 ? 50000000 : a;
			else if ( !lstrcmpi( k , "arena" ) ) n.arenaOn = a;
			else if ( !lstrcmpi( k , "faixa" ) && got>=2 && b>=a && n.bands<PVP_BANDS ) { n.bandMin[n.bands] = a; n.bandMax[n.bands++] = b; }
			else if ( !lstrcmpi( k , "guerra" ) ) n.warOn = a;
			else if ( !lstrcmpi( k , "guerra_duracao" ) && a>=5 && a<=55 ) n.warLength = a;
			else if ( !lstrcmpi( k , "guerra_bonus" ) && got==3 && a<=300 && b>=0 && b<=300 && c>=0 && c<=300 ) { n.warExp = a; n.warDrop = b; n.warGold = c; }
			else if ( !lstrcmpi( k , "guerra_nivel" ) && got==3 && a>=1 && a<=2 && c>=b ) { n.zoneMin[a-1] = b; n.zoneMax[a-1] = c; }
			else if ( !lstrcmpi( k , "dano" ) && a>=10 && a<=500 ) n.damage = a;
			else if ( !lstrcmpi( k , "classe" ) && got==3 && a>=1 && a<=PVP_CLASSES && b>=10 && b<=500 && c>=10 && c<=500 ) { n.attack[a] = b; n.defense[a] = c; }
			else if ( !lstrcmpi( k , "premio" ) && got>=2 && a>=1 && a<=4 && b>=0 && b<=5000 ) n.prize[a-1] = b;
			else if ( !lstrcmpi( k , "chefe" ) && a<=1000 ) n.bossPrize = a;
			else if ( !lstrcmpi( k , "recompensa" ) && got==3 && b>=0 && c>=0 ) { n.priceBase = a; n.priceStep = b; n.priceMax = c; }
		}
		fclose( fp );
	}
	if ( !n.bands ) {
		static const int d[6][2] = { { 40,59 }, { 60,79 }, { 80,99 }, { 100,119 }, { 120,139 }, { 140,999 } };
		for ( a=0; a<6; a++ ) { n.bandMin[a] = d[a][0]; n.bandMax[a] = d[a][1]; }
		n.bands = 6;
	}
	if ( !n.hourCount ) { n.hours[0] = 18; n.hours[1] = 23; n.hourCount = 2; }
	Cfg = n;
}

static int BandOf( int level )
{
	for ( int i=0; i<Cfg.bands; i++ ) if ( level>=Cfg.bandMin[i] && level<=Cfg.bandMax[i] ) return i;
	return -1;
}

// ---- helpers -----------------------------------------------------------------------------------
static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }
static int FieldOf( rsPLAYINFO *p ) { return (int)p->Position.Area; }
static int ZoneOf( int field ) { return field==Zone[0].field ? 0 : field==Zone[1].field ? 1 : -1; }
int Pvp_IsField( int field ) { return PVP_IS_FIELD( field ) || ( rsServerConfig.Enable_PKField>=0 && field==rsServerConfig.Enable_PKField ); }

static void Say( rsPLAYINFO *p , const char *line ) { if ( Ready( p ) ) SendQuickMessage2( p , (char *)line ); }
static void Notice( rsPLAYINFO *p , const char *text )
{
	char msg[240];
	wsprintf( msg , "#PTDAILY|PVP|N|%s" , text );
	Say( p , msg );
	wsprintf( msg , "> PVP: %s" , text );
	Say( p , msg );
}

// Notices to the whole server, one at a time so that each can be read.
static char NewsText[16][200];
static int NewsIn = 0, NewsOut = 0;
static void News( const char *text ) { if ( NewsIn-NewsOut<16 ) lstrcpyn( NewsText[NewsIn++ & 15] , text , 200 ); }
static void NewsTick()
{
	static DWORD last = 0;
	if ( NewsIn==NewsOut || ( last && GetTickCount()-last<6000 ) ) return;
	last = GetTickCount();
	rsSetNoticeMessage( NewsText[NewsOut++ & 15] );
}

static rsPLAYINFO *Online( const char *name , const char *acc )
{
	rsPLAYINFO *p = name[0] ? FindUserFromName( (char *)name ) : NULL;
	return ( Ready( p ) && !lstrcmpi( p->szID , acc ) ) ? p : NULL;
}

static int DayNumber()
{
	SYSTEMTIME st; GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + st.wDay;
}

static void Warp( rsPLAYINFO *p , int field , int x , int z )		// x, z in fixed point
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.code = smTRANSCODE_WARPFIELD;
	t.size = sizeof( smTRANS_COMMAND );
	t.WParam = field; t.SParam = x; t.LParam = z;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	p->Position.x = x; p->Position.z = z;
}

static void WarpHome( rsPLAYINFO *p )
{
	sFIELD *f = &sField[ JOB_IS_TEMPSKRON( p->smCharInfo.JOB_CODE ) ? START_FIELD_NUM : START_FIELD_MORYON ];
	if ( f->StartPointCnt>0 ) Warp( p , f->FieldCode , f->StartPoint[0].x*fONE , f->StartPoint[0].y*fONE );
	else Warp( p , f->FieldCode , f->cX*fONE , f->cZ*fONE );
}

// NULL if p can be taken somewhere else now, else why not
static const char *CantMove( rsPLAYINFO *p )
{
	if ( p->smCharInfo.Life[0]<=0 ) return "levante-se antes.";
	if ( p->EventMode ) return "termine o evento em que voce esta.";
	if ( Pvp_IsField( FieldOf( p ) ) ) return "saia primeiro do mapa de PVP em que voce esta.";
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z );
	if ( a && a->lpField && ( a->lpField->State==FIELD_STATE_CASTLE || a->lpField->FieldCode==QUEST_ARENA_FIELD || rsIsSodField( a->lpField->FieldCode ) ) )
		return "volte a uma cidade antes.";
	return NULL;
}

// ---- the season --------------------------------------------------------------------------------
struct sPVP_REC {
	char acc[32], name[32];
	int cls, level;
	int points, wins, losses, duelW, duelL;		// Arena and duels
	int war, kills, deaths, bounties;			// Zona de Guerra
};
static sPVP_REC *Rec = NULL;
static int RecCount = 0, Season = 0, RecDirty = 0;

struct sPVP_CHAMP { int kind, band, cls, points; char acc[32], name[32], title[48]; };		// kind 1 Arena, 2 war
static sPVP_CHAMP Champ[PVP_BANDS+2];
static int ChampCount = 0, ChampLoaded = 0;

static int SeasonNow() { SYSTEMTIME st; GetLocalTime( &st ); return st.wYear*100+st.wMonth; }
static int SeasonDaysLeft()
{
	SYSTEMTIME st; GetLocalTime( &st );
	static const int days[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
	int n = days[st.wMonth-1];
	if ( st.wMonth==2 && st.wYear%4==0 && ( st.wYear%100 || st.wYear%400==0 ) ) n++;
	return n-st.wDay+1;
}

static void SeasonFile( int season , char *out )
{
	CreateDirectory( Dir , NULL );
	wsprintf( out , "%s\\temporada-%d.txt" , Dir , season );
}

static void RecLoad( int season )
{
	char file[128], line[300]; FILE *fp;
	if ( !Rec ) Rec = new sPVP_REC[PVP_REC_MAX];
	Season = season; RecCount = 0; RecDirty = 0;
	SeasonFile( season , file );
	fp = fopen( file , "r" );
	if ( !fp ) return;
	while ( RecCount<PVP_REC_MAX && fgets( line , sizeof(line) , fp ) ) {
		sPVP_REC *r = &Rec[RecCount];
		ZeroMemory( r , sizeof(*r) );
		if ( sscanf( line , "%31[^\t]\t%31[^\t]\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d" , r->acc , r->name , &r->cls , &r->level , &r->points , &r->wins , &r->losses ,
			&r->duelW , &r->duelL , &r->war , &r->kills , &r->deaths , &r->bounties )==13 ) RecCount++;
	}
	fclose( fp );
}

static void RecSave()
{
	char file[128]; FILE *fp;
	if ( !RecDirty || !Season ) return;
	SeasonFile( Season , file );
	fp = Guarda_Abrir( file );
	if ( !fp ) return;
	for ( int i=0; i<RecCount; i++ ) {
		sPVP_REC *r = &Rec[i];
		fprintf( fp , "%s\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n" , r->acc , r->name , r->cls , r->level , r->points , r->wins , r->losses ,
			r->duelW , r->duelL , r->war , r->kills , r->deaths , r->bounties );
	}
	if ( Guarda_Fechar( fp , file ) ) RecDirty = 0;
}

static sPVP_REC *RecOf( const char *acc , const char *name )
{
	for ( int i=0; i<RecCount; i++ ) if ( !lstrcmpi( Rec[i].name , name ) && !lstrcmpi( Rec[i].acc , acc ) ) return &Rec[i];
	return NULL;
}
static sPVP_REC *RecFor( rsPLAYINFO *p )		// makes it
{
	sPVP_REC *r = RecOf( p->szID , p->smCharInfo.szName );
	if ( !r ) {
		if ( RecCount>=PVP_REC_MAX ) return NULL;
		r = &Rec[RecCount++];
		ZeroMemory( r , sizeof(*r) );
		lstrcpyn( r->acc , p->szID , 32 ); lstrcpyn( r->name , p->smCharInfo.szName , 32 );
	}
	r->cls = (int)p->smCharInfo.JOB_CODE; r->level = p->smCharInfo.Level;
	RecDirty = 1;
	return r;
}

static int WarZoneOfLevel( int level )
{
	for ( int i=0; i<2; i++ ) if ( level>=Cfg.zoneMin[i] && level<=Cfg.zoneMax[i] ) return i;
	return -1;
}
// the value a ranking is sorted by, -1 if r is not in that ranking
static int RankValue( sPVP_REC *r , int kind , int band )
{
	if ( kind==1 ) return BandOf( r->level )==band && r->wins+r->losses>0 ? r->points : -1;
	return WarZoneOfLevel( r->level )==band && r->war>0 ? r->war : -1;
}
static int PlaceOf( sPVP_REC *r , int kind , int band )
{
	int mine = RankValue( r , kind , band ), pos = 1;
	if ( mine<0 ) return 0;
	for ( int i=0; i<RecCount; i++ ) if ( RankValue( &Rec[i] , kind , band )>mine ) pos++;
	return pos;
}
// 0 Bronze, 1 Prata, 2 Ouro, 3 Campeao (the first of the range, once he has Ouro)
static int RankOf( sPVP_REC *r )
{
	if ( r->points<PVP_RANK_SILVER ) return 0;
	if ( r->points<PVP_RANK_GOLD ) return 1;
	return PlaceOf( r , 1 , BandOf( r->level ) )==1 ? 3 : 2;
}

static void ChampLoad()
{
	char file[128], line[300]; FILE *fp;
	if ( ChampLoaded ) return;
	ChampLoaded = 1; ChampCount = 0;
	wsprintf( file , "%s\\campeoes.txt" , Dir );
	fp = fopen( file , "r" );
	if ( !fp ) return;
	while ( ChampCount<PVP_BANDS+2 && fgets( line , sizeof(line) , fp ) ) {
		sPVP_CHAMP *c = &Champ[ChampCount];
		if ( sscanf( line , "%d\t%d\t%d\t%d\t%31[^\t]\t%31[^\t]\t%47[^\r\n]" , &c->kind , &c->band , &c->cls , &c->points , c->acc , c->name , c->title )==7 ) ChampCount++;
	}
	fclose( fp );
}

static void ChampAdd( int kind , int band , const char *title )
{
	int best = -1, top = 0;
	for ( int i=0; i<RecCount; i++ ) {
		int v = RankValue( &Rec[i] , kind , band );
		if ( v>top && ( kind==2 || v>=PVP_RANK_GOLD ) ) { top = v; best = i; }
	}
	if ( best<0 || ChampCount>=PVP_BANDS+2 ) return;
	sPVP_CHAMP *c = &Champ[ChampCount++];
	c->kind = kind; c->band = band; c->cls = Rec[best].cls; c->points = top;
	lstrcpyn( c->acc , Rec[best].acc , 32 ); lstrcpyn( c->name , Rec[best].name , 32 ); lstrcpyn( c->title , title , 48 );
}

// The season that ended: its champions, and the Lembrancas of everybody who fought in the Arena.
static void SeasonClose()
{
	char file[128], t[48], msg[200]; FILE *fp;
	ChampLoaded = 1; ChampCount = 0;
	for ( int b=0; b<Cfg.bands; b++ ) {
		if ( Cfg.bandMax[b]<999 ) wsprintf( t , "Campeao da Arena %d-%d" , Cfg.bandMin[b] , Cfg.bandMax[b] );
		else wsprintf( t , "Campeao da Arena %d+" , Cfg.bandMin[b] );
		ChampAdd( 1 , b , t );
	}
	ChampAdd( 2 , 0 , "Senhor de Ricarten Esquecida" );
	ChampAdd( 2 , 1 , "Senhor do Castelo Esquecido" );
	// written before the prizes: a crash in the middle must not pay twice
	CreateDirectory( Dir , NULL );
	wsprintf( file , "%s\\campeoes.txt" , Dir );
	fp = Guarda_Abrir( file );
	if ( fp ) {
		for ( int i=0; i<ChampCount; i++ )
			fprintf( fp , "%d\t%d\t%d\t%d\t%s\t%s\t%s\n" , Champ[i].kind , Champ[i].band , Champ[i].cls , Champ[i].points , Champ[i].acc , Champ[i].name , Champ[i].title );
		Guarda_Fechar( fp , file );
	}
	wsprintf( file , "%s\\paga-%d.txt" , Dir , Season );
	fp = fopen( file , "r" );
	if ( fp ) { fclose( fp ); return; }
	fp = fopen( file , "w" );
	if ( !fp ) return;
	fprintf( fp , "paga\n" );
	fclose( fp );
	for ( int i=0; i<RecCount; i++ ) {
		if ( Rec[i].wins+Rec[i].losses<5 ) continue;		// at least five matches
		Oferenda_AddLemb( Rec[i].acc , Cfg.prize[RankOf( &Rec[i] )] );
	}
	for ( int i=0; i<ChampCount; i++ ) {
		if ( Champ[i].kind==2 ) Oferenda_AddLemb( Champ[i].acc , Cfg.prize[3] );
		wsprintf( msg , "PVP: %s e o novo %s!" , Champ[i].name , Champ[i].title );
		News( msg );
	}
}

static void SeasonTick()
{
	static DWORD saved = 0;
	int now = SeasonNow();
	if ( !Season ) {			// the server has just started: a month may have ended while it was off
		char file[128]; FILE *fp; int last = now%100==1 ? now-89 : now-1;
		wsprintf( file , "%s\\paga-%d.txt" , Dir , last );
		fp = fopen( file , "r" );
		if ( fp ) fclose( fp );
		else { RecLoad( last ); if ( RecCount ) SeasonClose(); }
		RecLoad( now );
		ChampLoaded = 0; ChampLoad();
	}
	else if ( Season!=now ) { RecSave(); SeasonClose(); RecLoad( now ); }
	if ( RecDirty && GetTickCount()-saved>10000 ) { saved = GetTickCount(); RecSave(); }
}

// ---- the same opponent again and again gives nothing ----
struct sPVP_PAIR { char k[32], v[32]; int day, n, war; };
static sPVP_PAIR Pair[1024];
static int PairNext = 0;
static int PairCount( const char *k , const char *v , int war )		// counts this one too; the Arena and the war count apart
{
	int today = DayNumber();
	for ( int i=0; i<1024; i++ )
		if ( Pair[i].day==today && Pair[i].war==war && !lstrcmpi( Pair[i].k , k ) && !lstrcmpi( Pair[i].v , v ) ) return ++Pair[i].n;
	sPVP_PAIR *p = &Pair[PairNext++ & 1023];
	lstrcpyn( p->k , k , 32 ); lstrcpyn( p->v , v , 32 );
	p->day = today; p->n = 1; p->war = war;
	return 1;
}

// ---- bets: the gold already paid ---------------------------------------------------------------
struct sPVP_PAID { char acc[32], name[32]; int gold, match; };		// match 0 = to be given back
#define PAID_MAX 256
static sPVP_PAID Paid[PAID_MAX];
static int PaidLoaded = 0;

static void PaidSave()
{
	char file[128]; FILE *fp;
	CreateDirectory( Dir , NULL );
	wsprintf( file , "%s\\apostas.txt" , Dir );
	fp = Guarda_Abrir( file );
	if ( !fp ) return;
	for ( int i=0; i<PAID_MAX; i++ ) if ( Paid[i].gold>0 ) fprintf( fp , "%s\t%s\t%d\n" , Paid[i].acc , Paid[i].name , Paid[i].gold );
	Guarda_Fechar( fp , file );
}
static void PaidLoad()
{
	char file[128], line[160]; FILE *fp; int n = 0;
	if ( PaidLoaded ) return;
	PaidLoaded = 1;
	wsprintf( file , "%s\\apostas.txt" , Dir );
	fp = fopen( file , "r" );
	if ( !fp ) return;
	while ( n<PAID_MAX && fgets( line , sizeof(line) , fp ) )
		if ( sscanf( line , "%31[^\t]\t%31[^\t]\t%d" , Paid[n].acc , Paid[n].name , &Paid[n].gold )==3 && Paid[n].gold>0 ) { Paid[n].match = 0; n++; }
		else Paid[n].gold = 0;
	fclose( fp );
}
static int PaidAdd( const char *acc , const char *name , int gold , int match )
{
	for ( int i=0; i<PAID_MAX; i++ ) if ( Paid[i].gold<=0 ) {
		lstrcpyn( Paid[i].acc , acc , 32 ); lstrcpyn( Paid[i].name , name , 32 ); Paid[i].gold = gold; Paid[i].match = match;
		PaidSave();
		return TRUE;
	}
	return FALSE;
}
// The bets of a match: all to the winner, or (acc NULL) each one back to who paid it. Given out by PaidTick.
static void PaidClose( int match , const char *acc , const char *name )
{
	int any = 0;
	for ( int i=0; i<PAID_MAX; i++ ) if ( Paid[i].gold>0 && Paid[i].match==match ) {
		if ( acc ) { lstrcpyn( Paid[i].acc , acc , 32 ); lstrcpyn( Paid[i].name , name , 32 ); }
		Paid[i].match = 0; any = 1;
	}
	if ( any ) PaidSave();
}
static void PaidTick()
{
	static struct { DWORD id, since; } Here[PAID_MAX];
	char msg[120];
	PaidLoad();
	for ( int i=0; i<PAID_MAX; i++ ) {
		if ( Paid[i].gold<=0 || Paid[i].match ) continue;
		rsPLAYINFO *p = Online( Paid[i].name , Paid[i].acc );
		if ( !p ) { Here[i].id = 0; continue; }
		if ( Here[i].id!=p->dwObjectSerial ) { Here[i].id = p->dwObjectSerial; Here[i].since = GetTickCount(); }
		if ( GetTickCount()-Here[i].since<3000 ) continue;		// (just came in: his game is still loading)
		int gold = Paid[i].gold;
		Paid[i].gold = 0; Here[i].id = 0;
		PaidSave();					// before giving it: never twice
		rsSendMoneyToUser( p , gold );
		wsprintf( msg , "voce recebeu %d de gold da aposta do duelo." , gold );
		Notice( p , msg );
	}
}

// ---- matches: the duel and the Arena -----------------------------------------------------------
#define M_PAY		1		// waiting for both bets
#define M_CALLED	2		// "you will be taken to the arena"
#define M_READY		3
#define M_FIGHT		4
#define M_OVER		5
struct sPVP_SEAT {
	char acc[32], name[32]; int cls, level;
	int field, x, z;				// where he was
	int moved, home, paid, out;		// taken there / taken back / his bet is here / he left
	DWORD gone, tried;
};
struct sPVP_MATCH {
	int state, id, kind, n, bet, spot, winner;		// kind 0 duel, 1, 3; winner -1 = called off
	int band, score[2];
	DWORD since;
	sPVP_SEAT seat[2][PVP_TEAM];
};
#define MATCH_MAX	32
static sPVP_MATCH Match[MATCH_MAX];
static int MatchId = 0;

#define MS_PAY		20000
#define MS_CALLED	8000
#define MS_READY	10000
#define MS_LATE		25000		// more time for who is still loading the map
#define MS_GONE		15000		// out of the arena or offline for this long: he left
#define MS_OVER		6000
#define DUEL_SECONDS	180
#define TEAM_SECONDS	300
#define TEAM_FALLS		10

// flat, clear ground of the arena (tools/pvp/arena.py moves the map); the first four are wide enough for six
static const int Spot[][2] = { { 173904 , -23856 }, { 177888 , -23904 }, { 175920 , -21360 }, { 176112 , -27120 }, { 175920 , -24048 },
	{ 172992 , -25920 }, { 172944 , -22128 }, { 179040 , -25824 }, { 178800 , -21840 } };
#define SPOTS		( (int)( sizeof(Spot)/sizeof(Spot[0]) ) )
#define TEAM_SPOTS	4

static rsPLAYINFO *SeatPlayer( sPVP_SEAT *s ) { return Online( s->name , s->acc ); }

static sPVP_MATCH *MatchOf( const char *acc , const char *name , int *side , int *at )
{
	for ( int i=0; i<MATCH_MAX; i++ ) {
		if ( !Match[i].state ) continue;
		for ( int s=0; s<2; s++ ) for ( int k=0; k<Match[i].n; k++ )
			if ( !lstrcmpi( Match[i].seat[s][k].name , name ) && !lstrcmpi( Match[i].seat[s][k].acc , acc ) && !Match[i].seat[s][k].home ) {
				if ( side ) *side = s;
				if ( at ) *at = k;
				return &Match[i];
			}
	}
	return NULL;
}
static sPVP_MATCH *MatchOf( rsPLAYINFO *p , int *side , int *at ) { return MatchOf( p->szID , p->smCharInfo.szName , side , at ); }

static int MatchSeconds( sPVP_MATCH *m )
{
	int all = m->state==M_PAY ? MS_PAY : m->state==M_CALLED ? MS_CALLED : m->state==M_READY ? MS_READY : m->state==M_FIGHT ? ( m->kind==3 ? TEAM_SECONDS : DUEL_SECONDS )*1000 : MS_OVER;
	int left = all-(int)( GetTickCount()-m->since );
	return left>0 ? ( left+999 )/1000 : 0;
}

static void MatchLine( sPVP_MATCH *m , int side , int at , int points )
{
	char msg[256], names[2][110];
	for ( int s=0; s<2; s++ ) {
		names[s][0] = 0;
		for ( int k=0; k<m->n; k++ ) { if ( k ) lstrcat( names[s] , "," ); lstrcat( names[s] , m->seat[s][k].name ); }
	}
	int result = m->state!=M_OVER ? 0 : m->winner<0 ? 3 : m->winner==side ? 1 : 2;
	wsprintf( msg , "#PTDAILY|PVP|L|%d;%d;%d;%d;%d;%d;%d;%s;%s;%d;%d" , m->kind , m->state , MatchSeconds( m ) , side , m->score[0] , m->score[1] , m->bet ,
		names[0] , names[1] , result , points );
	Say( SeatPlayer( &m->seat[side][at] ) , msg );
}
static void MatchTell( sPVP_MATCH *m ) { for ( int s=0; s<2; s++ ) for ( int k=0; k<m->n; k++ ) MatchLine( m , s , k , 0 ); }

static sPVP_MATCH *MatchNew( int kind , int n )
{
	for ( int i=0; i<MATCH_MAX; i++ ) if ( !Match[i].state ) {
		sPVP_MATCH *m = &Match[i];
		ZeroMemory( m , sizeof(*m) );
		m->id = ++MatchId; m->kind = kind; m->n = n; m->spot = -1; m->winner = -1;
		m->since = GetTickCount();
		return m;
	}
	return NULL;
}
static void Seat( sPVP_MATCH *m , int side , int at , rsPLAYINFO *p )
{
	sPVP_SEAT *s = &m->seat[side][at];
	lstrcpyn( s->acc , p->szID , 32 ); lstrcpyn( s->name , p->smCharInfo.szName , 32 );
	s->cls = (int)p->smCharInfo.JOB_CODE; s->level = p->smCharInfo.Level;
}

static int FreeSpot( int kind )
{
	int from = kind==3 ? 0 : SPOTS-1, to = kind==3 ? TEAM_SPOTS : -1, step = kind==3 ? 1 : -1;		// the pairs leave the wide ones for the teams
	for ( int s=from; s!=to; s+=step ) {
		int busy = 0;
		for ( int i=0; i<MATCH_MAX; i++ ) if ( Match[i].state>=M_CALLED && Match[i].spot==s ) busy = 1;
		if ( !busy ) return s;
	}
	return -1;
}

static void SeatWarp( sPVP_MATCH *m , int side , int at , rsPLAYINFO *p )
{
	int x = Spot[m->spot][0] + ( m->n>1 ? ( at-1 )*70 : 0 ), z = Spot[m->spot][1] + ( side ? 150 : -150 );
	Warp( p , PVP_FIELD_ARENA , x*fONE , z*fONE );
}

// The match ends. winner -1 = called off (bets go back, no points).
static void MatchEnd( sPVP_MATCH *m , int winner )
{
	int had = m->state;
	m->winner = winner; m->state = M_OVER; m->since = GetTickCount();
	if ( winner<0 ) {
		PaidClose( m->id , NULL , NULL );
		MatchTell( m );
		return;
	}
	sPVP_SEAT *w0 = &m->seat[winner][0];
	if ( m->bet>0 ) PaidClose( m->id , w0->acc , w0->name );
	// winners count each opponent; one who is new today is enough for the points
	int fresh = 0;
	for ( int k=0; k<m->n && m->kind; k++ ) for ( int o=0; o<m->n; o++ )
		if ( PairCount( m->seat[winner][k].acc , m->seat[1-winner][o].acc , 0 )<=PVP_PAIR_DAY ) fresh = 1;
	for ( int s=0; s<2; s++ ) for ( int k=0; k<m->n; k++ ) {
		sPVP_SEAT *t = &m->seat[s][k];
		rsPLAYINFO *p = SeatPlayer( t );
		sPVP_REC *r = p ? RecFor( p ) : RecOf( t->acc , t->name );
		int pts = 0;
		if ( r && !( p && Aura_IsGm( p ) ) ) {
			RecDirty = 1;
			if ( m->kind==0 ) { if ( s==winner ) r->duelW++; else r->duelL++; }
			else {
				if ( s==winner ) r->wins++; else r->losses++;
				if ( s!=winner ) pts = r->points<10 ? -r->points : -10;
				else if ( fresh && had==M_FIGHT && !t->out ) pts = 20;		// not against who did not come, nor for who left his team
				r->points += pts;
			}
		}
		MatchLine( m , s , k , pts );
	}
	if ( m->kind==0 && m->bet>0 ) {
		char msg[200];
		wsprintf( msg , "Duelo: %s venceu %s e levou %d de gold!" , w0->name , m->seat[1-winner][0].name , m->bet*2 );
		News( msg );
	}
}

static int LifePercent( sPVP_MATCH *m , int side )
{
	int sum = 0;
	for ( int k=0; k<m->n; k++ ) {
		rsPLAYINFO *p = SeatPlayer( &m->seat[side][k] );
		if ( p && !m->seat[side][k].out && p->smCharInfo.Life[1]>0 ) sum += p->smCharInfo.Life[0]*1000/p->smCharInfo.Life[1];
	}
	return sum;
}

static void QueueBack( rsPLAYINFO *p , int kind );		// below

// The match was called and somebody can't come. The others did nothing wrong: in the Arena they are the first of the queue again.
static void MatchCallOff( sPVP_MATCH *m )
{
	MatchEnd( m , -1 );
	if ( !m->kind ) return;
	for ( int s=0; s<2; s++ ) for ( int k=0; k<m->n; k++ ) m->seat[s][k].home = 1;		// free, or the queue drops them
	for ( int s=0; s<2; s++ ) for ( int k=0; k<m->n; k++ ) {
		rsPLAYINFO *p = SeatPlayer( &m->seat[s][k] );
		if ( p && !CantMove( p ) ) QueueBack( p , m->kind );
	}
}

static void MatchTick( sPVP_MATCH *m )
{
	DWORD now = GetTickCount(), t = now-m->since;
	int s, k, in[2] = { 0 , 0 };
	if ( m->state==M_PAY ) {
		if ( m->seat[0][0].paid && m->seat[1][0].paid ) { m->state = M_CALLED; m->since = now; m->spot = -1; MatchTell( m ); }
		else if ( t>MS_PAY || !SeatPlayer( &m->seat[0][0] ) || !SeatPlayer( &m->seat[1][0] ) ) {
			for ( s=0; s<2; s++ ) { m->seat[s][0].home = 0; Notice( SeatPlayer( &m->seat[s][0] ) , "a aposta nao foi paga pelos dois. Duelo cancelado, o gold volta." ); }
			MatchEnd( m , -1 );
		}
		return;
	}
	if ( m->state==M_CALLED ) {
		if ( m->spot<0 ) {			// no place free: they wait a little more
			m->spot = FreeSpot( m->kind );
			if ( m->spot<0 ) { m->since = now; return; }
		}
		if ( t<MS_CALLED ) return;
		for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ ) {
			sPVP_SEAT *q = &m->seat[s][k];
			rsPLAYINFO *p = SeatPlayer( q );
			const char *why = p ? CantMove( p ) : "saiu do jogo.";
			if ( why ) {
				char msg[160];
				if ( p ) Notice( p , why );
				wsprintf( msg , "%s nao pode ir a arena agora. Partida cancelada." , q->name );
				for ( int a=0; a<2; a++ ) for ( int b=0; b<m->n; b++ ) Notice( SeatPlayer( &m->seat[a][b] ) , msg );
				MatchCallOff( m );
				return;
			}
		}
		for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ ) {
			sPVP_SEAT *q = &m->seat[s][k];
			rsPLAYINFO *p = SeatPlayer( q );
			q->field = FieldOf( p ); q->x = p->Position.x; q->z = p->Position.z;
			q->moved = 1; q->gone = now;
			SeatWarp( m , s , k , p );
		}
		m->state = M_READY; m->since = now;
		MatchTell( m );
		return;
	}
	if ( m->state==M_OVER ) {
		int left = 0;
		for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ ) {
			sPVP_SEAT *q = &m->seat[s][k];
			if ( q->home ) continue;
			rsPLAYINFO *p = SeatPlayer( q );
			if ( !q->moved || !p || ( FieldOf( p )!=PVP_FIELD_ARENA && q->tried ) ) { if ( !q->moved || t>MS_OVER ) q->home = 1; else left++; continue; }
			if ( t>=MS_OVER && p->smCharInfo.Life[0]>0 && ( !q->tried || now-q->tried>10000 ) ) {		// (who fell is getting up)
				q->tried = now ? now : 1;
				Warp( p , q->field , q->x , q->z );
			}
			left++;
		}
		if ( !left || t>90000 ) {
			for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ ) {
				sPVP_MATCH *now_ = MatchOf( m->seat[s][k].acc , m->seat[s][k].name , NULL , NULL );
				if ( !now_ || now_==m ) Say( SeatPlayer( &m->seat[s][k] ) , "#PTDAILY|PVP|L|0;0;0;0;0;0;0;;;0;0" );		// (else he was called to another one)
			}
			m->state = 0;
		}
		return;
	}
	// ready or fighting: who is there
	for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ ) {
		sPVP_SEAT *q = &m->seat[s][k];
		rsPLAYINFO *p = SeatPlayer( q );
		int here = p && FieldOf( p )==PVP_FIELD_ARENA;
		if ( here ) q->gone = now;
		else if ( m->state==M_FIGHT && now-q->gone>MS_GONE ) q->out = 1;
		if ( m->state==M_READY ? ( here && p->smCharInfo.Life[0]>0 ) : !q->out ) in[s]++;
	}
	if ( m->state==M_READY ) {
		if ( t<MS_READY ) return;
		int full = in[0]==m->n && in[1]==m->n;
		if ( !full && t<MS_READY+MS_LATE ) return;
		if ( !in[0] || !in[1] ) { MatchEnd( m , in[0] ? 0 : in[1] ? 1 : -1 ); return; }
		for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ ) if ( m->seat[s][k].gone!=now ) m->seat[s][k].out = 1;
		m->state = M_FIGHT; m->since = now;
		MatchTell( m );
		return;
	}
	if ( !in[0] || !in[1] ) { MatchEnd( m , in[0] ? 0 : in[1] ? 1 : -1 ); return; }
	// the game fills both lives as the fight starts: a life of 0 in the first instants is still the old one
	if ( m->n==1 && t>2000 ) for ( s=0; s<2; s++ ) {
		rsPLAYINFO *p = SeatPlayer( &m->seat[s][0] );
		if ( p && FieldOf( p )==PVP_FIELD_ARENA && p->smCharInfo.Life[0]<=0 ) { MatchEnd( m , 1-s ); return; }
	}
	if ( t>=(DWORD)( m->kind==3 ? TEAM_SECONDS : DUEL_SECONDS )*1000 ) {
		if ( m->score[0]!=m->score[1] ) MatchEnd( m , m->score[1]>m->score[0] ? 1 : 0 );
		else {
			int a = LifePercent( m , 0 ), b = LifePercent( m , 1 );
			if ( a==b ) for ( s=0; s<2; s++ ) for ( k=0; k<m->n; k++ )		// else who asked for the duel would win the bet by running until the end
				Notice( SeatPlayer( &m->seat[s][k] ) , m->bet>0 ? "empate! Ninguem venceu, e cada um recebe a sua aposta de volta." : "empate! Ninguem venceu." );
			MatchEnd( m , a==b ? -1 : b>a ? 1 : 0 );
		}
	}
}

static void MatchDeath( rsPLAYINFO *victim , rsPLAYINFO *killer )
{
	int a, b; sPVP_MATCH *m = MatchOf( victim , &a , NULL );
	if ( !m || m->state!=M_FIGHT || MatchOf( killer , &b , NULL )!=m || a==b ) return;
	m->score[b]++;
	if ( m->n==1 || m->score[b]>=TEAM_FALLS ) MatchEnd( m , b );
	else MatchTell( m );
}

// ---- the duel's invitation ---------------------------------------------------------------------
struct sPVP_ASK { char from[32], to[32]; int bet; DWORD since; int refused; };
#define ASK_MAX		64
#define ASK_MS		45000
#define ASK_REFUSED	60000			// the same one can't ask again so soon
static sPVP_ASK Ask[ASK_MAX];
static char Block[256][32];			// who wants no invitations (the page says so at each visit)
static int BlockNext = 0;

static int *Queue_Kind( rsPLAYINFO *p );		// below
static void QueueLeave( rsPLAYINFO *p );

static int Blocked( const char *name ) { for ( int i=0; i<256; i++ ) if ( !lstrcmpi( Block[i] , name ) ) return i+1; return 0; }
static void SetBlock( rsPLAYINFO *p , int on )
{
	int at = Blocked( p->smCharInfo.szName );
	if ( on && !at ) lstrcpyn( Block[BlockNext++ & 255] , p->smCharInfo.szName , 32 );
	if ( !on && at ) Block[at-1][0] = 0;
}

static sPVP_ASK *AskOf( const char *from , const char *to , int refused )		// NULL = anyone
{
	sPVP_ASK *hit = NULL; DWORD now = GetTickCount();
	for ( int i=0; i<ASK_MAX; i++ ) {
		sPVP_ASK *a = &Ask[i];
		if ( !a->from[0] ) continue;
		if ( now-a->since>=(DWORD)( a->refused ? ASK_REFUSED : ASK_MS ) ) { a->from[0] = 0; continue; }
		if ( a->refused==refused && ( !from || !lstrcmpi( a->from , from ) ) && ( !to || !lstrcmpi( a->to , to ) ) ) hit = a;
	}
	return hit;
}

static void SendAsk( rsPLAYINFO *p )
{
	char msg[160]; int any = 0;
	if ( !Ready( p ) ) return;
	for ( int in=1; in>=0; in-- ) {
		sPVP_ASK *a = in ? AskOf( NULL , p->smCharInfo.szName , 0 ) : AskOf( p->smCharInfo.szName , NULL , 0 );
		rsPLAYINFO *o = a ? FindUserFromName( in ? a->from : a->to ) : NULL;
		if ( !a ) continue;
		if ( !Ready( o ) ) { a->from[0] = 0; continue; }
		wsprintf( msg , "#PTDAILY|PVP|D|%s;%s;%d;%d;%d;%d" , in ? "in" : "out" , o->smCharInfo.szName , (int)o->smCharInfo.JOB_CODE , (int)o->smCharInfo.Level , a->bet ,
			(int)( ( ASK_MS-( GetTickCount()-a->since ) )/1000 ) );
		Say( p , msg );
		any = 1;
	}
	if ( !any ) Say( p , "#PTDAILY|PVP|D|none" );
}

static int GoldOf( rsPLAYINFO *p ) { return p->ServerMoney; }

// why p can't fight a duel now, NULL = he can
static const char *DuelProblem( rsPLAYINFO *p , int bet )
{
	if ( p->smCharInfo.Level<Cfg.duelLevel ) return "ainda nao tem nivel para duelar.";
	if ( MatchOf( p , NULL , NULL ) ) return "ja esta em uma partida.";
	if ( CantMove( p ) ) return "nao pode ir a arena agora.";
	if ( bet>0 && GoldOf( p )<bet ) return "nao tem esse gold para apostar.";
	return NULL;
}

static void Challenge( rsPLAYINFO *p , char *args )
{
	char msg[200]; const char *why; sPVP_ASK *a = NULL; int bet = 0, n = 0;
	if ( sscanf( args , "%d %n" , &bet , &n )<1 || !n ) { Notice( p , "use /duelo 0 Nome, ou o valor da aposta no lugar do 0." ); return; }
	args += n;
	if ( !Cfg.duelOn ) { Notice( p , "os duelos estao fechados." ); return; }
	if ( bet<0 || bet>Cfg.betMax ) { wsprintf( msg , "a aposta vai ate %d de gold." , Cfg.betMax ); Notice( p , msg ); return; }
	rsPLAYINFO *o = args[0] ? FindUserFromName( args ) : NULL;
	if ( !Ready( o ) || o==p ) { Notice( p , "esse jogador nao esta no jogo." ); return; }
	char *name = o->smCharInfo.szName;
	if ( !lstrcmpi( o->szID , p->szID ) ) { Notice( p , "nao da para duelar com a propria conta." ); return; }
	if ( ( why = DuelProblem( p , bet ) )!=NULL ) { wsprintf( msg , "voce %s" , why ); Notice( p , msg ); return; }
	if ( ( why = DuelProblem( o , 0 ) )!=NULL ) { wsprintf( msg , "%s %s" , name , why ); Notice( p , msg ); return; }
	if ( Blocked( name ) ) { wsprintf( msg , "%s nao esta aceitando desafios." , name ); Notice( p , msg ); return; }
	if ( AskOf( p->smCharInfo.szName , name , 1 ) ) { wsprintf( msg , "%s acabou de recusar. Espere 1 minuto." , name ); Notice( p , msg ); return; }
	if ( AskOf( p->smCharInfo.szName , NULL , 0 ) ) { Notice( p , "voce ja tem um desafio esperando resposta." ); return; }
	if ( AskOf( NULL , name , 0 ) || AskOf( name , NULL , 0 ) || AskOf( NULL , p->smCharInfo.szName , 0 ) ) { Notice( p , "ha outro desafio esperando resposta." ); return; }
	for ( int i=0; i<ASK_MAX && !a; i++ ) if ( !Ask[i].from[0] ) a = &Ask[i];
	if ( !a ) { Notice( p , "muitos desafios agora. Tente em um minuto." ); return; }
	lstrcpyn( a->from , p->smCharInfo.szName , 32 ); lstrcpyn( a->to , name , 32 );
	a->bet = bet; a->since = GetTickCount(); a->refused = 0;
	wsprintf( msg , bet ? "> %s desafiou voce para um duelo, valendo %d de gold! /duelo_aceitar ou /duelo_recusar" : "> %s desafiou voce para um duelo! /duelo_aceitar ou /duelo_recusar" , p->smCharInfo.szName , bet );
	Say( o , msg );
	SendAsk( p ); SendAsk( o );
}

static void DuelAnswer( rsPLAYINFO *p , int yes )
{
	char msg[200]; const char *why;
	sPVP_ASK *a = AskOf( NULL , p->smCharInfo.szName , 0 );
	rsPLAYINFO *o = a ? FindUserFromName( a->from ) : NULL;
	if ( !a || !Ready( o ) ) { if ( a ) a->from[0] = 0; Notice( p , "nenhum desafio esperando resposta." ); SendAsk( p ); return; }
	int bet = a->bet;
	if ( !yes ) {
		a->refused = 1; a->since = GetTickCount();
		wsprintf( msg , "%s recusou o duelo." , p->smCharInfo.szName );
		Notice( o , msg );
		SendAsk( p ); SendAsk( o );
		return;
	}
	if ( ( why = DuelProblem( p , bet ) )!=NULL ) { wsprintf( msg , "voce %s" , why ); Notice( p , msg ); return; }		// the invitation stays
	if ( ( why = DuelProblem( o , bet ) )!=NULL ) { wsprintf( msg , "%s %s" , o->smCharInfo.szName , why ); Notice( p , msg ); return; }
	sPVP_MATCH *m = MatchNew( 0 , 1 );
	if ( !m ) { Notice( p , "a arena esta cheia. Tente em um minuto." ); return; }
	a->from[0] = 0;
	QueueLeave( p ); QueueLeave( o );
	Seat( m , 0 , 0 , o ); Seat( m , 1 , 0 , p );
	m->bet = bet;
	m->state = bet>0 ? M_PAY : M_CALLED;
	SendAsk( p ); SendAsk( o );
	MatchTell( m );
	if ( bet>0 ) for ( int s=0; s<2; s++ ) {
		wsprintf( msg , "#PTAPOSTA|%d|%d" , bet , m->id );		// his game takes the gold and answers smTRANSCODE_GIVEMONEY (netplay.cpp)
		Say( SeatPlayer( &m->seat[s][0] ) , msg );
	}
}

static void DuelCancel( rsPLAYINFO *p )
{
	sPVP_ASK *a = AskOf( p->smCharInfo.szName , NULL , 0 );
	if ( !a ) return;
	rsPLAYINFO *o = FindUserFromName( a->to );
	a->refused = 1; a->since = GetTickCount();
	SendAsk( p ); SendAsk( o );
}

// The bet arrived (rsRecvGiveMoney, OnSever.cpp): the player's game has already taken the gold from him.
void Pvp_BetPaid( rsPLAYINFO *p , int gold , int id )
{
	int side; sPVP_MATCH *m = Ready( p ) ? MatchOf( p , &side , NULL ) : NULL;
	int good = m && m->id==id && m->state==M_PAY && m->bet==gold && !m->seat[side][0].paid;
	if ( !Ready( p ) || gold<=0 || gold>50000000 || p->ServerMoney<gold ) return;
	p->SubServerMoney( gold , WHERE_GIVE_MONEY );
	if ( !PaidAdd( p->szID , p->smCharInfo.szName , gold , good ? id : 0 ) ) { rsSendMoneyToUser( p , gold ); return; }
	if ( good ) m->seat[side][0].paid = 1;		// too late or not asked for: PaidTick gives it back
}

static void SendNear( rsPLAYINFO *p )
{
	char msg[120]; int n = 0;
	for ( int i=0; i<CONNECTMAX && n<20; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( o==p || !Ready( o ) || FieldOf( o )!=FieldOf( p ) || !lstrcmpi( o->szID , p->szID ) || Blocked( o->smCharInfo.szName ) || DuelProblem( o , 0 ) ) continue;
		__int64 x = ( o->Position.x-p->Position.x )>>FLOATNS, z = ( o->Position.z-p->Position.z )>>FLOATNS;
		if ( x*x+z*z>2000*2000 ) continue;
		wsprintf( msg , "#PTDAILY|PVP|K|%s;%d;%d" , o->smCharInfo.szName , (int)o->smCharInfo.JOB_CODE , (int)o->smCharInfo.Level );
		Say( p , msg );
		n++;
	}
	Say( p , "#PTDAILY|PVP|K|" );
}

// ---- the Arena's queue -------------------------------------------------------------------------
struct sPVP_QUEUE { char acc[32], name[32]; int kind, band, level, busy; DWORD since; };		// busy: can't be taken to the arena now
#define QUEUE_MAX 200
static sPVP_QUEUE Queue[QUEUE_MAX];
static int QueueCount = 0;

static int QueueAt( const char *acc , const char *name )
{
	for ( int i=0; i<QueueCount; i++ ) if ( !lstrcmpi( Queue[i].name , name ) && !lstrcmpi( Queue[i].acc , acc ) ) return i;
	return -1;
}
static void QueueDrop( int i ) { for ( QueueCount--; i<QueueCount; i++ ) Queue[i] = Queue[i+1]; }		// keeps who came first in front
static void QueueLeave( rsPLAYINFO *p ) { int i = QueueAt( p->szID , p->smCharInfo.szName ); if ( i>=0 ) QueueDrop( i ); }

static void SendQueue( rsPLAYINFO *p )
{
	char msg[120]; int i = QueueAt( p->szID , p->smCharInfo.szName ), band = BandOf( p->smCharInfo.Level ), one = 0, three = 0;
	for ( int k=0; k<QueueCount; k++ ) if ( Queue[k].band==band ) { if ( Queue[k].kind==1 ) one++; else three++; }
	wsprintf( msg , "#PTDAILY|PVP|Q|%d;%d;%d;%d" , i>=0 ? Queue[i].kind : 0 , i>=0 ? (int)( ( GetTickCount()-Queue[i].since )/1000 ) : 0 , one , three );
	Say( p , msg );
}

static void QueueEnter( rsPLAYINFO *p , int kind )
{
	const char *why = CantMove( p ); int band = BandOf( p->smCharInfo.Level ); char msg[120];
	if ( kind!=1 && kind!=3 ) return;
	if ( !Cfg.arenaOn ) { Notice( p , "a Arena esta fechada." ); return; }
	if ( band<0 ) { wsprintf( msg , "a Arena pede nivel %d." , Cfg.bandMin[0] ); Notice( p , msg ); return; }
	if ( MatchOf( p , NULL , NULL ) ) { Notice( p , "voce ja esta em uma partida." ); return; }
	if ( why ) { Notice( p , why ); return; }
	QueueLeave( p );
	if ( QueueCount>=QUEUE_MAX ) { Notice( p , "a fila esta cheia." ); return; }
	sPVP_QUEUE *q = &Queue[QueueCount++];
	lstrcpyn( q->acc , p->szID , 32 ); lstrcpyn( q->name , p->smCharInfo.szName , 32 );
	q->kind = kind; q->band = band; q->level = p->smCharInfo.Level; q->busy = 0; q->since = GetTickCount();
	SendQueue( p );
}

static void QueueBack( rsPLAYINFO *p , int kind )		// to the front
{
	int band = BandOf( p->smCharInfo.Level );
	QueueLeave( p );
	if ( band<0 || QueueCount>=QUEUE_MAX ) return;
	for ( int i=QueueCount++; i>0; i-- ) Queue[i] = Queue[i-1];
	sPVP_QUEUE *q = &Queue[0];
	lstrcpyn( q->acc , p->szID , 32 ); lstrcpyn( q->name , p->smCharInfo.szName , 32 );
	q->kind = kind; q->band = band; q->level = p->smCharInfo.Level; q->busy = 0; q->since = GetTickCount();
	Notice( p , "voce voltou para a frente da fila." );
	SendQueue( p );
}

static DWORD PartyOf( rsPLAYINFO *p ) { return ( p->dwPartyInfo && p->lpPartyMaster ) ? p->lpPartyMaster->dwObjectSerial : 0; }

static void MatchCall( int kind , rsPLAYINFO *a[] , rsPLAYINFO *b[] , int n , int band )
{
	sPVP_MATCH *m = MatchNew( kind , n );
	if ( !m ) return;
	for ( int k=0; k<n; k++ ) { Seat( m , 0 , k , a[k] ); Seat( m , 1 , k , b[k] ); }
	for ( int k=0; k<n; k++ ) { QueueLeave( a[k] ); QueueLeave( b[k] ); }
	m->band = band; m->state = M_CALLED;
	MatchTell( m );
	for ( int k=0; k<n; k++ ) { SendQueue( a[k] ); SendQueue( b[k] ); }
}

static void QueueTick()
{
	for ( int i=QueueCount-1; i>=0; i-- ) {
		rsPLAYINFO *p = Online( Queue[i].name , Queue[i].acc );
		if ( !p || MatchOf( p , NULL , NULL ) ) QueueDrop( i );
		else { Queue[i].level = p->smCharInfo.Level; Queue[i].band = BandOf( p->smCharInfo.Level ); Queue[i].busy = CantMove( p )!=NULL; }
	}
	// 1 against 1: who waits longest takes the nearest level
	for ( int i=0; i<QueueCount; i++ ) {
		if ( Queue[i].kind!=1 || Queue[i].busy ) continue;
		int best = -1, gap = 0;
		for ( int k=i+1; k<QueueCount; k++ ) {
			int d = abs( Queue[k].level-Queue[i].level );
			if ( Queue[k].kind==1 && !Queue[k].busy && Queue[k].band==Queue[i].band && lstrcmpi( Queue[k].acc , Queue[i].acc ) && ( best<0 || d<gap ) ) { best = k; gap = d; }
		}
		if ( best<0 ) continue;
		rsPLAYINFO *a = Online( Queue[i].name , Queue[i].acc ), *b = Online( Queue[best].name , Queue[best].acc );
		if ( a && b ) MatchCall( 1 , &a , &b , 1 , Queue[i].band );
		return;					// the next pair on the next tick
	}
	// 3 against 3: the six who wait longest; friends of the same party on the same side
	for ( int band=0; band<Cfg.bands; band++ ) {
		rsPLAYINFO *six[PVP_TEAM*2], *side[2][PVP_TEAM]; int n = 0, count[2] = { 0 , 0 }, used[PVP_TEAM*2] = { 0 };
		for ( int i=0; i<QueueCount && n<PVP_TEAM*2; i++ ) {
			if ( Queue[i].kind!=3 || Queue[i].busy || Queue[i].band!=band ) continue;
			rsPLAYINFO *p = Online( Queue[i].name , Queue[i].acc ); int same = 0;
			for ( int k=0; k<n; k++ ) if ( p && !lstrcmpi( six[k]->szID , p->szID ) ) same = 1;
			if ( p && !same ) six[n++] = p;
		}
		if ( n<PVP_TEAM*2 ) continue;
		for ( int k=0; k<n; k++ ) {			// parties first
			if ( used[k] || !PartyOf( six[k] ) ) continue;
			int mates[PVP_TEAM], c = 0;
			for ( int o=k; o<n && c<PVP_TEAM; o++ ) if ( !used[o] && PartyOf( six[o] )==PartyOf( six[k] ) ) mates[c++] = o;
			int s = count[0]+c<=PVP_TEAM ? 0 : 1;
			if ( c<2 || count[s]+c>PVP_TEAM ) continue;
			for ( int o=0; o<c; o++ ) { side[s][count[s]++] = six[mates[o]]; used[mates[o]] = 1; }
		}
		for ( ;; ) {						// the others, the strongest first, to the side with fewer levels
			int top = -1, sum[2] = { 0 , 0 }, s;
			for ( int k=0; k<n; k++ ) if ( !used[k] && ( top<0 || six[k]->smCharInfo.Level>six[top]->smCharInfo.Level ) ) top = k;
			if ( top<0 ) break;
			for ( s=0; s<2; s++ ) for ( int k=0; k<count[s]; k++ ) sum[s] += side[s][k]->smCharInfo.Level;
			s = count[0]>=PVP_TEAM ? 1 : count[1]>=PVP_TEAM ? 0 : sum[1]<sum[0] ? 1 : 0;
			side[s][count[s]++] = six[top]; used[top] = 1;
		}
		MatchCall( 3 , side[0] , side[1] , PVP_TEAM , band );
		return;
	}
}

// ---- the Zona de Guerra ------------------------------------------------------------------------
struct sPVP_WAR { int streak, wanted; char acc[32], name[32]; DWORD gone; };		// kills in a row; gone: since when he is out of the zone
#define WAR_MAX 256
static sPVP_WAR War[WAR_MAX];
static int WarCount = 0;
static int WarTest = -1;			// a GM opened it: the minute of the day it began
struct sPVP_BOSS { smCHAR *boss; DWORD serial; int x, z, down, set; };
static sPVP_BOSS Boss[2];

static int WarState( int *minutes , int *next )		// 0 closed, 1 opens within 10 minutes, 2 open
{
	SYSTEMTIME st; int best = -1;
	GetLocalTime( &st );
	int now = st.wHour*60+st.wMinute;
	*minutes = 0; *next = Cfg.hours[0];
	if ( WarTest>=0 ) {
		int gone = ( now-WarTest+1440 )%1440;
		if ( gone<15 ) { *minutes = 15-gone; return 2; }
		WarTest = -1;
	}
	if ( !Cfg.warOn ) return 0;
	for ( int i=0; i<Cfg.hourCount; i++ ) {
		int start = Cfg.hours[i]*60, gone = ( now-start+1440 )%1440, wait = ( start-now+1440 )%1440;
		if ( gone<Cfg.warLength ) { *minutes = Cfg.warLength-gone; *next = Cfg.hours[i]; return 2; }
		if ( best<0 || wait<best ) { best = wait; *next = Cfg.hours[i]; }
	}
	*minutes = best;
	return best<=10 ? 1 : 0;
}
static int WarOpen() { int m, n; return WarState( &m , &n )==2; }

static STG_AREA *AreaOf( int field )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==field ) return &StageArea[i];
	return NULL;
}

static sPVP_WAR *WarOf( rsPLAYINFO *p , int create )
{
	for ( int i=0; i<WarCount; i++ ) if ( !lstrcmpi( War[i].name , p->smCharInfo.szName ) && !lstrcmpi( War[i].acc , p->szID ) ) return &War[i];
	if ( !create || WarCount>=WAR_MAX ) return NULL;
	sPVP_WAR *w = &War[WarCount++];
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( w->acc , p->szID , 32 ); lstrcpyn( w->name , p->smCharInfo.szName , 32 );
	return w;
}
static int Price( sPVP_WAR *w )
{
	int v = Cfg.priceBase+Cfg.priceStep*( w->streak-PVP_WANTED );
	return v>Cfg.priceMax ? Cfg.priceMax : v;
}

static void SendWar( rsPLAYINFO *p )
{
	char msg[200]; int minutes, next, state = WarState( &minutes , &next ), inside = ZoneOf( FieldOf( p ) );
	int z = inside>=0 ? inside : WarZoneOfLevel( p->smCharInfo.Level );
	if ( z<0 ) z = 0;
	wsprintf( msg , "#PTDAILY|PVP|W|%d;%d;%d;%d;%d;%d;%s;%d;%d;%d;%d" , z+1 , AreaOf( Zone[z].field ) ? state : 0 , minutes , inside>=0 ? 1 : 0 , Cfg.zoneMin[z] , Cfg.zoneMax[z] ,
		Zone[z].name , next , Cfg.warExp , Cfg.warDrop , Cfg.warGold );
	Say( p , msg );
}

static int BossAlive( sPVP_BOSS *b ) { return b->boss && b->boss->Flag && b->boss->dwObjectSerial==b->serial && b->boss->smCharInfo.Life[0]>0; }

// the Procurados and the boss, for who is in the zone (z) - for its map
static void SendMarks( rsPLAYINFO *p , int z )
{
	char msg[160]; sPVP_BOSS *b = &Boss[z];
	for ( int i=0; i<WarCount; i++ ) {
		rsPLAYINFO *o = War[i].wanted ? Online( War[i].name , War[i].acc ) : NULL;
		if ( !o || FieldOf( o )!=Zone[z].field ) continue;
		wsprintf( msg , "#PTDAILY|PVP|P|%s;%d;%d;%d;%d;%d" , War[i].name , Zone[z].field , o->Position.x>>FLOATNS , o->Position.z>>FLOATNS , War[i].streak , Price( &War[i] ) );
		Say( p , msg );
	}
	Say( p , "#PTDAILY|PVP|P|" );
	int alive = BossAlive( b ) ? 1 : b->down ? 2 : 0, x = b->x, bz = b->z, life = 0;
	if ( alive==1 ) {
		x = b->boss->pX>>FLOATNS; bz = b->boss->pZ>>FLOATNS;
		if ( b->boss->smCharInfo.Life[1]>0 ) life = b->boss->smCharInfo.Life[0]*100/b->boss->smCharInfo.Life[1];
		if ( life<1 ) life = 1;
	}
	wsprintf( msg , "#PTDAILY|PVP|B|%d;%d;%d;%d;%d;%s" , Zone[z].field , x , bz , alive , life , Zone[z].boss );
	Say( p , msg );
}

static void WarEnter( rsPLAYINFO *p )
{
	const char *why = CantMove( p ); char msg[140]; int z = WarZoneOfLevel( p->smCharInfo.Level ), minutes, next;
	if ( z<0 ) { wsprintf( msg , "a Zona de Guerra pede nivel %d." , Cfg.zoneMin[0] ); Notice( p , msg ); return; }
	if ( WarState( &minutes , &next )!=2 ) { wsprintf( msg , "a Zona de Guerra abre as %dh." , next ); Notice( p , msg ); return; }
	if ( !AreaOf( Zone[z].field ) ) { Notice( p , "esta zona esta fechada." ); return; }
	if ( MatchOf( p , NULL , NULL ) ) { Notice( p , "voce esta em uma partida." ); return; }
	if ( why ) { Notice( p , why ); return; }
	QueueLeave( p );
	sFIELD *f = &sField[Zone[z].field];
	int i = f->StartPointCnt ? rand()%f->StartPointCnt : -1;
	Warp( p , Zone[z].field , ( i<0 ? Zone[z].x : f->StartPoint[i].x )*fONE , ( i<0 ? Zone[z].z : f->StartPoint[i].y )*fONE );
}

static void WarLeave( rsPLAYINFO *p )
{
	if ( ZoneOf( FieldOf( p ) )<0 ) return;
	if ( p->smCharInfo.Life[0]<=0 ) { Notice( p , "levante-se antes." ); return; }
	sPVP_WAR *w = WarOf( p , FALSE );
	if ( w && w->wanted && WarOpen() ) { Notice( p , "um Procurado so sai quando cai ou quando a guerra termina." ); return; }
	WarpHome( p );
}

static void WarDeath( rsPLAYINFO *victim , rsPLAYINFO *killer )
{
	char msg[200];
	if ( !WarOpen() || !lstrcmpi( victim->szID , killer->szID ) || Aura_IsGm( victim ) || Aura_IsGm( killer ) ) return;
	sPVP_WAR *v = WarOf( victim , TRUE ), *k = WarOf( killer , TRUE );
	sPVP_REC *rv = RecFor( victim ), *rk = RecFor( killer );
	if ( !v || !k || !rv || !rk ) return;
	rv->deaths++;
	int fresh = PairCount( killer->szID , victim->szID , 1 )<=PVP_PAIR_DAY, price = v->wanted ? Price( v ) : 0, wanted = v->wanted;
	v->streak = 0; v->wanted = 0;
	if ( fresh ) {
		int gain = victim->smCharInfo.Level+15<killer->smCharInfo.Level ? 2 : 10;
		if ( price ) { gain += 20; rk->bounties++; Oferenda_AddLemb( killer->szID , price ); }
		rk->war += gain; rk->kills++; k->streak++;
		wsprintf( msg , "voce derrubou %s: +%d pontos de guerra." , victim->smCharInfo.szName , gain );
		Notice( killer , msg );
	}
	else Notice( killer , "voce ja derrubou este jogador 3 vezes hoje. Ele nao conta mais." );
	if ( wanted ) {
		if ( fresh ) wsprintf( msg , "%s derrubou o Procurado %s e ganhou %d Lembrancas!" , killer->smCharInfo.szName , victim->smCharInfo.szName , price );
		else wsprintf( msg , "%s derrubou o Procurado %s!" , killer->smCharInfo.szName , victim->smCharInfo.szName );
		News( msg );
		Titulo_Refresh( victim );
	}
	if ( fresh && k->streak>=PVP_WANTED && !k->wanted ) {
		k->wanted = 1;
		int z = ZoneOf( FieldOf( killer ) );
		wsprintf( msg , "PROCURADO: %s derrubou %d sem cair em %s. Recompensa: %d Lembrancas!" , k->name , k->streak , Zone[z<0 ? 0 : z].name , Price( k ) );
		News( msg );
		Titulo_Refresh( killer );
	}
}

static void BossCall( int z )
{
	sPVP_BOSS *b = &Boss[z]; STG_AREA *a = AreaOf( Zone[z].field ); int count = 0, here = 0, pick, i;
	if ( !a || b->down ) return;
	if ( !b->set ) {
		for ( i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state ) count++;
		b->x = Zone[z].x; b->z = Zone[z].z;
		pick = count ? rand()%count : -1;
		for ( i=0; i<STG_START_POINT_MAX && count; i++ ) if ( a->StartPoint[i].state && !pick-- ) { b->x = a->StartPoint[i].x; b->z = a->StartPoint[i].z; break; }
		b->set = 1;
	}
	if ( BossAlive( b ) ) { b->boss->ReopenCount = 1000; return; }		// (else a monster with nobody near is removed)
	for ( i=0; i<CONNECTMAX && !here; i++ ) if ( Ready( &rsPlayInfo[i] ) && FieldOf( &rsPlayInfo[i] )==Zone[z].field ) here = 1;
	if ( !here ) return;
	int x = b->x<<FLOATNS, zz = b->z<<FLOATNS;
	smCHAR *c = OpenMonsterFromName( (char *)Zone[z].boss , x , a->lpStage->GetHeight( x , zz ) , zz , NULL );
	if ( !c ) return;
	b->boss = c; b->serial = c->dwObjectSerial;
	Chefes_Grand( c );
	c->dwUpdateCharInfoTime = 0; c->ReopenCount = 1000;
	if ( !c->lpAttackDamageList ) {		// the server keeps who hit it and how much
		c->lpAttackDamageList = new ATTACK_DAMAGE_LIST[ ATTACK_DAMAGE_LIST_MAX ];
		if ( c->lpAttackDamageList ) ZeroMemory( c->lpAttackDamageList , sizeof(ATTACK_DAMAGE_LIST)*ATTACK_DAMAGE_LIST_MAX );
	}
	char msg[160];
	wsprintf( msg , "%s apareceu em %s!" , Zone[z].boss , Zone[z].name );
	News( msg );
}

int Pvp_IsBoss( smCHAR *c )		// also just after it fell
{
	for ( int z=0; z<2; z++ ) if ( c && Boss[z].boss==c && Boss[z].serial==c->dwObjectSerial ) return z+1;
	return 0;
}

// A monster fell (OnSever.cpp, beside Cacadas_OnDeath): the boss pays everybody who fought it.
void Pvp_OnDeath( smCHAR *c )
{
	int z = Pvp_IsBoss( c )-1, n = 0; char msg[200];
	if ( z<0 || Boss[z].down ) return;
	ATTACK_DAMAGE_LIST *list = c->lpAttackDamageList;
	if ( !list || !list[0].dwUserCode ) { Boss[z].boss = NULL; return; }		// it left without a fight: it comes back
	Boss[z].down = 1;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) || FieldOf( p )!=Zone[z].field ) continue;
		for ( int k=0; k<ATTACK_DAMAGE_LIST_MAX; k++ ) {
			if ( list[k].dwUserCode!=p->dwObjectSerial ) continue;
			if ( list[k].DamageCount<c->smCharInfo.Life[1]*2/100 && list[k].Count<10 ) break;
			sPVP_REC *r = RecFor( p );
			if ( r && !Aura_IsGm( p ) ) r->war += 10;
			Oferenda_AddLemb( p->szID , Cfg.bossPrize );
			wsprintf( msg , "%s caiu! +10 pontos de guerra e +%d Lembrancas." , Zone[z].boss , Cfg.bossPrize );
			Notice( p , msg );
			n++;
			break;
		}
	}
	wsprintf( msg , n==1 ? "%s caiu em %s! %d guerreiro recebeu a recompensa." : "%s caiu em %s! %d guerreiros receberam a recompensa." , Zone[z].boss , Zone[z].name , n );
	News( msg );
}

// percent of extra EXP (kind 0), drop (1) or gold (2) for a kill of lpChar now (as Mare_Percent)
int Pvp_WarPercent( smCHAR *lpChar , int kind )
{
	STG_AREA *a = lpChar ? (STG_AREA *)lpChar->lpExt1 : NULL;
	if ( !a || !a->lpField || ZoneOf( a->lpField->FieldCode )<0 || !WarOpen() ) return 0;
	return kind==0 ? Cfg.warExp : kind==1 ? Cfg.warDrop : Cfg.warGold;
}

static void WarClose()
{
	char msg[200];
	for ( int i=0; i<WarCount; i++ ) {
		if ( !War[i].wanted ) continue;
		War[i].wanted = 0;
		rsPLAYINFO *p = Online( War[i].name , War[i].acc );
		if ( !p || ZoneOf( FieldOf( p ) )<0 ) { if ( p ) Titulo_Refresh( p ); continue; }		// he ran away: nothing
		Oferenda_AddLemb( War[i].acc , Cfg.priceBase );
		wsprintf( msg , "Ninguem pegou %s! O Procurado sobreviveu com %d vitorias seguidas e ganhou %d Lembrancas." , War[i].name , War[i].streak , Cfg.priceBase );
		News( msg );
		Titulo_Refresh( p );
	}
	WarCount = 0;
	for ( int z=0; z<2; z++ ) {
		if ( BossAlive( &Boss[z] ) ) {		// nobody brought it down: it goes, with no prize
			Boss[z].boss->lpExt2 = 0;
			Boss[z].boss->smCharInfo.Life[0] = 0;
			Boss[z].boss->SetMotionFromCode( CHRMOTION_STATE_DEAD );
		}
		ZeroMemory( &Boss[z] , sizeof(Boss[z]) );
	}
}

// A Procurado can't go home by the window, but a scroll or a fall of the connection takes him out: then the title is lost.
static void WantedTick()
{
	char msg[200]; DWORD now = GetTickCount();
	for ( int i=0; i<WarCount; i++ ) {
		sPVP_WAR *w = &War[i];
		rsPLAYINFO *p = w->wanted ? Online( w->name , w->acc ) : NULL;
		if ( !p || ZoneOf( FieldOf( p ) )>=0 ) { w->gone = 0; continue; }
		if ( !w->gone ) { w->gone = now ? now : 1; continue; }
		if ( now-w->gone<10000 ) continue;			// (just came in, or the place he sent is still the old one)
		w->wanted = 0; w->streak = 0; w->gone = 0;
		wsprintf( msg , "%s fugiu da Zona de Guerra e deixou de ser Procurado." , w->name );
		News( msg );
		Titulo_Refresh( p );
	}
}

static void WarTick()
{
	static int last = 0; static DWORD marks = 0;
	int minutes, next, state = WarState( &minutes , &next ); char msg[200];
	if ( state!=last ) {
		if ( last==2 ) { WarClose(); News( "A Zona de Guerra fechou. Os pontos de guerra ja estao no ranking." ); }		// also when the next one is near
		if ( state==1 ) { wsprintf( msg , "Zona de Guerra em %d min! PVP liberado, chefe e mais drops. Entra quem quer: menu PVP." , minutes ); News( msg ); }
		else if ( state==2 ) { ZeroMemory( Boss , sizeof(Boss) ); WarCount = 0; News( "A Zona de Guerra abriu! La todos podem atacar todos. Cair nao custa EXP nem gold." ); }
		last = state;
		for ( int i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) ) SendWar( &rsPlayInfo[i] );
	}
	if ( state!=2 ) return;
	WantedTick();
	for ( int z=0; z<2; z++ ) if ( minutes<=( WarTest>=0 ? 14 : Cfg.warLength-10 ) ) BossCall( z );		// ten minutes after it opens
	if ( GetTickCount()-marks<4000 ) return;
	marks = GetTickCount();
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) ) { int z = ZoneOf( FieldOf( &rsPlayInfo[i] ) ); if ( z>=0 ) SendMarks( &rsPlayInfo[i] , z ); }
}

// These maps have no gate: whoever is on one with nothing to do there goes back to town.
static void DoorTick()
{
	static struct { int field; DWORD id, since; } Seen[CONNECTMAX];
	DWORD now = GetTickCount(); int open = WarOpen();
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) ) { Seen[i].id = 0; continue; }
		int f = FieldOf( p ), mine = PVP_IS_FIELD( f );
		if ( Seen[i].id!=p->dwObjectSerial || Seen[i].field!=f ) {
			if ( ZoneOf( f )>=0 || ( Seen[i].id==p->dwObjectSerial && ZoneOf( Seen[i].field )>=0 ) ) SendWar( p );
			Seen[i].id = p->dwObjectSerial; Seen[i].field = f; Seen[i].since = now;
		}
		if ( !mine || ( f==PVP_FIELD_ARENA ? MatchOf( p , NULL , NULL )!=NULL : open ) || Aura_IsGm( p ) ) { Seen[i].since = now; continue; }
		if ( now-Seen[i].since>=( f==PVP_FIELD_ARENA ? 10000u : 60000u ) && p->smCharInfo.Life[0]>0 ) { Seen[i].since = now-( f==PVP_FIELD_ARENA ? 0 : 50000 ); WarpHome( p ); }
	}
}

// ---- for the other files -----------------------------------------------------------------------
// every server timer (OnSever.cpp, beside Torneio_Tick)
void Pvp_Tick()
{
	static DWORD last = 0;
	if ( GetTickCount()-last<500 ) return;
	last = GetTickCount();
	Config();
	SeasonTick();
	NewsTick();
	PaidTick();
	for ( int i=0; i<MATCH_MAX; i++ ) if ( Match[i].state ) MatchTick( &Match[i] );
	QueueTick();
	WarTick();
	DoorTick();
}

// Who p may hurt on the PVP map he is on: FALSE = he is on none of these (the Torneio's is its own).
// who[0] -1 nobody, 0 everybody but his party and clan, else up to three serials.
int Pvp_Targets( rsPLAYINFO *p , int *field , int *who )
{
	int f = FieldOf( p ), side, at, n = 0;
	if ( !PVP_IS_FIELD( f ) ) return FALSE;
	*field = f;
	who[0] = -1; who[1] = who[2] = 0;
	if ( f!=PVP_FIELD_ARENA ) { if ( WarOpen() ) who[0] = 0; return TRUE; }
	sPVP_MATCH *m = MatchOf( p , &side , &at );
	if ( !m || m->state!=M_FIGHT || m->seat[side][at].out ) return TRUE;
	for ( int k=0; k<m->n; k++ ) {
		rsPLAYINFO *o = m->seat[1-side][k].out ? NULL : SeatPlayer( &m->seat[1-side][k] );
		if ( o && FieldOf( o )==f ) who[n++] = (int)o->dwObjectSerial;
	}
	return TRUE;
}

// He is in a duel, not in the Arena (Forca.cpp): both are fought on the same map
int Pvp_InDuel( rsPLAYINFO *p )
{
	int side, at;
	sPVP_MATCH *m = MatchOf( p , &side , &at );
	return m && m->kind==0;
}

// Svr_Damge.cpp asks before any blow of a player on another one.
int Pvp_CanHit( rsPLAYINFO *a , rsPLAYINFO *b )
{
	int fa = FieldOf( a ), fb = FieldOf( b ), sa, sb, ka, kb;
	if ( !PVP_IS_FIELD( fa ) && !PVP_IS_FIELD( fb ) ) return Torneio_CanHit( a , b );
	if ( fa!=fb ) return FALSE;
	if ( fa!=PVP_FIELD_ARENA ) return WarOpen() && ( !PartyOf( a ) || PartyOf( a )!=PartyOf( b ) );
	sPVP_MATCH *m = MatchOf( a , &sa , &ka );
	return m && m->state==M_FIGHT && MatchOf( b , &sb , &kb )==m && sa!=sb && !m->seat[sa][ka].out && !m->seat[sb][kb].out;
}

// The blow between players on a PVP map (the Torneio's too), after "dano" and "classe" of Pvp.txt.
int Pvp_Power( rsPLAYINFO *a , rsPLAYINFO *b , int power )
{
	if ( power<=0 || !Pvp_IsField( FieldOf( a ) ) ) return power;
	int ca = (int)a->smCharInfo.JOB_CODE, cb = (int)b->smCharInfo.JOB_CODE;
	double v = (double)power*Cfg.damage/100;
	if ( Cfg.damage<=0 ) return power;			// (the settings are not read yet)
	if ( ca>=1 && ca<=PVP_CLASSES ) v = v*Cfg.attack[ca]/100;
	if ( cb>=1 && cb<=PVP_CLASSES ) v = v*100/Cfg.defense[cb];
	return v<1 ? 1 : v>30000 ? 30000 : (int)v;
}

// A player reported that he was killed by another player (smTRANSCODE_PLAYERKILLING, OnSever.cpp).
void Pvp_OnPK( rsPLAYINFO *victim , rsPLAYINFO *killer )
{
	if ( !Ready( victim ) || !Ready( killer ) || victim==killer || FieldOf( victim )!=FieldOf( killer ) ) return;
	if ( FieldOf( victim )==PVP_FIELD_ARENA ) MatchDeath( victim , killer );
	else if ( ZoneOf( FieldOf( victim ) )>=0 ) WarDeath( victim , killer );
}

// the title under the name (Titulo.cpp): last season's champion
void Pvp_Title( rsPLAYINFO *p , char *out , int size )
{
	out[0] = 0;
	ChampLoad();
	for ( int i=0; i<ChampCount; i++ )
		if ( !lstrcmpi( Champ[i].name , p->smCharInfo.szName ) && !lstrcmpi( Champ[i].acc , p->szID ) ) { lstrcpyn( out , Champ[i].title , size ); return; }
}
// a Procurado shows it, whatever title he chose
int Pvp_Wanted( rsPLAYINFO *p )
{
	sPVP_WAR *w = WarOf( p , FALSE );
	return w && w->wanted;
}

// ---- the page ----------------------------------------------------------------------------------
static void SendState( rsPLAYINFO *p )
{
	char msg[240]; sPVP_REC none, *r = RecOf( p->szID , p->smCharInfo.szName ); int band = BandOf( p->smCharInfo.Level );
	ZeroMemory( &none , sizeof(none) );
	if ( !r ) r = &none; else r->level = p->smCharInfo.Level;
	wsprintf( msg , "#PTDAILY|PVP|S|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , band+1 , band<0 ? 0 : Cfg.bandMin[band] , band<0 ? 0 : Cfg.bandMax[band] ,
		r->points , r==&none ? 0 : RankOf( r ) , r==&none || band<0 ? 0 : PlaceOf( r , 1 , band ) , r->wins , r->losses , r->duelW , r->duelL , r->war , r->kills , r->deaths , r->bounties ,
		SeasonDaysLeft() , Cfg.betMax , Cfg.duelLevel , Cfg.bandMin[0] , Blocked( p->smCharInfo.szName ) ? 1 : 0 );
	Say( p , msg );
}

static void SendAll( rsPLAYINFO *p )
{
	char msg[160]; int side, at;
	SendState( p ); SendQueue( p ); SendAsk( p ); SendWar( p );
	ChampLoad();
	for ( int i=0; i<ChampCount; i++ ) {
		wsprintf( msg , "#PTDAILY|PVP|C|%d;%d;%s;%d;%d" , Champ[i].kind , Champ[i].band+1 , Champ[i].name , Champ[i].cls , Champ[i].points );
		Say( p , msg );
	}
	sPVP_MATCH *m = MatchOf( p , &side , &at );
	if ( m ) MatchLine( m , side , at , 0 );
}

static void SendRanking( rsPLAYINFO *p , int kind , int band )
{
	char msg[160]; static char used[PVP_REC_MAX];
	if ( kind!=1 && kind!=2 ) return;
	if ( band<1 || band>( kind==1 ? Cfg.bands : 2 ) ) band = ( kind==1 ? BandOf( p->smCharInfo.Level ) : WarZoneOfLevel( p->smCharInfo.Level ) )+1;
	if ( band<1 ) band = 1;
	ZeroMemory( used , sizeof(used) );
	for ( int pos=1; pos<=20; pos++ ) {
		int best = -1, top = -1;
		for ( int i=0; i<RecCount; i++ ) { int v = used[i] ? -1 : RankValue( &Rec[i] , kind , band-1 ); if ( v>top ) { top = v; best = i; } }
		if ( best<0 ) break;
		used[best] = 1;
		wsprintf( msg , "#PTDAILY|PVP|R|%d;%d;%d;%s;%d;%d;%d;%d" , kind , band , pos , Rec[best].name , Rec[best].cls , Rec[best].level , top , kind==1 ? RankOf( &Rec[best] ) : 0 );
		Say( p , msg );
	}
	wsprintf( msg , "#PTDAILY|PVP|R|%d;%d;0" , kind , band );
	Say( p , msg );
}

static int IsGmHere( rsPLAYINFO *p )		// as TorGm (Torneio.cpp)
{
	return p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) );
}

int Pvp_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char *c = szChatCommand; int a = 0, b = 0;
	if ( !Ready( p ) || c[0]!='/' ) return FALSE;
	if ( !lstrcmpi( c , "/diarias_dados" ) ) { Config(); if ( Season ) { SendState( p ); SendWar( p ); } return FALSE; }
	if ( strncmp( c , "/pvp_" , 5 ) && strncmp( c , "/duelo" , 6 ) && strncmp( c , "/arena_" , 7 ) && strncmp( c , "/guerra_" , 8 ) ) return FALSE;
	Config();
	if ( !Season ) return TRUE;			// the first tick has not run
	if ( !lstrcmpi( c , "/pvp_dados" ) ) { SendAll( p ); return TRUE; }
	if ( !lstrcmpi( c , "/pvp_perto" ) ) { SendNear( p ); return TRUE; }
	if ( sscanf( c , "/pvp_ranking %d %d" , &a , &b )>=1 ) { SendRanking( p , a , b ); return TRUE; }
	if ( !lstrcmpi( c , "/duelo_aceitar" ) ) { DuelAnswer( p , TRUE ); return TRUE; }
	if ( !lstrcmpi( c , "/duelo_recusar" ) ) { DuelAnswer( p , FALSE ); return TRUE; }
	if ( !lstrcmpi( c , "/duelo_cancelar" ) ) { DuelCancel( p ); return TRUE; }
	if ( sscanf( c , "/duelo_bloquear %d" , &a )==1 ) { SetBlock( p , a ); SendState( p ); return TRUE; }
	if ( !strncmp( c , "/duelo " , 7 ) ) { Challenge( p , c+7 ); return TRUE; }
	if ( sscanf( c , "/arena_fila %d" , &a )==1 ) { QueueEnter( p , a ); return TRUE; }
	if ( !lstrcmpi( c , "/arena_sair" ) ) { QueueLeave( p ); SendQueue( p ); return TRUE; }
	if ( !lstrcmpi( c , "/guerra_entrar" ) ) { WarEnter( p ); return TRUE; }
	if ( !lstrcmpi( c , "/guerra_sair" ) ) { WarLeave( p ); return TRUE; }
	if ( IsGmHere( p ) ) {
		SYSTEMTIME st; GetLocalTime( &st );
		if ( !lstrcmpi( c , "/guerra_ensaio" ) ) { WarTest = st.wHour*60+st.wMinute; Notice( p , "Zona de Guerra aberta por 15 minutos." ); return TRUE; }
		if ( !lstrcmpi( c , "/guerra_parar" ) ) { WarTest = -1; return TRUE; }
	}
	return FALSE;
}
