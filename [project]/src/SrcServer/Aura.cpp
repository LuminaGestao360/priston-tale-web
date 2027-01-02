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
//   7 Mestre do Jogo         only the accounts named by *GM_ACCOUNT in server.ini: damage, EXP, gold and drop
//                            (Auras.txt, "gm"), outside the players' cap. "/aura_gm off" plays as a common player.
//   8 Filho dos Deuses       whoever completed the divine set (Divino.cpp): for good, and only a look, no bonus at all
//   9 Aura da Alma           everybody from the first form's level: his own aura, that evolves (Asas.cpp). A small EXP
//                            (Auras.txt, "alma", one number for each of its eight forms); it shows only when he has no other,
//                            or picks it. Sent to the game as 9+form (10 to 17).
//  10 to 14 the auras of the collection (Asas.cpp): bought with gems or found, for good, a small EXP that does not add up
//     among them (Auras.txt, "colecao") and takes no brilho. Sent to the game as 8+n (18 to 22).
// The GM accounts never enter a ranking, with the aura on or off: Estrela (here), Masmorras, Torneio, SOD.
// One aura is shown (8 before the others, then the lowest number, or the one the player picks in the Guarda-roupa; he may also hide it, Asas.cpp),
// but the bonuses of every one earned add up, shown or not, capped (Auras.txt, "teto").
// Torneio and Masmorras already pay their own EXP/gold: the aura only counts them for the cap.
//
// Auras.txt (server folder, reread every 5 minutes):
//   ligado 1                      0 switches every aura (and bonus) off
//   teto 40                       most EXP percent from Torneio + Masmorras + auras together
//   estrela 12 0                  EXP % and gold % of each aura
//   castelo 12 5
//   sod1 12 0
//   sod2 9 0
//   sod3 7 0
//   brilho 2                      EXP % for each strengthening of the aura (Asas.cpp)
//   alma 1 1 2 2 3 3 4 5          EXP % of the aura that evolves, form 1 to 8
//   colecao 3                     EXP % of the auras of the collection, once however many he has
//   gm 1000 1000 1000 1000        the GM aura: extra EXP %, gold %, drop % and damage %
//   nivelmin 100                  lowest level that can be Estrela da Classe
//
// Files: DataServer\Auras\candidatos.txt (best seen per class), DataServer\Auras\estrelas.txt (the day's stars).
// Chat (the game asks, the server answers; the page only draws):
//   /auras_mapa    answers  #PTAURA|-|   and   #PTAURA|character|aura|wings|strengthening of the wings|of the aura|Bodas|spouse|feathers of his wing (Asas.cpp)|hidden|VIP 0..3   for the players on the same map
//   /aura          tells the player which aura he wears and the bonus
//   /aura_gm on, /aura_gm off     GM accounts only; kept in DataServer\Auras\gm-desligada.txt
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
int  SodLedger_ClanFlag( int ClanID );							// SodScore.cpp: Bellatra place 1-3 | Ardor place <<4
void Torneio_ChampionTitle( rsPLAYINFO *p , char *out , int size );	// Torneio.cpp
int  Masmorras_Place( rsPLAYINFO *p );							// Masmorras.cpp: 0 to 2 yesterday's place, -1 none
int  Torneio_ExpPercent( rsPLAYINFO *p );
int  Masmorras_ExpPercent( rsPLAYINFO *p );
int  Torneio_ChampionUntil( rsPLAYINFO *p );					// Torneio.cpp
time_t SodLedger_NextClose( int Arena );						// SodScore.cpp
int  Asa_AuraShow( rsPLAYINFO *p );							// Asas.cpp: 0 the lowest number, -1 none, n that one
int  Asa_Of( rsPLAYINFO *p , int *lpWingLevel , int *lpAuraLevel );		// Asas.cpp
int  Asas_Feathers( rsPLAYINFO *p );
int  Asa_Hidden( rsPLAYINFO *p );
int  Casamento_Glow( rsPLAYINFO *p , const char **mate );		// Casamento.cpp: a couple together
int  Casamento_ExpPercent( rsPLAYINFO *p );
int  Vip_Mark( rsPLAYINFO *p );							// Vip.cpp: 1 to 3
int  Divino_SetDone( rsPLAYINFO *p );							// Divino.cpp
int  Alma_Of( rsPLAYINFO *p , int *lpSteps );					// Asas.cpp: the aura that evolves
int  Asa_AurasOwned( rsPLAYINFO *p );							// Asas.cpp: the collection's
int  Asa_AurasLent( rsPLAYINFO *p );							// ... and those the open beta lends (BetaAberto.cpp)

