// Mare.cpp - "A Mare do Esquecimento": a daily event. For a while each evening (default 20:00, 30 minutes)
// the Mare rises over three maps, one for low, middle and high levels, picked by the day. Monsters killed
// there give extra EXP, drops and gold. The server announces it 10 minutes before, at the start and at the end.
// See mare.md. Server side only; no data files besides Mare.txt (beside server.exe, read again every 5 minutes).
//
// Mare.txt:   hora 20 0 30         start hour, minute, minutes it lasts
//             bonus 30 30 20       percent more EXP, drops, gold
//             mapa 1 fore-1,o_fore-1 | Jardim da Liberdade     tier 1/2/3, the map's file names, its name
// Page lines (fewer than 8 '|' fields; the answer to /diarias_dados):
//   #PTDAILY|M|S|state|minutes|exp|drop|gold      state 0 = not today's hour, 1 = rising soon (minutes to start), 2 = on (minutes left)
//   #PTDAILY|M|P|tier|field|name                  one of today's maps (field = the number the game uses, -1 unknown)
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

#define MARE_MAX_MAPS	24
#define MARE_TIERS		3

struct sMARE_MAP {
	int tier;
	char keys[96];		// "fore-1,o_fore-1"
	char name[48];
};
static struct {
	int hour, minute, length;
	int exp, drop, gold;
	sMARE_MAP maps[MARE_MAX_MAPS];
	int mapCount;
} Cfg;
static DWORD dwLoaded = 0;

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );

static int MareDay()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth, d = st.wDay;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + d;
}

static void MareLoad()
{
	FILE *fp; char line[240];
	if ( dwLoaded && (GetTickCount()-dwLoaded)<300000 ) return;
	dwLoaded = GetTickCount();
	ZeroMemory( &Cfg , sizeof(Cfg) );
	Cfg.hour = 20; Cfg.minute = 0; Cfg.length = 30; Cfg.exp = 30; Cfg.drop = 30; Cfg.gold = 20;
	fp = fopen( "Mare.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int a, b, c, t; char keys[96], name[48];
		for ( char *q=line; *q; q++ ) if ( *q=='\r' || *q=='\n' ) *q = 0;
		if ( line[0]=='/' || line[0]=='#' ) continue;
		if ( sscanf( line , "hora %d %d %d" , &a , &b , &c )==3 ) { Cfg.hour = a; Cfg.minute = b; Cfg.length = c; }
		else if ( sscanf( line , "bonus %d %d %d" , &a , &b , &c )==3 ) { Cfg.exp = a; Cfg.drop = b; Cfg.gold = c; }
		else if ( Cfg.mapCount<MARE_MAX_MAPS && sscanf( line , "mapa %d %95[^| ] |" , &t , keys )==2 && t>=1 && t<=MARE_TIERS ) {
			char *bar = strchr( line , '|' );
			sMARE_MAP *m = &Cfg.maps[Cfg.mapCount];
			name[0] = 0;
			if ( bar ) { bar++; while ( *bar==' ' ) bar++; lstrcpyn( name , bar , sizeof(name) ); }
			m->tier = t; lstrcpyn( m->keys , keys , sizeof(m->keys) ); lstrcpyn( m->name , name[0] ? name : keys , sizeof(m->name) );
			Cfg.mapCount++;
		}
	}
	fclose( fp );
	if ( Cfg.length<1 || Cfg.length>240 ) Cfg.length = 30;
}

// today's map of a tier (-1 = none)
static int TodayMap( int tier )
{
	int n = 0, day = MareDay();
	for ( int i=0; i<Cfg.mapCount; i++ ) if ( Cfg.maps[i].tier==tier ) n++;
	if ( !n ) return -1;
	int pick = day % n;
	for ( int i=0; i<Cfg.mapCount; i++ ) if ( Cfg.maps[i].tier==tier && !pick-- ) return i;
	return -1;
}

static int KeyMatches( const char *keys , const char *key )
{
	char buf[96]; char *p, *tok;
	lstrcpyn( buf , keys , sizeof(buf) );
	for ( tok=buf, p=buf; ; p++ ) {
		if ( *p==',' || !*p ) {
			char save = *p; *p = 0;
			if ( !lstrcmpi( tok , key ) ) return TRUE;
			if ( !save ) break;
			tok = p+1;
		}
	}
	return FALSE;
}

static void FieldKey( const char *szName , char *key , int size )
{
	const char *b = szName, *p; int n = 0;
	for ( p=szName; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<size-1 ) { key[n] = b[n]; n++; }
	key[n] = 0;
}

