// Boas.cpp - the welcome kit: a few symbolic items (Item Distributor) the first time a character enters the world.
// Items from Boas.txt (one line "CODIGO [QUANTIDADE]", re-read every 5 minutes). Marker file per character:
// DataServer\Boas\<hash>\<name>.txt. Given when the page asks for its data (/diarias_dados). See boas.md.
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
#include "onserver.h"
#include "Guarda.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
extern int rsPostBoxAging;			// record.cpp: ... aged +N
extern int rsPostBoxSpecJob;		// record.cpp: the next item is made for this class

int CreateDefItem( sITEMINFO *lpItem , sDEF_ITEMINFO *lpDefItem , int SpJobCode , int ItemNormam );	// fileread.cpp
extern int CreateDefItem_AnyJob;
int rsPutItem2( rsPLAYINFO *lpPlayInfo , sITEMINFO *lpItem );

#define BOA_MAX 12
struct sBOA { char code[16]; int qty; };
static sBOA Items[BOA_MAX];
static int Count = 0, Loaded = 0;
static DWORD dwLoaded = 0;

static void Load()
{
	char line[100]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount(); Count = 0;
	fp = fopen( "Boas.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) && Count<BOA_MAX ) {
		char code[16]; int q = 1;
		if ( line[0]=='/' || line[0]=='\r' || line[0]=='\n' ) continue;
		if ( sscanf( line , "%15s %d" , code , &q )>=1 ) {
			lstrcpy( Items[Count].code , code ); Items[Count].qty = q<1 ? 1 : ( q>20 ? 20 : q ); Count++;
		}
	}
	fclose( fp );
}

static void MarkerFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Boas" , NULL );
	wsprintf( szFile , "DataServer\\Boas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Boas\\%02d\\%s.txt" , h%100 , name );
}

void Boas_MarkerFile( const char *szName , char *szFile ) { MarkerFile( szName , szFile ); }		// Basicas.cpp marks beside these

// Kit por nivel e classe (KitNivel.txt): "<nivel> <classe> CODIGO CODIGO ...", classe = mecanico lutador pique arqueira cavaleiro
// atalanta sacerdotisa mago assassina xama marcial todas. Todas as linhas de um nivel que servem ao personagem sao entregues juntas,
// uma vez por personagem (marcador .n<nivel>), e so ele pode retirar. "<nivel> ouro <valor> <sacos>": ouro, uma vez por conta
// (DataServer\Boas\Contas), para nao render criando personagens.
extern char *rsPostBoxCharName;		// record.cpp: only this character may take the next item
extern int rsPostBoxKit;			// record.cpp: the next item is always of the class and asks for no attributes
#define KIT_MAX 64
#define KIT_GOLD_MAX 100000000		// what a bag holds (sinMoneyLimit)
struct sKIT { int level; DWORD job; char code[6][12]; int n; int aging[6]; };
struct sKITGOLD { int level; int money; int bags; };
static sKIT Kits[KIT_MAX];
static sKITGOLD Gold[8];
static int KitCount = 0, GoldCount = 0, KitLoaded = 0;
static DWORD dwKitLoaded = 0;

static DWORD KitJob( const char *s )
{
	// JOB_CODE of the character (smPacket.h JOBCODE_*), not the item class masks
	static const struct { const char *n; DWORD j; } T[] = {
		{"lutador",1},{"mecanico",2},{"arqueira",3},{"pique",4},{"atalanta",5},{"cavaleiro",6},
		{"mago",7},{"sacerdotisa",8},{"assassina",9},{"xama",10},{"marcial",11},{"todas",0} };
	for ( int i=0; i<12; i++ ) if ( !lstrcmpi( s , T[i].n ) ) return T[i].j;
	return 0xFFFFFFFF;
}

