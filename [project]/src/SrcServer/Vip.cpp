// Vip.cpp - the "Passe do Viajante" (VIP). See vip.md.
// Server side only. The server decides and keeps the expiry dates; the browser never does.
// The Passe sells comfort and looks only: warehouse tabs 2 and 3, costumes while it is
// active. It never changes damage, defence, EXP, gold or drops, and it is not part of the 25% cap.
//
// Per account: DataServer\Vip\<nn>\<account>.txt, lines "passe <date>", "aba2 <date>", "aba3 <date>"
// (dates are UNIX seconds, server clock, UTC). Nothing is ever deleted when a date
// passes: the warehouse (done elsewhere) only stops accepting deposits in tabs 2/3.
// Warehouse rule (one place): Vip_AbaLiberada( account , 2 or 3 ):
//   GM account (*GM_ACCOUNT) = always; or "passe" still valid; or "abaN" still valid.
// Products sold by the Loja (Loja.txt, tab "Passe"): VIP7 / VIP30 (the Passe, days in the code),
// ABA2 / ABA3 (one tab, 30 days). Free days (Daily month chest, Jornada gold) never put the
// Passe more than VIP_FREE_AHEAD_DAYS ahead of today.
// Costumes: Vip.txt lists the looks ("traje CODE"); VipSendLooks sends them only while the Passe is active, and the game's
// Guarda-roupa shows them only while the page lists them. A costume is never an item given for good.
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

#define VIP_FREE_AHEAD_DAYS		14			// free days never stack beyond this many days ahead
#define VIP_MAX_AHEAD_DAYS		365			// even bought time: a typo must not give years
#define VIP_DAY					86400

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *FindUserFromID( char *szID );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Aura_IsGm( rsPLAYINFO *p );		// Aura.cpp: an account of *GM_ACCOUNT

struct sVIP { __int64 passe, aba2, aba3; };

