// Ordem.cpp - the Ordens de classe: every class has an Order (Ragnarok-style guild of hunters). A character of level 20+
// swears the oath ("/ordem_juramento") and, while it hunts, earns ranks: Iniciado, Companheiro, Veterano, Mestre da Ordem.
// Each rank asks for monsters (and bosses) killed after the oath, gives a title under the name (Titulo.cpp) and an item
// in the Item Distributor. See ordem.md. Config dist/server/Ordem.txt (re-read every 5 minutes):
//   nivel 20                         minimum level to swear
//   rank N KILLS BOSSES | NOME       N = 1..3 (Companheiro, Veterano, Mestre)
//   premio N CODE [QTD]              item for reaching rank N
// Character file DataServer\Ordem\<hash>\<name>.txt: "joined kills bosses rank class". Kills are kept in memory and
// saved every 25 kills and on every rank.
//   #PTDAILY|R|S|joined;class;rank;kills;bosses;nextKills;nextBosses;nextName     (answer to /diarias_dados and /ordem_dados)
//   #PTDAILY|R|N|text                                                              notice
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

int Jornada_IsBoss( smCHAR *lpChar );		// Jornada.cpp: bosses by class or by the map's boss list

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp

#define ORD_RANKS 3
#define ORD_PRIZES 12
#define ORD_CACHE 256

static const char *RankName[ORD_RANKS+1] = { "Iniciado" , "Companheiro" , "Veterano" , "Mestre da Ordem" };

struct sORDPRIZE { int rank; char code[16]; int qty; };
static int MinLevel = 20;
static int NeedKills[ORD_RANKS+1] = { 0 , 1000 , 5000 , 20000 };
static int NeedBoss[ORD_RANKS+1] = { 0 , 0 , 10 , 50 };
static sORDPRIZE Prizes[ORD_PRIZES];
static int PrizeCount = 0;
static DWORD dwLoaded = 0;
static int Loaded = 0;

struct sORDCHAR { char name[32]; int joined, kills, bosses, rank, cls, dirty; };
static sORDCHAR Cache[ORD_CACHE];
static int CacheNext = 0;

static void CheckLoad()
{
	char line[160]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	PrizeCount = 0;
	fp = fopen( "Ordem.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int n, k, b, q; char code[16];
		if ( !strncmp( line , "nivel " , 6 ) ) { MinLevel = atoi( line+6 ); continue; }
		if ( !strncmp( line , "rank " , 5 ) && sscanf( line+5 , "%d %d %d" , &n , &k , &b )==3 && n>=1 && n<=ORD_RANKS ) { NeedKills[n] = k; NeedBoss[n] = b; continue; }
		if ( !strncmp( line , "premio " , 7 ) && PrizeCount<ORD_PRIZES ) {
			q = 1;
			if ( sscanf( line+7 , "%d %15s %d" , &n , code , &q )>=2 && n>=1 && n<=ORD_RANKS ) {
				Prizes[PrizeCount].rank = n; lstrcpy( Prizes[PrizeCount].code , code ); Prizes[PrizeCount].qty = q<1 ? 1 : q; PrizeCount++;
			}
		}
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
	CreateDirectory( "DataServer\\Ordem" , NULL );
	wsprintf( szFile , "DataServer\\Ordem\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Ordem\\%02d\\%s.txt" , h%100 , name );
}

static void Save( sORDCHAR *c )
{
	char szFile[128]; FILE *fp;
	CharFile( c->name , szFile );
	fp = fopen( szFile , "w" );
	if ( !fp ) return;
	fprintf( fp , "%d %d %d %d %d\n" , c->joined , c->kills , c->bosses , c->rank , c->cls );
	fclose( fp );
	c->dirty = 0;
}

static sORDCHAR *Get( rsPLAYINFO *p )
{
	char szFile[128]; FILE *fp; sORDCHAR *c;
	for ( int i=0; i<ORD_CACHE; i++ ) if ( lstrcmpi( Cache[i].name , p->smCharInfo.szName )==0 ) return &Cache[i];
	c = &Cache[CacheNext]; CacheNext = ( CacheNext+1 )%ORD_CACHE;
	if ( c->name[0] && c->dirty ) Save( c );
	ZeroMemory( c , sizeof(sORDCHAR) );
	lstrcpyn( c->name , p->smCharInfo.szName , sizeof(c->name) );
	CharFile( c->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) { fscanf( fp , "%d %d %d %d %d" , &c->joined , &c->kills , &c->bosses , &c->rank , &c->cls ); fclose( fp ); }
	return c;
}

static void Notice( rsPLAYINFO *p , const char *text )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|R|N|%s" , text );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> Ordem: %s" , text );
	SendQuickMessage2( p , msg );
}