#define AU_CLASSES	11
#define AU_MAX		15
#define AU_COL		10			// the first of the collection's
#define AU_COL_MASK	( 0x1F<<AU_COL )
#define AU_SON		8			// Filho dos Deuses
#define AU_ALMA		9			// the aura that evolves
static const char *AuName[AU_MAX] = { "", "Gloria Eterna", "Estrela da Classe", "Brasao do Castelo",
	"Chama do Sobrevivente", "Brasa do Sobrevivente", "Fulgor das Masmorras", "Mestre do Jogo", "Filho dos Deuses", "Aura da Alma",
	"Mandala dos Ciclos", "Anel do Eclipse", "Selo Arcano", "Selo Carmesim", "Estrela de Prata" };

struct sAU_CFG { int on, cap, glow, collection, minLevel, gmExp, gmGold, gmDrop, gmDamage; int exp[AU_MAX], gold[AU_MAX], alma[9]; };
struct sAU_BEST { char name[32]; int level; INT64 exp; };

static sAU_BEST Cand[AU_CLASSES+1];		// the best seen in each class (kept on disk)
static sAU_BEST Star[AU_CLASSES+1];		// the day's stars
static int CandLoaded = 0, StarDay = 0;
static int Have[CONNECTMAX];				// the aura each connected player wears now (0 none), set by Aura_Tick
static WORD Mask[CONNECTMAX];				// bit n: aura n is earned (for the bonus)
static char Said[CONNECTMAX][32];			// the name Have[] was worked out for
static char Notice[16][200]; static int NoticeIn = 0, NoticeOut = 0;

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
	Cfg.on = 1; Cfg.cap = 40; Cfg.glow = 2; Cfg.collection = 3; Cfg.minLevel = 100; Cfg.gmExp = 1000; Cfg.gmGold = 1000; Cfg.gmDrop = 1000; Cfg.gmDamage = 1000;
	Cfg.exp[2] = 12; Cfg.exp[3] = 12; Cfg.gold[3] = 5; Cfg.exp[4] = 12; Cfg.exp[5] = 9; Cfg.exp[0] = 7;
	{ static const int alma[9] = { 0 , 1 , 1 , 2 , 2 , 3 , 3 , 4 , 5 }; memcpy( Cfg.alma , alma , sizeof(alma) ); }
	fp = fopen( "Auras.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int a = 0, b = 0;
			if ( line[0]=='/' || line[0]=='#' ) continue;
			if ( sscanf( line , "%31s %d %d" , k , &a , &b )<2 ) continue;
			if ( !lstrcmpi( k , "ligado" ) ) Cfg.on = a;
			else if ( !lstrcmpi( k , "teto" ) && a>=0 ) Cfg.cap = a;
			else if ( !lstrcmpi( k , "brilho" ) && a>=0 ) Cfg.glow = a;
			else if ( !lstrcmpi( k , "colecao" ) && a>=0 ) Cfg.collection = a;
			else if ( !lstrcmpi( k , "nivelmin" ) && a>=1 ) Cfg.minLevel = a;
			else if ( !lstrcmpi( k , "gm" ) ) { Cfg.gmExp = a; Cfg.gmGold = b; sscanf( line , "%*s %*d %*d %d %d" , &Cfg.gmDrop , &Cfg.gmDamage ); }
			else if ( !lstrcmpi( k , "estrela" ) ) { Cfg.exp[2] = a; Cfg.gold[2] = b; }
			else if ( !lstrcmpi( k , "castelo" ) ) { Cfg.exp[3] = a; Cfg.gold[3] = b; }
			else if ( !lstrcmpi( k , "sod1" ) ) { Cfg.exp[4] = a; Cfg.gold[4] = b; }
			else if ( !lstrcmpi( k , "sod2" ) ) { Cfg.exp[5] = a; Cfg.gold[5] = b; }
			else if ( !lstrcmpi( k , "sod3" ) ) { Cfg.exp[0] = a; Cfg.gold[0] = b; }	// slot 0 holds the 3rd place
			else if ( !lstrcmpi( k , "alma" ) ) {
				int *v = Cfg.alma;
				sscanf( line , "%*s %d %d %d %d %d %d %d %d" , v+1 , v+2 , v+3 , v+4 , v+5 , v+6 , v+7 , v+8 );
				for ( int i=1; i<=8; i++ ) if ( v[i]<0 ) v[i] = 0;
			}
		}
		fclose( fp );
	}
	for ( int i=0; i<AU_MAX; i++ ) { if ( Cfg.exp[i]<0 ) Cfg.exp[i] = 0; if ( Cfg.gold[i]<0 ) Cfg.gold[i] = 0; }
	int *gm[4] = { &Cfg.gmExp , &Cfg.gmGold , &Cfg.gmDrop , &Cfg.gmDamage };
	for ( int i=0; i<4; i++ ) { if ( *gm[i]<0 ) *gm[i] = 0; if ( *gm[i]>10000 ) *gm[i] = 10000; }
	*c = Cfg;
}

