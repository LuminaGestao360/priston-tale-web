// Vip.cpp - VIP levels: 1 Bronze, 2 Prata, 3 Ouro. See vip.md.
// Server side only. The server decides and keeps the expiry dates; the browser never does.
// VIP sells comfort, looks and a small EXP bonus from monsters (5 / 10 / 15%, the owner's choice): warehouse tabs,
// trips, Lembrancas earned faster, a discount in the Loja, a longer offline shop and some costumes while it is
// active. It never changes damage, defence, gold or drops.
//
// Per account: DataServer\Vip\<nn>\<account>.txt, lines "bronze <date>", "prata <date>", "ouro <date>",
// "aba2 <date>", "aba3 <date>" (UNIX seconds, server clock). An old file's "passe <date>" counts as Prata.
// The account's level is the highest one whose date has not passed. A lower level never runs at the same time
// as a higher one: it waits (its date is pushed forward), so no bought day is lost.
// Products sold by the Loja (Loja.txt, tab "VIP"): BRONZE30 / PRATA30 / OURO30 (the days are in the code).
// ABA2 / ABA3 (one tab, 30 days) are no longer listed but still work. Free days (Daily month chest, Jornada
// gold) are Bronze and never go more than VIP_FREE_AHEAD_DAYS ahead of today.
// Costumes: Vip.txt lists the looks ("traje CODE level"); VipSendLooks sends those of the account's level.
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

struct sVIP { __int64 nivel[4], aba2, aba3; };		// nivel[1..3]: Bronze, Prata, Ouro

static const char *VipNome[4] = { "", "Bronze", "Prata", "Ouro" };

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

// The level is asked at every monster killed: kept for 30 seconds instead of reading the file each time
struct sVIPCACHE { char id[32]; int lv; __int64 until; };
static sVIPCACHE VipCache[1024];
static sVIPCACHE *VipCacheOf( const char *szID )
{
	unsigned h = 0;
	for ( const char *p=szID; *p; p++ ) h = h*31 + (unsigned char)tolower(*p);
	return &VipCache[h%1024];
}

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
		if ( !lstrcmpi( k , "bronze" ) ) v->nivel[1] = n;
		else if ( !lstrcmpi( k , "prata" ) || !lstrcmpi( k , "passe" ) ) { if ( n>v->nivel[2] ) v->nivel[2] = n; }
		else if ( !lstrcmpi( k , "ouro" ) ) v->nivel[3] = n;
		else if ( !lstrcmpi( k , "aba2" ) ) v->aba2 = n;
		else if ( !lstrcmpi( k , "aba3" ) ) v->aba3 = n;
	}
	fclose( fp );
}

