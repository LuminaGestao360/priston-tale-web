// Volta.cpp - who comes back after days away: the dragon's welcome and some days of extra EXP. See volta.md.
//
// By account, so that changing character is not coming back. DataServer\Volta\<hash>\<account>.txt:
//   "V last day|end of the bonus|days away|window seen"   "L character|last hunting ground"
// Volta.txt (re-read every 5 minutes): "ligada 1", "dias 7", "exp 50" (percent), "horas 72".
// Page (volta.js): #PTDAILY|VOL|S|days away;percent;seconds left;seen;last hunting ground     with /diarias_dados, only while it lasts
//                  /volta_vista                                                            the window was seen
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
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
#include "VoltaConta.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
void Novidades_MapName( int area , char *out , int size );		// Novidades.cpp

struct sVTSLOT { char id[64]; sVT v; char name[32], map[48]; int area; };
static sVTSLOT Vt[CONNECTMAX];

static const sVT_CFG *Config()
{
	static sVT_CFG c = { 1 , 7 , 50 , 72 }; static DWORD at = 0; static int loaded = 0; char line[100], k[20]; int n; FILE *fp;
	if ( loaded && GetTickCount()-at<300000 ) return &c;
	loaded = 1; at = GetTickCount();
	fp = fopen( "Volta.txt" , "r" );
	if ( !fp ) return &c;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "%19s %d" , k , &n )!=2 || n<0 ) continue;
		if ( !lstrcmpi( k , "ligada" ) ) c.on = n;
		else if ( !lstrcmpi( k , "dias" ) ) c.days = n<1 ? 1 : n;
		else if ( !lstrcmpi( k , "exp" ) ) c.exp = n>200 ? 200 : n;
		else if ( !lstrcmpi( k , "horas" ) ) c.hours = n>720 ? 720 : n;
	}
	fclose( fp );
	return &c;
}

static void AccountFile( const char *szID , char *szFile )
{
	unsigned h = 0; char id[160]; int n = 0;
	for ( const char *q=szID; *q && n<150; q++ ) {		// two different IDs never share a file
		unsigned char c = (unsigned char)tolower( (unsigned char)*q );
		h = h*31+c;
		if ( c<128 && isalnum( c ) ) id[n++] = (char)c;
		else { wsprintf( id+n , "_%02x" , (int)c ); n += 3; }
	}
	id[n] = 0;
	CreateDirectory( "DataServer\\Volta" , NULL );
	wsprintf( szFile , "DataServer\\Volta\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Volta\\%02d\\%s.txt" , h%100 , id );
}

static void Save( sVTSLOT *s )
{
	char szFile[200]; FILE *fp;
	AccountFile( s->id , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	fprintf( fp , "V %d|%.0f|%d|%d\n" , s->v.last , (double)s->v.until , s->v.away , s->v.seen );
	if ( s->name[0] ) fprintf( fp , "L %s|%s\n" , s->name , s->map );
	Guarda_Fechar( fp , szFile );
}

static sVTSLOT *Slot( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	return i>=0 && i<CONNECTMAX && p->szID[0] && !lstrcmpi( Vt[i].id , p->szID ) ? &Vt[i] : NULL;
}

// Novidades.cpp: a character came into the world. charLast: the last day he played, 0 never. The days he was away, or 0.
int Volta_Enter( rsPLAYINFO *p , int charLast , int today )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1; char szFile[200], line[200]; double until; FILE *fp;
	if ( i<0 || i>=CONNECTMAX || !p->szID[0] ) return 0;
	sVTSLOT *s = &Vt[i];
	ZeroMemory( s , sizeof(*s) );
	lstrcpyn( s->id , p->szID , sizeof(s->id) ); s->area = -1;
	AccountFile( s->id , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			if ( line[0]=='V' ) { if ( sscanf( line+1 , "%d|%lf|%d|%d" , &s->v.last , &until , &s->v.away , &s->v.seen )==4 ) s->v.until = (__int64)until; }
			else if ( line[0]=='L' ) sscanf( line+2 , "%31[^|]|%47[^\r\n]" , s->name , s->map );
		}
		fclose( fp );
	}
	int came = Volta_Came( &s->v , Config() , charLast , today , (__int64)time( NULL ) );
	Save( s );
	return came ? s->v.away : 0;
}

// Novidades.cpp: midnight went by with him in the game
void Volta_Day( rsPLAYINFO *p , int today )
{
	sVTSLOT *s = Slot( p );
	if ( s && s->v.last!=today ) { s->v.last = today; Save( s ); }
}

// Novidades.cpp, every 2 seconds: where he is. Only hunting grounds count, and it is written when he comes into another one,
// so that leaving from the town, or the server falling, loses nothing.
void Volta_Where( rsPLAYINFO *p , int area )
{
	sVTSLOT *s = Slot( p ); char map[48];
	if ( !s || s->area==area || area<0 || area>=FIELD_MAX ) return;
	s->area = area;
	if ( sField[area].State==FIELD_STATE_VILLAGE ) return;
	Novidades_MapName( area , map , sizeof(map) );
	if ( !map[0] || ( !lstrcmpi( s->map , map ) && !lstrcmpi( s->name , p->smCharInfo.szName ) ) ) return;
	lstrcpyn( s->name , p->smCharInfo.szName , sizeof(s->name) ); lstrcpyn( s->map , map , sizeof(s->map) );
	Save( s );
}

int Volta_ExpPercent( rsPLAYINFO *p )		// OnSever.cpp, beside Casamento_ExpPercent
{
	sVTSLOT *s = Slot( p ); const sVT_CFG *c = Config();
	return s && Volta_Left( &s->v , c , (__int64)time( NULL ) ) ? c->exp : 0;
}

int Volta_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	int data = lstrcmpi( szChatCommand , "/diarias_dados" )==0;
	if ( !data && lstrcmpi( szChatCommand , "/volta_vista" ) ) return FALSE;
	sVTSLOT *s = Slot( p );
	if ( !s ) return !data;
	if ( !data ) { if ( !s->v.seen ) { s->v.seen = 1; Save( s ); } return TRUE; }
	const sVT_CFG *c = Config(); char msg[220]; int left = Volta_Left( &s->v , c , (__int64)time( NULL ) );
	if ( left ) {
		// the map is his only if it was this character who hunted there
		wsprintf( msg , "#PTDAILY|VOL|S|%d;%d;%d;%d;%s" , s->v.away , c->exp , left , s->v.seen ,
			lstrcmpi( s->name , p->smCharInfo.szName ) ? "" : s->map );
		SendQuickMessage2( p , msg );
	}
	return FALSE;			// the others answer it too
}
