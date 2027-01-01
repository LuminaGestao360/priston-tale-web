// Novidades.cpp - one novelty at a time. Each letter of the dragon (Cartas.cpp) introduces one part of the game and opens
// its doors in the Menu; this file says when: the character's level is reached, ten minutes of play went by since the one
// before, and he is not fighting. Who levels fast loses nothing, it all comes in order. See novidades.md.
// It also writes down where each player stops, for tools/novidades/relatorio.py.
//
// Character file DataServer\Novidades\<hash>\<name>.txt:
//   "T seconds played|seconds when the last came|first day|last day|days played|level"   then "N id" for each that came, in order
// Log DataServer\Registro\YYYY-MM.csv: "time;login;character;class;level;minutes played;event;detail"
//   novo, voltou (days away, Volta.cpp), entrou (once a day), nivel, novidade (its letter), saiu (map>last letter)
// Page: #PTDAILY|NOV|S|doors open, by comma|level of the next door (0 none)     answers /diarias_dados and /novidades_dados
//       #PTDAILY|NOV|E|letter|its doors                                        it came now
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
#include "NovidadesFila.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Cartas_List( sNVITEM *it , const char **doors , int max );		// Cartas.cpp
void Cartas_Came( rsPLAYINFO *p );
int Aura_IsGm( rsPLAYINFO *p );										// Aura.cpp
int Volta_Enter( rsPLAYINFO *p , int charLast , int today );		// Volta.cpp
void Volta_Day( rsPLAYINFO *p , int today );
void Volta_Leave( int slot , const char *szLogin , const char *szName , const char *szMap );

#define NV_IDLE_MS		300000		// standing for so long is not playing
#define NV_SAVE_MS		120000

struct sNOV {
	char name[32], login[32]; int got[NV_MAX], n, secs, last, first, lastDay, days, level, cls, area, dirty, x, z;
	DWORD dwMoved, dwHit, dwSaved;
};
static sNOV Nov[CONNECTMAX];

// days since 1970 in Brasilia time (UTC-3)
static int Today() { return (int)( ( (__int64)time( NULL )-3*3600 )/86400 ); }

static void CharFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Novidades" , NULL );
	wsprintf( szFile , "DataServer\\Novidades\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Novidades\\%02d\\%s.txt" , h%100 , name );
}

static void Save( sNOV *w )
{
	char szFile[128], szTemp[140]; FILE *fp;
	w->dwSaved = GetTickCount();
	CharFile( w->name , szFile );
	wsprintf( szTemp , "%s.tmp" , szFile );
	fp = fopen( szTemp , "w" );
	if ( !fp ) return;
	fprintf( fp , "T %d|%d|%d|%d|%d|%d\n" , w->secs , w->last , w->first , w->lastDay , w->days , w->level );
	for ( int i=0; i<w->n; i++ ) fprintf( fp , "N %d\n" , w->got[i] );
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	if ( !ok ) { DeleteFile( szTemp ); return; }
	if ( Guarda_Trocar( szTemp , szFile ) ) w->dirty = 0;
}

// Guarda.cpp: the character was deleted
void Novidades_Forget( const char *szName )
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Nov[i].name , szName ) ) ZeroMemory( &Nov[i] , sizeof(Nov[i]) );
}

static void Log( sNOV *w , const char *event , const char *detail )
{
	char szFile[64]; FILE *fp; time_t t = time( NULL )-3*3600; struct tm *g = gmtime( &t );
	if ( !g ) return;
	CreateDirectory( "DataServer\\Registro" , NULL );
	wsprintf( szFile , "DataServer\\Registro\\%04d-%02d.csv" , g->tm_year+1900 , g->tm_mon+1 );
	fp = fopen( szFile , "a" );
	if ( !fp ) return;
	fprintf( fp , "%04d-%02d-%02d %02d:%02d;%s;%s;%d;%d;%d;%s;%s\n" , g->tm_year+1900 , g->tm_mon+1 , g->tm_mday , g->tm_hour , g->tm_min ,
		w->login , w->name , w->cls , w->level , w->secs/60 , event , detail );
	fclose( fp );
}

