// Aura.cpp - Auras de Prestigio. See auras.md. Server side only: the server decides who wears which aura and
// applies the bonus; the game page only draws what it is told.
//
// Sources (all already kept by other files, nothing here is trusted from the client):
//   1 Gloria Eterna          champion of the Torneio dos Campeoes (Torneio.cpp, 30 days)
//   2 Estrela da Classe      the best of each class in level and EXP, chosen at midnight (this file)
//   3 Brasao do Castelo      members of the clan that owns the Bless Castle (rsBlessCastle.dwMasterClan)
//   4 Chama do Sobrevivente  the clan that owns a SOD arena this season (SodScore.cpp, place 1)
//   5 Brasa do Sobrevivente  2nd and 3rd clan of a SOD arena this season
//   6 Fulgor das Masmorras   yesterday's top three of the dungeons (Masmorras.cpp, until midnight)
//   7 Mestre do Jogo         the GM account (AdminMode 2 or more): EXP, gold and drop (Auras.txt, "gm"), no cap
// One aura is shown (the lowest number), but the bonuses add up, capped (Auras.txt, "teto").
// Torneio and Masmorras already pay their own EXP/gold: the aura only counts them for the cap.
//
// Auras.txt (server folder, reread every 5 minutes):
//   ligado 1                      0 switches every aura (and bonus) off
//   teto 25                       most EXP percent from Torneio + Masmorras + auras together
//   estrela 5 0                   EXP % and gold % of each aura
//   castelo 5 3
//   sod1 5 0
//   sod2 3 0
//   sod3 2 0
//   gm 1000 1000 1000             the GM aura: EXP %, gold %, drop chance (points)
//   nivelmin 100                  lowest level that can be Estrela da Classe
//
// Files: DataServer\Auras\candidatos.txt (best seen per class), DataServer\Auras\estrelas.txt (the day's stars).
// Chat (the game asks, the server answers; the page only draws):
//   /auras_mapa    answers  #PTAURA|-|   and   #PTAURA|character|aura number   for the players on the same map
//   /aura          tells the player which aura he wears and the bonus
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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );
int rsClan_OfChar( const char *szChaName , int *lpRank );		// ClanInGame.cpp
int  SodLedger_OwnerClan( int Arena , int Place );				// SodScore.cpp
void Torneio_ChampionTitle( rsPLAYINFO *p , char *out , int size );	// Torneio.cpp
int  Masmorras_Place( rsPLAYINFO *p );							// Masmorras.cpp: 0 to 2 yesterday's place, -1 none
int  Torneio_ExpPercent( rsPLAYINFO *p );
int  Masmorras_ExpPercent( rsPLAYINFO *p );

#define AU_CLASSES	11
#define AU_MAX		8
static const char *AuName[AU_MAX] = { "", "Gloria Eterna", "Estrela da Classe", "Brasao do Castelo",
	"Chama do Sobrevivente", "Brasa do Sobrevivente", "Fulgor das Masmorras", "Mestre do Jogo" };

struct sAU_CFG { int on, cap, minLevel, gmExp, gmGold, gmDrop; int exp[AU_MAX], gold[AU_MAX]; };
struct sAU_BEST { char name[32]; int level; INT64 exp; };

static sAU_BEST Cand[AU_CLASSES+1];		// the best seen in each class (kept on disk)
static sAU_BEST Star[AU_CLASSES+1];		// the day's stars
static int CandLoaded = 0, StarDay = 0;
static int Have[CONNECTMAX];				// the aura each connected player wears now (0 none), set by Aura_Tick
static BYTE Mask[CONNECTMAX];				// bit n: aura n is earned (for the bonus)
static char Said[CONNECTMAX][32];			// the name Have[] was worked out for
static char Notice[8][200]; static int NoticeIn = 0, NoticeOut = 0;

static int AuDay()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	return st.wYear*10000 + st.wMonth*100 + st.wDay;
}