// ---- the GM -----------------------------------------------------------------------------------
static char GmOff[8][32]; static int GmOffCount = 0, GmOffRead = 0;
#define GM_OFF_FILE "DataServer\\Auras\\gm-desligada.txt"

// One of the accounts of *GM_ACCOUNT. Without that line nobody is (AdminMode alone is not enough: with *GM_CHEATS
// and no *GM_ACCOUNT anybody could become admin).
int Aura_IsGmId( const char *szID )
{
	if ( !szID || !szID[0] ) return FALSE;
	for ( int i=0; i<rsServerConfig.GmAccountCount; i++ )
		if ( !lstrcmpi( szID , rsServerConfig.szGmAccount[i] ) ) return TRUE;
	return FALSE;
}
int Aura_IsGm( rsPLAYINFO *p ) { return p && Aura_IsGmId( p->szID ); }

static int GmOffFind( const char *id )
{
	if ( !GmOffRead ) {
		char line[64]; FILE *fp = fopen( GM_OFF_FILE , "r" );
		GmOffRead = 1;
		if ( fp ) {
			while ( GmOffCount<8 && fgets( line , sizeof(line) , fp ) ) {
				for ( char *q=line; *q; q++ ) if ( *q=='\r' || *q=='\n' ) *q = 0;
				if ( line[0] ) lstrcpyn( GmOff[GmOffCount++] , line , 32 );
			}
			fclose( fp );
		}
	}
	for ( int i=0; i<GmOffCount; i++ ) if ( !lstrcmpi( GmOff[i] , id ) ) return i;
	return -1;
}

static void GmSwitch( rsPLAYINFO *p , int on )
{
	int i = GmOffFind( p->szID );
	if ( on && i>=0 ) { GmOffCount--; if ( i!=GmOffCount ) lstrcpy( GmOff[i] , GmOff[GmOffCount] ); }
	else if ( !on && i<0 && GmOffCount<8 ) lstrcpyn( GmOff[GmOffCount++] , p->szID , 32 );
	else return;
	CreateDirectory( "DataServer" , NULL );
	CreateDirectory( "DataServer\\Auras" , NULL );
	FILE *fp = fopen( GM_OFF_FILE , "w" );
	if ( !fp ) return;
	for ( i=0; i<GmOffCount; i++ ) fprintf( fp , "%s\n" , GmOff[i] );
	fclose( fp );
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
	if ( NoticeIn-NoticeOut>=16 ) return;
	lstrcpyn( Notice[NoticeIn++ & 15] , text , 200 );
}

static void AuSayTick()
{
	static DWORD last = 0;
	if ( NoticeIn==NoticeOut || ( last && GetTickCount()-last<6000 ) ) return;
	last = GetTickCount();
	rsSetNoticeMessage( Notice[NoticeOut++ & 15] );
}

