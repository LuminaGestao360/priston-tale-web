// FixedEvents.cpp - weekly fixed EXP / drop events with a notice 10 minutes before. See fixedevents.md.
// Schedule (server clock), editable below:
//   Hora da EXP    mon-sat 20:00-21:00  EXP +50%
//   Domingao       sun     20:00-22:00  EXP +100%
//   Tarde do Drop  sat     15:00-17:00  Drop +50%
// *FIXED_EVENTS in server.ini turns it on.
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

int	rsSetNoticeMessage( char *szMessage );

struct sFIXED_EVENT {
	const char *name;
	int dayMask;		// bit 0 = sunday ... bit 6 = saturday
	int from, to;		// minutes since midnight
	int exp, drop;		// percent bonus
};

static const sFIXED_EVENT Events[] = {
	{ "Hora da EXP",   0x7E, 20*60, 21*60, 50, 0 },
	{ "Domingao da EXP", 0x01, 20*60, 22*60, 100, 0 },
	{ "Tarde do Drop", 0x40, 15*60, 17*60, 0, 50 },
};
#define EVENT_COUNT ((int)(sizeof(Events)/sizeof(Events[0])))

static int InEvent( const sFIXED_EVENT *e , const SYSTEMTIME *st , int minute )
{
	return ( e->dayMask & (1<<st->wDayOfWeek) ) && minute>=e->from && minute<e->to;
}

// Total bonus now (percent). Several events add up.
static int BonusNow( int forDrop )
{
	SYSTEMTIME st; int i, total = 0, minute;
	if ( !rsServerConfig.FixedEvents ) return 0;
	GetLocalTime( &st );
	minute = st.wHour*60 + st.wMinute;
	for ( i=0; i<EVENT_COUNT; i++ )
		if ( InEvent( &Events[i] , &st , minute ) ) total += forDrop ? Events[i].drop : Events[i].exp;
	return total;
}

int FixedEvents_ExpPercent() { return BonusNow( 0 ); }
int FixedEvents_DropPercent() { return BonusNow( 1 ); }

// Once per timer tick (0.1 s): announces each event 10 minutes before and when it starts.
void FixedEvents_Tick()
{
	static DWORD dwLast = 0;
	static int lastMinute = -1;
	SYSTEMTIME st; int i, minute; char msg[160];

	if ( !rsServerConfig.FixedEvents ) return;
	if ( (dwPlayServTime-dwLast)<5000 ) return;
	dwLast = dwPlayServTime;

	GetLocalTime( &st );
	minute = st.wHour*60 + st.wMinute;
	if ( minute==lastMinute ) return;
	lastMinute = minute;

	for ( i=0; i<EVENT_COUNT; i++ ) {
		const sFIXED_EVENT *e = &Events[i];
		const char *what = e->exp ? "EXP" : "Drop";
		int pct = e->exp ? e->exp : e->drop;
		if ( (e->dayMask & (1<<st.wDayOfWeek)) && minute==e->from-10 ) {
			wsprintf( msg , "%s comeca em 10 minutos! %s +%d%%." , e->name , what , pct );
			rsSetNoticeMessage( msg );
		}
		if ( InEvent( e , &st , minute ) && minute==e->from ) {
			wsprintf( msg , "%s comecou! %s +%d%%." , e->name , what , pct );
			rsSetNoticeMessage( msg );
		}
	}
}
