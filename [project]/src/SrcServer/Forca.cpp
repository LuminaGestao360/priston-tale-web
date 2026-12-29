// Forca.cpp - "Forca do Mundo": the percent of damage and of life a character gets from everything it conquered in the
// world (wing, seals, pet, Order, marriage, album), in ONE sum. See forca.md. The sums are in ForcaConta.h.
//
// Damage is added here, to the blow (Aura_Damage, Aura.cpp, and rsSendAttackUser, Svr_Damge.cpp). Life is worked out by
// the game (SetItemToChar, sinInvenTory.cpp), so the server tells it how much:
//   #PTFORCA|tenths of a percent of life, already as it counts on this map     answers /forca_vida, and again when it changes
// and the site's page (forca.js), as answer to /diarias_dados and /forca_dados, and whenever something changed:
//   #PTDAILY|FOR|damage;life;how much of it counts here (100, 50 or 0)|damage,life,most;... one for each FM_ of ForcaConta.h
//
// Where it counts: monsters of every map, whole, but not in the castle nor in the SOD, whose points come from the damage.
// Between players, half (Zona de Guerra, castle, duel). In the Arena and in the Torneio, nothing: damage nor life.
#include <windows.h>
#include <stdio.h>
#include <string.h>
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
#include "ForcaConta.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Asa_Owned( rsPLAYINFO *p , int *glow );								// Asas.cpp
void Asas_Look( rsPLAYINFO *p );
void Jornada_Chapters( const char *szName , int *silver , int *gold );	// Jornada.cpp
int Pets_Forca( rsPLAYINFO *p , int *side , int *species );				// Pets.cpp
int Ordem_Rank( rsPLAYINFO *p );										// Ordem.cpp
int Casamento_Bodas( rsPLAYINFO *p );									// Casamento.cpp
int Chama_Weeks( rsPLAYINFO *p );										// Chama.cpp
int Marcos_Count( rsPLAYINFO *p );										// Missoes.cpp
int Pvp_InDuel( rsPLAYINFO *p );										// Pvp.cpp
void Novidades_OnHit( rsPLAYINFO *p );									// Novidades.cpp

struct sFORCA {
	char name[32]; DWORD serial;
	int game;						// his game asked for the life (/forca_vida): an older one would write the line in the chat
	int silver, gold;				// chapters: read once from the character's file, and again after a new seal
	int part[FM_KINDS][2], place, saidLife;
	int said[FM_KINDS][2], saidPlace;	// what the page was told last
};
static sFORCA Forca[CONNECTMAX];
static char Owed[CONNECTMAX];			// the page asked before he was all here (his level decides his wing): told as soon as he is
static sFORCA_CFG Cfg;
static int CfgLoaded = 0;
static DWORD dwCfg = 0;

// ---- Forca.txt (server folder, read again every 5 minutes) ----
static void Numbers( char *s , int *out , int n )
{
	int i = 0;
	for ( char *t=strtok( s , " \t\r\n" ); t && i<n; t=strtok( NULL , " \t\r\n" ) ) { int v = atoi( t ); out[i++] = v<0 ? 0 : v>2000 ? 2000 : v; }
}