static void LoadKits()
{
	char line[200]; FILE *fp;
	if ( KitLoaded && GetTickCount()-dwKitLoaded<300000 ) return;
	KitLoaded = 1; dwKitLoaded = GetTickCount(); KitCount = GoldCount = 0;
	fp = fopen( "KitNivel.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) && KitCount<KIT_MAX ) {
		char cls[24], c[6][12]; int lv = 0, n;
		if ( line[0]=='/' || line[0]=='#' || line[0]=='\r' || line[0]=='\n' ) continue;
		memset( c , 0 , sizeof(c) );
		n = sscanf( line , "%d %23s %11s %11s %11s %11s %11s %11s" , &lv , cls , c[0] , c[1] , c[2] , c[3] , c[4] , c[5] );
		if ( n<3 || lv<0 ) continue;
		if ( !lstrcmpi( cls , "ouro" ) ) {
			int money = atoi( c[0] ), bags = n>3 ? atoi( c[1] ) : 1;
			if ( GoldCount<8 && money>0 && money<=KIT_GOLD_MAX && bags>0 && bags<=KIT_GOLD_MAX/money ) {
				Gold[GoldCount].level = lv; Gold[GoldCount].money = money; Gold[GoldCount].bags = bags; GoldCount++;
			}
			continue;
		}
		DWORD j = KitJob( cls );
		if ( j==0xFFFFFFFF ) continue;
		Kits[KitCount].level = lv; Kits[KitCount].job = j; Kits[KitCount].n = n-2;
		for ( int q=0; q<6; q++ ) {		// "WA104+10": the item aged +10
			char *pl = strchr( c[q] , '+' );
			Kits[KitCount].aging[q] = 0;
			if ( pl ) { *pl = 0; Kits[KitCount].aging[q] = atoi( pl+1 ); }
		}
		memcpy( Kits[KitCount].code , c , sizeof(c) ); KitCount++;
	}
	fclose( fp );
}

// TRUE the first time only. The mark is written before the prize: a server that falls in between must not give it twice.
static int MarkOnce( const char *szMark )
{
	FILE *fp = fopen( szMark , "r" );
	if ( fp ) { fclose( fp ); return FALSE; }
	fp = fopen( szMark , "w" );
	if ( !fp ) return FALSE;
	int ok = fprintf( fp , "1\n" )>0;
	if ( fclose( fp ) ) ok = FALSE;
	return ok;
}

int Boas_MarkOnce( const char *szMark ) { return MarkOnce( szMark ); }
DWORD Boas_KitJob( const char *s ) { return KitJob( s ); }
void Basicas_Check( rsPLAYINFO *p );		// Basicas.cpp: the prizes of the game's own quests

static int KitFits( const sKIT *K , rsPLAYINFO *p , int level )
{
	return K->level==level && ( !K->job || K->job==(DWORD)p->smCharInfo.JOB_CODE );
}

static void GiveLevelGold( rsPLAYINFO *p )
{
	char dir[64], mk[160], msg[140];
	for ( int g=0; g<GoldCount; g++ ) {
		unsigned h = 0; char id[80]; int n = 0;
		if ( (int)p->smCharInfo.Level<Gold[g].level ) continue;
		for ( const char *q=p->szID; *q && n<72; q++ ) {		// two different IDs never share a mark
			unsigned char c = (unsigned char)tolower( (unsigned char)*q );
			h = h*31 + c;
			if ( isalnum( c ) && c<128 ) id[n++] = (char)c;
			else { wsprintf( id+n , "_%02x" , (int)c ); n += 3; }
		}
		id[n] = 0;
		CreateDirectory( "DataServer\\Boas" , NULL );
		CreateDirectory( "DataServer\\Boas\\Contas" , NULL );
		wsprintf( dir , "DataServer\\Boas\\Contas\\%02d" , h%100 );
		CreateDirectory( dir , NULL );
		wsprintf( mk , "%s\\%s.ouro%d" , dir , id , Gold[g].level );
		if ( rsPostBoxFree( p )<Gold[g].bags || !MarkOnce( mk ) ) continue;
		for ( int i=0; i<Gold[g].bags; i++ ) rsAddPostBoxMoney( p , Gold[g].money , "Ouro para comecar" );
		wsprintf( msg , "> Voce ganhou ouro para comecar: %d saco(s) no Distribuidor de Itens." , Gold[g].bags );
		SendQuickMessage2( p , msg );
	}
}

// The gear a character is born with (level 0 lines): straight into the bag, where the game wears it by itself. A character
// used to come into the world with its bare hands. Once per character, up to level 10, and only after he is in the world; "+N" on a potion is how many.
extern sDEF_ITEMINFO *DefaultItems;
extern int DefaultItemCount;
static DWORD ItemCodeOf( const char *szCode )
{
	for ( int i=0; i<MAX_ITEM; i++ ) if ( !lstrcmpi( sItem[i].LastCategory , szCode ) ) return sItem[i].CODE;
	return 0;
}