static void MapName( int area , char *out , int size )
{
	const char *b;
	out[0] = 0;
	if ( area<0 || area>=FIELD_MAX ) return;
	b = sField[area].szName;
	for ( const char *q=b; *q; q++ ) if ( *q=='\\' || *q=='/' ) b = q+1;
	lstrcpyn( out , b , size );
	for ( char *q=out; *q; q++ ) if ( *q=='.' || *q==';' || *q=='>' ) { *q = 0; break; }
}

static void Leave( sNOV *w )
{
	char d[80];
	if ( !w->name[0] ) return;
	MapName( w->area , d , 60 );
	Volta_Leave( (int)( w-Nov ) , w->login , w->name , d );
	wsprintf( d+lstrlen( d ) , ">%d" , w->n ? w->got[w->n-1] : 0 );
	Log( w , "saiu" , d );
	Save( w );
	w->name[0] = 0;
}

static int Slot( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	return i>=0 && i<CONNECTMAX && p->smCharInfo.szName[0] ? i : -1;
}

static sNOV *Get( rsPLAYINFO *p )
{
	int i = Slot( p ), today = Today(), id; char szFile[128], line[120]; FILE *fp;
	if ( i<0 ) return NULL;
	sNOV *w = &Nov[i];
	if ( !lstrcmpi( w->name , p->smCharInfo.szName ) ) return w;
	Leave( w );							// whoever was on this connection before
	for ( int k=0; k<CONNECTMAX; k++ )			// he himself, on the connection he had before
		if ( Nov[k].name[0] && !lstrcmpi( Nov[k].name , p->smCharInfo.szName ) ) Leave( &Nov[k] );
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	lstrcpyn( w->login , p->szID , sizeof(w->login) );
	w->level = p->smCharInfo.Level; w->cls = (int)p->smCharInfo.JOB_CODE; w->area = (int)p->Position.Area;
	w->last = -1; w->x = p->Position.x; w->z = p->Position.z;
	w->dwMoved = w->dwSaved = GetTickCount(); w->dwHit = w->dwMoved-60000;
	CharFile( w->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			if ( line[0]=='T' ) sscanf( line+1 , "%d|%d|%d|%d|%d" , &w->secs , &w->last , &w->first , &w->lastDay , &w->days );
			else if ( line[0]=='N' && w->n<NV_MAX && sscanf( line+1 , "%d" , &id )==1 && id>0 ) w->got[w->n++] = id;
		}
		fclose( fp );
	}
	else {
		// who was already playing when the queue came knows what is behind him
		sNVITEM it[NV_MAX]; const char *doors[NV_MAX];
		int count = Cartas_List( it , doors , NV_MAX );
		for ( int k=0; k<count; k++ ) if ( it[k].level<w->level ) w->got[w->n++] = it[k].id;
		w->first = today;
		Log( w , "novo" , w->level>1 ? "ja jogava" : "" );
	}
	int away = Volta_Enter( p , w->lastDay , today );
	if ( away ) { char d[20]; wsprintf( d , "%d" , away ); Log( w , "voltou" , d ); }
	if ( w->lastDay!=today ) { w->lastDay = today; w->days++; Log( w , "entrou" , "" ); }
	Save( w );
	return w;
}

// the letter with this number already came to him (Cartas.cpp)
int Novidades_Got( rsPLAYINFO *p , int id )
{
	sNOV *w = Get( p );
	return !w || Novidades_Has( w->got , w->n , id );
}

// the last that came among those the caller likes best: the place of each in the order they came, -1 it did not
int Novidades_Order( rsPLAYINFO *p , int id )
{
	sNOV *w = Get( p );
	for ( int i=0; w && i<w->n; i++ ) if ( w->got[i]==id ) return i;
	return -1;
}

// his blow on a monster (Forca.cpp): he is fighting
void Novidades_OnHit( rsPLAYINFO *p )
{
	int i = Slot( p );
	if ( i>=0 ) Nov[i].dwHit = GetTickCount();
}

