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
#include "Guarda.h"
#include "Contratos.h"

int Jornada_IsBoss( smCHAR *lpChar );		// Jornada.cpp: bosses by class or by the map's boss list

#define DAILY_MIN_LEVEL		10
#define DAILY_WEEK_DAYS		5			// closed days for the week chest
#define DAILY_MONTH_DAYS	20			// closed days for the month chest
#define DAILY_MISSIONS		4
#define DAILY_WEEK_SHIFT	1			// makes the week turn on Monday (see DailyToday)

// The kinds of mission. Two of them come every day; the other two of the day's four change (DailyPair).
enum { DK_NEAR , DK_BOSS , DK_PARTY , DK_ALL , DK_MAP , DK_TOUGH , DK_KINDS };

// One line per level range: from which level, how many missions close the day, the goal of each kind, and the chest
// names in Daily.txt. The day's counts stay when the character changes range; what a range asks is its own.
struct sDAILY_BAND { int level, need, goal[DK_KINDS]; const char *chest[3]; };
static const sDAILY_BAND DailyBand[] = {		//	near boss party all map tough
	{ 10 , 2 , {  40 , 1 , 20 ,  80 , 30 , 25 } , { "dia10" , "semana10" , "mes10" } },
	{ 30 , 3 , {  70 , 1 , 35 , 140 , 50 , 45 } , { "dia30" , "semana30" , "mes10" } },
	{ 60 , 3 , { 100 , 1 , 50 , 200 , 80 , 65 } , { "dia" , "semana" , "mes" } },
};

// The two missions that change, by day. Never boss and party together: who plays alone can always close the day.
#define DAILY_PAIRS		5
static const int DailyPair[DAILY_PAIRS][2] = {
	{ DK_MAP , DK_BOSS } , { DK_TOUGH , DK_PARTY } , { DK_MAP , DK_TOUGH } , { DK_BOSS , DK_TOUGH } , { DK_MAP , DK_PARTY },
};

static const char *DailyName[DK_KINDS] = {
	"Cacar %d monstros perto do seu nivel",
	"Derrotar %d chefe",
	"Cacar %d monstros em grupo",
	"Cacar %d monstros no total",
	"Cacar %d monstros em qualquer mapa",		// a day of map without a map for the level
	"Cacar %d monstros do seu nivel ou acima",
};

#define DAILY_TOUGH_CAP	140		// "of your level" stops growing here: the world has few monsters above it

// Daily.txt, read again every 5 minutes: the chests' items and the maps of the day.
#define DAILY_ITEMS		96
#define DAILY_MAPS		64
struct sDAILY_ITEM { char kind[16], code[16]; int amount; };		// amount: of LEMBRANCAS
struct sDAILY_MAP { int from, to; char key[2][32], name[2][40]; };		// one or two maps (one of each kingdom)
static sDAILY_ITEM Items[DAILY_ITEMS]; static int ItemCount = 0;
static sDAILY_MAP Maps[DAILY_MAPS]; static int MapCount = 0;
static DWORD dwLoaded = 0; static int Loaded = 0;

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
	int week, weekDays, weekGiven;		// week number (DailyToday), closed days, chest given
	int month, monthDays, monthGiven;	// yyyymm
	int hunted, levels;					// monsters that counted today and the sum of their levels (HuntedLevel)
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
void Oferenda_AddLemb( const char *szID , int add );		// Oferenda.cpp
int Vip_AddFreeDays( rsPLAYINFO *p , int days , const char *szWhy );		// Vip.cpp
void Jornada_SendData( rsPLAYINFO *lpPlayInfo );		// Jornada.cpp
extern void Plain( const char *in , char *out , int max );		// Masmorras.cpp: UTF-8 to the chat's plain letters

