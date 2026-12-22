// Daily.cpp - daily missions (level 10+, goals and chests by level range) with day / week / month chests. See daily.md.
// Server side only. Counts kills per account, keeps a small text file per account, and puts the
// chest rewards in the account's in-game mailbox (the Item Distributor, see rsPOST_BOX_ITEM).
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

int Jornada_IsBoss( smCHAR *lpChar );		// Jornada.cpp: bosses by class or by the map's boss list

#define DAILY_MIN_LEVEL		10
#define DAILY_WEEK_DAYS		5			// closed days for the week chest
#define DAILY_MONTH_DAYS	20			// closed days for the month chest
#define DAILY_MISSIONS		4

// One line per level range: from which level, how many missions close the day, the four goals, and the chest
// names in Daily.txt. The day's counts stay when the character changes range; what a range asks is its own.
struct sDAILY_BAND { int level, need, goal[DAILY_MISSIONS]; const char *day, *week, *month; };
static const sDAILY_BAND DailyBand[] = {
	{ 10 , 2 , { 40 , 1 , 20 , 80 } , "dia10" , "semana10" , "mes10" },
	{ 30 , 3 , { 70 , 1 , 35 , 140 } , "dia30" , "semana30" , "mes10" },
	{ 60 , 3 , { 100 , 1 , 50 , 200 } , "dia" , "semana" , "mes" },
};
static const char *DailyName[DAILY_MISSIONS] = {
	"Cacar %d monstros perto do seu nivel",
	"Derrotar %d chefe",
	"Cacar %d monstros em grupo",
	"Cacar %d monstros no total",
};

static const sDAILY_BAND *BandOf( rsPLAYINFO *p )
{
	int i = sizeof(DailyBand)/sizeof(DailyBand[0])-1;
	while ( i>0 && p->smCharInfo.Level<DailyBand[i].level ) i--;
	return &DailyBand[i];
}

struct sDAILY {
	int date;			// yyyymmdd
	int kills[DAILY_MISSIONS];
	int closed;			// day closed (chest given)
	int week, weekDays, weekGiven;		// yyyyww (days since 2000-01-01 / 7), closed days, chest given
	int month, monthDays, monthGiven;	// yyyymm
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Vip_AddFreeDays( rsPLAYINFO *p , int days , const char *szWhy );		// Vip.cpp
void Jornada_SendData( rsPLAYINFO *lpPlayInfo );		// Jornada.cpp

static int DailyToday( int *week, int *month )
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	*week = (int)( time( NULL ) / (86400*7) );
	*month = st.wYear*100 + st.wMonth;
	return st.wYear*10000 + st.wMonth*100 + st.wDay;
}

static void DailyFile( rsPLAYINFO *lpPlayInfo , char *szFile )
{
	unsigned h = 0; char *p;
	for ( p=lpPlayInfo->szID; *p; p++ ) h = h*31 + (unsigned char)tolower(*p);
	CreateDirectory( "DataServer\\Daily" , NULL );
	wsprintf( szFile , "DataServer\\Daily\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Daily\\%02d\\%s.txt" , h%100 , lpPlayInfo->szID );
}

static void DailyLoad( rsPLAYINFO *lpPlayInfo , sDAILY *d )
{
	char szFile[128]; FILE *fp;
	ZeroMemory( d , sizeof(sDAILY) );
	DailyFile( lpPlayInfo , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		fscanf( fp , "%d %d %d %d %d %d %d %d %d %d %d %d" , &d->date , &d->kills[0] , &d->kills[1] , &d->kills[2] , &d->kills[3] ,
			&d->closed , &d->week , &d->weekDays , &d->weekGiven , &d->month , &d->monthDays , &d->monthGiven );
		fclose( fp );
	}
	int week, month, today = DailyToday( &week , &month );
	if ( d->date!=today ) {			// a new day
		d->date = today; d->closed = 0;
		for ( int i=0; i<DAILY_MISSIONS; i++ ) d->kills[i] = 0;
	}
	if ( d->week!=week ) { d->week = week; d->weekDays = 0; d->weekGiven = 0; }
	if ( d->month!=month ) { d->month = month; d->monthDays = 0; d->monthGiven = 0; }
}