static void Config()
{
	char line[200]; FILE *fp;
	if ( CfgLoaded && GetTickCount()-dwCfg<300000 ) return;
	CfgLoaded = 1; dwCfg = GetTickCount();
	sFORCA_CFG c = Forca_Default();
	fp = fopen( "Forca.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			char *v = strchr( line , ' ' ); int n[2] = { 0 , 0 };
			if ( line[0]=='/' || !v ) continue;
			*v++ = 0;
			if ( !lstrcmpi( line , "ligada" ) ) Numbers( v , &c.on , 1 );
			else if ( !lstrcmpi( line , "teto" ) ) Numbers( v , &c.top , 1 );
			else if ( !lstrcmpi( line , "maximos" ) ) Numbers( v , c.max , FM_KINDS );
			else if ( !lstrcmpi( line , "asa" ) ) { Numbers( v , n , 2 ); if ( n[0]>=1 && n[0]<=FM_WINGS ) c.wing[n[0]] = n[1]; }
			else if ( !lstrcmpi( line , "brilho" ) ) Numbers( v , &c.glow , 1 );
			else if ( !lstrcmpi( line , "selos" ) ) { n[0] = c.silver; n[1] = c.gold; Numbers( v , n , 2 ); c.silver = n[0]; c.gold = n[1]; }
			else if ( !lstrcmpi( line , "pet" ) ) {
				int k[6] = { c.petMain , c.petOther , c.petEven , c.petMainMax , c.petOtherMax , c.petEvenMax };
				Numbers( v , k , 6 );
				c.petMain = k[0]; c.petOther = k[1]; c.petEven = k[2]; c.petMainMax = k[3]; c.petOtherMax = k[4]; c.petEvenMax = k[5];
			}
			else if ( !lstrcmpi( line , "album" ) ) { n[0] = c.album; n[1] = c.albumEach; Numbers( v , n , 2 ); c.album = n[0]; c.albumEach = n[1]; }
			else if ( !lstrcmpi( line , "ordem" ) ) Numbers( v , c.order , FM_ORDERS );
			else if ( !lstrcmpi( line , "bodas" ) ) Numbers( v , c.bodas , FM_BODAS );
			else if ( !lstrcmpi( line , "marcos" ) ) { n[0] = c.marks; n[1] = c.marksEach; Numbers( v , n , 2 ); c.marks = n[0]; c.marksEach = n[1]; }
			else if ( !lstrcmpi( line , "cla" ) ) Numbers( v , c.clan , FM_CLANS );
			else if ( !lstrcmpi( line , "guerra" ) ) { Numbers( v , &c.war , 1 ); if ( c.war>100 ) c.war = 100; }
		}
		fclose( fp );
	}
	Cfg = c;
}

// ---- how much a character has ----
static int Slot( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	return i>=0 && i<CONNECTMAX && p->smCharInfo.szName[0] ? i : -1;
}

static int Place( rsPLAYINFO *p )		// percent of it that counts where he is
{
	int f = (int)p->Position.Area;
	if ( f==PVP_FIELD_TORNEIO ) return 0;
	if ( f==PVP_FIELD_ARENA ) return Pvp_InDuel( p ) ? Cfg.war : 0;
	return PVP_IS_FIELD( f ) || f==rsCASTLE_FIELD ? Cfg.war : 100;
}

static void Work( rsPLAYINFO *p , sFORCA *w )
{
	int glow = 0, side = -1, species = 0, n;
	ZeroMemory( w->part , sizeof(w->part) );
	w->place = Place( p );
	n = Asa_Owned( p , &glow );
	w->part[FM_ASA][0] = w->part[FM_ASA][1] = Forca_Wing( Cfg , n , glow );
	w->part[FM_SELOS][0] = w->part[FM_SELOS][1] = w->silver*Cfg.silver + w->gold*Cfg.gold;
	n = Pets_Forca( p , &side , &species );
	w->part[FM_PET][FM_DANO] = Forca_Pet( Cfg , n , side , FM_DANO );
	w->part[FM_PET][FM_VIDA] = Forca_Pet( Cfg , n , side , FM_VIDA );
	w->part[FM_ALBUM][0] = w->part[FM_ALBUM][1] = Forca_Album( Cfg , species );
	n = Ordem_Rank( p );
	if ( n>=0 && n<FM_ORDERS ) w->part[FM_ORDEM][0] = w->part[FM_ORDEM][1] = Cfg.order[n];
	w->part[FM_MARCOS][0] = w->part[FM_MARCOS][1] = Forca_Marks( Cfg , Marcos_Count( p ) );
	w->part[FM_CLA][0] = w->part[FM_CLA][1] = Forca_Clan( Cfg , Chama_Weeks( p ) , NULL );
	n = Casamento_Bodas( p );
	if ( n>=1 && n<=FM_BODAS ) w->part[FM_CASAMENTO][0] = w->part[FM_CASAMENTO][1] = Cfg.bodas[n-1];
}

static sFORCA *Get( rsPLAYINFO *p )
{
	int i = Slot( p );
	if ( i<0 ) return NULL;
	sFORCA *w = &Forca[i];
	Config();
	if ( w->serial==p->dwObjectSerial && !lstrcmpi( w->name , p->smCharInfo.szName ) ) return w;
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	w->serial = p->dwObjectSerial;
	w->saidLife = -1;
	Jornada_Chapters( w->name , &w->silver , &w->gold );
	Work( p , w );
	return w;
}

// For the window of the wings (Asas.cpp): what wings n give as a form, without the brilho, or what his wing gives now (n 0)
int Forca_WingNow( rsPLAYINFO *p , int n , int *most )
{
	int glow = 0;
	Config();
	if ( most ) *most = Cfg.max[FM_ASA];
	if ( n ) return n>=1 && n<=FM_WINGS ? Cfg.wing[n] : 0;
	n = Asa_Owned( p , &glow );
	return Forca_Wing( Cfg , n , glow );
}

