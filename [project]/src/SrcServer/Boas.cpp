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

int Boas_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char szFile[128]; FILE *fp;
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )!=0 ) return FALSE;
	MarkerFile( p->smCharInfo.szName , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) { fclose( fp ); return FALSE; }
	Load();
	if ( !Count ) return FALSE;
	fp = fopen( szFile , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "1\n" );
	fclose( fp );
	for ( int i=0; i<Count; i++ )
		for ( int q=0; q<Items[i].qty; q++ ) rsAddPostBoxItem( p , Items[i].code , "Kit de boas-vindas" );
	char msg[120];
	lstrcpy( msg , "> Bem-vindo! Seu kit de boas-vindas esta no Distribuidor de Itens." );
	SendQuickMessage2( p , msg );
	return FALSE;
}
