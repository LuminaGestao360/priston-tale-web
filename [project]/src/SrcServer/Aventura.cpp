// Aventura.cpp - "EXP de aventura": daily missions, the Desafio of a dungeon, the Grande Cacada, contracts and the seals
// of the Jornada also give EXP, as a share of the character's level. See aventura.md. Server side; the client only adds it.
// Config dist/server/Aventura.txt (UTF-8, re-read every 5 minutes). Without the file, the numbers below:
//   dia 5                 % of the level for closing the day's missions
//   masmorra 4            for each Desafio finished with a prize (3 a day, Masmorras.cpp)
//   cacada 3              for the account's first Grande Cacada of the day
//   selo 5 10 15          for the Bronze, Silver and Gold seal of a map
//   normal 300            EXP of every kill, at every level, before the lines below and the events (100 = as in the monster files)
//   comeco 10 200         extra EXP of the kills up to level 10 (%), then little by little to the next "comeco" line and to 0
//   topo 140 200 50       from level 140 on every share shrinks little by little, down to 50% of itself at level 200
// The share of a contract is its own (Contratos.txt, last field).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\playsub.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern INT64 ExpLevelTable[];		// playsub.cpp: [n-1] = EXP at which level n starts

#define AV_SHARE_MAX	50			// % of a level: no single prize gives more

static int Share[AV_KINDS] = { 5 , 4 , 3 , 5 , 10 , 15 };
static int TopFrom = 140, TopTo = 200, TopShare = 50;
static DWORD dwLoaded = 0; static int Loaded = 0;

// Extra EXP of the kills in the first levels (curva.md): level, %. Between two points it follows a straight line; past the last, none.
#define AV_START_MAX	12
static int StartLv[AV_START_MAX] = { 10 , 30 , 50 , 70 , 85 , 100 };
static int StartPc[AV_START_MAX] = { 200 , 170 , 130 , 80 , 40 , 0 };
static int StartCount = 6;
static int Normal = 100;		// % of the kills' EXP at every level: the server's own pace, with no event

static void CheckLoad()
{
	char line[200]; int a, b, c; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	fp = fopen( "Aventura.txt" , "r" );
	if ( !fp ) return;
	int start = 0;
	Normal = 100;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "dia %d" , &a )==1 ) Share[AV_DAY] = a;
		else if ( sscanf( line , "masmorra %d" , &a )==1 ) Share[AV_DUNGEON] = a;
		else if ( sscanf( line , "cacada %d" , &a )==1 ) Share[AV_HUNT] = a;
		else if ( sscanf( line , "selo %d %d %d" , &a , &b , &c )==3 ) { Share[AV_BRONZE] = a; Share[AV_SILVER] = b; Share[AV_GOLD] = c; }
		else if ( sscanf( line , "normal %d" , &a )==1 && a>=100 && a<=1000 ) Normal = a;
		else if ( sscanf( line , "comeco %d %d" , &a , &b )==2 && start<AV_START_MAX && b>=0 && b<=1000 && ( !start || a>StartLv[start-1] ) ) {
			StartLv[start] = a; StartPc[start] = b; StartCount = ++start;
		}
		else if ( sscanf( line , "topo %d %d %d" , &a , &b , &c )==3 && a<b ) { TopFrom = a; TopTo = b; TopShare = c; }
	}
	fclose( fp );
}

// the EXP of a kill for a character of this level, with the server's pace and the extra of the first levels (OnSever.cpp, PartySever.cpp)
int Aventura_StartExp( int exp , int level )
{
	int pc = 0;
	CheckLoad();
	if ( StartCount>0 && level<=StartLv[0] ) pc = StartPc[0];
	for ( int i=1; i<StartCount; i++ )
		if ( level>StartLv[i-1] && level<=StartLv[i] )
			pc = StartPc[i-1]+( StartPc[i]-StartPc[i-1] )*( level-StartLv[i-1] )/( StartLv[i]-StartLv[i-1] );
	return rsExpCap( (INT64)exp*( 100+pc )/100*Normal/100 );
}

// Gives percent % of a level to p. maxLevel: the highest level the deed is meant for (0 = any); a stronger character
// gets the share of that level, so going back to an easy map is worth little. Returns FALSE when nothing was given.
int Aventura_Give( rsPLAYINFO *p , int percent , int maxLevel , const char *what )
{
	smTRANS_COMMAND cmd; char msg[200]; INT64 exp; int level, keep = 100;
	if ( !p || !p->lpsmSock || !p->smCharInfo.szName[0] || percent<=0 ) return FALSE;
	CheckLoad();
	level = p->smCharInfo.Level;
	if ( level<1 || level>=CHAR_LEVEL_MAX ) return FALSE;		// the last level has nothing more to fill
	if ( level>=100 && p->smCharInfo.ChangeJob<3 ) {			// the client keeps no EXP before that quest (AddExp)
		SendQuickMessage2( p , "> Aventura: sem EXP. Faca antes a missao da 3a mudanca de classe." );
		return FALSE;
	}
	if ( maxLevel>0 && level>maxLevel ) level = maxLevel;
	if ( percent>AV_SHARE_MAX ) percent = AV_SHARE_MAX;
	if ( level>TopFrom ) keep = 100-( 100-TopShare )*( ( level<TopTo ? level : TopTo )-TopFrom )/( TopTo-TopFrom );
	exp = ( ExpLevelTable[level]-ExpLevelTable[level-1] )*percent*keep/10000;
	if ( exp<=0 ) return FALSE;

	// Not through rsCountExpOut: spEXP_Out is the count of the kills, compared with the client's every 30 s.
	// spEXP_Sent is the one the save is checked against (exp-conferencia.md).
	p->spEXP_Sent += exp;
	ZeroMemory( &cmd , sizeof(cmd) );
	cmd.code = smTRANSCODE_ADVENTURE_EXP;
	cmd.size = sizeof(cmd);
	cmd.WParam = (int)( exp&0xFFFFFFFF );
	cmd.LParam = (int)( exp>>32 );
	cmd.SParam = ADVENTURE_EXP_SUM( cmd.WParam , cmd.LParam );
	p->lpsmSock->Send2( (char *)&cmd , cmd.size , TRUE );

	int cent = percent*keep;		// in hundredths of a percent of the level
	if ( cent%100 ) wsprintf( msg , "> Aventura: +%d,%02d%% do nivel %d em EXP (%s)" , cent/100 , cent%100 , level , what );
	else wsprintf( msg , "> Aventura: +%d%% do nivel %d em EXP (%s)" , cent/100 , level , what );
	SendQuickMessage2( p , msg );
	return TRUE;
}

int Aventura_Prize( rsPLAYINFO *p , int kind , int maxLevel , const char *what )
{
	CheckLoad();
	if ( kind<0 || kind>=AV_KINDS ) return FALSE;
	return Aventura_Give( p , Share[kind] , maxLevel , what );
}