// For the window of the clan (Chama.cpp)
int Forca_ClanWeeks( int weeks , int *next ) { Config(); return Forca_Clan( Cfg , weeks , next ); }

// a new seal (Jornada.cpp)
void Forca_Seals( rsPLAYINFO *p )
{
	sFORCA *w = Get( p );
	if ( w ) Jornada_Chapters( w->name , &w->silver , &w->gold );
}

static void SendPage( rsPLAYINFO *p , sFORCA *w )
{
	char msg[240];
	if ( !Cfg.on ) return;				// the page shows nothing of it
	wsprintf( msg , "#PTDAILY|FOR|%d;%d;%d|" , Forca_Sum( Cfg , w->part , FM_DANO ) , Forca_Sum( Cfg , w->part , FM_VIDA ) , w->place );
	for ( int i=0; i<FM_KINDS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ";%d,%d,%d" : "%d,%d,%d" , w->part[i][FM_DANO] , w->part[i][FM_VIDA] , Cfg.max[i] );
	SendQuickMessage2( p , msg );
	memcpy( w->said , w->part , sizeof(w->said) ); w->saidPlace = w->place;
	Owed[p-rsPlayInfo] = 0;
}

static int Life( sFORCA *w ) { return Forca_Sum( Cfg , w->part , FM_VIDA )*w->place/100; }

static void SendLife( rsPLAYINFO *p , sFORCA *w )
{
	char msg[40];
	w->saidLife = Life( w );
	wsprintf( msg , "#PTFORCA|%d" , w->saidLife );
	SendQuickMessage2( p , msg );
}

void Forca_Tick()		// WM_TIMER, OnSever.cpp
{
	static DWORD last = 0; DWORD now = GetTickCount();
	if ( now-last<1500 ) return;
	last = now;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->smCharInfo.szName[0] ) { Forca[i].name[0] = 0; continue; }
		sFORCA *w = Get( p );
		if ( !w ) continue;
		Asas_Look( p );
		Work( p , w );
		if ( w->game && Life( w )!=w->saidLife ) SendLife( p , w );
		if ( Owed[i] || w->place!=w->saidPlace || memcmp( w->said , w->part , sizeof(w->said) ) ) SendPage( p , w );
	}
}

// ---- the blow ----
// On a monster, after every other rule. Never on a player's summoned creature. It stops at the life left: Life is a short.
int Forca_Damage( rsPLAYINFO *p , smCHAR *lpChar , int damage )
{
	Novidades_OnHit( p );
	if ( !p || !lpChar || damage<=0 || lpChar->lpMasterPlayInfo || lpChar->PartyFlag==rsHARDCORE_EVENT_FLAG || p->Position.Area==rsCASTLE_FIELD ) return damage;
	sFORCA *w = Get( p );
	if ( !w ) return damage;
	__int64 big = Forca_Apply( damage , Forca_Sum( Cfg , w->part , FM_DANO )*w->place/100 );
	if ( big>lpChar->smCharInfo.Life[0] ) big = lpChar->smCharInfo.Life[0];
	return big>damage ? (int)big : damage;
}

// On another player (rsSendAttackUser), wherever they may fight
int Forca_Power( rsPLAYINFO *p , int power )
{
	sFORCA *w = power>0 ? Get( p ) : NULL;
	if ( !w ) return power;
	__int64 big = Forca_Apply( power , Forca_Sum( Cfg , w->part , FM_DANO )*Forca_Least( Place( p ) , Cfg.war )/100 );
	return big>30000 ? ( power>30000 ? power : 30000 ) : (int)big;
}

int Forca_ChatCommand( rsPLAYINFO *p , char *s )
{
	if ( !lstrcmpi( s , "/forca_vida" ) ) {
		sFORCA *g = Get( p );
		if ( g ) { g->game = 1; Work( p , g ); SendLife( p , g ); }
		return TRUE;
	}
	int data = lstrcmpi( s , "/diarias_dados" )==0;
	if ( !data && lstrcmpi( s , "/forca_dados" ) ) return FALSE;
	sFORCA *w = Get( p );
	if ( w && !p->TransInfoFlag ) Owed[p-rsPlayInfo] = 1;
	else if ( w ) { Work( p , w ); SendPage( p , w ); }
	return !data;			// /diarias_dados: the others answer it too
}