static void AuTell( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "> %s" , text );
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
		if ( Aura_IsGm( p ) ) {		// the GM never takes a player's place
			if ( cls>=1 && cls<=AU_CLASSES && !lstrcmpi( Cand[cls].name , p->smCharInfo.szName ) ) { ZeroMemory( &Cand[cls] , sizeof(sAU_BEST) ); changed = 1; }
			continue;
		}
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
	"Cavaleiro", "Mago", "Sacerdotisa", "Assassina", "Xama", "Artista Marcial" };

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
// bit n of the result: aura n earned. *sodPlace: the best place (1 to 3) in a SOD arena, 0 none
static int AuEarned( rsPLAYINFO *p , int *sodPlace , int *sodArena )
{
	int mask = 0, best = 0;
	char title[48];
	*sodPlace = 0; *sodArena = 0;
	Torneio_ChampionTitle( p , title , sizeof(title) );
	if ( title[0] ) mask |= 1<<1;
	if ( !Aura_IsGm( p ) && AuIsStar( p ) ) mask |= 1<<2;
	if ( Aura_IsGm( p ) && GmOffFind( p->szID )<0 ) mask |= 1<<7;
	if ( rsServerConfig.BlessCastleMode && p->dwClanCode && p->dwClanCode==rsBlessCastle.dwMasterClan ) mask |= 1<<3;
	{
		int clan = rsClan_OfChar( p->smCharInfo.szName , NULL );
		int flag = clan>0 ? SodLedger_ClanFlag( clan ) : 0;
		int bel = flag & 15, ard = (flag>>4) & 15;
		best = bel && ( !ard || bel<=ard ) ? bel : ard;
		*sodArena = best && best!=bel;
	}
	if ( best==1 ) mask |= 1<<4;
	else if ( best>=2 ) mask |= 1<<5;
	*sodPlace = best;
	if ( Masmorras_Place( p )>=0 ) mask |= 1<<6;
	if ( Divino_SetDone( p ) ) mask |= 1<<AU_SON;
	if ( Alma_Of( p , NULL ) ) mask |= 1<<AU_ALMA;
	mask |= Asa_AurasOwned( p ) | Asa_AurasLent( p );
	return mask;
}

static int AuTop( int mask )
{
	if ( mask & (1<<7) ) return 7;		// the GM's aura wins over every other
	if ( mask & (1<<AU_SON) ) return AU_SON;
	for ( int i=1; i<AU_ALMA; i++ ) if ( mask & (1<<i) ) return i;		// won by a feat first,
	for ( int i=AU_COL; i<AU_MAX; i++ ) if ( mask & (1<<i) ) return i;	// then the collection's,
	if ( mask & (1<<AU_ALMA) ) return AU_ALMA;							// the one that evolves last
	return 0;
}

static int AuSlot( rsPLAYINFO *p )
{
	int i = (int)( p-rsPlayInfo );
	return ( i>=0 && i<CONNECTMAX ) ? i : -1;
}

static int Arena[CONNECTMAX];				// the SOD arena of that place: 0 Bellatra, 1 Ardor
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
	if ( m & (1<<AU_ALMA) ) { int f = Alma_Of( &rsPlayInfo[slot] , NULL ); if ( f>0 && f<=8 ) e += c->alma[f]; }
	if ( ( m & AU_COL_MASK ) && Asa_AurasOwned( &rsPlayInfo[slot] ) ) e += c->collection;		// a lent one is only a look
	if ( m & ~((1<<AU_SON)|(1<<AU_ALMA)|AU_COL_MASK) ) { int lv; Asa_Of( &rsPlayInfo[slot] , NULL , &lv ); e += lv*c->glow; }		// a strengthened aura (Asas.cpp)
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
	// the GM is not held by the cap; in a party the EXP is shared, and his bonus must not reach the players
	if ( Mask[slot] & (1<<7) ) return p->dwPartyInfo ? 0 : e;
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

// Extra items dropped, in percent (only the GM aura gives it)
int Aura_DropPercent( rsPLAYINFO *p )
{
	sAU_CFG c; int slot;
	slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	AuConfig( &c );
	return ( c.on && ( Mask[slot] & (1<<7) ) ) ? c.gmDrop : 0;
}

// Damage to a monster after every other rule (Svr_Damge.cpp). Only the Forca do Mundo and the GM aura change it, never
// against players, in the castle or in the SOD. It stops at the life left: Life is a short, and more than that could wrap it.
int Cacadas_Damage( smCHAR *lpChar , int damage );		// Cacadas.cpp
int Cacadas_Equal( smCHAR *lpChar );
int Forca_Damage( rsPLAYINFO *p , smCHAR *lpChar , int damage );		// Forca.cpp: what he conquered in the world, his pet too
int Classes_Damage( rsPLAYINFO *p , smCHAR *lpChar , int damage );		// Classes.cpp: the curve of the class, the marks of the raid
int Classes_Last( rsPLAYINFO *p , smCHAR *lpChar , int damage );
static int GmDamage( rsPLAYINFO *p , smCHAR *lpChar , int damage );
int Aura_Damage( rsPLAYINFO *p , smCHAR *lpChar , int damage )
{
	damage = Classes_Damage( p , lpChar , damage );
	damage = Cacadas_Damage( lpChar , damage );
	if ( Cacadas_Equal( lpChar ) ) return damage>lpChar->smCharInfo.Life[0] ? lpChar->smCharInfo.Life[0] : damage;		// the weekly meeting: no strength of his own changes what a hit is worth
	damage = Forca_Damage( p , lpChar , damage );
	return Classes_Last( p , lpChar , GmDamage( p , lpChar , damage ) );
}