static void GiveStart( rsPLAYINFO *p )
{
	char szFile[128], mk[140]; int k, i, c, sent = 0;
	if ( !p->szName[0] || !p->smCharInfo.szName[0] || (int)p->smCharInfo.Level>10 ) return;
	LoadKits();
	for ( k=0; k<KitCount && !KitFits( &Kits[k] , p , 0 ); k++ ) ;
	if ( k>=KitCount ) return;
	MarkerFile( p->smCharInfo.szName , szFile );
	wsprintf( mk , "%s.n0" , szFile );
	if ( !MarkOnce( mk ) ) return;
	for ( ; k<KitCount; k++ ) {
		if ( !KitFits( &Kits[k] , p , 0 ) ) continue;
		for ( i=0; i<Kits[k].n; i++ ) {
			DWORD dwCode = ItemCodeOf( Kits[k].code[i] );
			for ( c=0; c<DefaultItemCount && dwCode; c++ ) {
				sDEF_ITEMINFO *D = &DefaultItems[c]; sITEMINFO Item;
				if ( D->Item.CODE!=dwCode || D->Item.UniqueItem ) continue;
				if ( ( D->Item.CODE&sinITEM_MASK1 )==( sinPM1&sinITEM_MASK1 ) ) {
					CreateDefItem( &Item , D , 0 , 1 );
					Item.PotionCount = Kits[k].aging[i]>0 ? Kits[k].aging[i] : 1;
				}
				else {
					CreateDefItem_AnyJob = 1;
					CreateDefItem( &Item , D , p->smCharInfo.JOB_CODE , 1 );
					Item.Strength = Item.Spirit = Item.Talent = Item.Dexterity = Item.Health = 0;		// worn at once
				}
				ReformItem( &Item );
				if ( rsPutItem2( p , &Item ) ) sent++;
				break;
			}
		}
	}
	if ( !sent ) remove( mk );		// nothing left the server: the next request tries again
}

static void GiveLevelKits( rsPLAYINFO *p )
{
	char szFile[128], mk[140]; int last = 0, k, i;
	LoadKits();
	if ( !p->smCharInfo.szName[0] ) return;
	MarkerFile( p->smCharInfo.szName , szFile );
	for ( int level=1; level<=(int)p->smCharInfo.Level && KitCount; level++ ) {
		int need = 0;
		if ( level<=10 && (int)p->smCharInfo.Level>14 ) continue;		// the first gear is no news for who is past it
		for ( k=0; k<KitCount; k++ ) if ( KitFits( &Kits[k] , p , level ) ) need += Kits[k].n;
		if ( !need ) continue;
		wsprintf( mk , "%s.n%d" , szFile , level );
		if ( rsPostBoxFree( p )<need || !MarkOnce( mk ) ) continue;		// a full mailbox: it comes when there is room
		for ( k=0; k<KitCount; k++ ) {
			if ( !KitFits( &Kits[k] , p , level ) ) continue;
			for ( i=0; i<Kits[k].n; i++ ) {
				rsPostBoxSpecJob = p->smCharInfo.JOB_CODE; rsPostBoxAging = Kits[k].aging[i];
				rsPostBoxCharName = p->smCharInfo.szName; rsPostBoxKit = 1;
				rsAddPostBoxItem( p , Kits[k].code[i] , "Kit de nivel" );
			}
		}
		last = level;
	}
	if ( last ) {
		char msg[120];
		wsprintf( msg , "> Kit de nivel %d da sua classe esta no Distribuidor de Itens." , last );
		SendQuickMessage2( p , msg );
	}
	GiveLevelGold( p );
	Basicas_Check( p );
}


// ---- Item Distributor window (site distribuidor.js): the list of what waits for the character ----
//   #PTDAILY|X|L|itemCode;codeText;name;qty;aging;doc      one per kind of item
//                                                          (MONEY and EXP: name = how much, the first waiting one)
//   #PTDAILY|X|E|                                          end
//   #PTDAILY|X|A|                                          the player clicked the NPC: open the window (Svr_Damge.cpp)
extern sDEF_ITEMINFO *DefaultItems;
extern int DefaultItemCount;
int rsLoadPostBox( rsPLAYINFO *lpPlayInfo );		// record.cpp

static void Clean( char *d , const char *s , int max )
{
	int n = 0;
	for ( ; *s && n<max-1; s++ ) { d[n++] = ( *s==';' || *s=='|' || *s<' ' ) ? ' ' : *s; }
	d[n] = 0;
}

