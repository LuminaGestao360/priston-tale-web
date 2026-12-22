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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
extern int rsPostBoxAging;			// record.cpp: ... aged +N
extern int rsPostBoxSpecJob;		// record.cpp: the next item is made for this class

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

// Kit por nivel e classe (KitNivel.txt): "<nivel> <classe> CODIGO CODIGO ...", classe = mecanico lutador pique arqueira cavaleiro
// atalanta sacerdotisa mago assassina xama todas. Cada nivel e entregue uma vez por personagem (marcador .n<nivel>).
#define KIT_MAX 48
struct sKIT { int level; DWORD job; char code[6][12]; int n; int aging[6]; };
static sKIT Kits[KIT_MAX];
static int KitCount = 0, KitLoaded = 0;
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
	KitLoaded = 1; dwKitLoaded = GetTickCount(); KitCount = 0;
	fp = fopen( "KitNivel.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) && KitCount<KIT_MAX ) {
		char cls[24], c[6][12]; int lv = 0, n;
		if ( line[0]=='/' || line[0]=='#' || line[0]=='\r' || line[0]=='\n' ) continue;
		memset( c , 0 , sizeof(c) );
		n = sscanf( line , "%d %23s %11s %11s %11s %11s %11s %11s" , &lv , cls , c[0] , c[1] , c[2] , c[3] , c[4] , c[5] );
		if ( n<3 || lv<1 ) continue;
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

static void GiveLevelKits( rsPLAYINFO *p )
{
	char szFile[128], mk[140]; FILE *fp; int given[8], ng = 0;
	LoadKits();
	if ( !KitCount ) return;
	MarkerFile( p->smCharInfo.szName , szFile );
	for ( int k=0; k<KitCount; k++ ) {
		sKIT *K = &Kits[k];
		if ( (int)p->smCharInfo.Level < K->level ) continue;
		if ( K->job && K->job!=(DWORD)p->smCharInfo.JOB_CODE ) continue;
		wsprintf( mk , ( K->level==10 ? "%s.k%d" : "%s.n%d" ) , szFile , K->level );	// .k10 = kit de nivel 10 v3 (luva, bota, bracelete +10, pocao de EXP)
		fp = fopen( mk , "r" );
		if ( fp ) { fclose( fp ); continue; }
		fp = fopen( mk , "w" );
		if ( !fp ) continue;
		fprintf( fp , "1\n" ); fclose( fp );
		for ( int i=0; i<K->n; i++ ) { rsPostBoxSpecJob = p->smCharInfo.JOB_CODE; rsPostBoxAging = K->aging[i]; rsAddPostBoxItem( p , K->code[i] , "Kit de nivel" ); }
		if ( ng<8 ) given[ng++] = K->level;
	}
	if ( ng ) {
		char msg[120];
		wsprintf( msg , "> Kit de nivel %d da sua classe esta no Distribuidor de Itens." , given[ng-1] );
		SendQuickMessage2( p , msg );
	}
}


// ---- Item Distributor window (site distribuidor.js): the list of what waits for the character ----
//   #PTDAILY|X|L|itemCode;codeText;name;qty;aging;doc      one per kind of item
//   #PTDAILY|X|E|                                          end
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
	if ( rsLoadPostBox( p )==FALSE || !p->lpPostBoxItem ) { SendQuickMessage2( p , "#PTDAILY|X|E|" ); return; }
	for ( i=0; i<p->lpPostBoxItem->ItemCounter; i++ ) {
		_POST_BOX_ITEM *it = &p->lpPostBoxItem->PostItem[i];
		if ( !it->Flag ) continue;
		if ( it->szCharName[0]!='*' && lstrcmpi( p->szName , it->szCharName )!=0 ) continue;
		if ( it->dwItemCode==(sinGG1|sin01) || it->dwItemCode==(sinGG1|sin02) ) continue;		// money / exp gifts: the NPC's own box
		for ( k=0; k<ng; k++ ) if ( g[k].code==it->dwItemCode ) break;
		if ( k<ng ) { g[k].qty++; continue; }
		if ( ng>=80 ) continue;
		g[ng].code = it->dwItemCode; g[ng].qty = 1; g[ng].job = (int)it->dwJobCode; g[ng].idx = i; ng++;
	}
	for ( k=0; k<ng; k++ ) {
		_POST_BOX_ITEM *it = &p->lpPostBoxItem->PostItem[ g[k].idx ];
		char name[72] = "", doc[48], cd[24], msg[240]; int aging = 0, c;
		DWORD fam = g[k].code&sinITEM_MASK2;
		if ( g[k].job>=100 && ( (fam>=sinWA1 && fam<=sinDA2) || fam==sinOA2 || fam==sinOM1 ) ) aging = g[k].job/100;
		for ( c=0; c<DefaultItemCount; c++ )
			if ( DefaultItems[c].Item.CODE==g[k].code && !DefaultItems[c].Item.UniqueItem ) { CleanName( name , DefaultItems[c].Item.ItemName , sizeof(name) ); break; }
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
	MarkerFile( p->smCharInfo.szName , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) { fclose( fp ); GiveLevelKits( p ); return FALSE; }
	Load();
	if ( !Count ) return FALSE;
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
