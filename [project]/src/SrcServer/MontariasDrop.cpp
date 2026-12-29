// MontariasDrop.cpp - once in a very long while a monster drops the item of a mount (montarias.md).
// Config (server dir) Montarias.txt, one per line:
//   chefe N          1 in N kills of a boss (0 = never)
//   rapido N         the same for the bosses that come back all the time, in the maps of the "mapa" lines
//   comum N          1 in N kills of an ordinary monster
//   folga N          a player more than N levels above the monster gets nothing
//   mapa PART        part of a map's file name (iron-1, \o_ ...)
//   croma N PRICE    gems for the croma N (1 to 7, MontariaPintura.cpp) of any mount (Cromas.cpp)
//   SP180 MIN MAX    this mount falls from monsters of level MIN to MAX
// No event and no bonus changes these chances. Read again every 5 minutes, so it can be edited without restarting.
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
#include "..\\Mount.h"
#include "..\\MontariaPintura.h"
#include "onserver.h"

int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int Chefes_IsBoss( smCHAR *c );									// Chefes.cpp
int Masmorras_IsBoss( smCHAR *lpChar );							// Masmorras.cpp

#define MD_MOUNTS	32
#define MD_MAPS		32

static struct { DWORD code; int lo, hi; } Row[MD_MOUNTS];
static char Fast[MD_MAPS][32];
static int Rows = 0, Maps = 0;
static int OneBoss = 0, OneFast = 0, OneCommon = 0, Spare = 25;
static int CromaPrice[CROMA_MAX+1];

static DWORD CodeOf( const char *szCode )
{
	for ( int cnt=0; cnt<MAX_ITEM; cnt++ )
		if ( lstrcmpi( sItem[cnt].LastCategory , szCode )==0 ) return Mount_IsItem( sItem[cnt].CODE ) ? sItem[cnt].CODE : 0;
	return 0;
}

static void Lower( char *d , const char *s , int size )
{
	lstrcpyn( d , s , size );
	for ( ; *d; d++ ) *d = (char)tolower( (unsigned char)*d );
}

static void Load()
{
	static DWORD dwLoaded = 0; static int Loaded = 0;
	FILE *fp; char line[200], name[48], word[48]; int a, b;
	if ( Loaded && (dwPlayServTime-dwLoaded)<300000 ) return;
	fp = fopen( "Montarias.txt" , "r" );
	dwLoaded = dwPlayServTime; Loaded = 1;
	Rows = Maps = OneBoss = OneFast = OneCommon = 0; Spare = 25;
	ZeroMemory( CromaPrice , sizeof(CromaPrice) );
	if ( !fp ) return;					// without the file no mount falls
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%47s %47s" , name , word )!=2 ) continue;
		a = atoi( word );
		if ( !lstrcmpi( name , "chefe" ) ) OneBoss = a;
		else if ( !lstrcmpi( name , "rapido" ) ) OneFast = a;
		else if ( !lstrcmpi( name , "comum" ) ) OneCommon = a;
		else if ( !lstrcmpi( name , "folga" ) ) Spare = a;
		else if ( !lstrcmpi( name , "mapa" ) ) { if ( Maps<MD_MAPS ) Lower( Fast[Maps++] , word , sizeof(Fast[0]) ); }
		else if ( !lstrcmpi( name , "croma" ) ) { if ( sscanf( line , "%47s %d %d" , name , &a , &b )==3 && a>=1 && a<=CROMA_MAX && b>0 ) CromaPrice[a] = b; }
		else if ( Rows<MD_MOUNTS && sscanf( line , "%47s %d %d" , name , &a , &b )==3 && a>0 && b>=a ) {
			DWORD code = CodeOf( name );
			if ( code ) { Row[Rows].code = code; Row[Rows].lo = a; Row[Rows].hi = b; Rows++; }
		}
	}
	fclose( fp );
}

// 0: not for sale
int MontariasDrop_CromaPrice( int croma )
{
	Load();
	return croma>=1 && croma<=CROMA_MAX ? CromaPrice[croma] : 0;
}

// rand() gives only 15 bits on Windows
static int Hit( int one )
{
	if ( one<=0 ) return 0;
	unsigned r = ( (unsigned)( rand()&0x7FFF )<<15 )|( rand()&0x7FFF );
	return r%(unsigned)one==0;
}

// The mount a killed monster drops (0 = none this time)
DWORD MontariasDrop_Roll( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	if ( !lpChar || !lpChar->lpExt1 || lpChar->lpMasterPlayInfo ) return 0;
	sFIELD *f = ((STG_AREA *)lpChar->lpExt1)->lpField;
	if ( !f || !lpChar->smMonsterInfo.FallItemCount ) return 0;		// called by a GM, or a Desafio past the day's prizes
	Load();
	int level = lpChar->smCharInfo.Level;
	if ( !Rows || (int)lpPlayInfo->smCharInfo.Level>level+Spare ) return 0;

	int one = OneCommon;
	if ( lpChar->smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS || Chefes_IsBoss( lpChar ) || Masmorras_IsBoss( lpChar ) ) {
		char map[64];
		Lower( map , f->szName , sizeof(map) );
		one = OneBoss;
		for ( int i=0; i<Maps; i++ ) if ( strstr( map , Fast[i] ) ) one = OneFast;
	}
	if ( !Hit( one ) ) return 0;

	DWORD fit[MD_MOUNTS]; int n = 0;
	for ( int i=0; i<Rows; i++ ) if ( level>=Row[i].lo && level<=Row[i].hi ) fit[n++] = Row[i].code;
	if ( !n ) return 0;
	SendQuickMessage2( lpPlayInfo , (char *)"> SORTE LENDARIA! Caiu uma MONTARIA. Pegue do chao!" );
	return fit[ rand()%n ];
}
