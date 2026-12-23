// TrajesDrop.cpp - bosses now and then drop a costume, by rarity (loja.md; looks in sinbaram\sinCostumeBonus.h).
// Config (server dir) TrajesDrop.txt, one per line:  NAME N   = 1 in N kills (0 = never). See the names in Rate[].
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
#include "..\\sinbaram\\sinCostumeBonus.h"
#include "..\\record.h"
#include "onserver.h"

int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int Chefes_IsBoss( smCHAR *c );									// Chefes.cpp
int Cacadas_WasBoss( smCHAR *lpChar );							// Cacadas.cpp
int Masmorras_IsBoss( smCHAR *lpChar );							// Masmorras.cpp

#define TD_COMUM	0
#define TD_RARO		1
#define TD_PRIME	2

#define TD_LEVEL_COMUM	50		// a map boss below this level drops nothing here
#define TD_LEVEL_RARO	100		// a dungeon boss from this level on drops Raro

enum { TD_BOSS , TD_DUNGEON , TD_TOP , TD_HUNT , TD_HOPY , TD_SANTA , TD_AGAIN , TD_RATES };
static struct { const char *name; int def, one; } Rate[TD_RATES] = {
	{ "chefe" ,		200 },		// Comum: map bosses of level 50+
	{ "masmorra" ,	150 },		// Raro: dungeon bosses of level 100+
	{ "alta" ,		200 },		// Prime: the four dungeons of level 145 to 200
	{ "cacada" ,	50 },		// Grandes Cacadas: Comum, or Prime from level 100 on (at a third of the chance)
	{ "hopy" ,		100 },		// Comum: Zzangpy, the golden Hopy
	{ "velho" ,		100 },		// Comum: Velho do Saco (the Santa Goblin of the maps' timetables)
	{ "novojogo" ,	500 },		// Novo Jogo+ maps, whose bosses come back every few minutes
};

static void Load()
{
	static DWORD dwLoaded = 0; static int Loaded = 0;
	FILE *fp; char line[200], name[48]; int one;
	if ( Loaded && (dwPlayServTime-dwLoaded)<300000 ) return;
	dwLoaded = dwPlayServTime; Loaded = 1;
	for ( int i=0; i<TD_RATES; i++ ) Rate[i].one = Rate[i].def;
	fp = fopen( "TrajesDrop.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "%47s %d" , name , &one )!=2 ) continue;
		for ( int i=0; i<TD_RATES; i++ ) if ( lstrcmpi( Rate[i].name , name )==0 ) Rate[i].one = one<0 ? 0 : one;
	}
	fclose( fp );
}

static DWORD CodeOf( const char *szCode )
{
	for ( int cnt=0; cnt<MAX_ITEM; cnt++ )
		if ( _strnicmp( sItem[cnt].LastCategory , szCode , 5 )==0 && !sItem[cnt].LastCategory[5] ) return sItem[cnt].CODE;
	return 0;
}

// A look of this rarity, in one of its four cuts (-1 = any)
static const char *Pick( int tier , int cut )
{
	const char *list = sinCostumeDropCodes[tier];
	int looks = ( lstrlen( list )+1 )/24;
	return list + ( rand()%looks )*24 + ( cut<0 ? rand()%4 : cut )*6;
}

// The champion's prize (Torneio.cpp): a Prime costume in the cut of the player's class
const char *TrajesDrop_Prime( rsPLAYINFO *p )
{
	static char szCode[8];
	int cut = 0;
	switch ( p->smCharInfo.JOB_CODE ) {
	case 3: case 5: case 9: case 11:	cut = 1; break;		// Archer, Atalanta, Assassin, Martial Artist
	case 7: case 10:					cut = 2; break;		// Magician, Shaman
	case 8:								cut = 3; break;		// Priestess
	}
	lstrcpyn( szCode , Pick( TD_PRIME , cut ) , 6 );
	return szCode;
}

int Beta_DropTimes();		// Beta.cpp: 100, or 300 for three times

static int Has( const char *text , const char *part )
{
	char a[128]; int n;
	lstrcpyn( a , text , sizeof(a) );
	for ( n=0; a[n]; n++ ) a[n] = (char)tolower( (unsigned char)a[n] );
	return strstr( a , part )!=NULL;
}

// The costume a killed monster drops (0 = none this time)
DWORD TrajesDrop_Roll( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	if ( !lpChar || !lpChar->lpExt1 || lpChar->lpMasterPlayInfo ) return 0;
	sFIELD *f = ((STG_AREA *)lpChar->lpExt1)->lpField;
	if ( !f || !lpChar->smMonsterInfo.FallItemCount ) return 0;		// called by a GM, or a Desafio past the day's prizes

	smCHAR_INFO *m = &lpChar->smCharInfo;
	int santa = Has( m->szModelName , "hobsanta" ), listed = Chefes_IsBoss( lpChar ) || Masmorras_IsBoss( lpChar );
	if ( santa ? !listed : ( m->wPlayClass[0]!=MONSTER_CLASS_BOSS && !listed ) ) return 0;		// a boss's helpers do not count
	Load();

	int rate, tier = TD_COMUM, mult = 1;
	int dungeon = f->State==FIELD_STATE_DUNGEON || f->FieldCode==35 || f->FieldCode==rsMOKOVA_FIELD;	// + Ice 2 and the Lost Temple
	if ( santa ) rate = TD_SANTA;
	else if ( Cacadas_WasBoss( lpChar ) ) {
		rate = TD_HUNT;
		if ( m->Level>=TD_LEVEL_RARO ) { tier = TD_PRIME; mult = 3; }
	}
	else if ( Has( f->szName , "\\o_" ) ) { rate = TD_AGAIN; if ( Has( f->szName , "o_dun" ) ) tier = TD_RARO; }
	else if ( m->Level<20 && Has( m->szModelName , "hopy" ) ) rate = TD_HOPY;
	else if ( f->FieldCode>=90 && f->FieldCode<=93 ) { rate = TD_TOP; tier = TD_PRIME; }
	else if ( dungeon && m->Level>=TD_LEVEL_RARO ) { rate = TD_DUNGEON; tier = TD_RARO; }
	else if ( m->Level>=TD_LEVEL_COMUM ) rate = TD_BOSS;
	else return 0;

	int one = Rate[rate].one*mult;
	if ( one<=0 ) return 0;
	one = one*100/Beta_DropTimes();		// the beta event
	if ( one>1 && rand()%one ) return 0;
	DWORD dwCode = CodeOf( Pick( tier , -1 ) );
	if ( dwCode ) {
		char msg[120];
		wsprintf( msg , "> SORTE RARA! Caiu um Traje %s. Pegue do chao!" , sinCostumeTierName[tier] );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	return dwCode;
}
