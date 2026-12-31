// Oferenda.cpp - "Oferenda do Santuario" (7-day login calendar) and "Lembrancas" (free currency
// earned by hunting). See oferenda.md. Server side only, one small text file per account:
// DataServer\Oferenda\<hash>\<account>.txt
//   Lembrancas come from time online (1 a minute, up to 480 minutes a day) and from hunting (1 more for each
//   minute with a kill, up to 240 a day). The automatic ones stop while the account holds 30000 or more.
//   Lines "online N", "caca N" and "carteira N" in Oferenda.txt change the three limits.
//   The same minutes unlock the daily box: 10 active minutes.
//   Calendar: 7 boxes. Claiming today moves to the next box; missing a day steps back ONE box;
//   after box 7 the calendar restarts at box 1.
// Prizes: Oferenda.txt beside server.exe, lines "N CODE" (N = box 1..7, CODE = item as in OpenItem,
// several lines per box allowed) and "N lembrancas 50" for a Lembrancas bonus.
// Page lines (all have fewer than 8 '|' fields, the missions window ignores them):
//   #PTDAILY|O|S|cur|next|claimedToday|activeMin|needMin|lemb       state (answers /diarias_dados)
//   #PTDAILY|O|D|box|code|qty ...                                    one prize line per item (code or "lembrancas")
//   #PTDAILY|O|OK|box|lemb                                           claimed
//   #PTDAILY|O|ERR|reason
// The page claims with the chat command "/oferenda_receber".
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

#define OFER_BOXES		7
#define OFER_NEED_MIN	10
#define LEMB_ONLINE_MAX	480
#define LEMB_HUNT_MAX	240
#define LEMB_WALLET		30000
#define LEMB_MAX		10000000

struct sOFER {
	int cur;			// last box claimed (0..7)
	int lastClaim;		// day number of the last claim
	int day;			// day number of "active"
	int active;			// distinct minutes with a kill today
	int lastMin;		// minute stamp of the last counted kill
	int lemb;			// Lembrancas balance
	int online;			// minutes online counted today
	int lastOn;			// minute stamp of the last counted minute online
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp

// local day number (days since 0000-03-01, civil calendar, local time)
static int OferDay()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth, d = st.wDay;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + d;
}

