// FixedEvents.cpp - weekly fixed EXP / drop events with a notice 10 minutes before. See fixedevents.md.
// Schedule (Brasilia time, whatever the clock of the machine), editable below:
//   Hora da EXP    every day 12:00-13:00 and 20:00-21:00  EXP +50%: always on
//   Tarde do Drop  sat       15:00-17:00                  Drop +50%: only with *FIXED_EVENTS in server.ini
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

int	rsSetNoticeMessage( char *szMessage );
int	SendSaveClientData( rsPLAYINFO *lpPlayInfo );
int	rsSendServerNoticeToUser( rsPLAYINFO *lpPlayInfo );

// The update script (tools/asas/atualizar.sh) warns who is playing before it stops the server: it writes one line to
// DataServer\aviso.txt, which becomes a notice for everyone online and asks their games to save.
static void UpdateNoticeTick()
{
	static DWORD dwLast = 0;
	char line[200]; int cnt; size_t len;

	if ( (dwPlayServTime-dwLast)<1000 ) return;
	dwLast = dwPlayServTime;

	FILE *fp = fopen( "DataServer\\aviso.txt" , "rb" );
	if ( !fp ) return;
	len = fread( line , 1 , sizeof(line)-1 , fp );
	fclose( fp );
	if ( remove( "DataServer\\aviso.txt" ) ) return;		// still there: it would repeat every second
	line[len] = 0;
	line[strcspn( line , "\r\n" )] = 0;
	if ( !line[0] || !rsPlayInfo ) return;

	rsSetNoticeMessage( line );
	for ( cnt=0; cnt<CONNECTMAX; cnt++ )
		if ( rsPlayInfo[cnt].lpsmSock && rsPlayInfo[cnt].szName[0] ) {
			rsSendServerNoticeToUser( &rsPlayInfo[cnt] );		// now: their games only ask for notices every 7 s or so
			SendSaveClientData( &rsPlayInfo[cnt] );
		}
}

struct sFIXED_EVENT {
	const char *name;
	int dayMask;		// bit 0 = sunday ... bit 6 = saturday
	int from, to;		// minutes since midnight
	int exp, drop;		// percent bonus
};

static const sFIXED_EVENT Events[] = {
	{ "Hora da EXP",   0x7F, 12*60, 13*60, 50, 0 },
	{ "Hora da EXP",   0x7F, 20*60, 21*60, 50, 0 },
	{ "Tarde do Drop", 0x40, 15*60, 17*60, 0, 50 },
};
#define EVENT_COUNT ((int)(sizeof(Events)/sizeof(Events[0])))

// Minutes since midnight and the day of the week (0 = sunday) in Brasilia, UTC-3
static int Clock( int *day )
{
	__int64 t = (__int64)time( NULL )-10800;
	*day = (int)( ( t/86400+4 )%7 );		// 1970-01-01 was a thursday
	return (int)( t%86400/60 );
}

static int Listed( const sFIXED_EVENT *e , int day )
{
	return ( e->exp || rsServerConfig.FixedEvents ) && ( e->dayMask & (1<<day) );
}

static int InEvent( const sFIXED_EVENT *e , int day , int minute )
{
	return Listed( e , day ) && minute>=e->from && minute<e->to;
}

// Total bonus now (percent). Several events add up.
static int BonusNow( int forDrop )
{
	int i, total = 0, day, minute = Clock( &day );
	for ( i=0; i<EVENT_COUNT; i++ )
		if ( InEvent( &Events[i] , day , minute ) ) total += forDrop ? Events[i].drop : Events[i].exp;
	return total;
}

int FixedEvents_ExpPercent() { return BonusNow( 0 ); }
int FixedEvents_DropPercent() { return BonusNow( 1 ); }

// Once per timer tick (0.1 s): announces each event 10 minutes before and when it starts.
void FixedEvents_Tick()
{
	static DWORD dwLast = 0;
	static int lastMinute = -1;
	static const char *volatile szMark = "EVENTO-UP-2"; (void)szMark;		// tools/testes/atualizar.sh looks for it in server.exe
	int i, day, minute; char msg[160];

	UpdateNoticeTick();
	if ( (dwPlayServTime-dwLast)<5000 ) return;
	dwLast = dwPlayServTime;

	minute = Clock( &day );
	if ( minute==lastMinute ) return;
	lastMinute = minute;

	for ( i=0; i<EVENT_COUNT; i++ ) {
		const sFIXED_EVENT *e = &Events[i];
		const char *what = e->exp ? "EXP" : "Drop";
		int pct = e->exp ? e->exp : e->drop;
		if ( Listed( e , day ) && minute==e->from-10 ) {
			wsprintf( msg , "%s comeca em 10 minutos! %s +%d%%." , e->name , what , pct );
			rsSetNoticeMessage( msg );
		}
		if ( InEvent( e , day , minute ) && minute==e->from ) {
			wsprintf( msg , "%s comecou! %s +%d%%." , e->name , what , pct );
			rsSetNoticeMessage( msg );
		}
	}
}
