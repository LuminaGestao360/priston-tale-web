// BetaAberto.cpp - the open beta: while it is on, everybody may try everything. See beta-aberto.md. Server side only.
// Nothing of the old beta event (Beta.cpp) comes with it: EXP, level, drops and gold stay as in the real game.
//
// While it is on:
//   wings and auras of the collection, mounts, cromas and pets are lent to every character (Asas.cpp, Aura.cpp, Cromas.cpp,
//   Pets.cpp); evolving and strengthening them costs nothing, but still asks for the character's level
//   the tabs of the Loja in "gratis" cost nothing (Loja.cpp), and the Vendedor do Beta gives sheltoms and aging stones
//   the aging follows the beta's own table (below)
// What is given for free is worth nothing to the NPCs' shops (BetaAberto_FreeDoc, OnSever.cpp).
//
// BetaAberto.txt (server folder, reread every minute):
//   ligado 1                                 the state before any GM command
//   gratis Trajes Oficina Redistribuicao     tabs of Loja.txt that cost nothing while it is on
// BetaAbertoEstado.txt: 1 on, 0 ended: written by the GM commands, wins over "ligado". Outside DataServer, as BetaEstado.txt
//
// Aging.txt (server folder, reread every minute), percent of failure from +0 to +24, one number for each level:
//   oficial ...         without a stone; without this line, the table of sinTrade.cpp
//   oficial_pedra ...   with the Pedra de Aging
//   beta ...            while the open beta is on, whatever the stone: a failure takes one level and never breaks the item
// AgingTentativas.txt: how many tries, by table, stone and level, and what came of them, to tune the real one with
//
// Chat: /beta_sheltons 1*2,5*1,B10*1   puts 2 Lucidy (OS101), 1 Raident (OS105) and 1 Pedra de Aging (BI110) in the Item Distributor
//       /beta_aberto_ligar, /beta_aberto_encerrar, /beta_aging    accounts of *GM_ACCOUNT only
// Page: #PTDAILY|BA|S|on                 with the missions request (/diarias_dados) and when it is turned on or off
//       #PTDAILY|BA|V                    the Vendedor do Beta was clicked (Svr_Damge.cpp)
//       #PTDAILY|BA|R|OK or ERR|text|itemCode*n,..     what went to the Item Distributor
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int rsSetNoticeMessage( char *szMessage );
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp: an account of *GM_ACCOUNT
void Aura_SendMap( rsPLAYINFO *p );
void Pets_SendMap( rsPLAYINFO *p );						// Pets.cpp
void Cromas_Again( rsPLAYINFO *p );						// Cromas.cpp

#define BA_LEVELS	25				// +0 to +24
#define BA_RESULTS	4				// broke, lost levels, +1, +2
#define BA_DOC		"Beta: gratis"	// how the Item Distributor says it, and how the server knows what is worth nothing
#define BA_TABS		160

static const char *volatile szMark = "BETA-ABERTO-1";		// lets the update script check that this server.exe has it

static int On = 0, State = -1, Loaded = 0;		// State: BetaAbertoEstado.txt, -1 no file
static DWORD dwLoaded = 0;
static char Tabs[BA_TABS];						// " trajes oficina "
enum { AG_OFFICIAL , AG_STONE , AG_BETA , AG_TABLES };
static int Fail[AG_TABLES][BA_LEVELS], Has[AG_TABLES];
static int Tries[2][2][BA_LEVELS][BA_RESULTS];	// [beta][with a stone]
static int TriesRead = 0, TriesDirty = 0;

static const int BetaDefault[BA_LEVELS] = { 0,0,0,0,0,0,0,0,0,0, 10,10,10,10,10, 25,25,25,25,25, 40,40,40,40,40 };

static void LoadAging()
{
	char line[400]; FILE *fp;
	static const char *name[AG_TABLES] = { "oficial" , "oficial_pedra" , "beta" };
	ZeroMemory( Has , sizeof(Has) );
	memcpy( Fail[AG_BETA] , BetaDefault , sizeof(BetaDefault) ); Has[AG_BETA] = 1;
	fp = fopen( "Aging.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int v[BA_LEVELS], n = 0, t;
		char *w = strtok( line , " \t\r\n" );
		if ( !w || w[0]=='/' || w[0]=='#' ) continue;
		for ( t=0; t<AG_TABLES; t++ ) if ( !lstrcmpi( w , name[t] ) ) break;
		if ( t==AG_TABLES ) continue;
		while ( n<BA_LEVELS && ( w = strtok( NULL , " \t\r\n" ) )!=NULL ) {
			int f = atoi( w );
			if ( w[0]<'0' || w[0]>'9' || f>100 ) break;
			v[n++] = f;
		}
		if ( n==BA_LEVELS ) { memcpy( Fail[t] , v , sizeof(v) ); Has[t] = 1; }		// a line with a number missing changes nothing
	}
	fclose( fp );
}