static int VipSafeID( const char *szID )
{
	if ( !szID || !szID[0] || lstrlen( szID )>31 ) return FALSE;
	for ( const char *p=szID; *p; p++ ) {
		char c = *p;
		if ( !( (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-' ) ) return FALSE;
	}
	return TRUE;
}

static __int64 VipNow() { return (__int64)time( NULL ); }

static void VipFile( const char *szID , char *szFile )
{
	unsigned h = 0; const char *p;
	for ( p=szID; *p; p++ ) h = h*31 + (unsigned char)tolower(*p);
	CreateDirectory( "DataServer\\Vip" , NULL );
	wsprintf( szFile , "DataServer\\Vip\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Vip\\%02d\\%s.txt" , h%100 , szID );
}

static void VipLoad( const char *szID , sVIP *v )
{
	char szFile[128], line[96]; FILE *fp;
	ZeroMemory( v , sizeof(*v) );
	if ( !VipSafeID( szID ) ) return;
	VipFile( szID , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char k[16]; __int64 n = 0;
		if ( sscanf( line , "%15s %I64d" , k , &n )!=2 ) continue;
		if ( !lstrcmpi( k , "passe" ) ) v->passe = n;
		else if ( !lstrcmpi( k , "aba2" ) ) v->aba2 = n;
		else if ( !lstrcmpi( k , "aba3" ) ) v->aba3 = n;
	}
	fclose( fp );
}

static int VipSave( const char *szID , sVIP *v )
{
	char szFile[128]; FILE *fp;
	if ( !VipSafeID( szID ) ) return FALSE;
	VipFile( szID , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "passe %I64d\naba2 %I64d\naba3 %I64d\n" , v->passe , v->aba2 , v->aba3 );
	return Guarda_Fechar( fp , szFile );
}

static void VipLog( const char *szWhat )
{
	SYSTEMTIME st; FILE *fp;
	CreateDirectory( "DataServer\\Loja" , NULL );
	fp = fopen( "DataServer\\Loja\\registro.txt" , "a" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%04d-%02d-%02d %02d:%02d:%02d %s\n" , st.wYear , st.wMonth , st.wDay , st.wHour , st.wMinute , st.wSecond , szWhat );
	fclose( fp );
}

// "VIP7", "VIP30" (any days 1..365) = the Passe; "ABA2" / "ABA3" = one tab for 30 days.
// Returns the days (0 = not a Passe product) and which field: 1 passe, 2 aba2, 3 aba3.
int Vip_ProductDays( const char *szCode , int *which )
{
	int d;
	if ( !szCode ) return 0;
	if ( !_strnicmp( szCode , "VIP" , 3 ) && ( d = atoi( szCode+3 ) )>=1 && d<=365 ) { if ( which ) *which = 1; return d; }
	if ( !lstrcmpi( szCode , "ABA2" ) ) { if ( which ) *which = 2; return 30; }
	if ( !lstrcmpi( szCode , "ABA3" ) ) { if ( which ) *which = 3; return 30; }
	return 0;
}

// Bought or given by a GM: adds days after what is left (never from the past).
static __int64 VipAddDays( const char *szID , int which , int days )
{
	sVIP v; __int64 now = VipNow(), *f, end, cap = now + (__int64)VIP_MAX_AHEAD_DAYS*VIP_DAY;
	VipLoad( szID , &v );
	f = which==2 ? &v.aba2 : which==3 ? &v.aba3 : &v.passe;
	end = ( *f>now ? *f : now ) + (__int64)days*VIP_DAY;
	if ( end>cap ) end = cap;
	if ( end<*f ) end = *f;			// a negative number from a GM may shorten, never below now
	if ( end<now ) end = now;
	*f = end;
	VipSave( szID , &v );
	return end;
}

int Vip_Buy( rsPLAYINFO *lpTo , const char *szCode )
{
	int which = 0, days = Vip_ProductDays( szCode , &which );
	if ( !days || !lpTo || !VipSafeID( lpTo->szID ) ) return FALSE;
	VipAddDays( lpTo->szID , which , days );
	return TRUE;
}

static int VipDaysLeft( __int64 end )
{
	__int64 now = VipNow();
	if ( end<=now ) return 0;
	return (int)( ( end-now + VIP_DAY-1 )/VIP_DAY );
}

int Vip_IsGm( rsPLAYINFO *p ) { return Aura_IsGm( p ); }

// The Passe (marks, monthly costume). GM accounts always.
int Vip_Active( rsPLAYINFO *p )
{
	sVIP v;
	if ( !p || !p->szID[0] ) return FALSE;
	if ( Aura_IsGm( p ) ) return TRUE;
	VipLoad( p->szID , &v );
	return v.passe>VipNow();
}

// THE rule for the warehouse (tab n = 2 or 3). Tab 1 is always free.
int Vip_AbaLiberada( rsPLAYINFO *p , int n )
{
	sVIP v;
	if ( n<=1 ) return TRUE;
	if ( n>3 || !p || !p->szID[0] ) return FALSE;
	if ( Aura_IsGm( p ) ) return TRUE;
	VipLoad( p->szID , &v );
	return v.passe>VipNow() || ( n==2 ? v.aba2 : v.aba3 )>VipNow();
}

// When tab n stops taking deposits (UNIX seconds): -1 never (GM), 0 it never took any.
__int64 Vip_AbaVence( rsPLAYINFO *p , int n )
{
	sVIP v; __int64 t;
	if ( n<=1 ) return -1;
	if ( n>3 || !p || !p->szID[0] ) return 0;
	if ( Aura_IsGm( p ) ) return -1;
	VipLoad( p->szID , &v );
	t = n==2 ? v.aba2 : v.aba3;
	return v.passe>t ? v.passe : t;
}

// Free days from playing (Daily month chest, Jornada gold). Returns the days really added.
int Vip_AddFreeDays( rsPLAYINFO *p , int days , const char *szWhy )
{
	sVIP v; __int64 now = VipNow(), cap = now + (__int64)VIP_FREE_AHEAD_DAYS*VIP_DAY, base, end;
	char msg[200]; int got;
	if ( !p || !VipSafeID( p->szID ) || days<=0 ) return 0;
	VipLoad( p->szID , &v );
	base = v.passe>now ? v.passe : now;
	end = base + (__int64)days*VIP_DAY;
	if ( end>cap ) end = cap;
	if ( end<=base ) {
		SendQuickMessage2( p , "> Passe do Viajante: voce ja tem dias de sobra, o brinde de dias gratis nao soma mais por enquanto." );
		return 0;
	}
	got = (int)( ( end-base )/VIP_DAY );
	if ( got<1 ) got = 1;
	v.passe = end;
	VipSave( p->szID , &v );
	wsprintf( msg , "BRINDE conta=%s passe+%dd motivo=%s" , p->szID , got , szWhy ? szWhy : "-" );
	VipLog( msg );
	wsprintf( msg , "> Passe do Viajante: +%d dia(s) de brinde (%s)! Faltam %d dia(s)." , got , szWhy ? szWhy : "jogo" , VipDaysLeft( end ) );
	SendQuickMessage2( p , msg );
	return got;
}

static void VipSendStatus( rsPLAYINFO *p , int chat )
{
	sVIP v; char msg[200]; int gm = Aura_IsGm( p ), dp, d2, d3;
	VipLoad( p->szID , &v );
	dp = VipDaysLeft( v.passe ); d2 = VipDaysLeft( v.aba2 ); d3 = VipDaysLeft( v.aba3 );
	// for the page (later): #PTDAILY|V|gm|passeDays|aba2Days|aba3Days
	wsprintf( msg , "#PTDAILY|V|%d|%d|%d|%d" , gm , dp , d2 , d3 );
	SendQuickMessage2( p , msg );
	if ( chat ) {
		if ( gm ) wsprintf( msg , "> Passe do Viajante: conta GM, tudo liberado." );
		else wsprintf( msg , "> Passe do Viajante: %s | Aba 2 do armazem: %s | Aba 3: %s" ,
			dp ? "ativo" : "sem Passe" , ( dp || d2 ) ? "liberada" : "so retirada" , ( dp || d3 ) ? "liberada" : "so retirada" );
		SendQuickMessage2( p , msg );
		if ( !gm ) {
			if ( dp ) { wsprintf( msg , "> Faltam %d dia(s) de Passe." , dp ); SendQuickMessage2( p , msg ); }
			if ( d2 ) { wsprintf( msg , "> Faltam %d dia(s) da aba 2 avulsa." , d2 ); SendQuickMessage2( p , msg ); }
			if ( d3 ) { wsprintf( msg , "> Faltam %d dia(s) da aba 3 avulsa." , d3 ); SendQuickMessage2( p , msg ); }
		}
	}
	if ( !gm && dp>0 && dp<=3 ) {
		wsprintf( msg , "> Passe do Viajante: acaba em %d dia(s). Renove na Loja (os itens guardados nao se perdem)." , dp );
		SendQuickMessage2( p , msg );
	}
}

// Vip.txt beside server.exe: lines "traje CODE" (an armour or robe code of GameServer\OpenItem, e.g. CA553). While the
// account's Passe is active (or it is a GM account) these are sent to the page as #PTDAILY|V|T|n;n;..., the
// numbers the client knows the looks by; the page tells the game, whose Guarda-roupa lists them. With no Passe the
// line is empty, so the looks vanish at once (nothing is kept for good).
static void VipSendLooks( rsPLAYINFO *p )
{
	FILE *fp = fopen( "Vip.txt" , "r" ); char line[96], msg[256]; int n = 0;
	char list[200]; list[0] = 0;
	if ( fp ) {
		if ( Vip_Active( p ) ) {
			while ( n<16 && fgets( line , sizeof(line) , fp ) ) {
				char k[16], c[16]; DWORD code = 0;
				if ( line[0]=='#' || line[0]=='/' ) continue;
				if ( sscanf( line , "%15s %15s" , k , c )!=2 || lstrcmpi( k , "traje" ) ) continue;
				for ( int i=0; i<MAX_ITEM; i++ ) if ( lstrcmpi( sItem[i].LastCategory , c )==0 ) { code = sItem[i].CODE; break; }
				if ( !code ) continue;
				wsprintf( msg , "%s%u" , n ? ";" : "" , (unsigned)code );
				if ( lstrlen( list )+lstrlen( msg )>=190 ) break;
				lstrcat( list , msg ); n++;
			}
		}
		fclose( fp );
	}
	wsprintf( msg , "#PTDAILY|V|T|%s" , list );
	SendQuickMessage2( p , msg );
}

void Vip_SendData( rsPLAYINFO *p ) { if ( p && p->szID[0] ) { VipSendStatus( p , 0 ); VipSendLooks( p ); } }

static void VipGm( rsPLAYINFO *p , char *szArgs )
{
	char szID[64] = { 0 }, what[16] = { 0 }, msg[256]; int days = 0, which = 1;
	// /darvip <conta> <dias>   or   /darvip <conta> aba2|aba3 <dias>
	int n = sscanf( szArgs , "%63s %15s %d" , szID , what , &days );
	if ( n==2 ) { days = atoi( what ); what[0] = 0; }
	if ( n<2 || !days || !VipSafeID( szID ) || days<-365 || days>365 ) {
		SendQuickMessage2( p , "> Uso: /darvip <conta> <dias>  ou  /darvip <conta> aba2|aba3 <dias>  (negativo tira)" );
		return;
	}
	if ( !lstrcmpi( what , "aba2" ) ) which = 2; else if ( !lstrcmpi( what , "aba3" ) ) which = 3;
	else if ( what[0] ) { SendQuickMessage2( p , "> Uso: /darvip <conta> <dias>  ou  /darvip <conta> aba2|aba3 <dias>" ); return; }
	__int64 end = VipAddDays( szID , which , days );
	wsprintf( msg , "GM gm=%s conta=%s vip%s mudou=%dd ate-faltam=%d" , p->szID , szID , which==1 ? "" : which==2 ? "-aba2" : "-aba3" , days , VipDaysLeft( end ) );
	VipLog( msg );
	wsprintf( msg , "> Passe: conta %s agora com %d dia(s) (%s)." , szID , VipDaysLeft( end ) , which==1 ? "Passe" : which==2 ? "aba 2" : "aba 3" );
	SendQuickMessage2( p , msg );
	rsPLAYINFO *t = FindUserFromID( szID );
	if ( t && t!=p && days>0 ) SendQuickMessage2( t , "> Passe do Viajante: voce recebeu dias! Digite /vip." );
}

int Vip_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/vip" )==0 ) { VipSendStatus( p , 1 ); return TRUE; }
	if ( !strncmp( szChatCommand , "/darvip" , 7 ) && ( szChatCommand[7]==' ' || !szChatCommand[7] ) ) {
		if ( p->AdminMode<2 ) return FALSE;
		VipGm( p , szChatCommand+7 );
		return TRUE;
	}
	return FALSE;
}