static int OferSafeID( const char *szID )
{
	if ( !szID || !szID[0] || lstrlen( szID )>31 ) return FALSE;
	for ( const char *p=szID; *p; p++ ) {
		char c = *p;
		if ( !( (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-' ) ) return FALSE;
	}
	return TRUE;
}

static void OferFile( const char *szID , char *szFile )
{
	unsigned h = 0; const char *p;
	for ( p=szID; *p; p++ ) h = h*31 + (unsigned char)tolower(*p);
	CreateDirectory( "DataServer\\Oferenda" , NULL );
	wsprintf( szFile , "DataServer\\Oferenda\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Oferenda\\%02d\\%s.txt" , h%100 , szID );
}

static int LimOnline = LEMB_ONLINE_MAX, LimHunt = LEMB_HUNT_MAX, LimWallet = LEMB_WALLET;

static void OferLimits()
{
	static DWORD last = 0;
	char line[160]; int n;
	if ( last && GetTickCount()-last<300000 ) return;
	last = GetTickCount()|1;
	FILE *fp = fopen( "Oferenda.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "online %d" , &n )==1 && n>=0 && n<=1440 ) LimOnline = n;
		else if ( sscanf( line , "caca %d" , &n )==1 && n>=0 && n<=1440 ) LimHunt = n;
		else if ( sscanf( line , "carteira %d" , &n )==1 && n>0 && n<=LEMB_MAX ) LimWallet = n;
	}
	fclose( fp );
}

static void OferLoad( const char *szID , sOFER *o )
{
	char szFile[128]; FILE *fp;
	ZeroMemory( o , sizeof(*o) );
	if ( !OferSafeID( szID ) ) return;
	OferFile( szID , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		fscanf( fp , "%d %d %d %d %d %d %d %d" , &o->cur , &o->lastClaim , &o->day , &o->active , &o->lastMin , &o->lemb , &o->online , &o->lastOn );
		fclose( fp );
	}
	if ( o->cur<0 || o->cur>OFER_BOXES ) o->cur = 0;
	if ( o->lemb<0 ) o->lemb = 0;
	int today = OferDay();
	if ( o->day!=today ) { o->day = today; o->active = 0; o->online = 0; }
}

static int OferSave( const char *szID , sOFER *o )
{
	char szFile[128]; FILE *fp;
	if ( !OferSafeID( szID ) ) return FALSE;
	OferFile( szID , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d %d %d %d %d %d %d\n" , o->cur , o->lastClaim , o->day , o->active , o->lastMin , o->lemb , o->online , o->lastOn );
	return Guarda_Fechar( fp , szFile );
}

int Vip_LembPct( rsPLAYINFO *p );		// Vip.cpp: 0, 10, 20 or 30

// The n-th Lembranca of today's online (or hunt) count, plus the VIP's share of extra ones
static void OferEarn( rsPLAYINFO *p , sOFER *o , int n )
{
	int pct = Vip_LembPct( p );
	int add = 1 + n*pct/100 - (n-1)*pct/100;
	if ( o->lemb<LimWallet ) o->lemb = o->lemb+add>LimWallet ? LimWallet : o->lemb+add;
}

// the box that today's claim opens (1..7)
static int OferNext( sOFER *o )
{
	int today = OferDay(), base = o->cur;
	if ( o->lastClaim==today ) return o->cur;			// already claimed: the box of today
	if ( o->lastClaim<today-1 && base>0 ) base--;		// missed a day: one box back
	if ( base>=OFER_BOXES ) base = 0;
	return base+1;
}

int Oferenda_GetLemb( const char *szID )
{
	sOFER o;
	OferLoad( szID , &o );
	return o.lemb;
}

void Oferenda_AddLemb( const char *szID , int add )
{
	sOFER o;
	if ( add<=0 ) return;
	OferLoad( szID , &o );
	o.lemb = o.lemb+add>LEMB_MAX ? LEMB_MAX : o.lemb+add;
	OferSave( szID , &o );
}

// returns FALSE when there are not enough Lembrancas
int Oferenda_SpendLemb( const char *szID , int price )
{
	sOFER o;
	OferLoad( szID , &o );
	if ( price<=0 || o.lemb<price ) return FALSE;
	o.lemb -= price;
	return OferSave( szID , &o );
}

// Call where the kill is credited (OnSever.cpp, beside Daily_OnKill).
void Oferenda_OnKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	sOFER o;
	if ( !lpPlayInfo || !lpChar || !lpPlayInfo->szID[0] ) return;
	if ( lpChar->lpMasterPlayInfo ) return;
	int stamp = (int)( time( NULL )/60 );
	OferLoad( lpPlayInfo->szID , &o );
	if ( o.lastMin==stamp ) return;
	o.lastMin = stamp;
	OferLimits();
	if ( o.active<1440 ) {
		o.active++;
		if ( o.active<=LimHunt ) OferEarn( lpPlayInfo , &o , o.active );
	}
	OferSave( lpPlayInfo->szID , &o );
}

// WM_TIMER (OnSever.cpp): once a minute, every character in the game. An offline shop has no socket and does not count.
void Oferenda_Tick()
{
	static DWORD last = 0;
	if ( last && GetTickCount()-last<60000 ) return;
	last = GetTickCount()|1;
	OferLimits();
	int stamp = (int)( time( NULL )/60 );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->szID[0] || !p->smCharInfo.szName[0] ) continue;
		sOFER o;
		OferLoad( p->szID , &o );
		if ( o.lastOn==stamp || o.online>=LimOnline ) continue;		// two characters of one account count once
		o.lastOn = stamp; o.online++;
		OferEarn( p , &o , o.online );
		OferSave( p->szID , &o );
	}
}

static void OferSendPrizes( rsPLAYINFO *lpPlayInfo )
{
	FILE *fp = fopen( "Oferenda.txt" , "r" );
	char line[160], code[64], msg[160]; int box, qty;
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' ) continue;
		qty = 1;
		if ( sscanf( line , "%d %63s %d" , &box , code , &qty )<2 ) continue;
		if ( box<1 || box>OFER_BOXES ) continue;
		wsprintf( msg , "#PTDAILY|O|D|%d|%s|%d" , box , code , qty );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	fclose( fp );
}

static void OferSendData( rsPLAYINFO *lpPlayInfo )
{
	sOFER o; char msg[160];
	OferLoad( lpPlayInfo->szID , &o );
	wsprintf( msg , "#PTDAILY|O|S|%d|%d|%d|%d|%d" , o.cur , OferNext( &o ) , o.lastClaim==OferDay() ? 1 : 0 , o.active , OFER_NEED_MIN );
	SendQuickMessage2( lpPlayInfo , msg );
	OferLimits();
	wsprintf( msg , "#PTDAILY|O|B|%d|%d|%d;%d;%d;%d;%d" , o.lemb , LimOnline+LimHunt ,		// balance, day limit; online;limit;hunt;limit;wallet
		o.online , LimOnline , o.active<LimHunt ? o.active : LimHunt , LimHunt , LimWallet );
	SendQuickMessage2( lpPlayInfo , msg );
	OferSendPrizes( lpPlayInfo );
}

static void OferError( rsPLAYINFO *lpPlayInfo , const char *szReason )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|O|ERR|%s" , szReason );
	SendQuickMessage2( lpPlayInfo , msg );
}