static void DailySave( rsPLAYINFO *lpPlayInfo , sDAILY *d )
{
	char szFile[128]; FILE *fp;
	DailyFile( lpPlayInfo , szFile );
	fp = fopen( szFile , "w" );
	if ( !fp ) return;
	fprintf( fp , "%d %d %d %d %d %d %d %d %d %d %d %d\n" , d->date , d->kills[0] , d->kills[1] , d->kills[2] , d->kills[3] ,
		d->closed , d->week , d->weekDays , d->weekGiven , d->month , d->monthDays , d->monthGiven );
	fclose( fp );
}

static int DailyDone( sDAILY *d , const sDAILY_BAND *b )
{
	int n = 0;
	for ( int i=0; i<DAILY_MISSIONS; i++ ) if ( d->kills[i]>=b->goal[i] ) n++;
	return n;
}

// Rewards: server dir "Daily.txt", lines "dia CODE", "semana CODE", "mes CODE" and, for the lower ranges,
// "dia10", "dia30", "semana10", "semana30", "mes10" (CODE = item name as in
// GameServer\OpenItem, e.g. BI201); several lines per chest allowed. No file = no prize (message only).
static int DailyGiveChest( rsPLAYINFO *lpPlayInfo , const char *szKind , const char *szDocText )
{
	FILE *fp = fopen( "Daily.txt" , "r" );
	char line[160], kind[32], code[64]; int given = 0;
	if ( !fp ) return 0;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' ) continue;
		if ( sscanf( line , "%31s %63s" , kind , code )!=2 ) continue;
		if ( lstrcmpi( kind , szKind )!=0 ) continue;
		if ( rsAddPostBoxItem( lpPlayInfo , code , (char *)szDocText ) ) given++;
	}
	fclose( fp );
	return given;
}

static void DailyCheckChests( rsPLAYINFO *lpPlayInfo , sDAILY *d )
{
	char msg[160]; const sDAILY_BAND *b = BandOf( lpPlayInfo );
	if ( !d->closed && DailyDone( d , b )>=b->need ) {
		d->closed = 1; d->weekDays++; d->monthDays++;
		int n = DailyGiveChest( lpPlayInfo , b->day , "Bau do dia" );
		wsprintf( msg , "> Missoes diarias: dia fechado! %s" , n ? "Bau do dia no Distribuidor de Itens." : "(bau sem premio configurado)" );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	if ( !d->weekGiven && d->weekDays>=DAILY_WEEK_DAYS ) {
		d->weekGiven = 1;
		DailyGiveChest( lpPlayInfo , b->week , "Bau da semana" );
		SendQuickMessage2( lpPlayInfo , "> Missoes diarias: bau da semana no Distribuidor de Itens!" );
	}
	if ( !d->monthGiven && d->monthDays>=DAILY_MONTH_DAYS ) {
		d->monthGiven = 1;
		DailyGiveChest( lpPlayInfo , b->month , "Bau do mes" );
		Vip_AddFreeDays( lpPlayInfo , 3 , "bau do mes" );		// 3 free days of the Passe (capped, Vip.cpp)
		SendQuickMessage2( lpPlayInfo , "> Missoes diarias: bau do mes no Distribuidor de Itens!" );
	}
}

// Call when lpPlayInfo's character killed lpChar (OnSever.cpp, where the kill is credited).
void Daily_OnKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	sDAILY d; int boss, party, near_;
	if ( !lpPlayInfo || !lpChar || !lpPlayInfo->szID[0] ) return;
	if ( lpPlayInfo->smCharInfo.Level<DAILY_MIN_LEVEL ) return;
	if ( lpChar->lpMasterPlayInfo ) return;
	const sDAILY_BAND *b = BandOf( lpPlayInfo );
	DailyLoad( lpPlayInfo , &d );
	boss = Jornada_IsBoss( lpChar );
	party = ( lpPlayInfo->dwPartyInfo && lpPlayInfo->lpPartyMaster && lpPlayInfo->lpPartyMaster->PartyUserCount>1 );		// only the leader carries the count
	near_ = ( lpChar->smCharInfo.Level + 10 >= lpPlayInfo->smCharInfo.Level );
	if ( boss ) { if ( d.kills[1]<b->goal[1] ) d.kills[1]++; }
	else {
		if ( near_ && d.kills[0]<b->goal[0] ) d.kills[0]++;
		if ( party && d.kills[2]<b->goal[2] ) d.kills[2]++;
		if ( d.kills[3]<b->goal[3] ) d.kills[3]++;
	}
	DailyCheckChests( lpPlayInfo , &d );
	DailySave( lpPlayInfo , &d );
}