static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static void CheckLoad()
{
	char line[256]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	ItemCount = 0; MapCount = 0;
	fp = fopen( "Daily.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' ) continue;
		if ( !strncmp( line , "mapa " , 5 ) ) {		// mapa FROM-TO | file | name [| file | name]
			char *f[5]; int n = 0;
			if ( MapCount>=DAILY_MAPS ) continue;
			f[n++] = line+5;
			for ( char *p=line+5; *p && n<5; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
			sDAILY_MAP *m = &Maps[MapCount];
			ZeroMemory( m , sizeof(sDAILY_MAP) );
			if ( n<3 || sscanf( f[0] , "%d-%d" , &m->from , &m->to )!=2 ) continue;
			for ( int i=0; i<2 && 2+i*2<n; i++ ) {
				lstrcpyn( m->key[i] , Trim( f[1+i*2] ) , sizeof(m->key[i]) );
				lstrcpyn( m->name[i] , Trim( f[2+i*2] ) , sizeof(m->name[i]) );
			}
			MapCount++;
		}
		else if ( ItemCount<DAILY_ITEMS && ( Items[ItemCount].amount = 0 , sscanf( line , "%15s %15s %d" , Items[ItemCount].kind , Items[ItemCount].code , &Items[ItemCount].amount ) )>=2 ) ItemCount++;
	}
	fclose( fp );
}

static void FieldKey( const char *szName , char *key , int size )		// "forest\\fore-1.ase" -> "fore-1"
{
	const char *b = szName, *p; int n = 0;
	for ( p=szName; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<size-1 ) { key[n] = b[n]; n++; }
	key[n] = 0;
}

static int FieldOf( const char *key )		// the field number of a map, -1 unknown
{
	char k[48];
	for ( int f=0; f<FIELD_MAX; f++ ) {
		if ( !sField[f].szName[0] ) continue;
		FieldKey( sField[f].szName , k , sizeof(k) );
		if ( lstrcmpi( k , key )==0 ) return f;
	}
	return -1;
}

// yyyymmdd as a running day number (it only has to grow by one a day)
static int DayNumber( int date )
{
	int y = date/10000, m = date/100%100, d = date%100;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + d;
}

static int KindOf( int date , int slot )
{
	if ( slot==0 ) return DK_NEAR;
	if ( slot==3 ) return DK_ALL;
	return DailyPair[ DayNumber( date )%DAILY_PAIRS ][slot-1];
}

// the map of the day for a level; NULL = none for that level (then any map counts)
static sDAILY_MAP *MapOf( int date , int level )
{
	int day = DayNumber( date ), n = 0, turn = 0, i, k;
	CheckLoad();
	for ( i=0; i<MapCount; i++ ) if ( level>=Maps[i].from && level<=Maps[i].to ) n++;
	if ( !n ) return NULL;
	// counts only the days that have a map mission, so that every map gets its turn
	for ( i=0; i<DAILY_PAIRS; i++ ) if ( DailyPair[i][0]==DK_MAP ) { turn += day/DAILY_PAIRS; if ( i<day%DAILY_PAIRS ) turn++; }
	k = turn%n;
	for ( i=0; i<MapCount; i++ ) if ( level>=Maps[i].from && level<=Maps[i].to && k--==0 ) return &Maps[i];
	return NULL;
}

static void MissionName( rsPLAYINFO *p , int date , int slot , char *out )		// out: 128
{
	int kind = KindOf( date , slot ), goal = BandOf( p )->goal[kind];
	sDAILY_MAP *m = NULL;
	if ( kind==DK_MAP && (m = MapOf( date , p->smCharInfo.Level ))!=NULL ) {
		if ( m->key[1][0] ) wsprintf( out , "Cacar %d em %s ou %s" , goal , m->name[0] , m->name[1] );
		else wsprintf( out , "Cacar %d monstros em %s" , goal , m->name[0] );
	}
	// past the cap the mission is easier than "of your level": it says which level counts
	else if ( kind==DK_TOUGH && p->smCharInfo.Level>DAILY_TOUGH_CAP ) wsprintf( out , "Cacar %d monstros do nivel %d ou acima" , goal , DAILY_TOUGH_CAP );
	else wsprintf( out , DailyName[kind] , goal );
}

static int DailyToday( int *week, int *month )
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	int today = st.wYear*10000 + st.wMonth*100 + st.wDay;
	*week = ( DayNumber( today )+DAILY_WEEK_SHIFT )/7;		// turns on Monday, 0:00 of the server
	*month = st.wYear*100 + st.wMonth;
	return today;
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
		fscanf( fp , "%d %d %d %d %d %d %d %d %d %d %d %d %d %d" , &d->date , &d->kills[0] , &d->kills[1] , &d->kills[2] , &d->kills[3] ,
			&d->closed , &d->week , &d->weekDays , &d->weekGiven , &d->month , &d->monthDays , &d->monthGiven , &d->hunted , &d->levels );
		fclose( fp );
	}
	int week, month, today = DailyToday( &week , &month );
	if ( d->date!=today ) {			// a new day
		d->date = today; d->closed = 0; d->hunted = 0; d->levels = 0;
		for ( int i=0; i<DAILY_MISSIONS; i++ ) d->kills[i] = 0;
	}
	if ( d->week!=week ) { d->week = week; d->weekDays = 0; d->weekGiven = 0; }
	if ( d->month!=month ) { d->month = month; d->monthDays = 0; d->monthGiven = 0; }
}

