// Atlas.cpp - how many trips of the Atlas an account has each day. See atlas.md.
// The trip itself is the game program's (AutoHunt.cpp); the server keeps the day's count, so that it is the same in any
// browser, and knows who has the Passe (Vip.cpp). A new day begins at midnight of the server's clock.
//
//   Atlas.txt beside server.exe (read again at every question): "livre 20" up to this level nothing is counted;
//   "cidades 10" free trips to a town a day without the Passe; "vip_cidades -1" with it (-1: no limit);
//   "vip_cacas 5" trips a day to a hunting map without spending the Teleport Core, only with the Passe
//   DataServer\Atlas\<nn>\<account>.txt: "day towns hunts"
//
// From the page (atlas.js): /atlas_estado, /atlas_cidade (went to a town), /atlas_caca (went to a map without the Core).
// To the page, the answer to all three:
//   #PTDAILY|ATL|passe 0/1|towns left (-1 no limit)|hunts left|towns a day|hunts a day with the Passe|free up to level
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <ctype.h>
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
int Vip_Level( rsPLAYINFO *p );		// Vip.cpp

struct sATLASRULE { int free, towns, vipTowns, vipHunts; };

static void AtlasRule( sATLASRULE *r )
{
	char line[128], k[32]; int n; FILE *fp;
	r->free = 20; r->towns = 10; r->vipTowns = -1; r->vipHunts = 5;
	fp = fopen( "Atlas.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || sscanf( line , "%31s %d" , k , &n )!=2 || n<-1 || n>1000 ) continue;
		if ( !lstrcmpi( k , "livre" ) ) r->free = n;
		else if ( !lstrcmpi( k , "cidades" ) ) r->towns = n;
		else if ( !lstrcmpi( k , "vip_cidades" ) ) r->vipTowns = n;
		else if ( !lstrcmpi( k , "vip_cacas" ) ) r->vipHunts = n<0 ? 0 : n;
	}
	fclose( fp );
}

static int AtlasToday()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	return st.wYear*10000 + st.wMonth*100 + st.wDay;
}

static int AtlasFile( const char *szID , char *szFile )
{
	unsigned h = 0;
	if ( !szID[0] || lstrlen( szID )>31 ) return FALSE;
	for ( const char *p=szID; *p; p++ ) {
		if ( !isalnum( (unsigned char)*p ) && *p!='_' && *p!='-' ) return FALSE;
		h = h*31 + (unsigned char)tolower( (unsigned char)*p );
	}
	CreateDirectory( "DataServer\\Atlas" , NULL );
	wsprintf( szFile , "DataServer\\Atlas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Atlas\\%02d\\%s.txt" , h%100 , szID );
	return TRUE;
}

int Atlas_ChatCommand( rsPLAYINFO *p , char *s )
{
	static const char *volatile szMark = "ATLAS-LIMITE";		// tools/atlas/atualizar.sh looks for it in server.exe
	int town = !lstrcmpi( s , "/atlas_cidade" ) , hunt = !lstrcmpi( s , "/atlas_caca" );
	char szFile[128], msg[128];
	int day = 0, towns = 0, hunts = 0, today = AtlasToday(), vip, most, mostHunts;
	sATLASRULE r; FILE *fp;

	if ( !szMark || !p || !p->szID[0] ) return FALSE;
	if ( !town && !hunt && lstrcmpi( s , "/atlas_estado" ) ) return FALSE;
	if ( !AtlasFile( p->szID , szFile ) ) return TRUE;
	AtlasRule( &r );
	int lv = Vip_Level( p );
	vip = lv ? 1 : 0;
	fp = fopen( szFile , "r" );
	if ( fp ) {
		if ( fscanf( fp , "%d %d %d" , &day , &towns , &hunts )!=3 ) day = 0;
		fclose( fp );
	}
	if ( day!=today || towns<0 || hunts<0 ) towns = hunts = 0;
	most = p->smCharInfo.Level<=r.free ? -1 : vip ? r.vipTowns : r.towns;
	mostHunts = lv==1 ? r.vipHunts*3/5 : lv==2 ? r.vipHunts : lv==3 ? r.vipHunts*2 : 0;		// Bronze 3, Prata 5, Ouro 10
	if ( ( town && most>=0 ) || hunt ) {
		if ( town && towns<1000 ) towns++;
		if ( hunt && hunts<1000 ) hunts++;
		fp = Guarda_Abrir( szFile );
		if ( fp ) {
			fprintf( fp , "%d %d %d\n" , today , towns , hunts );
			Guarda_Fechar( fp , szFile );
		}
	}
	wsprintf( msg , "#PTDAILY|ATL|%d|%d|%d|%d|%d|%d" , vip , most<0 ? -1 : most>towns ? most-towns : 0 ,
		mostHunts>hunts ? mostHunts-hunts : 0 , r.towns , vip ? mostHunts : r.vipHunts , r.free );
	SendQuickMessage2( p , msg );
	return TRUE;
}