static int GmDamage( rsPLAYINFO *p , smCHAR *lpChar , int damage )
{
	sAU_CFG c; int slot, life; INT64 big;
	slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || damage<=0 || !lpChar || !( Mask[slot] & (1<<7) ) || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return damage;
	if ( lpChar->PartyFlag==rsHARDCORE_EVENT_FLAG || p->Position.Area==rsCASTLE_FIELD ) return damage;
	AuConfig( &c );
	if ( !c.on ) return damage;
	life = lpChar->smCharInfo.Life[0];
	big = (INT64)damage*(100+c.gmDamage)/100;
	if ( big>life ) big = life;
	return big>damage ? (int)big : damage;
}

// The first of p's auras (0: he has none), whether he shows it or not.
int Aura_Of( rsPLAYINFO *p )
{
	int slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	return Have[slot];
}

// bit n: aura n earned now (Asas.cpp: the wings that come with the same feats)
int Aura_Mask( rsPLAYINFO *p )
{
	int slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return 0;
	return Mask[slot];
}

// Asas.cpp: aura n has just become his. Without this the answer to his purchase would still show it locked, until the next AuRefresh
void Aura_Won( rsPLAYINFO *p , int n )
{
	int slot = p ? AuSlot( p ) : -1;
	if ( slot<0 || Said[slot][0]==0 || lstrcmpi( Said[slot] , p->smCharInfo.szName ) ) return;
	Mask[slot] |= (WORD)( 1<<n );
	if ( !Have[slot] ) Have[slot] = n;
}

// The aura to draw on p (0 none): as he picked. One he no longer has gives way to the first of the others.
int Aura_Shown( rsPLAYINFO *p )
{
	int a = Aura_Of( p ), pick = a || ( Aura_Mask( p ) & AU_COL_MASK ) ? Asa_AuraShow( p ) : 0;
	if ( pick<0 ) return 0;
	return pick && ( Aura_Mask( p ) & (1<<pick) ) ? pick : a;
}

// Minutes until aura n of p comes up for renewal; -1: no date (the castle, the GM, the divine set)
int Aura_MinutesLeft( rsPLAYINFO *p , int n )
{
	int slot = AuSlot( p ); time_t now = time( NULL ), end = 0;
	struct tm t = *localtime( &now );
	t.tm_hour = 0; t.tm_min = 0; t.tm_sec = 0; t.tm_isdst = -1;
	if ( n==2 || n==6 ) { t.tm_mday++; end = mktime( &t ); }
	else if ( n==1 ) {
		int d = Torneio_ChampionUntil( p );
		if ( !d ) return -1;
		t.tm_year = d/10000-1900; t.tm_mon = d/100%100-1; t.tm_mday = d%100+1;		// that whole day still counts
		end = mktime( &t );
	}
	else if ( ( n==4 || n==5 ) && slot>=0 ) end = SodLedger_NextClose( Arena[slot] );
	if ( end<=now ) return -1;
	return (int)( ( end-now )/60 );
}

void Aura_SendMap( rsPLAYINFO *p );
static void AuRefresh( const sAU_CFG *c )
{
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		int mask, place, arena = 0, top, old;
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->smCharInfo.szName[0] ) { Said[i][0] = 0; Have[i] = 0; Mask[i] = 0; continue; }
		mask = c->on ? AuEarned( p , &place , &arena ) : 0;
		if ( !c->on ) place = 0;
		top = AuTop( mask & ~( Asa_AurasLent( p ) & ~Asa_AurasOwned( p ) ) );		// a lent one shows only when he picks it
		old = lstrcmpi( Said[i] , p->smCharInfo.szName )==0 ? Have[i] : -1;		// -1: just arrived
		Mask[i] = (WORD)mask;
		Place[i] = place; Arena[i] = arena;
		Have[i] = top;
		lstrcpyn( Said[i] , p->smCharInfo.szName , sizeof(Said[i]) );
		if ( old>=0 && old!=top ) {
			char msg[200];
			if ( top==AU_ALMA && old>0 ) wsprintf( msg , "Sua aura %s chegou ao fim. Voce volta a sua Aura da Alma." , AuName[old] );
			else if ( top==AU_ALMA ) lstrcpy( msg , "Sua Aura da Alma nasceu! Abra o Guarda-roupa, aba Auras, para evolui-la." );
			else if ( top ) wsprintf( msg , "Voce recebeu a aura %s!" , AuName[top] );
			else wsprintf( msg , "Sua aura %s chegou ao fim." , AuName[old] );
			AuTell( p , msg );
			Aura_SendMap( p );		// at once on his own screen; the others see it at their next question
		}
	}
}