static void DailySave( rsPLAYINFO *lpPlayInfo , sDAILY *d )
{
	char szFile[128]; FILE *fp;
	DailyFile( lpPlayInfo , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	fprintf( fp , "%d %d %d %d %d %d %d %d %d %d %d %d %d %d\n" , d->date , d->kills[0] , d->kills[1] , d->kills[2] , d->kills[3] ,
		d->closed , d->week , d->weekDays , d->weekGiven , d->month , d->monthDays , d->monthGiven , d->hunted , d->levels );
	Guarda_Fechar( fp , szFile );
}

// The highest level the day's EXP is worth: that of the monsters hunted, plus the 10 levels of "near your level".
// So a strong character who closes the day on weak monsters gets the EXP of their range, not of its own level.
static int HuntedLevel( sDAILY *d ) { return d->hunted ? d->levels/d->hunted+10 : 0; }

static int DailyDone( sDAILY *d , const sDAILY_BAND *b )
{
	int n = 0;
	for ( int i=0; i<DAILY_MISSIONS; i++ ) if ( d->kills[i]>=b->goal[KindOf( d->date , i )] ) n++;
	return n;
}

// Rewards: server dir "Daily.txt", lines "dia CODE", "semana CODE", "mes CODE" and, for the lower ranges,
// "dia10", "dia30", "semana10", "semana30", "mes10" (CODE = item name as in
// GameServer\OpenItem, e.g. BI201); several lines per chest allowed. No file = no prize (message only).
static int DailyGiveChest( rsPLAYINFO *lpPlayInfo , const char *szKind , const char *szDocText )
{
	int given = 0;
	CheckLoad();
	for ( int i=0; i<ItemCount; i++ ) {
		if ( lstrcmpi( Items[i].kind , szKind )!=0 ) continue;
		if ( !lstrcmpi( Items[i].code , "LEMBRANCAS" ) ) { Oferenda_AddLemb( lpPlayInfo->szID , Items[i].amount ); given++; }
		else if ( Premio_Dar( lpPlayInfo , Items[i].code , szDocText ) ) given++;
	}
	return given;
}

static void DailyCheckChests( rsPLAYINFO *lpPlayInfo , sDAILY *d )
{
	char msg[160]; const sDAILY_BAND *b = BandOf( lpPlayInfo );
	if ( !d->closed && DailyDone( d , b )>=b->need ) {
		d->closed = 1; d->weekDays++; d->monthDays++;
		int n = DailyGiveChest( lpPlayInfo , b->chest[0] , "Bau do dia" );
		wsprintf( msg , "> Missoes diarias: dia fechado! %s" , n ? "Bau do dia no Distribuidor de Itens." : "(bau sem premio configurado)" );
		SendQuickMessage2( lpPlayInfo , msg );
		Aventura_Prize( lpPlayInfo , AV_DAY , HuntedLevel( d ) , "missoes do dia" );
		Cartas_On( lpPlayInfo , "missoes" , 0 );
	}
	if ( !d->weekGiven && d->weekDays>=DAILY_WEEK_DAYS ) {
		d->weekGiven = 1;
		DailyGiveChest( lpPlayInfo , b->chest[1] , "Bau da semana" );
		SendQuickMessage2( lpPlayInfo , "> Missoes diarias: bau da semana no Distribuidor de Itens!" );
	}
	if ( !d->monthGiven && d->monthDays>=DAILY_MONTH_DAYS ) {
		d->monthGiven = 1;
		DailyGiveChest( lpPlayInfo , b->chest[2] , "Bau do mes" );
		Vip_AddFreeDays( lpPlayInfo , 3 , "bau do mes" );		// 3 free days of the Passe (capped, Vip.cpp)
		SendQuickMessage2( lpPlayInfo , "> Missoes diarias: bau do mes no Distribuidor de Itens!" );
	}
}

// does this kill count for a mission of this kind?
static int Counts( rsPLAYINFO *p , smCHAR *lpChar , int kind , int date )
{
	int boss = Jornada_IsBoss( lpChar ), level = p->smCharInfo.Level;
	if ( kind==DK_BOSS ) return boss;
	if ( kind==DK_MAP ) {
		sDAILY_MAP *m = MapOf( date , level ); STG_AREA *lpArea = (STG_AREA *)lpChar->lpExt1; char key[48];
		if ( !m ) return TRUE;
		if ( !lpArea || !lpArea->lpField ) return FALSE;
		FieldKey( lpArea->lpField->szName , key , sizeof(key) );
		return lstrcmpi( key , m->key[0] )==0 || ( m->key[1][0] && lstrcmpi( key , m->key[1] )==0 );
	}
	if ( kind==DK_TOUGH ) return lpChar->smCharInfo.Level >= ( level<DAILY_TOUGH_CAP ? level : DAILY_TOUGH_CAP );
	if ( boss ) return FALSE;
	if ( kind==DK_NEAR ) return lpChar->smCharInfo.Level + 10 >= level;
	if ( kind==DK_PARTY ) return p->dwPartyInfo && p->lpPartyMaster && p->lpPartyMaster->PartyUserCount>1;		// only the leader carries the count
	return TRUE;
}

// Call when lpPlayInfo's character killed lpChar (OnSever.cpp, where the kill is credited).
void Daily_OnKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	sDAILY d; char name[128], plain[128], msg[200];
	if ( !lpPlayInfo || !lpChar || !lpPlayInfo->szID[0] ) return;
	if ( lpPlayInfo->smCharInfo.Level<DAILY_MIN_LEVEL ) return;
	if ( lpChar->lpMasterPlayInfo ) return;
	const sDAILY_BAND *b = BandOf( lpPlayInfo ); int used = 0;
	DailyLoad( lpPlayInfo , &d );
	for ( int i=0; i<DAILY_MISSIONS; i++ ) {
		int kind = KindOf( d.date , i );
		if ( d.kills[i]>=b->goal[kind] || !Counts( lpPlayInfo , lpChar , kind , d.date ) ) continue;
		if ( !used++ ) { d.hunted++; d.levels += lpChar->smCharInfo.Level; }
		if ( ++d.kills[i]<b->goal[kind] || d.closed ) continue;
		MissionName( lpPlayInfo , d.date , i , name );
		Plain( name , plain , sizeof(plain) );
		wsprintf( msg , "> Missao feita: %s (%d de %d para o bau do dia)" , plain , DailyDone( &d , b ) , b->need );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	DailyCheckChests( lpPlayInfo , &d );
	DailySave( lpPlayInfo , &d );
}

// the items of a chest as "CODE:qty,CODE:qty"
static void ChestText( const char *szKind , char *out , int max )
{
	char part[32];
	out[0] = 0;
	for ( int i=0; i<ItemCount; i++ ) {
		int qty = 0, before = 0;
		if ( lstrcmpi( Items[i].kind , szKind )!=0 ) continue;
		for ( int k=0; k<ItemCount; k++ )
			if ( lstrcmpi( Items[k].kind , szKind )==0 && lstrcmpi( Items[k].code , Items[i].code )==0 ) { qty++; if ( k<i ) before = 1; }
		if ( before ) continue;
		if ( !lstrcmpi( Items[i].code , "LEMBRANCAS" ) ) qty = Items[i].amount;
		wsprintf( part , "%s%s:%d" , out[0] ? "," : "" , Items[i].code , qty );
		if ( lstrlen( out )+lstrlen( part )<max ) lstrcat( out , part );
	}
}

// /diarias_dados : the same, in lines for the game page's missions window (site daily.js);
// the web client hands lines starting with #PTDAILY| to the page instead of the chat (netplay.cpp).
// #PTDAILY|DIA|P|day chest|week chest|month chest		each CODE:qty,CODE:qty (ChestText)
// #PTDAILY|DIA|M|mission 0-3|field;name[|field;name]	where to do it: the map of the day, a good map for the level, or the next bosses
// #PTDAILY|levelOk|need|closed|weekDays|weekNeed|monthDays|monthNeed|name;count;goal|...	always the last of these
static int Daily_DataCommand( rsPLAYINFO *lpPlayInfo )
{
	sDAILY d; char msg[256]; char part[160], name[128], chest[3][72];
	const sDAILY_BAND *b = BandOf( lpPlayInfo );
	int ok = lpPlayInfo->smCharInfo.Level>=DAILY_MIN_LEVEL, i;
	if ( ok ) DailyLoad( lpPlayInfo , &d ); else memset( &d , 0 , sizeof(d) );
	CheckLoad();
	for ( i=0; i<3; i++ ) ChestText( b->chest[i] , chest[i] , sizeof(chest[i]) );
	wsprintf( msg , "#PTDAILY|DIA|P|%s|%s|%s" , chest[0] , chest[1] , chest[2] );
	SendQuickMessage2( lpPlayInfo , msg );
	for ( i=0; ok && i<DAILY_MISSIONS; i++ ) {
		int kind = KindOf( d.date , i ), lv = lpPlayInfo->smCharInfo.Level;
		sDAILY_MAP *m = kind==DK_MAP ? MapOf( d.date , lv ) : NULL;
		if ( !m ) {			// the others happen anywhere: a good map for this character, or where the next boss comes
			int field = -1, minutes = 0, had = -1; char map[90] = "";
			msg[0] = 0;
			if ( kind==DK_BOSS )
				for ( int n=0; n<2; n++ ) {
					char where[70] = "";
					field = Chefes_Next( lpPlayInfo , lv-30 , lv , had , &minutes , where , sizeof(where) );
					if ( field<0 && !n ) field = Chefes_Next( lpPlayInfo , 1 , lv+15 , -1 , &minutes , where , sizeof(where) );
					if ( field<0 ) break;
					had = field;
					if ( !n ) wsprintf( msg , "#PTDAILY|DIA|M|%d" , i );
					if ( minutes ) wsprintf( part , "|%d;%s, chefe em %d min" , field , where , minutes );
					else wsprintf( part , u8"|%d;%s, o chefe está lá" , field , where );
					lstrcat( msg , part );
				}
			else if ( kind!=DK_ALL ) {
				field = Missoes_Best( lpPlayInfo , kind==DK_TOUGH ? ( lv<DAILY_TOUGH_CAP ? lv : DAILY_TOUGH_CAP ) : lv-10 , 255 );
				Chefes_MapName( field , map , sizeof(map) );
				if ( field>=0 && map[0] ) wsprintf( msg , "#PTDAILY|DIA|M|%d|%d;%s" , i , field , map );
			}
			if ( msg[0] ) SendQuickMessage2( lpPlayInfo , msg );
			continue;
		}
		wsprintf( msg , "#PTDAILY|DIA|M|%d|%d;%s" , i , FieldOf( m->key[0] ) , m->name[0] );
		if ( m->key[1][0] ) { wsprintf( part , "|%d;%s" , FieldOf( m->key[1] ) , m->name[1] ); lstrcat( msg , part ); }
		SendQuickMessage2( lpPlayInfo , msg );
	}
	wsprintf( msg , "#PTDAILY|%d|%d|%d|%d|%d|%d|%d" , ok , b->need , d.closed ? 1 : 0 , d.weekDays , DAILY_WEEK_DAYS , d.monthDays , DAILY_MONTH_DAYS );
	for ( i=0; ok && i<DAILY_MISSIONS; i++ ) {
		MissionName( lpPlayInfo , d.date , i , name );
		wsprintf( part , "|%s;%d;%d" , name , d.kills[i] , b->goal[KindOf( d.date , i )] );
		if ( lstrlen( msg )+lstrlen( part )<255 ) lstrcat( msg , part );
	}
	SendQuickMessage2( lpPlayInfo , msg );
	Jornada_SendData( lpPlayInfo );		// the Jornada window rides on the same request (Jornada.cpp)
	return TRUE;
}

// /diarias : progress. Returns TRUE when the message was this command.
int Daily_ChatCommand( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	sDAILY d; char msg[200];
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
		char name[128], plain[128];
		MissionName( lpPlayInfo , d.date , i , name );
		Plain( name , plain , sizeof(plain) );
		wsprintf( msg , ">  %s: %d/%d" , plain , d.kills[i] , b->goal[KindOf( d.date , i )] );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	wsprintf( msg , "> Semana: %d/%d dias fechados | Mes: %d/%d dias fechados" , d.weekDays , DAILY_WEEK_DAYS , d.monthDays , DAILY_MONTH_DAYS );
	SendQuickMessage2( lpPlayInfo , msg );
	return TRUE;
}