static void Load()
{
	FILE *fp; char line[200], k[24]; int a;
	if ( Loaded && GetTickCount()-dwLoaded<60000 ) return;
	(void)szMark;
	if ( !Loaded ) {
		State = -1;
		fp = fopen( "BetaAbertoEstado.txt" , "r" );
		if ( fp ) { if ( fscanf( fp , "%d" , &a )==1 ) State = a ? 1 : 0; fclose( fp ); }
	}
	Loaded = 1; dwLoaded = GetTickCount();
	On = -1; lstrcpy( Tabs , " " );				// without BetaAberto.txt there is no open beta
	LoadAging();
	fp = fopen( "BetaAberto.txt" , "r" );
	if ( !fp ) return;
	On = 0;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%23s" , k )!=1 ) continue;
		if ( !lstrcmpi( k , "ligado" ) ) { if ( sscanf( line , "%*s %d" , &a )==1 ) On = a ? 1 : 0; }
		else if ( !lstrcmpi( k , "gratis" ) ) {
			strtok( line , " \t\r\n" );
			for ( char *w; ( w = strtok( NULL , " \t\r\n" ) )!=NULL; )
				if ( lstrlen( Tabs )+lstrlen( w )+2<BA_TABS ) { lstrcat( Tabs , w ); lstrcat( Tabs , " " ); }
		}
	}
	fclose( fp );
	_strlwr( Tabs );
}

int BetaAberto_On()
{
	Load();
	return On<0 ? 0 : State>=0 ? State : On;
}

// Loja.cpp: does this tab cost nothing now?
int BetaAberto_TabFree( const char *szTab )
{
	char w[40];
	if ( !BetaAberto_On() || !szTab[0] || lstrlen( szTab )>30 ) return FALSE;
	wsprintf( w , " %s " , szTab );
	_strlwr( w );
	return strstr( Tabs , w )!=NULL;
}

// OnSever.cpp: an item of the Item Distributor with this word came for free, and no NPC pays for it
int BetaAberto_FreeDoc( const char *szDoc ) { return szDoc && !strncmp( szDoc , BA_DOC , sizeof(BA_DOC)-1 ); }

// ---- aging (sinTrade.cpp, cAGING::AgingItem) --------------------------------------------------
// Percent of failure of the real table at that level: the one in the program, unless Aging.txt has another
int Aging_Fail( int stone , int level , int normal )
{
	int t = stone ? AG_STONE : AG_OFFICIAL;
	Load();
	return level>=0 && level<BA_LEVELS && Has[t] ? Fail[t][level] : normal;
}

// What comes of the try: 0 broke, 1 and 2 lost that many levels, 3 won one, 4 won two (its bonus is already in the item, so it stays)
int Aging_Result( int level , int result )
{
	if ( !BetaAberto_On() || result==4 || level<0 || level>=BA_LEVELS ) return result;
	return rand()%100<Fail[AG_BETA][level] ? 1 : 3;
}

