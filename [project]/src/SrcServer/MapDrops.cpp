// MapDrops.cpp - each hunting map has a "specialty": a small extra chance of one item. See mapdrops.md.
// Config (server dir) MapDrops.txt, one row per line:  MAPKEY ITEM CHANCE
//   MAPKEY = part of the map file name (ruin-1, fore-, mine-1...), ITEM = name in GameServer\OpenItem (OS101),
//   CHANCE = out of 10000 per monster killed (300 = 3%). Several rows may match one map. Lines with // are ignored.
// The file is read again every 5 minutes, so it can be edited without restarting.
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

int Beta_DropTimes();		// Beta.cpp: 100, or 300 for three times

#define MAPDROP_MAX 128

struct sMAPDROP { char key[48]; DWORD code; int chance; };
static sMAPDROP Rows[MAPDROP_MAX];
static int RowCount = 0;
static DWORD dwLoaded = 0;
static int Loaded = 0;

static DWORD ItemCodeOf( const char *szName )
{
	for ( int cnt=0; cnt<MAX_ITEM; cnt++ )
		if ( lstrcmpi( sItem[cnt].LastCategory , szName )==0 ) return sItem[cnt].CODE;
	return 0;
}

static void Load()
{
	FILE *fp; char line[200], key[48], item[48]; int chance;
	dwLoaded = dwPlayServTime; Loaded = 1;
	RowCount = 0;
	fp = fopen( "MapDrops.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) && RowCount<MAPDROP_MAX ) {
		if ( line[0]=='/' || line[0]=='#' ) continue;
		if ( sscanf( line , "%47s %47s %d" , key , item , &chance )!=3 ) continue;
		DWORD code = ItemCodeOf( item );
		if ( !code || chance<=0 ) continue;
		if ( chance>2000 ) chance = 2000;		// never more than 20% from a specialty
		lstrcpy( Rows[RowCount].key , key );
		Rows[RowCount].code = code;
		Rows[RowCount].chance = chance;
		RowCount++;
	}
	fclose( fp );
}

// The item code a killed monster's map adds (0 = none this time).
DWORD MapDrops_Roll( smCHAR *lpChar )
{
	STG_AREA *lpArea;
	if ( !lpChar || !lpChar->lpExt1 || lpChar->lpMasterPlayInfo ) return 0;
	if ( !Loaded || (dwPlayServTime-dwLoaded)>300000 ) Load();
	if ( RowCount<=0 ) return 0;
	lpArea = (STG_AREA *)lpChar->lpExt1;
	if ( !lpArea->lpField ) return 0;
	for ( int i=0; i<RowCount; i++ ) {
		char *p = lpArea->lpField->szName;
		// case-insensitive "contains": the field file name against the row's key
		char a[64], k[48]; int n;
		lstrcpyn( a , p , sizeof(a) ); lstrcpyn( k , Rows[i].key , sizeof(k) );
		for ( n=0; a[n]; n++ ) a[n] = (char)tolower( (unsigned char)a[n] );
		for ( n=0; k[n]; n++ ) k[n] = (char)tolower( (unsigned char)k[n] );
		if ( strstr( a , k ) && (rand()%10000)<Rows[i].chance*Beta_DropTimes()/100 ) return Rows[i].code;
	}
	return 0;
}
