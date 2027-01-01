// Loja.cpp - the item shop ("Loja") paid with gems. See loja.md.
// Server side only. Each account has a gem balance in a small text file; the catalogue is
// Loja.txt beside server.exe (editable without recompiling); a purchase puts the item in the
// account's in-game mailbox (the Item Distributor, rsAddPostBoxItem in record.cpp), then takes
// the gems. A GM gives gems with /dargemas (no real money in this version).
//
// The game page's shop window (site loja.js) gets its data with the missions request
// (/diarias_dados, sent by the page through Module._PtWeb_DailyRequest), as lines that start with
// #PTDAILY|L| - the web client hands every #PTDAILY| line to the page instead of the chat
// (netplay.cpp), so the game program does not change:
//   #PTDAILY|L|S|gems|count                         balance, then count item lines
//   #PTDAILY|L|I|id;tab;price;code;itemCode;name    one catalogue item
//   #PTDAILY|L|OK|id|gems                           a purchase went through
//   #PTDAILY|L|ERR|reason                           it did not (reason: plain text)
// Every line has fewer than 8 '|' fields, so the missions window (daily.js) ignores them.
// The page buys by typing "/loja_comprar <id> <code>" into the game's chat box (the code guards
// against Loja.txt having changed since the window got it).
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

#define LOJA_MAX_ITEMS		400
#define LOJA_MAX_GEMS		10000000		// a typo in /dargemas must not create a fortune