static int VipSave( const char *szID , sVIP *v )
{
	char szFile[128]; FILE *fp;
	if ( !VipSafeID( szID ) ) return FALSE;
	VipCacheOf( szID )->until = 0;		// a new purchase counts at once
	VipFile( szID , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "bronze %I64d\nprata %I64d\nouro %I64d\naba2 %I64d\naba3 %I64d\n" , v->nivel[1] , v->nivel[2] , v->nivel[3] , v->aba2 , v->aba3 );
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

// "BRONZE30", "PRATA30", "OURO30" (any days 1..365) = a level; "ABA2" / "ABA3" = one tab for 30 days. "VIP7" /
// "VIP30" of an old Loja.txt = Prata. Returns the days (0 = not a VIP product) and which: 1..3 level, 4 tab 2, 5 tab 3.
int Vip_ProductDays( const char *szCode , int *which )
{
	static const char *szPre[] = { "BRONZE" , "PRATA" , "OURO" , "VIP" };
	static const int nivel[] = { 1 , 2 , 3 , 2 };
	int d;
	if ( !szCode ) return 0;
	for ( int i=0; i<4; i++ ) {
		int n = lstrlen( szPre[i] );
		if ( !_strnicmp( szCode , szPre[i] , n ) && ( d = atoi( szCode+n ) )>=1 && d<=365 ) { if ( which ) *which = nivel[i]; return d; }
	}
	if ( !lstrcmpi( szCode , "ABA2" ) ) { if ( which ) *which = 4; return 30; }
	if ( !lstrcmpi( szCode , "ABA3" ) ) { if ( which ) *which = 5; return 30; }
	return 0;
}

static int VipDaysLeft( __int64 end )
{
	__int64 now = VipNow();
	if ( end<=now ) return 0;
	return (int)( ( end-now + VIP_DAY-1 )/VIP_DAY );
}

static int VipLevelOf( const sVIP *v )
{
	__int64 now = VipNow();
	for ( int k=3; k>=1; k-- ) if ( v->nivel[k]>now ) return k;
	return 0;
}

// when level k's own days start: now, or when the levels above it end
static __int64 VipStart( const sVIP *v , int k )
{
	__int64 t = VipNow();
	for ( int j=k+1; j<=3; j++ ) if ( v->nivel[j]>t ) t = v->nivel[j];
	return t;
}

// days of level k still to be used
static int VipDaysOf( const sVIP *v , int k )
{
	__int64 from = VipStart( v , k );
	if ( v->nivel[k]<=from ) return 0;
	return (int)( ( v->nivel[k]-from + VIP_DAY-1 )/VIP_DAY );
}

// Bought or given by a GM: adds days of a level (or tab) after what is left (never from the past).
static __int64 VipAddDays( const char *szID , int which , int days )
{
	sVIP v; __int64 now = VipNow(), *f, base, end, cap = now + (__int64)VIP_MAX_AHEAD_DAYS*VIP_DAY;
	VipLoad( szID , &v );
	f = which==4 ? &v.aba2 : which==5 ? &v.aba3 : &v.nivel[which];
	base = *f>now ? *f : now;
	if ( which<=3 && days>0 && VipStart( &v , which )>base ) base = VipStart( &v , which );
	end = base + (__int64)days*VIP_DAY;
	if ( end>cap ) end = cap;
	if ( days>0 && end<*f ) end = *f;
	if ( end<now ) end = now;
	*f = end;
	// the lower levels wait while this one runs
	if ( which<=3 && days>0 )
		for ( int k=1; k<which; k++ )
			if ( v.nivel[k]>now ) { v.nivel[k] += (__int64)days*VIP_DAY; if ( v.nivel[k]>cap ) v.nivel[k] = cap; }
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

int Vip_IsGm( rsPLAYINFO *p ) { return Aura_IsGm( p ); }

// The account's level: 0 none, 1 Bronze, 2 Prata, 3 Ouro. GM accounts are Ouro.
int Vip_Level( rsPLAYINFO *p )
{
	sVIP v;
	if ( !p || !p->szID[0] ) return 0;
	if ( Aura_IsGm( p ) ) return 3;
	VipLoad( p->szID , &v );
	return VipLevelOf( &v );
}

int Vip_Active( rsPLAYINFO *p ) { return Vip_Level( p )>0; }

// Extra EXP from monsters, in percent (OnSever.cpp adds it to the potions' bonus)
int Vip_ExpPct( rsPLAYINFO *p )
{
	static const int n[4] = { 0 , 5 , 10 , 15 };
	if ( !p || !VipSafeID( p->szID ) ) return 0;
	sVIPCACHE *c = VipCacheOf( p->szID );
	if ( c->until<=VipNow() || lstrcmpi( c->id , p->szID ) ) {
		lstrcpyn( c->id , p->szID , sizeof(c->id) );
		c->lv = Vip_Level( p );
		c->until = VipNow()+30;
	}
	return n[c->lv];
}

// what each level gives (index = level); vip.md and the Loja's window say the same
int Vip_LembPct( rsPLAYINFO *p )  { static const int n[4] = { 0 , 10 , 20 , 30 }; return n[Vip_Level( p )]; }		// Oferenda.cpp
int Vip_Desconto( rsPLAYINFO *p ) { static const int n[4] = { 0 , 0 , 5 , 10 }; return n[Vip_Level( p )]; }		// Loja.cpp
int Vip_LojinhaDias( rsPLAYINFO *p ) { static const int n[4] = { 3 , 4 , 5 , 7 }; return n[Vip_Level( p )]; }	// Lojinha.cpp

// THE rule for the warehouse (tab n = 2 or 3). Tab 1 is always free; Bronze opens tab 2, Prata and Ouro both.
int Vip_AbaLiberada( rsPLAYINFO *p , int n )
{
	sVIP v;
	if ( n<=1 ) return TRUE;
	if ( n>3 || !p || !p->szID[0] ) return FALSE;
	if ( Aura_IsGm( p ) ) return TRUE;
	VipLoad( p->szID , &v );
	return VipLevelOf( &v )>=( n==2 ? 1 : 2 ) || ( n==2 ? v.aba2 : v.aba3 )>VipNow();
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
	for ( int k=( n==2 ? 1 : 2 ); k<=3; k++ ) if ( v.nivel[k]>t ) t = v.nivel[k];
	return t;
}

// Free days of Bronze from playing (Daily month chest, Jornada gold). Returns the days really added.
int Vip_AddFreeDays( rsPLAYINFO *p , int days , const char *szWhy )
{
	sVIP v; __int64 now = VipNow(), cap = now + (__int64)VIP_FREE_AHEAD_DAYS*VIP_DAY, base, end;
	char msg[200]; int got;
	if ( !p || !VipSafeID( p->szID ) || days<=0 ) return 0;
	VipLoad( p->szID , &v );
	base = VipStart( &v , 1 );
	if ( v.nivel[1]>base ) base = v.nivel[1];
	end = base + (__int64)days*VIP_DAY;
	if ( end>cap ) end = cap;
	if ( end<=base ) {
		SendQuickMessage2( p , "> VIP: voce ja tem dias de sobra, o brinde de dias gratis nao soma mais por enquanto." );
		return 0;
	}
	got = (int)( ( end-base )/VIP_DAY );
	if ( got<1 ) got = 1;
	v.nivel[1] = end;
	VipSave( p->szID , &v );
	wsprintf( msg , "BRINDE conta=%s bronze+%dd motivo=%s" , p->szID , got , szWhy ? szWhy : "-" );
	VipLog( msg );
	wsprintf( msg , "> VIP Bronze: +%d dia(s) de brinde (%s)! Digite /vip." , got , szWhy ? szWhy : "jogo" );
	SendQuickMessage2( p , msg );
	return got;
}

static void VipSendStatus( rsPLAYINFO *p , int chat )
{
	sVIP v; char msg[200]; int gm = Aura_IsGm( p ), lv, d[4] = { 0 };
	VipLoad( p->szID , &v );
	lv = gm ? 3 : VipLevelOf( &v );
	for ( int k=1; k<=3; k++ ) d[k] = VipDaysOf( &v , k );
	// for the Loja's window: #PTDAILY|V|S|gm;level;bronze days;prata days;ouro days
	wsprintf( msg , "#PTDAILY|V|S|%d;%d;%d;%d;%d" , gm , lv , d[1] , d[2] , d[3] );
	SendQuickMessage2( p , msg );
	if ( chat ) {
		if ( gm ) wsprintf( msg , "> VIP: conta GM, tudo liberado (Ouro)." );
		else if ( lv ) wsprintf( msg , "> VIP %s ativo: faltam %d dia(s)." , VipNome[lv] , d[lv] );
		else wsprintf( msg , "> Voce nao tem VIP. Veja os niveis na Loja, aba VIP." );
		SendQuickMessage2( p , msg );
		if ( !gm ) {
			for ( int k=lv-1; k>=1; k-- ) if ( d[k] ) { wsprintf( msg , "> Depois: %d dia(s) de VIP %s." , d[k] , VipNome[k] ); SendQuickMessage2( p , msg ); }
			if ( VipDaysLeft( v.aba2 ) ) { wsprintf( msg , "> Aba 2 avulsa: faltam %d dia(s)." , VipDaysLeft( v.aba2 ) ); SendQuickMessage2( p , msg ); }
			if ( VipDaysLeft( v.aba3 ) ) { wsprintf( msg , "> Aba 3 avulsa: faltam %d dia(s)." , VipDaysLeft( v.aba3 ) ); SendQuickMessage2( p , msg ); }
		}
	}
	if ( !gm && lv && d[lv]<=3 ) {
		wsprintf( msg , "> VIP %s: acaba em %d dia(s). Renove na Loja (os itens guardados nao se perdem)." , VipNome[lv] , d[lv] );
		SendQuickMessage2( p , msg );
	}
}

// Vip.txt beside server.exe: lines "traje CODE level" (an armour or robe code of GameServer\OpenItem; level 1..3,
// 1 when missing). The looks of the account's level are sent to the page as #PTDAILY|V|T|n;n;..., the numbers the
// client knows them by; the page tells the game, whose Guarda-roupa lists them. With no VIP the line is empty, so
// the looks vanish at once (nothing is kept for good).
static void VipSendLooks( rsPLAYINFO *p )
{
	FILE *fp = fopen( "Vip.txt" , "r" ); char line[96], msg[256]; int n = 0, lv = Vip_Level( p );
	char list[200]; list[0] = 0;
	if ( fp ) {
		while ( lv && n<16 && fgets( line , sizeof(line) , fp ) ) {
			char k[16], c[16]; DWORD code = 0; int need = 1;
			if ( line[0]=='#' || line[0]=='/' ) continue;
			if ( sscanf( line , "%15s %15s %d" , k , c , &need )<2 || lstrcmpi( k , "traje" ) || need>lv ) continue;
			for ( int i=0; i<MAX_ITEM; i++ ) if ( lstrcmpi( sItem[i].LastCategory , c )==0 ) { code = sItem[i].CODE; break; }
			if ( !code ) continue;
			wsprintf( msg , "%s%u" , n ? ";" : "" , (unsigned)code );
			if ( lstrlen( list )+lstrlen( msg )>=190 ) break;
			lstrcat( list , msg ); n++;
		}
		fclose( fp );
	}
	wsprintf( msg , "#PTDAILY|V|T|%s" , list );
	SendQuickMessage2( p , msg );
}

void Vip_SendData( rsPLAYINFO *p ) { if ( p && p->szID[0] ) { VipSendStatus( p , 0 ); VipSendLooks( p ); } }

static void VipGm( rsPLAYINFO *p , char *szArgs )
{
	char szID[64] = { 0 }, what[16] = { 0 }, msg[256]; int days = 0, which = 2;
	const char *uso = "> Uso: /darvip <conta> bronze|prata|ouro|aba2|aba3 <dias>  (negativo tira)";
	int n = sscanf( szArgs , "%63s %15s %d" , szID , what , &days );
	if ( n==2 ) { days = atoi( what ); what[0] = 0; }		// without a level: Prata
	if ( n<2 || !days || !VipSafeID( szID ) || days<-365 || days>365 ) { SendQuickMessage2( p , (char *)uso ); return; }
	if ( !lstrcmpi( what , "bronze" ) ) which = 1;
	else if ( !lstrcmpi( what , "ouro" ) ) which = 3;
	else if ( !lstrcmpi( what , "aba2" ) ) which = 4;
	else if ( !lstrcmpi( what , "aba3" ) ) which = 5;
	else if ( what[0] && lstrcmpi( what , "prata" ) ) { SendQuickMessage2( p , (char *)uso ); return; }
	__int64 end = VipAddDays( szID , which , days );
	const char *nome = which<=3 ? VipNome[which] : which==4 ? "aba 2" : "aba 3";
	wsprintf( msg , "GM gm=%s conta=%s vip-%s mudou=%dd ate-faltam=%d" , p->szID , szID , nome , days , VipDaysLeft( end ) );
	VipLog( msg );
	wsprintf( msg , "> VIP: conta %s, %s agora com %d dia(s)." , szID , nome , VipDaysLeft( end ) );
	SendQuickMessage2( p , msg );
	rsPLAYINFO *t = FindUserFromID( szID );
	if ( t && t!=p && days>0 ) SendQuickMessage2( t , "> VIP: voce recebeu dias! Digite /vip." );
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