static void TriesLoad()
{
	char line[120]; FILE *fp; int b, s, lv, r[BA_RESULTS];
	if ( TriesRead ) return;
	TriesRead = 1;
	fp = fopen( "AgingTentativas.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) )
		if ( sscanf( line , "%d %d %d %d %d %d %d" , &b , &s , &lv , r , r+1 , r+2 , r+3 )==7 && ( b|1 )==1 && ( s|1 )==1 && lv>=0 && lv<BA_LEVELS )
			memcpy( Tries[b][s][lv] , r , sizeof(r) );
	fclose( fp );
}

// OnSever.cpp: one more try. from: the level it had; result: as the game is told (0 broke)
void Aging_Count( int from , int stone , int result )
{
	if ( from<0 || from>=BA_LEVELS || result<0 || result>4 ) return;
	TriesLoad();
	Tries[BetaAberto_On()][stone ? 1 : 0][from][ result==0 ? 0 : result<=2 ? 1 : result-1 ]++;
	TriesDirty = 1;
}

static void TriesSave()
{
	FILE *fp = Guarda_Abrir( "AgingTentativas.txt" );
	if ( !fp ) return;
	fprintf( fp , "# tabela(0 oficial, 1 beta) pedra(0 sem, 1 com) nivel quebrou caiu +1 +2\n" );
	for ( int i=0; i<4*BA_LEVELS; i++ ) {
		int *r = Tries[i/( 2*BA_LEVELS )][( i/BA_LEVELS )%2][i%BA_LEVELS];
		if ( r[0]|r[1]|r[2]|r[3] ) fprintf( fp , "%d %d %d %d %d %d %d\n" , i/( 2*BA_LEVELS ) , ( i/BA_LEVELS )%2 , i%BA_LEVELS , r[0] , r[1] , r[2] , r[3] );
	}
	if ( Guarda_Fechar( fp , "AgingTentativas.txt" ) ) TriesDirty = 0;
}

static void TriesTell( rsPLAYINFO *gm )
{
	char msg[200]; int b = BetaAberto_On(), all = 0;
	TriesLoad();
	for ( int lv=0; lv<BA_LEVELS; lv++ ) {
		int r[BA_RESULTS];
		for ( int k=0; k<BA_RESULTS; k++ ) r[k] = Tries[b][0][lv][k]+Tries[b][1][lv][k];
		int n = r[0]+r[1]+r[2]+r[3];
		if ( !n ) continue;
		all += n;
		wsprintf( msg , "> Aging do +%d: %d tentativas, %d%% deram certo, %d quebraram." , lv , n , (int)( (INT64)( r[2]+r[3] )*100/n ) , r[0] );
		SendQuickMessage2( gm , msg );
	}
	wsprintf( msg , "#PTDAILY|GM|OK|aging na tabela %s: %d tentativas. Os numeros de cada nivel estao no chat." , b ? "do beta" : "oficial" , all );
	SendQuickMessage2( gm , msg );
}

// ---- what the page is told ---------------------------------------------------------------------
static int InWorld( rsPLAYINFO *p ) { return p->lpsmSock && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

static void SendState( rsPLAYINFO *p )
{
	char msg[40];
	wsprintf( msg , "#PTDAILY|BA|S|%d" , BetaAberto_On() );
	SendQuickMessage2( p , msg );
}

static void Result( rsPLAYINFO *p , int ok , const char *szText , const char *szItems )
{
	char msg[256];
	wsprintf( msg , "#PTDAILY|BA|R|%s|%s|%s" , ok ? "OK" : "ERR" , szText , szItems );
	SendQuickMessage2( p , msg );
	if ( ok ) return;
	wsprintf( msg , "> Vendedor do Beta: %s" , szText );
	SendQuickMessage2( p , msg );
}

// Once per timer tick (0.1 s): who is in the world hears of a change, and the tries go to their file once a minute
void BetaAberto_Tick()
{
	static DWORD dwLast = 0, dwSaved = 0; static int was = -1;
	DWORD now = GetTickCount();
	if ( now-dwLast<1000 ) return;
	dwLast = now;
	if ( TriesDirty && now-dwSaved>60000 ) { dwSaved = now; TriesSave(); }
	int on = BetaAberto_On();
	if ( on==was ) return;
	int first = was<0;
	was = on;
	if ( first ) return;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !InWorld( p ) ) continue;
		SendState( p );
		Aura_SendMap( p );
		Pets_SendMap( p );
		Cromas_Again( p );
	}
}

// ---- the Vendedor do Beta ------------------------------------------------------------------------
#define BA_EACH		12				// of one kind, and
#define BA_ALL		24				// in all, each time
#define BA_ROOM		100				// places of the Item Distributor kept for everything else
static const BYTE Stones[] = { 10 , 11 , 36 , 37 , 38 , 60 , 61 , 62 , 63 , 64 , 85 , 89 , 90 };		// BI1nn: the aging ones of the Loja's Oficina

static DWORD CodeOf( const char *szCode )
{
	for ( int i=0; i<MAX_ITEM; i++ ) if ( !lstrcmpi( sItem[i].LastCategory , szCode ) ) return sItem[i].CODE;
	return 0;
}