static void AuConfig( sAU_CFG *c )
{
	static sAU_CFG Cfg; static DWORD dwRead = 0; static int read = 0;
	FILE *fp; char line[160], k[32];
	if ( read && GetTickCount()-dwRead<300000 ) { *c = Cfg; return; }
	read = 1; dwRead = GetTickCount();
	ZeroMemory( &Cfg , sizeof(Cfg) );
	Cfg.on = 1; Cfg.cap = 25; Cfg.minLevel = 100; Cfg.gmExp = 1000; Cfg.gmGold = 1000; Cfg.gmDrop = 1000;
	Cfg.exp[2] = 5; Cfg.exp[3] = 5; Cfg.gold[3] = 3; Cfg.exp[4] = 5;
	fp = fopen( "Auras.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int a = 0, b = 0;
			if ( line[0]=='/' || line[0]=='#' ) continue;
			if ( sscanf( line , "%31s %d %d" , k , &a , &b )<2 ) continue;
			if ( !lstrcmpi( k , "ligado" ) ) Cfg.on = a;
			else if ( !lstrcmpi( k , "teto" ) && a>=0 ) Cfg.cap = a;
			else if ( !lstrcmpi( k , "nivelmin" ) && a>=1 ) Cfg.minLevel = a;
			else if ( !lstrcmpi( k , "gm" ) ) { Cfg.gmExp = a; Cfg.gmGold = b; sscanf( line , "%*s %*d %*d %d" , &Cfg.gmDrop ); }
			else if ( !lstrcmpi( k , "estrela" ) ) { Cfg.exp[2] = a; Cfg.gold[2] = b; }
			else if ( !lstrcmpi( k , "castelo" ) ) { Cfg.exp[3] = a; Cfg.gold[3] = b; }
			else if ( !lstrcmpi( k , "sod1" ) ) { Cfg.exp[4] = a; Cfg.gold[4] = b; }
			else if ( !lstrcmpi( k , "sod2" ) ) { Cfg.exp[5] = a; Cfg.gold[5] = b; }
			else if ( !lstrcmpi( k , "sod3" ) ) { Cfg.exp[0] = a; Cfg.gold[0] = b; }	// slot 0 holds the 3rd place
		}
		fclose( fp );
	} else {
		Cfg.exp[5] = 3; Cfg.exp[0] = 2;
	}
	for ( int i=0; i<AU_MAX; i++ ) { if ( Cfg.exp[i]<0 ) Cfg.exp[i] = 0; if ( Cfg.gold[i]<0 ) Cfg.gold[i] = 0; }
	*c = Cfg;
}

// ---- files ------------------------------------------------------------------------------------
static void AuSaveBest( const char *file , sAU_BEST *b , int day )
{
	char tmp[96]; FILE *fp;
	CreateDirectory( "DataServer" , NULL );
	CreateDirectory( "DataServer\\Auras" , NULL );
	wsprintf( tmp , "%s.tmp" , file );
	fp = fopen( tmp , "w" );
	if ( !fp ) return;
	fprintf( fp , "dia %d\n" , day );
	for ( int i=1; i<=AU_CLASSES; i++ )
		if ( b[i].name[0] ) fprintf( fp , "%d %d %lld %s\n" , i , b[i].level , (long long)b[i].exp , b[i].name );
	fclose( fp );
	DeleteFile( file );
	MoveFile( tmp , file );
}

static int AuLoadBest( const char *file , sAU_BEST *b )
{
	FILE *fp = fopen( file , "r" ); char line[160]; int day = 0;
	ZeroMemory( b , sizeof(sAU_BEST)*(AU_CLASSES+1) );
	if ( !fp ) return 0;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int cls, level; long long exp; char name[48];
		for ( char *q=line; *q; q++ ) if ( *q=='\r' || *q=='\n' ) *q = 0;
		if ( !strncmp( line , "dia " , 4 ) ) { day = atoi( line+4 ); continue; }
		if ( sscanf( line , "%d %d %lld %31[^\n]" , &cls , &level , &exp , name )==4 && cls>=1 && cls<=AU_CLASSES ) {
			lstrcpyn( b[cls].name , name , sizeof(b[cls].name ) ); b[cls].level = level; b[cls].exp = (INT64)exp;
		}
	}
	fclose( fp );
	return day ? day : 1;
}

static void AuSay( const char *text )
{
	if ( NoticeIn-NoticeOut>=8 ) return;
	lstrcpyn( Notice[NoticeIn++ & 7] , text , 200 );
}

static void AuSayTick()
{
	static DWORD last = 0;
	if ( NoticeIn==NoticeOut || ( last && GetTickCount()-last<6000 ) ) return;
	last = GetTickCount();
	rsSetNoticeMessage( Notice[NoticeOut++ & 7] );
}

static void AuTell( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|D|M|%s" , text );
	SendQuickMessage2( p , msg );
}

// ---- Estrela da Classe ------------------------------------------------------------------------
static INT64 AuExp( rsPLAYINFO *p )
{
	return ( (INT64)(unsigned)p->smCharInfo.Exp_High<<32 ) | (unsigned)p->smCharInfo.Exp;
}

static int AuBetter( int level , INT64 exp , sAU_BEST *b )
{
	return !b->name[0] || level>b->level || ( level==b->level && exp>b->exp );
}