static int MapField( int idx )		// the field number of a map (first key that matches), -1 unknown
{
	char key[48];
	for ( int f=0; f<FIELD_MAX; f++ ) {
		if ( !sField[f].szName[0] ) continue;
		FieldKey( sField[f].szName , key , sizeof(key) );
		if ( KeyMatches( Cfg.maps[idx].keys , key ) ) return f;
	}
	return -1;
}

// state now: 0 nothing, 1 starts within 10 minutes, 2 on. minutes = to start / left.
static int MareState( int *minutes )
{
	SYSTEMTIME st; int now, start;
	GetLocalTime( &st );
	now = st.wHour*60 + st.wMinute;
	start = Cfg.hour*60 + Cfg.minute;
	*minutes = 0;
	if ( now>=start && now<start+Cfg.length ) { *minutes = start+Cfg.length-now; return 2; }
	if ( now<start && now>=start-10 ) { *minutes = start-now; return 1; }
	return 0;
}

// percent of extra EXP (kind 0), drop (1) or gold (2) for a kill of lpChar now
int Mare_Percent( smCHAR *lpChar , int kind )
{
	STG_AREA *lpArea; char key[48]; int minutes;
	if ( !lpChar || !lpChar->lpExt1 ) return 0;
	MareLoad();
	if ( !Cfg.mapCount || MareState( &minutes )!=2 ) return 0;
	lpArea = (STG_AREA *)lpChar->lpExt1;
	if ( !lpArea || !lpArea->lpField ) return 0;
	FieldKey( lpArea->lpField->szName , key , sizeof(key) );
	for ( int t=1; t<=MARE_TIERS; t++ ) {
		int i = TodayMap( t );
		if ( i>=0 && KeyMatches( Cfg.maps[i].keys , key ) ) return kind==0 ? Cfg.exp : kind==1 ? Cfg.drop : Cfg.gold;
	}
	return 0;
}

static void Announce( const char *what )
{
	char msg[240], names[160] = { 0 };
	for ( int t=1; t<=MARE_TIERS; t++ ) {
		int i = TodayMap( t );
		if ( i<0 ) continue;
		if ( names[0] ) lstrcat( names , ", " );
		lstrcat( names , Cfg.maps[i].name );
	}
	if ( !names[0] ) return;
	wsprintf( msg , what , names , Cfg.exp , Cfg.drop , Cfg.gold );
	rsSetNoticeMessage( msg );
}

// Once per timer tick (0.1 s), from OnSever.cpp beside FixedEvents_Tick.
void Mare_Tick()
{
	static DWORD dwLast = 0;
	static int lastMinute = -1;
	SYSTEMTIME st; int minute, start;
	if ( (dwPlayServTime-dwLast)<5000 ) return;
	dwLast = dwPlayServTime;
	MareLoad();
	if ( !Cfg.mapCount ) return;
	GetLocalTime( &st );
	minute = st.wHour*60 + st.wMinute;
	if ( minute==lastMinute ) return;
	lastMinute = minute;
	start = Cfg.hour*60 + Cfg.minute;
	if ( minute==start-10 ) Announce( "A Mare do Esquecimento sobe em 10 minutos! %s (EXP +%d%%, drops +%d%%, ouro +%d%%)." );
	else if ( minute==start ) Announce( "A Mare do Esquecimento subiu! Cace em: %s (EXP +%d%%, drops +%d%%, ouro +%d%%)." );
	else if ( minute==start+Cfg.length ) rsSetNoticeMessage( "A Mare do Esquecimento baixou. Ate amanha!" );
}

static void MareSendData( rsPLAYINFO *p )
{
	char msg[200]; int minutes, state;
	MareLoad();
	state = MareState( &minutes );
	wsprintf( msg , "#PTDAILY|M|S|%d|%d|%d|%d|%d" , Cfg.mapCount ? state : 0 , minutes , Cfg.exp , Cfg.drop , Cfg.gold );
	SendQuickMessage2( p , msg );
	if ( !Cfg.mapCount ) return;
	for ( int t=1; t<=MARE_TIERS; t++ ) {
		int i = TodayMap( t );
		if ( i<0 ) continue;
		wsprintf( msg , "#PTDAILY|M|P|%d|%d|%s" , t , MapField( i ) , Cfg.maps[i].name );
		SendQuickMessage2( p , msg );
	}
}

int Mare_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { MareSendData( p ); return FALSE; }
	return FALSE;
}