static void OferClaim( rsPLAYINFO *lpPlayInfo )
{
	sOFER o; char msg[160], line[160], code[64]; int box, b, qty, given = 0, bonus = 0;
	OferLoad( lpPlayInfo->szID , &o );
	if ( o.lastClaim==OferDay() ) { OferError( lpPlayInfo , "voce ja recebeu a Oferenda de hoje." ); return; }
	if ( o.active<OFER_NEED_MIN ) { OferError( lpPlayInfo , "cace por mais alguns minutos para liberar." ); return; }
	box = OferNext( &o );
	o.cur = box; o.lastClaim = OferDay();
	if ( !OferSave( lpPlayInfo->szID , &o ) ) { OferError( lpPlayInfo , "nao consegui gravar. Tente de novo." ); return; }		// before the prizes: never twice
	FILE *fp = fopen( "Oferenda.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			if ( line[0]=='/' || line[0]=='#' ) continue;
			qty = 1;
			if ( sscanf( line , "%d %63s %d" , &b , code , &qty )<2 || b!=box ) continue;
			if ( lstrcmpi( code , "lembrancas" )==0 ) { if ( qty>0 && qty<=100000 ) bonus += qty; continue; }
			if ( Premio_Dar( lpPlayInfo , code , "Oferenda do Santuario" ) ) given++;
		}
		fclose( fp );
	}
	o.lemb += bonus; if ( o.lemb>LEMB_MAX ) o.lemb = LEMB_MAX;
	if ( bonus ) OferSave( lpPlayInfo->szID , &o );
	wsprintf( msg , "#PTDAILY|O|OK|%d|%d" , box , o.lemb );
	SendQuickMessage2( lpPlayInfo , msg );
	wsprintf( msg , "> Oferenda do Santuario: dia %d recebido! %s" , box , given ? "Retire os itens no Distribuidor de Itens." : "" );
	SendQuickMessage2( lpPlayInfo , msg );
	Cartas_On( lpPlayInfo , "oferenda" , 0 );
}

// Returns TRUE when the message was an Oferenda command. /diarias_dados returns FALSE after the lines.
int Oferenda_ChatCommand( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	if ( !lpPlayInfo || !lpPlayInfo->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { OferSendData( lpPlayInfo ); return FALSE; }
	if ( lstrcmpi( szChatCommand , "/oferenda_receber" )==0 ) { OferClaim( lpPlayInfo ); return TRUE; }
	return FALSE;
}