// Keeps the best of each class. The same character always updates its own line (a lower level counts too).
static void AuWatch( const sAU_CFG *c )
{
	int changed = 0;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		int cls, level; INT64 exp;
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->smCharInfo.szName[0] ) continue;
		cls = (int)p->smCharInfo.JOB_CODE; level = p->smCharInfo.Level; exp = AuExp( p );
		if ( cls<1 || cls>AU_CLASSES || level<c->minLevel ) continue;
		if ( !lstrcmpi( Cand[cls].name , p->smCharInfo.szName ) ) {
			if ( Cand[cls].level!=level || Cand[cls].exp!=exp ) { Cand[cls].level = level; Cand[cls].exp = exp; changed = 1; }
		} else if ( AuBetter( level , exp , &Cand[cls] ) ) {
			lstrcpyn( Cand[cls].name , p->smCharInfo.szName , sizeof(Cand[cls].name) );
			Cand[cls].level = level; Cand[cls].exp = exp; changed = 1;
		}
	}
	if ( changed ) AuSaveBest( "DataServer\\Auras\\candidatos.txt" , Cand , 0 );
}

static const char *AuClass[AU_CLASSES+1] = { "?", "Lutador", "Mecanico", "Arqueira", "Pikeman", "Atalanta",
	"Cavaleiro", "Magico", "Sacerdotisa", "Assassina", "Xama", "Mago" };

// At midnight (or the first run): the candidates become the day's stars.
static void AuStars( int today )
{
	char msg[200];
	sAU_BEST old[AU_CLASSES+1];
	memcpy( old , Star , sizeof(old) );
	memcpy( Star , Cand , sizeof(Star) );
	StarDay = today;
	AuSaveBest( "DataServer\\Auras\\estrelas.txt" , Star , today );
	for ( int i=1; i<=AU_CLASSES; i++ ) {
		if ( !Star[i].name[0] || !lstrcmpi( Star[i].name , old[i].name ) ) continue;
		wsprintf( msg , "Nova Estrela da Classe: %s e a estrela de %s ate a meia-noite!" , Star[i].name , AuClass[i] );
		AuSay( msg );
	}
}

static int AuIsStar( rsPLAYINFO *p )
{
	int cls = (int)p->smCharInfo.JOB_CODE;
	return cls>=1 && cls<=AU_CLASSES && Star[cls].name[0] && !lstrcmpi( Star[cls].name , p->smCharInfo.szName );
}

// ---- who wears what ---------------------------------------------------------------------------
// bit n of the result: aura n earned (n 1 to 6). *sodPlace: the best place (1 to 3) in a SOD arena, 0 none
static int AuEarned( rsPLAYINFO *p , int *sodPlace )
{
	int mask = 0, best = 0;
	char title[48];
	*sodPlace = 0;
	Torneio_ChampionTitle( p , title , sizeof(title) );
	if ( title[0] ) mask |= 1<<1;
	if ( AuIsStar( p ) ) mask |= 1<<2;
	if ( p->AdminMode>=2 ) mask |= 1<<7;		// the GM account (*GM_ACCOUNT in server.ini)
	if ( rsServerConfig.BlessCastleMode && p->dwClanCode && p->dwClanCode==rsBlessCastle.dwMasterClan ) mask |= 1<<3;
	{
		int clan = rsClan_OfChar( p->smCharInfo.szName , NULL );
		if ( clan>0 )
			for ( int a=0; a<2; a++ ) for ( int k=0; k<3; k++ )
				if ( SodLedger_OwnerClan( a , k )==clan && ( !best || k+1<best ) ) best = k+1;
	}
	if ( best==1 ) mask |= 1<<4;
	else if ( best>=2 ) mask |= 1<<5;
	*sodPlace = best;
	if ( Masmorras_Place( p )>=0 ) mask |= 1<<6;
	return mask;
}

static int AuTop( int mask )
{
	if ( mask & (1<<7) ) return 7;		// the GM's aura wins over every other
	for ( int i=1; i<AU_MAX; i++ ) if ( mask & (1<<i) ) return i;
	return 0;
}

static int AuSlot( rsPLAYINFO *p )
{
	int i = (int)( p-rsPlayInfo );
	return ( i>=0 && i<CONNECTMAX ) ? i : -1;
}

static int Place[CONNECTMAX];				// SOD place (1 to 3) behind Mask[]

// EXP and gold percent the player's auras give
static void AuBonus( int slot , const sAU_CFG *c , int *exp , int *gold )
{
	int e = 0, g = 0, m = Mask[slot];
	if ( m & (1<<7) ) { *exp = c->gmExp; *gold = c->gmGold; return; }
	if ( m & (1<<2) ) { e += c->exp[2]; g += c->gold[2]; }
	if ( m & (1<<3) ) { e += c->exp[3]; g += c->gold[3]; }
	if ( m & ((1<<4)|(1<<5)) ) {
		int pl = Place[slot]; int idx = pl==1 ? 4 : pl==2 ? 5 : 0;
		e += c->exp[idx]; g += c->gold[idx];
	}
	*exp = e; *gold = g;
}