static void SendState( rsPLAYINFO *p )
{
	char msg[200]; sORDCHAR *c;
	if ( !p->lpsmSock ) return;
	CheckLoad();
	c = Get( p );
	int nk = 0, nb = 0; const char *nn = "";
	if ( c->joined && c->rank<ORD_RANKS ) { nk = NeedKills[c->rank+1]; nb = NeedBoss[c->rank+1]; nn = RankName[c->rank+1]; }
	wsprintf( msg , "#PTDAILY|R|S|%d;%d;%d;%d;%d;%d;%d;%s" , c->joined , c->joined ? c->cls : (int)p->smCharInfo.JOB_CODE ,
		c->rank , c->kills , c->bosses , nk , nb , nn );
	SendQuickMessage2( p , msg );
}

// the title under the name for the highest rank ("" = none: not sworn or still Iniciado); used by Titulo.cpp
void Ordem_Title( rsPLAYINFO *p , char *out , int size )
{
	out[0] = 0;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	sORDCHAR *c = Get( p );
	if ( !c->joined || c->rank<1 ) return;
	lstrcpyn( out , RankName[c->rank] , size );
	lstrcat( out , " da Ordem" );
	if ( c->rank==3 ) lstrcpyn( out , RankName[3] , size );
}

void Ordem_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	sORDCHAR *c;
	if ( !p || !lpChar || !p->smCharInfo.szName[0] || lpChar->lpMasterPlayInfo ) return;
	c = Get( p );
	if ( !c->joined ) return;
	if ( c->kills<100000000 ) c->kills++;
	if ( Jornada_IsBoss( lpChar ) ) c->bosses++;
	c->dirty++;
	CheckLoad();
	while ( c->rank<ORD_RANKS && c->kills>=NeedKills[c->rank+1] && c->bosses>=NeedBoss[c->rank+1] ) {
		char text[160], doc[100];
		c->rank++;
		wsprintf( text , "Voce agora e %s da Ordem! Premio no Distribuidor de Itens." , RankName[c->rank] );
		wsprintf( doc , "Ordem - %s" , RankName[c->rank] );
		for ( int i=0; i<PrizeCount; i++ ) if ( Prizes[i].rank==c->rank )
			for ( int q=0; q<Prizes[i].qty && q<50; q++ ) rsAddPostBoxItem( p , Prizes[i].code , doc );
		Notice( p , text );
		Save( c );
		SendState( p );
	}
	if ( c->dirty>=25 ) Save( c );
}

int Ordem_Joined( rsPLAYINFO *p )		// for the letters (Cartas.cpp)
{
	CheckLoad();
	return Get( p )->joined;
}

int Ordem_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { SendState( p ); return FALSE; }
	if ( lstrcmpi( szChatCommand , "/ordem_dados" )==0 ) { SendState( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/ordem_juramento" )==0 ) {
		sORDCHAR *c; CheckLoad(); c = Get( p );
		if ( c->joined ) Notice( p , "Voce ja fez o juramento." );
		else if ( p->smCharInfo.Level<MinLevel ) { char t[100]; wsprintf( t , "A Ordem aceita quem chegou ao nivel %d." , MinLevel ); Notice( p , t ); }
		else {
			c->joined = 1; c->cls = (int)p->smCharInfo.JOB_CODE; c->kills = 0; c->bosses = 0; c->rank = 0;
			Save( c );
			Notice( p , "Juramento feito. Voce e Iniciado da Ordem. Cace para subir de posto." );
			Cartas_On( p , "ordem" , 0 );
		}
		SendState( p );
		return TRUE;
	}
	return FALSE;
}