// ---- chat -------------------------------------------------------------------------------------
// The wearers on p's map. Also sent right after he picks wings (Asas.cpp)
void Aura_SendMap( rsPLAYINFO *p )
{
	char msg[160]; int sent = 0;
	SendQuickMessage2( p , "#PTAURA|-|" );
	for ( int i=-1; i<CONNECTMAX && sent<48; i++ ) {		// -1: himself, always among the 48
		rsPLAYINFO *o = i<0 ? p : &rsPlayInfo[i];
		if ( i>=0 && o==p ) continue;
		if ( !o->lpsmSock || !o->TransInfoFlag || o->Position.Area!=p->Position.Area ) continue;
		int wingLevel, auraLevel, aura = Aura_Shown( o ), wing = Asa_Of( o , &wingLevel , &auraLevel );
		if ( aura>=AU_COL ) { aura += 8; auraLevel = 0; }		// 18 to 22: the collection's
		else if ( aura==AU_ALMA ) aura = AU_ALMA+Alma_Of( o , &auraLevel );		// 10 to 17, with its steps as the strength
		const char *mate = ""; int bodas = Casamento_Glow( o , &mate );
		int feathers = Asas_Feathers( o ), hidden = wing && Asa_Hidden( o );
		if ( hidden && o!=p ) wing = 0;			// himself is told: they still give their bonus
		if ( aura<=0 && !wing && !bodas && ( o!=p || !feathers ) ) continue;		// his own count without any wings on: they carry a bonus
		wsprintf( msg , "#PTAURA|%s|%d|%d|%d|%d|%d|%s|%d|%d|%d" , o->smCharInfo.szName , aura>0 ? aura : 0 , wing , wingLevel , auraLevel , bodas , mate , feathers , hidden , Vip_Mark( o ) );		// an older game reads only the first ones
		SendQuickMessage2( p , msg );
		sent++;
	}
}

int Aura_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/auras_mapa" )==0 ) { Aura_SendMap( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/aura" )==0 ) {
		char msg[220]; int a = Aura_Of( p ), pct = Aura_ExpExtra( p , Torneio_ExpPercent( p ) + Masmorras_ExpPercent( p ) + Casamento_ExpPercent( p ) );
		if ( a==7 ) {
			sAU_CFG c; AuConfig( &c );
			wsprintf( msg , "Aura %s ligada: dano +%d%%, EXP +%d%% (fora de grupo), ouro +%d%%, itens +%d%%. /aura_gm off joga como jogador comum." ,
				AuName[7] , c.gmDamage , c.gmExp , c.gmGold , c.gmDrop );
		}
		else if ( a ) wsprintf( msg , "Sua aura: %s. EXP extra das auras: +%d%%, ouro extra: +%d%%." , AuName[a] , pct , Aura_GoldPercent( p ) );
		else lstrcpy( msg , "Voce nao tem aura agora. Ganhe uma no Torneio, no Castelo, no SOD, nas Masmorras, no Caminho dos Deuses ou sendo a estrela da sua classe." );
		AuTell( p , msg );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/aura_gm" , 8 ) ) {
		if ( !Aura_IsGm( p ) ) return FALSE;
		if ( strstr( szChatCommand+8 , "off" ) ) { GmSwitch( p , FALSE ); AuTell( p , "Aura de GM desligada: voce joga como jogador comum." ); }
		else if ( strstr( szChatCommand+8 , "on" ) ) { GmSwitch( p , TRUE ); AuTell( p , "Aura de GM ligada." ); }
		else AuTell( p , "Use /aura_gm on ou /aura_gm off." );
		sAU_CFG c; AuConfig( &c ); AuRefresh( &c );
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