// What the aura adds to the EXP/gold bonus the character already has (existing = Torneio + Masmorras percent).
int Aura_ExpExtra( rsPLAYINFO *p , int existing )
{
	sAU_CFG c; int slot, e, g, room;
	slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	AuConfig( &c );
	if ( !c.on ) return 0;
	AuBonus( slot , &c , &e , &g );
	if ( Mask[slot] & (1<<7) ) return e;		// the GM is not held by the cap
	room = c.cap-existing;
	if ( room<0 ) room = 0;
	return e<room ? e : room;
}

int Aura_GoldPercent( rsPLAYINFO *p )
{
	sAU_CFG c; int slot, e, g;
	slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	AuConfig( &c );
	if ( !c.on ) return 0;
	AuBonus( slot , &c , &e , &g );
	return g;
}

// Extra drop chance in percent points (only the GM aura gives it)
int Aura_DropPercent( rsPLAYINFO *p )
{
	sAU_CFG c; int slot;
	slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	AuConfig( &c );
	return ( c.on && ( Mask[slot] & (1<<7) ) ) ? c.gmDrop : 0;
}

// The aura to draw on p (0 none): the lowest number earned.
int Aura_Of( rsPLAYINFO *p )
{
	int slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	return Have[slot];
}

static void AuRefresh( const sAU_CFG *c )
{
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		int mask, place, top, old;
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->smCharInfo.szName[0] ) { Said[i][0] = 0; Have[i] = 0; Mask[i] = 0; continue; }
		mask = c->on ? AuEarned( p , &place ) : 0;
		if ( !c->on ) place = 0;
		top = AuTop( mask );
		old = lstrcmpi( Said[i] , p->smCharInfo.szName )==0 ? Have[i] : -1;		// -1: just arrived
		Mask[i] = (BYTE)mask;
		Place[i] = place;
		Have[i] = top;
		lstrcpyn( Said[i] , p->smCharInfo.szName , sizeof(Said[i]) );
		if ( old>=0 && old!=top ) {
			char msg[200];
			if ( top ) wsprintf( msg , "Voce recebeu a aura %s!" , AuName[top] );
			else wsprintf( msg , "Sua aura %s chegou ao fim." , AuName[old] );
			AuTell( p , msg );
		}
	}
}

// ---- chat -------------------------------------------------------------------------------------
static void AuSendMap( rsPLAYINFO *p )
{
	char msg[100]; int sent = 0;
	SendQuickMessage2( p , "#PTAURA|-|" );
	for ( int i=0; i<CONNECTMAX && sent<48; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( !o->lpsmSock || !o->TransInfoFlag || o->Position.Area!=p->Position.Area ) continue;
		if ( Aura_Of( o )<=0 ) continue;
		wsprintf( msg , "#PTAURA|%s|%d" , o->smCharInfo.szName , Aura_Of( o ) );
		SendQuickMessage2( p , msg );
		sent++;
	}
}

int Aura_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/auras_mapa" )==0 ) { AuSendMap( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/aura" )==0 ) {
		char msg[220]; int a = Aura_Of( p ), pct = Aura_ExpExtra( p , Torneio_ExpPercent( p ) + Masmorras_ExpPercent( p ) );
		if ( a ) wsprintf( msg , "Sua aura: %s. EXP extra das auras: +%d%%, ouro extra: +%d%%." , AuName[a] , pct , Aura_GoldPercent( p ) );
		else lstrcpy( msg , "Voce nao tem aura agora. Ganhe uma no Torneio, no Castelo, no SOD, nas Masmorras ou sendo a estrela da sua classe." );
		AuTell( p , msg );
		return TRUE;
	}
	return FALSE;
}

// ---- timer ------------------------------------------------------------------------------------
void Aura_Tick()
{
	static DWORD last = 0, lastWatch = 0, start = 0; sAU_CFG c; int today;
	DWORD now = GetTickCount();
	if ( !start ) start = now;
	if ( now-last<3000 ) return;
	last = now;
	AuConfig( &c );
	AuSayTick();
	if ( !CandLoaded ) {
		CandLoaded = 1;
		AuLoadBest( "DataServer\\Auras\\candidatos.txt" , Cand );
		StarDay = AuLoadBest( "DataServer\\Auras\\estrelas.txt" , Star );
	}
	if ( c.on && now-lastWatch>=60000 ) { lastWatch = now; AuWatch( &c ); }
	today = AuDay();
	// midnight: the day's stars change. First run on this server: choose them 10 minutes after the start,
	// when the players of the moment have been seen.
	if ( c.on && StarDay!=today && ( StarDay>1 || now-start>600000 ) ) AuStars( today );
	AuRefresh( &c );
}
