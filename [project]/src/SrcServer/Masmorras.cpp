// Masmorras.cpp - the "Masmorras" window (site masmorras.js): dungeons without a gate, entered from the page.
// Config dist/server/Masmorras.txt (UTF-8, re-read every 5 minutes), fields separated by "|":
//   masmorra ID | FIELD | MINLEVEL | LEVELS | X | Z | NAME | BOSS | BOSS HOURS (game hours) | TEXT
// Page protocol (answer to "/masmorras_dados" and "/masmorra_entrar ID"):
//   #PTDAILY|D|S|level|gameHour                                        start of the list
//   #PTDAILY|D|I|id|minLevel|levels|bossHours|name|boss
//   #PTDAILY|D|T|id|text
//   #PTDAILY|D|E                                                       end of the list
//   #PTDAILY|D|M|text                                                  notice
//   #PTDAILY|D|G|id                                                    on the way (the page closes the window)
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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp

#define MS_MAX 16
struct sMS { int id, field, minLevel, x, z; char levels[16]; char name[48]; char boss[32]; char hours[48]; char text[200]; };
static sMS Ms[MS_MAX]; static int MsCount = 0;
static DWORD dwLoaded = 0; static int Loaded = 0;

static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static void CheckLoad()
{
	char line[600]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	MsCount = 0;
	fp = fopen( "Masmorras.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) && MsCount<MS_MAX ) {
		char *f[10]; int n = 0;
		if ( strncmp( line , "masmorra " , 9 ) ) continue;
		f[n++] = line+9;
		for ( char *p=line+9; *p && n<10; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
		if ( n<10 ) continue;
		for ( int i=0; i<n; i++ ) f[i] = Trim( f[i] );
		sMS *m = &Ms[MsCount++];
		m->id = atoi( f[0] ); m->field = atoi( f[1] ); m->minLevel = atoi( f[2] );
		lstrcpyn( m->levels , f[3] , sizeof(m->levels) );
		m->x = atoi( f[4] ); m->z = atoi( f[5] );
		lstrcpyn( m->name , f[6] , sizeof(m->name) ); lstrcpyn( m->boss , f[7] , sizeof(m->boss) );
		lstrcpyn( m->hours , f[8] , sizeof(m->hours) ); lstrcpyn( m->text , f[9] , sizeof(m->text) );
	}
	fclose( fp );
}

static void Notice( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|D|M|%s" , text );
	SendQuickMessage2( p , msg );
}

static void SendList( rsPLAYINFO *p )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|D|S|%d|%d" , p->smCharInfo.Level , (int)dwGameHour );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<MsCount; i++ ) {
		wsprintf( msg , "#PTDAILY|D|I|%d|%d|%s|%s|%s|%s" , Ms[i].id , Ms[i].minLevel , Ms[i].levels , Ms[i].hours , Ms[i].name , Ms[i].boss );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|T|%d|%s" , Ms[i].id , Ms[i].text );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , (char *)"#PTDAILY|D|E" );
}

static void Enter( rsPLAYINFO *p , int id )
{
	sMS *m = NULL; STG_AREA *lpArea = NULL; char t[160];
	for ( int i=0; i<MsCount; i++ ) if ( Ms[i].id==id ) m = &Ms[i];
	if ( !m ) { Notice( p , "Esta masmorra esta fechada." ); return; }
	if ( p->smCharInfo.Level<m->minLevel ) {
		wsprintf( t , "%s pede nivel %d." , m->name , m->minLevel );
		Notice( p , t );
		return;
	}
	if ( p->smCharInfo.Life[0]<=0 ) { Notice( p , "Levante-se antes de viajar." ); return; }
	if ( p->EventMode ) { Notice( p , "Termine a arena antes de viajar." ); return; }
	// Bless Castle and the arenas are left through their own ways only
	STG_AREA *lpNow = FindStageField( p->Position.x , p->Position.z );
	if ( lpNow && lpNow->lpField &&
		( lpNow->lpField->State==FIELD_STATE_CASTLE || rsIsSodField( lpNow->lpField->FieldCode ) ) ) {
		Notice( p , "Volte a uma cidade antes de viajar." );
		return;
	}
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==m->field ) { lpArea = &StageArea[i]; break; }
	if ( !lpArea ) { Notice( p , "Esta masmorra esta fechada." ); return; }

	smTRANS_COMMAND smTransCommand;
	ZeroMemory( &smTransCommand , sizeof(smTransCommand) );
	smTransCommand.code = smTRANSCODE_WARPFIELD;
	smTransCommand.size = sizeof( smTRANS_COMMAND );
	smTransCommand.WParam = m->field;
	smTransCommand.SParam = m->x*fONE;
	smTransCommand.LParam = m->z*fONE;
	wsprintf( t , "#PTDAILY|D|G|%d" , m->id );
	SendQuickMessage2( p , t );
	p->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );
	p->Position.x = smTransCommand.SParam;
	p->Position.z = smTransCommand.LParam;
}

int Masmorras_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->lpsmSock || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !strncmp( szChatCommand , "/masmorras_dados" , 16 ) ) { CheckLoad(); SendList( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/masmorra_entrar " , 17 ) ) { CheckLoad(); Enter( p , atoi( szChatCommand+17 ) ); return TRUE; }
	return FALSE;
}