// /diarias_dados : the same, in one line for the game page's missions window (site daily.js);
// the web client hands lines starting with #PTDAILY| to the page instead of the chat (netplay.cpp).
// #PTDAILY|levelOk|need|closed|weekDays|weekNeed|monthDays|monthNeed|name;count;goal|...
static int Daily_DataCommand( rsPLAYINFO *lpPlayInfo )
{
	sDAILY d; char msg[256]; char part[80], name[64];
	const sDAILY_BAND *b = BandOf( lpPlayInfo );
	int ok = lpPlayInfo->smCharInfo.Level>=DAILY_MIN_LEVEL;
	if ( ok ) DailyLoad( lpPlayInfo , &d ); else memset( &d , 0 , sizeof(d) );
	wsprintf( msg , "#PTDAILY|%d|%d|%d|%d|%d|%d|%d" , ok , b->need , d.closed ? 1 : 0 , d.weekDays , DAILY_WEEK_DAYS , d.monthDays , DAILY_MONTH_DAYS );
	for ( int i=0; i<DAILY_MISSIONS; i++ ) {
		wsprintf( name , DailyName[i] , b->goal[i] );
		wsprintf( part , "|%s;%d;%d" , name , d.kills[i] , b->goal[i] );
		if ( lstrlen( msg )+lstrlen( part )<240 ) lstrcat( msg , part );
	}
	SendQuickMessage2( lpPlayInfo , msg );
	Jornada_SendData( lpPlayInfo );		// the Jornada window rides on the same request (Jornada.cpp)
	return TRUE;
}

// /diarias : progress. Returns TRUE when the message was this command.
int Daily_ChatCommand( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	sDAILY d; char msg[160];
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) return Daily_DataCommand( lpPlayInfo );
	if ( lstrcmpi( szChatCommand , "/diarias" )!=0 && lstrcmpi( szChatCommand , "/missoes" )!=0 ) return FALSE;
	if ( lpPlayInfo->smCharInfo.Level<DAILY_MIN_LEVEL ) {
		SendQuickMessage2( lpPlayInfo , "> Missoes diarias: a partir do nivel 10." );
		return TRUE;
	}
	const sDAILY_BAND *b = BandOf( lpPlayInfo );
	DailyLoad( lpPlayInfo , &d );
	wsprintf( msg , "> Missoes de hoje (feche %d de %d) %s" , b->need , DAILY_MISSIONS , d.closed ? "- DIA FECHADO" : "" );
	SendQuickMessage2( lpPlayInfo , msg );
	for ( int i=0; i<DAILY_MISSIONS; i++ ) {
		char name[64];
		wsprintf( name , DailyName[i] , b->goal[i] );
		wsprintf( msg , ">  %s: %d/%d" , name , d.kills[i] , b->goal[i] );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	wsprintf( msg , "> Semana: %d/%d dias fechados | Mes: %d/%d dias fechados" , d.weekDays , DAILY_WEEK_DAYS , d.monthDays , DAILY_MONTH_DAYS );
	SendQuickMessage2( lpPlayInfo , msg );
	return TRUE;
}