// an item name (Latin-1, with accents) for the page, which reads UTF-8: Clean dropped the accented letters
static void CleanName( char *d , const char *s , int max )
{
	int n = 0;
	for ( ; *s && n<max-2; s++ ) {
		unsigned char c = (unsigned char)*s;
		if ( c>=0xA0 ) { d[n++] = (char)( 0xC0|( c>>6 ) ); d[n++] = (char)( 0x80|( c&0x3F ) ); }
		else d[n++] = ( c==';' || c=='|' || c<' ' || c>=0x7F ) ? ' ' : (char)c;
	}
	d[n] = 0;
}

static void SendDistribuidor( rsPLAYINFO *p )
{
	struct sG { DWORD code; int qty; int job; int idx; };
	static sG g[80];
	int ng = 0, i, k;
	if ( !p->szName[0] ) return;
	Premio_Entregar( p );		// what did not fit before (Guarda.cpp)
	GiveLevelKits( p );			// the page asks once a minute: a kit arrives soon after the level
	if ( rsLoadPostBox( p )==FALSE || !p->lpPostBoxItem ) { SendQuickMessage2( p , "#PTDAILY|X|E|" ); return; }
	for ( i=0; i<p->lpPostBoxItem->ItemCounter; i++ ) {
		_POST_BOX_ITEM *it = &p->lpPostBoxItem->PostItem[i];
		if ( !it->Flag ) continue;
		if ( it->szCharName[0]!='*' && lstrcmpi( p->szName , it->szCharName )!=0 ) continue;
		if ( it->dwPassCode ) continue;		// asks for a password: not from this window
		for ( k=0; k<ng; k++ ) if ( g[k].code==it->dwItemCode && ( ( it->dwItemCode&sinITEM_MASK2 )!=sinGG1 || g[k].job==(int)it->dwJobCode ) ) break;
		if ( k<ng ) { g[k].qty++; continue; }
		if ( ng>=80 ) continue;
		g[ng].code = it->dwItemCode; g[ng].qty = 1; g[ng].job = (int)it->dwJobCode; g[ng].idx = i; ng++;
	}
	for ( k=0; k<ng; k++ ) {
		_POST_BOX_ITEM *it = &p->lpPostBoxItem->PostItem[ g[k].idx ];
		char name[72] = "", doc[48], cd[24], msg[240]; int aging = 0, c;
		DWORD fam = g[k].code&sinITEM_MASK2;
		if ( fam>=sinWA1 && fam<=sinOR2 ) aging = g[k].job%POST_JOB_KIT/100;
		for ( c=0; c<DefaultItemCount; c++ )
			if ( DefaultItems[c].Item.CODE==g[k].code && !DefaultItems[c].Item.UniqueItem ) { CleanName( name , DefaultItems[c].Item.ItemName , sizeof(name) ); break; }
		if ( g[k].code==(sinGG1|sin01) || g[k].code==(sinGG1|sin02) ) wsprintf( name , "%d" , g[k].job );
		Clean( doc , it->szDoc , sizeof(doc) ); Clean( cd , it->szItemCode , sizeof(cd) );
		wsprintf( msg , "#PTDAILY|X|L|%u;%s;%s;%d;%d;%s" , g[k].code , cd , name , g[k].qty , aging , doc );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , "#PTDAILY|X|E|" );
}

int Boas_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char szFile[128]; FILE *fp;
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/distribuidor_dados" )==0 ) { SendDistribuidor( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )!=0 ) return FALSE;
	GiveStart( p );
	MarkerFile( p->smCharInfo.szName , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) Load();
	if ( fp || !Count ) { if ( fp ) fclose( fp ); GiveLevelKits( p ); return FALSE; }
	int need = 0;
	for ( int i=0; i<Count; i++ ) need += Items[i].qty;
	if ( rsPostBoxFree( p )<need ) return FALSE;		// a full mailbox: it comes when there is room
	fp = fopen( szFile , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "1\n" );
	fclose( fp );
	for ( int i=0; i<Count; i++ )
		for ( int q=0; q<Items[i].qty; q++ ) { rsPostBoxSpecJob = p->smCharInfo.JOB_CODE; rsAddPostBoxItem( p , Items[i].code , "Kit de boas-vindas" ); }
	char msg[120];
	lstrcpy( msg , "> Bem-vindo! Seu kit de boas-vindas esta no Distribuidor de Itens." );
	SendQuickMessage2( p , msg );
	GiveLevelKits( p );
	return FALSE;
}