static void SendDoors( rsPLAYINFO *p , sNOV *w )
{
	char msg[250]; sNVITEM it[NV_MAX]; const char *doors[NV_MAX]; int next = 0, gm = Aura_IsGm( p );
	int count = Cartas_List( it , doors , NV_MAX );
	if ( !count ) return;					// no letters: the page shows every door
	lstrcpy( msg , "#PTDAILY|NOV|S|" );
	int none = lstrlen( msg );
	for ( int i=0; i<count; i++ ) {
		if ( !doors[i][0] ) continue;
		if ( !gm && !Novidades_Has( w->got , w->n , it[i].id ) ) { if ( !next || it[i].level<next ) next = it[i].level; continue; }
		if ( lstrlen( msg )+lstrlen( doors[i] )>220 ) break;
		if ( lstrlen( msg )>none ) lstrcat( msg , "," );
		lstrcat( msg , doors[i] );
	}
	wsprintf( msg+lstrlen( msg ) , "|%d" , next );
	SendQuickMessage2( p , msg );
}

static void Come( rsPLAYINFO *p , sNOV *w , int id , const char *doors )
{
	char msg[120];
	if ( w->n>=NV_MAX ) return;
	w->got[w->n++] = id;
	w->last = w->secs;
	Save( w );
	wsprintf( msg , "%d" , id );
	Log( w , "novidade" , msg );
	wsprintf( msg , "#PTDAILY|NOV|E|%d|%s" , id , doors );
	SendQuickMessage2( p , msg );
	SendDoors( p , w );
	Cartas_Came( p );
}

void Novidades_Tick()		// WM_TIMER, OnSever.cpp
{
	static DWORD last = 0, rest = 0; DWORD now = GetTickCount(), dt = now-last;
	if ( dt<2000 ) return;
	last = now;
	if ( dt>10000 ) dt = 2000;				// the first time, or the server was held
	rest += dt;
	int secs = (int)( rest/1000 ); rest %= 1000;
	sNVITEM it[NV_MAX]; const char *doors[NV_MAX];
	int count = Cartas_List( it , doors , NV_MAX );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i]; sNOV *w = &Nov[i];
		if ( !p->lpsmSock || !p->TransInfoFlag || !p->smCharInfo.szName[0] ) { if ( w->name[0] ) Leave( w ); continue; }
		w = Get( p );
		if ( !w ) continue;
		if ( w->x!=p->Position.x || w->z!=p->Position.z ) { w->x = p->Position.x; w->z = p->Position.z; w->dwMoved = now; }
		w->area = (int)p->Position.Area; w->cls = (int)p->smCharInfo.JOB_CODE;
		if ( w->level!=(int)p->smCharInfo.Level ) { w->level = p->smCharInfo.Level; w->dirty = 1; Log( w , "nivel" , "" ); }
		if ( w->lastDay!=Today() ) { Volta_Day( p , Today() ); w->lastDay = Today(); w->days++; w->dirty = 1; Log( w , "entrou" , "" ); }
		if ( now-w->dwMoved<NV_IDLE_MS || now-w->dwHit<NV_IDLE_MS ) { w->secs += secs; w->dirty = 1; }
		int k = Novidades_Next( it , count , w->got , w->n , w->level );
		if ( k>=0 && Novidades_Time( w->secs , w->last , (int)( ( now-w->dwHit )/1000 ) , p->smCharInfo.Level ) ) Come( p , w , it[k].id , doors[k] );
		if ( w->dirty && now-w->dwSaved>NV_SAVE_MS ) Save( w );
	}
}

int Novidades_ChatCommand( rsPLAYINFO *p , char *s )
{
	int data = lstrcmpi( s , "/diarias_dados" )==0;
	if ( !data && lstrcmpi( s , "/novidades_dados" ) ) return FALSE;
	sNOV *w = Get( p );
	if ( w ) SendDoors( p , w );
	return !data;			// /diarias_dados: the others answer it too
}