static void Give( rsPLAYINFO *p , const char *s )
{
	static DWORD dwLast[CONNECTMAX];
	int slot = (int)( p-rsPlayInfo ), n = 0, all = 0; DWORD now = GetTickCount();
	char code[18][8], items[160]; int many[18]; DWORD dw[18];
	if ( slot<0 || slot>=CONNECTMAX ) return;
	if ( !BetaAberto_On() ) { Result( p , FALSE , "O beta aberto nao esta ligado agora." , "" ); return; }
	if ( dwLast[slot] && (int)( now-dwLast[slot] )<1000 ) { Result( p , FALSE , "Espere um instante e peca de novo." , "" ); return; }
	while ( *s ) {
		while ( *s==' ' || *s==',' ) s++;
		if ( !*s ) break;
		int stone = *s=='B' || *s=='b', num, q, ok = FALSE;
		if ( stone ) s++;
		if ( n>=18 || sscanf( s , "%d*%d" , &num , &q )!=2 || q<1 || q>BA_EACH ) { Result( p , FALSE , "Nao entendi o pedido." , "" ); return; }
		if ( stone ) { for ( int i=0; i<(int)sizeof(Stones); i++ ) if ( Stones[i]==num ) ok = TRUE; }
		else ok = num>=1 && num<=19 && num!=18;
		if ( !ok ) { Result( p , FALSE , "Esse item nao esta com o Vendedor do Beta." , "" ); return; }
		wsprintf( code[n] , stone ? "BI1%02d" : "OS1%02d" , num );
		dw[n] = CodeOf( code[n] );
		if ( !dw[n] ) { Result( p , FALSE , "Esse item nao existe neste servidor." , "" ); return; }
		many[n++] = q; all += q;
		while ( *s && *s!=',' ) s++;
	}
	if ( !n ) return;
	if ( all>BA_ALL ) { Result( p , FALSE , "Sao ate 24 itens de cada vez." , "" ); return; }
	if ( rsPostBoxFree( p )<all+BA_ROOM ) { Result( p , FALSE , "O seu Distribuidor de Itens esta cheio. Retire os itens e peca de novo." , "" ); return; }
	dwLast[slot] = now|1;
	items[0] = 0;
	for ( int i=0; i<n; i++ ) {
		int put = 0;
		while ( put<many[i] && rsAddPostBoxItem( p , code[i] , (char *)BA_DOC ) ) put++;
		if ( put ) wsprintf( items+lstrlen( items ) , items[0] ? ",%u*%d" : "%u*%d" , (unsigned)dw[i] , put );
	}
	if ( items[0] ) Result( p , TRUE , "" , items );
	else Result( p , FALSE , "Nao consegui entregar agora. Tente de novo." , "" );
}

// ---- commands --------------------------------------------------------------------------------------
static void Switch( rsPLAYINFO *gm , int on )
{
	FILE *fp;
	Loaded = 0; Load();
	if ( On<0 ) { SendQuickMessage2( gm , "#PTDAILY|GM|ERR|falta o arquivo BetaAberto.txt no servidor." ); return; }
	int was = BetaAberto_On();
	fp = Guarda_Abrir( "BetaAbertoEstado.txt" );
	if ( !fp || fprintf( fp , "%d\n" , on )<1 ) { if ( fp ) fclose( fp ); SendQuickMessage2( gm , "#PTDAILY|GM|ERR|nao consegui gravar. O beta aberto ficou como estava." ); return; }
	if ( !Guarda_Fechar( fp , "BetaAbertoEstado.txt" ) ) { SendQuickMessage2( gm , "#PTDAILY|GM|ERR|nao consegui gravar. O beta aberto ficou como estava." ); return; }
	State = on;
	if ( was!=on ) rsSetNoticeMessage( on ? (char *)"BETA ABERTO: asas, auras, montarias, pets, trajes e sheltoms liberados para todos!" : (char *)"O beta aberto terminou. Obrigado por testar!" );
	SendQuickMessage2( gm , on ? (char *)"#PTDAILY|GM|OK|beta aberto ligado." : (char *)"#PTDAILY|GM|OK|beta aberto encerrado." );
}

// Returns TRUE when the message was a command of this file. /diarias_dados returns FALSE: the others answer it too.
int BetaAberto_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/diarias_dados" ) ) { SendState( p ); return FALSE; }
	if ( !strncmp( szChatCommand , "/beta_sheltons " , 15 ) ) { Give( p , szChatCommand+15 ); return TRUE; }
	int on = !lstrcmpi( szChatCommand , "/beta_aberto_ligar" ), off = !lstrcmpi( szChatCommand , "/beta_aberto_encerrar" ), tries = !lstrcmpi( szChatCommand , "/beta_aging" );
	if ( !on && !off && !tries ) return FALSE;
	if ( !Aura_IsGm( p ) ) SendQuickMessage2( p , "#PTDAILY|GM|ERR|so a conta de GM mexe no beta aberto." );
	else if ( tries ) TriesTell( p );
	else Switch( p , on );
	return TRUE;
}