struct sLOJA_ITEM {
	char	szTab[24];
	char	szCode[16];
	int		Price;
	DWORD	dwCode;
	char	szName[48];
	int		OldPrice;		// "antes:N" - the usual price, shown struck through
	int		DayLimit;		// "limite:N" - purchases per account per day, 0 = no limit
	int		KitN;			// "kit:A,B*3,C" - a kit puts several items in the Item Distributor
	char	Kit[8][12];
	int		KitQty[8];
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *FindUserFromID( char *szID );
extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp
int Aura_IsGm( rsPLAYINFO *p );		// Aura.cpp: an account of *GM_ACCOUNT
int Aura_IsGmId( const char *szID );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Oferenda_GetLemb( const char *szID );		// Oferenda.cpp
int Oferenda_SpendLemb( const char *szID , int price );
void Oferenda_AddLemb( const char *szID , int add );
int Vip_ProductDays( const char *szCode , int *which );		// Vip.cpp
int Asas_GivePlumes( rsPLAYINFO *p , int n , int loose , const char *why );		// Asas.cpp
int Vip_Buy( rsPLAYINFO *lpTo , const char *szCode );
int Vip_CanBuy( rsPLAYINFO *lpTo , const char *szCode , int gift , char *why );
void Vip_SendData( rsPLAYINFO *p );
int Vip_Desconto( rsPLAYINFO *p );
int BetaAberto_TabFree( const char *szTab );		// BetaAberto.cpp: this tab costs nothing in the open beta

// "PLUMA60": 60 Plumas for the wing (Asas.cpp), not an item. 0: another code
static int LojaPlumes( const char *szCode )
{
	int n = _strnicmp( szCode , "PLUMA" , 5 ) ? 0 : atoi( szCode+5 );
	return n>0 && n<=100000 ? n : 0;
}

// Items whose tab is "lembrancas" are paid with Lembrancas (free currency from hunting), not gems.
static int LojaIsLemb( sLOJA_ITEM *it ) { return lstrcmpi( it->szTab , "lembrancas" )==0; }

// What this account pays: VIP Prata and Ouro get a discount on what costs gems (not on VIP itself nor on Plumas,
// which the window of the wings also sells).
static int LojaPrice( rsPLAYINFO *p , sLOJA_ITEM *it )
{
	if ( LojaIsLemb( it ) || Vip_ProductDays( it->szCode , NULL ) || LojaPlumes( it->szCode ) ) return it->Price;
	if ( BetaAberto_TabFree( it->szTab ) ) return 0;
	int price = it->Price - it->Price*Vip_Desconto( p )/100;
	return price>0 ? price : 1;
}

// An account ID as a file name: letters, digits, '_' and '-' only (a GM types it).
static int LojaSafeID( const char *szID )
{
	if ( !szID || !szID[0] || lstrlen( szID )>31 ) return FALSE;
	for ( const char *p=szID; *p; p++ ) {
		char c = *p;
		if ( !( (c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='_' || c=='-' ) ) return FALSE;
	}
	return TRUE;
}

static void LojaFile( const char *szID , char *szFile )
{
	unsigned h = 0; const char *p;
	for ( p=szID; *p; p++ ) h = h*31 + (unsigned char)tolower(*p);
	CreateDirectory( "DataServer\\Loja" , NULL );
	wsprintf( szFile , "DataServer\\Loja\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Loja\\%02d\\%s.txt" , h%100 , szID );
}

static int LojaGetGems( const char *szID )
{
	char szFile[128]; FILE *fp; int gems = 0;
	if ( Aura_IsGmId( szID ) ) return LOJA_MAX_GEMS;		// a GM never runs out, whatever he spends
	if ( !LojaSafeID( szID ) ) return 0;
	LojaFile( szID , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) { if ( fscanf( fp , "%d" , &gems )!=1 ) gems = 0; fclose( fp ); }
	return gems<0 ? 0 : gems;
}

static int LojaSetGems( const char *szID , int gems )
{
	char szFile[128]; FILE *fp;
	if ( !LojaSafeID( szID ) ) return FALSE;
	if ( gems<0 ) gems = 0;
	if ( gems>LOJA_MAX_GEMS ) gems = LOJA_MAX_GEMS;
	LojaFile( szID , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d\n" , gems );
	return Guarda_Fechar( fp , szFile );
}

// Gems from the game itself (the Torneio champion's bonus). Returns the new balance.
int Loja_AddGems( const char *szID , int amount )
{
	int g = LojaGetGems( szID ) + amount;
	if ( g<0 ) g = 0;
	if ( g>LOJA_MAX_GEMS ) g = LOJA_MAX_GEMS;
	LojaSetGems( szID , g );
	return g;
}

// Every purchase and every GM change, one line each: DataServer\Loja\registro.txt
static void LojaLog( const char *szWhat )
{
	SYSTEMTIME st; FILE *fp;
	CreateDirectory( "DataServer\\Loja" , NULL );
	fp = fopen( "DataServer\\Loja\\registro.txt" , "a" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%04d-%02d-%02d %02d:%02d:%02d %s\n" , st.wYear , st.wMonth , st.wDay , st.wHour , st.wMinute , st.wSecond , szWhat );
	fclose( fp );
}

int Loja_GetGems( const char *szID ) { return LojaGetGems( szID ); }

// Gems spent outside the catalogue (Asas.cpp), with a line in the record. The caller has checked the balance.
int Loja_SpendGems( rsPLAYINFO *p , int price , const char *szWhat )
{
	char msg[256]; int gems = LojaGetGems( p->szID )-price;
	if ( gems<0 || !LojaSetGems( p->szID , gems ) ) return FALSE;
	wsprintf( msg , "COMPRA conta=%s personagem=%s item=%s preco=%d saldo=%d" , p->szID , p->smCharInfo.szName , szWhat , price , gems );
	LojaLog( msg );
	return TRUE;
}

static DWORD LojaItemCode( const char *szCode )
{
	for ( int cnt=0; cnt<MAX_ITEM; cnt++ )
		if ( lstrcmpi( sItem[cnt].LastCategory , szCode )==0 ) return sItem[cnt].CODE;
	return 0;
}

// fifth column: words "antes:740 limite:1 kit:BI179,BI178,BI108*5"
static void LojaExtras( sLOJA_ITEM *it , char *s )
{
	char *w = strtok( s , " \t" );
	while ( w ) {
		if ( !strncmp( w , "antes:" , 6 ) ) it->OldPrice = atoi( w+6 );
		else if ( !strncmp( w , "limite:" , 7 ) ) it->DayLimit = atoi( w+7 );
		else if ( !strncmp( w , "kit:" , 4 ) ) {
			char *q = w+4;
			while ( *q && it->KitN<8 ) {
				char code[12]; int n = 0, qty = 1;
				while ( *q && *q!=',' && *q!='*' && n<11 ) code[n++] = *q++;
				code[n] = 0;
				if ( *q=='*' ) { qty = atoi( q+1 ); while ( *q && *q!=',' ) q++; }
				if ( *q==',' ) q++;
				if ( !code[0] ) continue;
				if ( qty<1 ) qty = 1;
				if ( qty>20 ) qty = 20;
				lstrcpy( it->Kit[it->KitN] , code ); it->KitQty[it->KitN] = qty; it->KitN++;
			}
		}
		w = strtok( NULL , " \t" );
	}
}

// Loja.txt: one item per line "tab|CODE|price|name" (name may be empty: the page then shows the
// code). Lines starting with # or / are notes. An item's id is its place in the file
// (1, 2, ...), counting only valid lines. Codes that the game does not know are skipped.
static int LojaLoad( sLOJA_ITEM *list )
{
	FILE *fp = fopen( "Loja.txt" , "r" );
	char line[256]; int n = 0;
	if ( !fp ) return 0;
	while ( n<LOJA_MAX_ITEMS && fgets( line , sizeof(line) , fp ) ) {
		char *f[5] = { 0 }; int k = 0; char *p = line;
		if ( line[0]=='#' || line[0]=='/' ) continue;
		for ( char *q=line; *q; q++ ) if ( *q=='\r' || *q=='\n' ) *q = 0;
		f[k++] = p;
		while ( *p && k<5 ) { if ( *p=='|' ) { *p = 0; f[k++] = p+1; } p++; }
		if ( k<3 ) continue;
		sLOJA_ITEM *it = &list[n];
		ZeroMemory( it , sizeof(*it) );
		lstrcpyn( it->szTab , f[0] , sizeof(it->szTab) );
		lstrcpyn( it->szCode , f[1] , sizeof(it->szCode) );
		it->Price = atoi( f[2] );
		if ( k>3 ) lstrcpyn( it->szName , f[3] , sizeof(it->szName) );
		if ( k>4 ) LojaExtras( it , f[4] );
		it->dwCode = Vip_ProductDays( it->szCode , NULL ) || LojaPlumes( it->szCode ) ? 1 : LojaItemCode( it->KitN ? it->Kit[0] : it->szCode );		// 1: a Passe product (Vip.cpp), not an item
		if ( !it->szTab[0] || it->Price<=0 || !it->dwCode ) continue;
		{	// every kit member must be a known item
			int bad = 0;
			for ( int i=0; i<it->KitN; i++ ) if ( !LojaItemCode( it->Kit[i] ) ) bad = 1;
			if ( bad ) continue;
		}
		n++;
	}
	fclose( fp );
	return n;
}

// The packs of Plumas for sale, for the window of the wings (Asas.cpp); returns how many
int Loja_PlumePacks( int *count , int *price , int max )
{
	static sLOJA_ITEM list[LOJA_MAX_ITEMS];
	int n = LojaLoad( list ), k = 0;
	for ( int i=0; i<n && k<max; i++ ) if ( LojaPlumes( list[i].szCode ) && !LojaIsLemb( &list[i] ) ) { count[k] = LojaPlumes( list[i].szCode ); price[k++] = list[i].Price; }
	return k;
}

// Purchases today per item: DataServer\Loja\dia\<account>.txt, first line the date, then "CODE count" lines.
static int LojaDayDate() { SYSTEMTIME st; GetLocalTime( &st ); return st.wYear*10000 + st.wMonth*100 + st.wDay; }
static void LojaDayFile( const char *szID , char *szFile )
{
	CreateDirectory( "DataServer\\Loja" , NULL );
	CreateDirectory( "DataServer\\Loja\\dia" , NULL );
	wsprintf( szFile , "DataServer\\Loja\\dia\\%s.txt" , szID );
}
static int LojaDayGet( const char *szID , const char *szCode )
{
	char szFile[128], line[96]; FILE *fp; int date = 0, count = 0;
	if ( !LojaSafeID( szID ) ) return 0;
	LojaDayFile( szID , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return 0;
	if ( fgets( line , sizeof(line) , fp ) ) date = atoi( line );
	if ( date==LojaDayDate() ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			char c[16]; int n = 0;
			if ( sscanf( line , "%15s %d" , c , &n )==2 && !lstrcmpi( c , szCode ) ) count = n;
		}
	}
	fclose( fp );
	return count;
}
static void LojaDayAdd( const char *szID , const char *szCode )
{
	char szFile[128], line[96]; FILE *fp; int date = 0, found = 0, n = 0;
	char codes[40][16]; int counts[40];
	if ( !LojaSafeID( szID ) ) return;
	LojaDayFile( szID , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		if ( fgets( line , sizeof(line) , fp ) ) date = atoi( line );
		if ( date==LojaDayDate() )
			while ( n<40 && fgets( line , sizeof(line) , fp ) )
				if ( sscanf( line , "%15s %d" , codes[n] , &counts[n] )==2 ) n++;
		fclose( fp );
	}
	for ( int i=0; i<n; i++ ) if ( !lstrcmpi( codes[i] , szCode ) ) { counts[i]++; found = 1; }
	if ( !found && n<40 ) { lstrcpyn( codes[n] , szCode , 16 ); counts[n] = 1; n++; }
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	fprintf( fp , "%d\n" , LojaDayDate() );
	for ( int i=0; i<n; i++ ) fprintf( fp , "%s %d\n" , codes[i] , counts[i] );
	Guarda_Fechar( fp , szFile );
}

static void LojaSendData( rsPLAYINFO *lpPlayInfo )
{
	static sLOJA_ITEM list[LOJA_MAX_ITEMS];
	char msg[256];
	int n = LojaLoad( list );
	wsprintf( msg , "#PTDAILY|L|S|%d|%d|%d" , LojaGetGems( lpPlayInfo->szID ) , n , Oferenda_GetLemb( lpPlayInfo->szID ) );
	SendQuickMessage2( lpPlayInfo , msg );
	char pack[256]; pack[0] = 0;		// item records "a^b^c" in one whisper (up to ~235 characters): 3-4 items per message
	for ( int i=0; i<n; i++ ) {
		char ex[120] = "", kit[80] = "", rec[200];
		for ( int k=0; k<list[i].KitN; k++ ) {
			char t[20]; wsprintf( t , "%s%s*%d" , k ? "," : "" , list[i].Kit[k] , list[i].KitQty[k] );
			lstrcat( kit , t );
		}
		int price = LojaPrice( lpPlayInfo , &list[i] );
		int old = list[i].OldPrice ? list[i].OldPrice : price<list[i].Price ? list[i].Price : 0;		// struck through
		wsprintf( ex , "~%d;%d;%d;%s" , old , list[i].DayLimit , list[i].DayLimit ? LojaDayGet( lpPlayInfo->szID , list[i].szCode ) : 0 , kit );
		wsprintf( rec , "%d;%s;%d;%s;%u;%s%s" , i+1 , list[i].szTab , price , list[i].szCode , (unsigned)list[i].dwCode , list[i].szName , ex );
		if ( pack[0] && lstrlen( pack )+1+lstrlen( rec )>230 ) {
			wsprintf( msg , "#PTDAILY|L|I|%s" , pack );
			SendQuickMessage2( lpPlayInfo , msg );
			pack[0] = 0;
		}
		if ( pack[0] ) lstrcat( pack , "^" );
		lstrcat( pack , rec );
	}
	if ( pack[0] ) {
		wsprintf( msg , "#PTDAILY|L|I|%s" , pack );
		SendQuickMessage2( lpPlayInfo , msg );
	}
}

static void LojaError( rsPLAYINFO *lpPlayInfo , const char *szReason )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|L|ERR|%s" , szReason );
	SendQuickMessage2( lpPlayInfo , msg );
	wsprintf( msg , "> Loja: %s" , szReason );
	SendQuickMessage2( lpPlayInfo , msg );
}

extern rsPLAYINFO *FindUserFromName( char *szName );

static int LojaCharge( rsPLAYINFO *p , int lemb , int price )
{
	return lemb ? Oferenda_SpendLemb( p->szID , price ) : LojaSetGems( p->szID , LojaGetGems( p->szID )-price );
}
static void LojaRefund( rsPLAYINFO *p , int lemb , int price )
{
	if ( lemb ) Oferenda_AddLemb( p->szID , price ); else Loja_AddGems( p->szID , price );
}

// szGift: the character that receives it (online), or NULL to buy for oneself
static void LojaBuy( rsPLAYINFO *lpPlayInfo , int id , const char *szCode , char *szGift = NULL )
{
	static sLOJA_ITEM list[LOJA_MAX_ITEMS];
	char msg[256], doc[128];
	int n = LojaLoad( list );
	if ( id<1 || id>n ) { LojaError( lpPlayInfo , "item nao encontrado. Abra a Loja de novo." ); return; }
	sLOJA_ITEM *it = &list[id-1];
	if ( szCode[0] && lstrcmpi( szCode , it->szCode )!=0 ) { LojaError( lpPlayInfo , "a Loja mudou. Abra a Loja de novo." ); return; }
	int lemb = LojaIsLemb( it );
	int gems = lemb ? Oferenda_GetLemb( lpPlayInfo->szID ) : LojaGetGems( lpPlayInfo->szID );
	it->Price = LojaPrice( lpPlayInfo , it );		// the VIP discount (the list was just read, so this is only this purchase)
	if ( gems<it->Price ) { LojaError( lpPlayInfo , lemb ? "lembrancas insuficientes." : "gemas insuficientes." ); return; }
	if ( it->DayLimit && LojaDayGet( lpPlayInfo->szID , it->szCode )>=it->DayLimit ) { LojaError( lpPlayInfo , "limite diario deste item atingido. Volte amanha." ); return; }
	int beta = !it->Price && BetaAberto_TabFree( it->szTab );
	if ( beta && rsPostBoxFree( lpPlayInfo )<100 ) { LojaError( lpPlayInfo , "o Distribuidor de Itens esta quase cheio. Retire seus itens e tente de novo." ); return; }		// for free, he would fill it
	rsPLAYINFO *lpTo = lpPlayInfo;
	if ( szGift && szGift[0] ) {
		if ( beta ) { LojaError( lpPlayInfo , "item gratis do beta nao precisa de presente: cada um pega o seu." ); return; }
		if ( lemb ) { LojaError( lpPlayInfo , "item de Lembrancas nao pode ser dado de presente." ); return; }
		lpTo = FindUserFromName( szGift );
		if ( !lpTo || !lpTo->szID[0] ) { LojaError( lpPlayInfo , "esse personagem nao esta online agora." ); return; }
		if ( lpTo==lpPlayInfo ) { LojaError( lpPlayInfo , "para voce, use Comprar." ); return; }
	}
	// paid first: a balance that cannot be written gives nothing. What is not delivered is paid back
	wsprintf( doc , szGift && szGift[0] ? "Presente da Loja de %s" : "Compra na Loja (%s)" , szGift && szGift[0] ? lpPlayInfo->smCharInfo.szName : it->szCode );		// plain letters: the game's font shows no UTF-8
	if ( beta ) wsprintf( doc , "Beta: gratis (%s)" , it->szCode );		// BetaAberto_FreeDoc
	int vipProduct = Vip_ProductDays( it->szCode , NULL ), plumes = LojaPlumes( it->szCode );
	if ( vipProduct ) {		// the Passe: no item, the server keeps the expiry date (Vip.cpp)
		if ( lemb ) { LojaError( lpPlayInfo , "o VIP so se compra com gemas." ); return; }
		char why[180];
		if ( !Vip_CanBuy( lpTo , it->szCode , lpTo!=lpPlayInfo , why ) ) { LojaError( lpPlayInfo , why ); return; }
		if ( !LojaCharge( lpPlayInfo , lemb , it->Price ) ) { LojaError( lpPlayInfo , "nao consegui cobrar. Nada mudou." ); return; }
		if ( !Vip_Buy( lpTo , it->szCode ) ) { LojaRefund( lpPlayInfo , lemb , it->Price ); LojaError( lpPlayInfo , "nao consegui ativar o VIP." ); return; }
	} else if ( plumes ) {	// Plumas: straight into the purse of the wing
		if ( !LojaCharge( lpPlayInfo , lemb , it->Price ) ) { LojaError( lpPlayInfo , "nao consegui cobrar. Nada mudou." ); return; }
		if ( !Asas_GivePlumes( lpTo , plumes , FALSE , lpTo!=lpPlayInfo ? "presente da Loja" : "compra na Loja" ) ) { LojaRefund( lpPlayInfo , lemb , it->Price ); LojaError( lpPlayInfo , "nao consegui entregar as Plumas. Nada foi cobrado." ); return; }
	} else if ( it->KitN ) {
		int total = 0;
		for ( int k=0; k<it->KitN; k++ ) total += it->KitQty[k];
		if ( rsPostBoxFree( lpTo )<total ) { LojaError( lpPlayInfo , "o Distribuidor de Itens esta cheio. Retire seus itens e tente de novo." ); return; }		// all of it or nothing: what fitted used to be free
		if ( !LojaCharge( lpPlayInfo , lemb , it->Price ) ) { LojaError( lpPlayInfo , "nao consegui cobrar. Nada mudou." ); return; }
		for ( int k=0; k<it->KitN; k++ )
			for ( int q=0; q<it->KitQty[k]; q++ )
				rsAddPostBoxItem( lpTo , it->Kit[k] , doc );		// there is room, and LojaLoad knows every item of it
	} else {
		if ( !LojaCharge( lpPlayInfo , lemb , it->Price ) ) { LojaError( lpPlayInfo , "nao consegui cobrar. Nada mudou." ); return; }
		if ( !rsAddPostBoxItem( lpTo , it->szCode , doc ) ) {
			LojaRefund( lpPlayInfo , lemb , it->Price );
			LojaError( lpPlayInfo , "o Distribuidor de Itens esta cheio. Retire seus itens e tente de novo." );
			return;
		}
	}
	if ( it->DayLimit ) LojaDayAdd( lpPlayInfo->szID , it->szCode );
	if ( lpTo!=lpPlayInfo && !plumes ) {
		char gm[160];
		wsprintf( gm , vipProduct ? "> Loja: %s lhe deu VIP de presente!" : "> Loja: %s lhe deu um presente! Veja o Distribuidor de Itens." , lpPlayInfo->smCharInfo.szName );
		SendQuickMessage2( lpTo , gm );
	}
	gems -= it->Price;
	wsprintf( msg , "COMPRA conta=%s personagem=%s item=%s preco=%d saldo=%d" , lpPlayInfo->szID , lpPlayInfo->smCharInfo.szName , it->szCode , it->Price , gems );
	LojaLog( msg );
	wsprintf( msg , "#PTDAILY|L|OK|%d|%d" , id , gems );
	SendQuickMessage2( lpPlayInfo , msg );
	if ( vipProduct ) SendQuickMessage2( lpPlayInfo , "> Loja: VIP ativado!" );
	else if ( plumes ) SendQuickMessage2( lpPlayInfo , "> Loja: compra feita! As Plumas ja estao com a asa." );
	else SendQuickMessage2( lpPlayInfo , "> Loja: compra feita! Retire o item no Distribuidor de Itens da cidade." );
}

// The answer to a GM: in the chat, and as #PTDAILY|GM|OK or ERR|text for the site's GM panel (gm.js).
static void LojaGmTell( rsPLAYINFO *lpPlayInfo , int ok , const char *szText )
{
	char msg[256];
	wsprintf( msg , "> Loja: %s" , szText );
	SendQuickMessage2( lpPlayInfo , msg );
	wsprintf( msg , "#PTDAILY|GM|%s|%s" , ok ? "OK" : "ERR" , szText );
	SendQuickMessage2( lpPlayInfo , msg );
}

// /dargemas <conta> <quantidade> (GM): adds gems (a negative number takes them away). The account
// may be offline. "." is the GM's own account, "@Name" the account of that character (online).
// Every change goes to the log.
static void LojaGive( rsPLAYINFO *lpPlayInfo , char *szArgs )
{
	char szID[64] = { 0 }, msg[256]; int amount = 0;
	int read = sscanf( szArgs , "%63s %d" , szID , &amount );
	if ( szID[0]=='.' && !szID[1] ) lstrcpy( szID , lpPlayInfo->szID );
	else if ( szID[0]=='@' ) {
		rsPLAYINFO *lpChar = FindUserFromName( szID+1 );
		if ( !lpChar || !lpChar->szID[0] ) { LojaGmTell( lpPlayInfo , 0 , "esse personagem nao esta online agora." ); return; }
		lstrcpyn( szID , lpChar->szID , sizeof(szID) );
	}
	if ( read!=2 || !amount || !LojaSafeID( szID ) ) {
		LojaGmTell( lpPlayInfo , 0 , "uso: /dargemas <conta, @personagem ou .> <quantidade>  (negativo tira)" );
		return;
	}
	int before = LojaGetGems( szID );
	int after = before + amount;
	if ( after<0 ) after = 0;
	if ( after>LOJA_MAX_GEMS ) after = LOJA_MAX_GEMS;
	if ( !LojaSetGems( szID , after ) ) { LojaGmTell( lpPlayInfo , 0 , "nao consegui gravar o saldo." ); return; }
	wsprintf( msg , "GM gm=%s conta=%s mudou=%d antes=%d depois=%d" , lpPlayInfo->szID , szID , amount , before , after );
	LojaLog( msg );
	wsprintf( msg , "conta %s agora tem %d gemas (antes %d)." , szID , after , before );
	LojaGmTell( lpPlayInfo , 1 , msg );
	rsPLAYINFO *lpTarget = FindUserFromID( szID );
	if ( lpTarget && lpTarget!=lpPlayInfo ) {
		wsprintf( msg , "> Loja: voce recebeu %d gemas. Saldo: %d." , amount , after );
		if ( amount>0 ) SendQuickMessage2( lpTarget , msg );
	}
}

// Chat commands. Returns TRUE when the message was a shop command. /diarias_dados returns FALSE
// after sending the shop lines, so the missions (Daily.cpp) still answer it too.
int Loja_ChatCommand( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	char msg[160];
	if ( !lpPlayInfo || !lpPlayInfo->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { LojaSendData( lpPlayInfo ); Vip_SendData( lpPlayInfo ); return FALSE; }
	if ( !strncmp( szChatCommand , "/loja_presente " , 15 ) ) {
		int id = 0; char code[16] = { 0 }, who[40] = { 0 };
		sscanf( szChatCommand+15 , "%d %15s %31s" , &id , code , who );
		if ( !who[0] ) { LojaError( lpPlayInfo , "diga o nome do personagem." ); return TRUE; }
		LojaBuy( lpPlayInfo , id , code , who );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/loja_comprar " , 14 ) ) {
		int id = 0; char code[16] = { 0 };
		sscanf( szChatCommand+14 , "%d %15s" , &id , code );
		LojaBuy( lpPlayInfo , id , code );
		return TRUE;
	}
	if ( lstrcmpi( szChatCommand , "/gemas" )==0 ) {
		wsprintf( msg , "> Loja: voce tem %d gemas. Abra a Loja pelo menu (gema do canto)." , LojaGetGems( lpPlayInfo->szID ) );
		SendQuickMessage2( lpPlayInfo , msg );
		return TRUE;
	}
	// /gm_estado: the GM panel (gm.js) asks if this account may use it: #PTDAILY|GM|S|level|gems. An account
	// of *GM_ACCOUNT gets level 1 here if the game had not asked for it yet.
	if ( lstrcmpi( szChatCommand , "/gm_estado" )==0 ) {
		int gm = Aura_IsGm( lpPlayInfo );
		if ( gm && !lpPlayInfo->AdminMode ) lpPlayInfo->AdminMode = 1;
		wsprintf( msg , "#PTDAILY|GM|S|%d|%d" , gm ? 4 : lpPlayInfo->AdminMode , LojaGetGems( lpPlayInfo->szID ) );
		SendQuickMessage2( lpPlayInfo , msg );
		return TRUE;
	}
	// /gm_online: who is playing, for the GM panel (gm.js). #PTDAILY|GM|I, one |L|account|name|level;class;map for each
	// (name empty: still choosing the character) and |F|count. Only a *GM_ACCOUNT: it shows account IDs.
	if ( lstrcmpi( szChatCommand , "/gm_online" )==0 ) {
		if ( !Aura_IsGm( lpPlayInfo ) ) return FALSE;
		int count = 0;
		SendQuickMessage2( lpPlayInfo , "#PTDAILY|GM|I" );
		for ( int i=0; i<CONNECTMAX; i++ ) {
			rsPLAYINFO *p = &rsPlayInfo[i];
			if ( !p->lpsmSock || !p->szID[0] ) continue;
			int world = p->smCharInfo.szName[0] && p->TransInfoFlag;
			STG_AREA *a = world ? FindStageField( p->Position.x , p->Position.z ) : 0;
			wsprintf( msg , "#PTDAILY|GM|L|%.31s|%.31s|%d;%d;%d" , p->szID , world ? p->smCharInfo.szName : "" ,
				world ? (int)p->smCharInfo.Level : 0 , world ? (int)p->smCharInfo.JOB_CODE : 0 , a && a->lpField ? (int)a->lpField->FieldCode : -1 );
			SendQuickMessage2( lpPlayInfo , msg );
			count++;
		}
		wsprintf( msg , "#PTDAILY|GM|F|%d" , count );
		SendQuickMessage2( lpPlayInfo , msg );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/dargemas" , 9 ) && ( szChatCommand[9]==' ' || !szChatCommand[9] ) ) {
		if ( lpPlayInfo->AdminMode<2 ) return FALSE;
		LojaGive( lpPlayInfo , szChatCommand+9 );
		return TRUE;
	}
	return FALSE;
}
