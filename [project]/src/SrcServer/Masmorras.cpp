// Masmorras.cpp - the "Masmorras" window (site masmorras.js): dungeons without a gate, entered from the page; the
// Desafio (a timed run, alone or in a party) and the Mural das Masmorras (boards of the day and all-time records). See masmorras.md.
// Config dist/server/Masmorras.txt (UTF-8, re-read every 5 minutes), fields separated by "|":
//   masmorra ID | FIELD | MINLEVEL | LEVELS | X | Z | NAME | BOSS | BOSS HOURS (game hours) | TEXT
//   desafio ID | KILLS (a party needs twice as many) | FAST TIME IN MINUTES (under it: +50% points) | BOSS (*Name of its .inf)
//   faixa ID | BAND 1 to 4 | HIGHEST LEVEL (0 none) | POINTS     without it: band 4, no highest level, ID*10 points
//   drops ID | TEXT
//   memoria ID | TEXT            shown once the character has finished the Desafio there
//   premio 30 20 10              Lembrancas of the day's first three in points of each band (solo and party)
//   bonus 10 7 5                 and their extra EXP in percent, during the whole next day
//   titulo ID | TEXT             title of yesterday's fastest there (no accents: the game draws it)
// Files in DataServer\Masmorras: dia-<n>.txt (the day's entries; the day turns at midnight in Brasilia), recordes.txt, <hash>\<name>.txt per character.
// Page protocol ("/masmorras_dados", "/masmorra_entrar ID", "/masmorra_desafio ID", "/masmorra_desistir", "/masmorra_mural ID MODE"):
//   #PTDAILY|D|S|level|gameHour                                        start of the list
//   #PTDAILY|D|I|id|minLevel|levels|bossHours|name|boss
//   #PTDAILY|D|T|id|text      D|L|id|drops      D|H|id|memory
//   #PTDAILY|D|J|id|band|highest level
//   #PTDAILY|D|P|id|times finished|kills|fast minutes
//   #PTDAILY|D|E|boss prizes left today|party size                     end of the list
//   #PTDAILY|D|M|text                                                  notice
//   #PTDAILY|D|G|id                                                    on the way (the page closes the window)
//   #PTDAILY|D|C|state|id|mode|kills|goal|elapsed ms|points|record     state 0 over, 1 waiting for the first kill, 2 killing, 3 boss, 4 finished
//   #PTDAILY|D|V|id|name                                               a party member opened a Desafio
//   #PTDAILY|D|Z|exp1|exp2|exp3|lemb1|lemb2|lemb3                      what the day's first three get
//   #PTDAILY|D|X|mode|position|class|name                              yesterday's first three of band 4 (they carry the bonus today)
//   #PTDAILY|D|U|band|mode|position|class|name                         the same, bands 1 to 3
//   #PTDAILY|D|Y|exp|title                                             the bonus this character has today
//   Mural (id 0 = points of all dungeons of band 4, 101 to 103 = of bands 1 to 3; mode 0 solo, 1 party):
//   #PTDAILY|D|B|id|mode|minutes to the end of the day                 start
//   #PTDAILY|D|R|column|position|value|class|name                      column 0 = most times (or points), 1 = best time in ms
//   #PTDAILY|D|O|value|class|date|name                                 all-time record
//   #PTDAILY|D|F                                                       end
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
#include "Chama.h"
#include "Guarda.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp
extern rsPLAYINFO *FindUserFromName( char *szName );	// OnSever.cpp
extern smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );	// OnSever.cpp
int rsSetNoticeMessage( char *szMessage );
void Oferenda_AddLemb( const char *szID , int add );	// Oferenda.cpp
int Aura_IsGm( rsPLAYINFO *p );		// Aura.cpp
int Pvp_IsField( int field );		// Pvp.cpp
void Ordem_OnDungeon( rsPLAYINFO *p , int level , int right );	// Ordem.cpp
void Divino_OnDungeon( rsPLAYINFO *p , int low , int right );	// Divino.cpp

#define MS_MAX 16
struct sMS { int id, field, minLevel, x, z; char levels[16]; char name[48]; char boss[32]; char hours[48]; char text[200];
	int goal, fast; char runBoss[32]; char drops[200]; char memory[210]; char title[48];
	int band, maxLevel, points; };		// over maxLevel: training only (no board, no prizes)
#define BANDS 4
static sMS Ms[MS_MAX]; static int MsCount = 0;
static int Prize[3], Bonus[3];
static DWORD dwLoaded = 0; static int Loaded = 0;

static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static sMS *Find( int id )
{
	for ( int i=0; i<MsCount; i++ ) if ( Ms[i].id==id ) return &Ms[i];
	return NULL;
}

static void CheckLoad()
{
	char line[600]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	fp = fopen( "Masmorras.txt" , "r" );
	if ( !fp ) return;
	MsCount = 0; ZeroMemory( Ms , sizeof(Ms) ); ZeroMemory( Prize , sizeof(Prize) ); ZeroMemory( Bonus , sizeof(Bonus) );
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *f[10]; int n = 0;
		if ( !strncmp( line , "premio " , 7 ) ) { sscanf( line+7 , "%d %d %d" , &Prize[0] , &Prize[1] , &Prize[2] ); continue; }
		if ( !strncmp( line , "bonus " , 6 ) ) { sscanf( line+6 , "%d %d %d" , &Bonus[0] , &Bonus[1] , &Bonus[2] ); continue; }
		char *body = strchr( line , ' ' );
		if ( !body || !strchr( line , '|' ) || line[0]=='/' ) continue;
		*body++ = 0;
		f[n++] = body;
		for ( char *p=body; *p && n<10; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
		for ( int i=0; i<n; i++ ) f[i] = Trim( f[i] );
		sMS *m;
		if ( !lstrcmp( line , "masmorra" ) ) {
			if ( n<10 || MsCount>=MS_MAX ) continue;
			m = &Ms[MsCount++];
			m->id = atoi( f[0] ); m->band = BANDS; m->points = m->id*10; m->field = atoi( f[1] ); m->minLevel = atoi( f[2] );
			lstrcpyn( m->levels , f[3] , sizeof(m->levels) );
			m->x = atoi( f[4] ); m->z = atoi( f[5] );
			lstrcpyn( m->name , f[6] , sizeof(m->name) ); lstrcpyn( m->boss , f[7] , sizeof(m->boss) );
			lstrcpyn( m->hours , f[8] , sizeof(m->hours) ); lstrcpyn( m->text , f[9] , sizeof(m->text) );
			continue;
		}
		m = Find( atoi( f[0] ) );
		if ( !m || n<2 ) continue;
		if ( !lstrcmp( line , "desafio" ) && n>=4 ) { m->goal = atoi( f[1] ); m->fast = atoi( f[2] ); lstrcpyn( m->runBoss , f[3] , sizeof(m->runBoss) ); }
		if ( !lstrcmp( line , "faixa" ) && n>=4 ) {
			m->band = atoi( f[1] ); m->maxLevel = atoi( f[2] ); m->points = atoi( f[3] );
			if ( m->band<1 || m->band>BANDS ) m->band = BANDS;
		}
		if ( !lstrcmp( line , "drops" ) ) lstrcpyn( m->drops , f[1] , sizeof(m->drops) );
		if ( !lstrcmp( line , "titulo" ) ) lstrcpyn( m->title , f[1] , sizeof(m->title) );
		if ( !lstrcmp( line , "memoria" ) ) lstrcpyn( m->memory , f[1] , sizeof(m->memory) );
	}
	fclose( fp );
}

// ---- the day's entries and the records ----
#define KIND_CHAR 0			// one character (times finished, best time)
#define KIND_TEAM 1			// one party, by its members' names (best time)
#define EN_MAX 4000
#define ROWS 8
struct sEN { int d, mode, kind, runs, best, cls; char name[128]; };		// d 0 and 101 to 103 (BandKey): runs = points of the day
static sEN En[EN_MAX]; static int EnCount = 0; static int Today = -1;
static sEN Rec[MS_MAX*2]; static char RecDate[MS_MAX*2][12]; static int RecCount = 0;
static char Last[BANDS+1][2][3][32]; static int LastCls[BANDS+1][2][3];		// yesterday's first three in points: today's champions
static char Fastest[MS_MAX+1][2][128];					// yesterday's best time in each dungeon (a party: all its names)

static int BandKey( int band ) { return band==BANDS ? 0 : 100+band; }
static int Seconds() { return (int)( time( NULL )-10800 ); }		// Brasilia
static int Day() { return Seconds()/86400; }

static int LoadDay( int day , sEN *out , int max )
{
	char file[80], line[260]; int n = 0;
	wsprintf( file , "DataServer\\Masmorras\\dia-%d.txt" , day );
	FILE *fp = fopen( file , "r" );
	if ( !fp ) return 0;
	while ( n<max && fgets( line , sizeof(line) , fp ) ) {
		sEN *e = &out[n]; int used = 0;
		if ( sscanf( line , "%d %d %d %d %d %d%n" , &e->d , &e->mode , &e->kind , &e->runs , &e->best , &e->cls , &used )<6 ) continue;
		lstrcpyn( e->name , Trim( line+used ) , sizeof(e->name) );
		if ( e->name[0] ) n++;
	}
	fclose( fp );
	return n;
}

static void SaveDay()
{
	char file[80];
	wsprintf( file , "DataServer\\Masmorras\\dia-%d.txt" , Today );
	FILE *fp = Guarda_Abrir( file );
	if ( !fp ) return;
	for ( int i=0; i<EnCount; i++ )
		fprintf( fp , "%d %d %d %d %d %d\t%s\n" , En[i].d , En[i].mode , En[i].kind , En[i].runs , En[i].best , En[i].cls , En[i].name );
	Guarda_Fechar( fp , file );
}

// column 0: most runs (points when d is 0), column 1: best time; returns the rows found
static int Top( int d , int mode , int col , int *out , int max )
{
	int n = 0;
	for ( int i=0; i<EnCount; i++ ) {
		if ( En[i].d!=d || En[i].mode!=mode ) continue;
		if ( En[i].kind!=( ( col==1 && mode==1 ) ? KIND_TEAM : KIND_CHAR ) ) continue;
		if ( col==1 && !En[i].best ) continue;
		int k = n;
		while ( k>0 && ( col==0 ? En[i].runs>En[out[k-1]].runs : En[i].best<En[out[k-1]].best ) ) k--;
		if ( k>=max ) continue;
		if ( n<max ) n++;
		for ( int m=n-1; m>k; m-- ) out[m] = out[m-1];
		out[k] = i;
	}
	return n;
}

static void CheckDay()
{
	int day = Day(), turned = Today>=0;
	if ( day==Today ) return;
	CreateDirectory( "DataServer\\Masmorras" , NULL );
	ZeroMemory( Last , sizeof(Last) ); ZeroMemory( Fastest , sizeof(Fastest) );
	EnCount = LoadDay( day-1 , En , EN_MAX );
	for ( int mode=0; mode<2; mode++ ) {
		int row[3];
		for ( int b=1; b<=BANDS; b++ ) {
			int n = Top( BandKey( b ) , mode , 0 , row , 3 );
			for ( int i=0; i<n; i++ ) { lstrcpyn( Last[b][mode][i] , En[row[i]].name , 32 ); LastCls[b][mode][i] = En[row[i]].cls; }
		}
		for ( int d=1; d<=MS_MAX; d++ ) if ( Top( d , mode , 1 , row , 1 ) ) lstrcpyn( Fastest[d][mode] , En[row[0]].name , sizeof(Fastest[d][mode]) );
	}
	EnCount = LoadDay( day , En , EN_MAX );
	Today = day;
	if ( turned ) {
		static const char *band[BANDS+1] = { "" , "20-59" , "60-99" , "100-139" , "140-200" };
		char t[200] = "Campeoes das Masmorras: "; int any = 0;
		for ( int b=1; b<=BANDS; b++ ) {
			char one[96]; const char *a = Last[b][0][0], *c = Last[b][1][0];
			if ( !a[0] && !c[0] ) continue;
			wsprintf( one , "%s%s%s%s (%s)" , any++ ? ", " : "" , a , a[0] && c[0] && lstrcmpi( a , c ) ? " e " : "" , a[0] && !lstrcmpi( a , c ) ? "" : c , band[b] );
			if ( lstrlen( t )+lstrlen( one )<180 ) lstrcat( t , one );
		}
		if ( any ) rsSetNoticeMessage( t );
	}
	if ( !RecCount ) {
		char line[260]; FILE *fp = fopen( "DataServer\\Masmorras\\recordes.txt" , "r" );
		if ( fp ) {
			while ( RecCount<MS_MAX*2 && fgets( line , sizeof(line) , fp ) ) {
				sEN *e = &Rec[RecCount]; int used = 0;
				if ( sscanf( line , "%d %d %d %d %11s%n" , &e->d , &e->mode , &e->best , &e->cls , RecDate[RecCount] , &used )<5 ) continue;
				lstrcpyn( e->name , Trim( line+used ) , sizeof(e->name) );
				RecCount++;
			}
			fclose( fp );
		}
	}
}

static sEN *Entry( int d , int mode , int kind , const char *name )
{
	for ( int i=0; i<EnCount; i++ )
		if ( En[i].d==d && En[i].mode==mode && En[i].kind==kind && !lstrcmpi( En[i].name , name ) ) return &En[i];
	if ( EnCount>=EN_MAX ) return NULL;
	sEN *e = &En[EnCount++];
	ZeroMemory( e , sizeof(sEN) );
	e->d = d; e->mode = mode; e->kind = kind;
	lstrcpyn( e->name , name , sizeof(e->name) );
	return e;
}

static int NewRecord( int d , int mode , int ms , int cls , const char *name )
{
	sEN *e = NULL; int i;
	for ( i=0; i<RecCount; i++ ) if ( Rec[i].d==d && Rec[i].mode==mode ) { e = &Rec[i]; break; }
	if ( e && e->best<=ms ) return FALSE;
	if ( !e ) { if ( RecCount>=MS_MAX*2 ) return FALSE; i = RecCount++; e = &Rec[i]; }
	SYSTEMTIME st; GetLocalTime( &st );
	e->d = d; e->mode = mode; e->best = ms; e->cls = cls;
	lstrcpyn( e->name , name , sizeof(e->name) );
	wsprintf( RecDate[i] , "%04d-%02d-%02d" , st.wYear , st.wMonth , st.wDay );
	FILE *fp = Guarda_Abrir( "DataServer\\Masmorras\\recordes.txt" );
	if ( fp ) {
		for ( i=0; i<RecCount; i++ ) fprintf( fp , "%d %d %d %d %s\t%s\n" , Rec[i].d , Rec[i].mode , Rec[i].best , Rec[i].cls , RecDate[i] , Rec[i].name );
		Guarda_Fechar( fp , "DataServer\\Masmorras\\recordes.txt" );
	}
	return TRUE;
}

// ---- the character: boss prizes used today, last day paid, times finished ----
#define BOSS_PRIZES 3			// Desafios a day whose boss drops items (and that give Lembrancas)
#define RUN_LEMB 10
struct sMC { int day, used, paid; int done[MS_MAX+1]; };

static void CharFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Masmorras" , NULL );
	wsprintf( szFile , "DataServer\\Masmorras\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Masmorras\\%02d\\%s.txt" , h%100 , name );
}

static void CharLoad( const char *name , sMC *c )
{
	char file[128]; FILE *fp;
	ZeroMemory( c , sizeof(sMC) );
	CharFile( name , file );
	fp = fopen( file , "r" );
	if ( fp ) {
		int id, n;
		fscanf( fp , "%d %d %d" , &c->day , &c->used , &c->paid );
		while ( fscanf( fp , "%d %d" , &id , &n )==2 ) if ( id>0 && id<=MS_MAX ) c->done[id] = n;
		fclose( fp );
	}
	if ( c->day!=Day() ) { c->day = Day(); c->used = 0; }
}

static void CharSave( const char *name , sMC *c )
{
	char file[128]; FILE *fp;
	CharFile( name , file );
	fp = Guarda_Abrir( file );
	if ( !fp ) return;
	fprintf( fp , "%d %d %d\n" , c->day , c->used , c->paid );
	for ( int i=1; i<=MS_MAX; i++ ) if ( c->done[i] ) fprintf( fp , "%d %d\n" , i , c->done[i] );
	Guarda_Fechar( fp , file );
}

// Lembrancas belong to the account, so their limits do too (else a new character would earn them again)
static void AccountName( rsPLAYINFO *p , char *out ) { out[0] = '@'; lstrcpyn( out+1 , p->szID , 32 ); }

// The page reads UTF-8. A text with accents needs u8"": the server is compiled with the Korean charset (.949), which turns them into "?".
static void Notice( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|D|M|%s" , text );
	SendQuickMessage2( p , msg );
}

static int PartySize( rsPLAYINFO *p );

// yesterday's place in points (0 to 2, the best of every band, solo and party), or -1
static int ChampionPlace( rsPLAYINFO *p )
{
	for ( int i=0; i<3; i++ ) for ( int b=1; b<=BANDS; b++ ) for ( int mode=0; mode<2; mode++ )
		if ( Last[b][mode][i][0] && !lstrcmpi( Last[b][mode][i] , p->smCharInfo.szName ) ) return i;
	return -1;
}

int Masmorras_Place( rsPLAYINFO *p )		// Aura.cpp: yesterday's place 0 to 2, -1 none
{
	if ( !p || !p->smCharInfo.szName[0] ) return -1;
	CheckLoad(); CheckDay();
	return ChampionPlace( p );
}

int Masmorras_ExpPercent( rsPLAYINFO *p )		// OnSever.cpp, beside Torneio_ExpPercent
{
	if ( !p || !p->smCharInfo.szName[0] ) return 0;
	CheckLoad(); CheckDay();
	int i = ChampionPlace( p );
	return i<0 ? 0 : Bonus[i];
}

// the title of yesterday's fastest, from the deepest dungeon (Titulo.cpp)
void Masmorras_Title( rsPLAYINFO *p , char *out , int size )
{
	out[0] = 0;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	CheckLoad(); CheckDay();
	int deep = -1;
	for ( int i=0; i<MsCount; i++ ) for ( int mode=0; mode<2; mode++ ) {
		sMS *m = &Ms[i]; char names[128];
		if ( !m->title[0] || m->id<1 || m->id>MS_MAX || m->minLevel<=deep ) continue;
		lstrcpyn( names , Fastest[m->id][mode] , sizeof(names) );
		for ( char *q=strtok( names , "," ); q; q=strtok( NULL , "," ) )
			if ( !lstrcmpi( Trim( q ) , p->smCharInfo.szName ) ) { lstrcpyn( out , m->title , size ); deep = m->minLevel; break; }
	}
}

static void PayDay( rsPLAYINFO *p , sMC *c )
{
	char t[200], id[40]; int sum = 0; sMC acc;
	if ( c->paid>=Today-1 ) return;
	for ( int b=1; b<=BANDS; b++ ) for ( int mode=0; mode<2; mode++ )
		for ( int i=0; i<3; i++ ) if ( Last[b][mode][i][0] && !lstrcmpi( Last[b][mode][i] , p->smCharInfo.szName ) ) sum += Prize[i];
	c->paid = Today-1;
	CharSave( p->smCharInfo.szName , c );
	if ( !sum ) return;
	AccountName( p , id ); CharLoad( id , &acc );
	if ( acc.paid>=Today-1 ) return;
	acc.paid = Today-1; CharSave( id , &acc );
	Oferenda_AddLemb( p->szID , sum );
	wsprintf( t , u8"Você foi campeão das Masmorras ontem: +%d Lembranças e +%d%% de EXP até a meia-noite." , sum , Masmorras_ExpPercent( p ) );
	Notice( p , t );
	wsprintf( t , "> Masmorras: voce foi campeao ontem! +%d Lembrancas." , sum );		// the window may be closed
	SendQuickMessage2( p , t );
}

// The champion is paid as soon as he is seen, not only if he opens the window that day
static void PayNow( rsPLAYINFO *p )
{
	sMC c;
	if ( !p->lpsmSock || !p->TransInfoFlag || !p->szID[0] || ChampionPlace( p )<0 ) return;
	CharLoad( p->smCharInfo.szName , &c );
	PayDay( p , &c );
}

static void SendList( rsPLAYINFO *p )
{
	char msg[260]; sMC c;
	CheckDay();
	CharLoad( p->smCharInfo.szName , &c );
	wsprintf( msg , "#PTDAILY|D|S|%d|%d" , p->smCharInfo.Level , (int)dwGameHour );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<MsCount; i++ ) {
		sMS *m = &Ms[i];
		int done = m->id<=MS_MAX ? c.done[m->id] : 0;
		wsprintf( msg , "#PTDAILY|D|I|%d|%d|%s|%s|%s|%s" , m->id , m->minLevel , m->levels , m->hours , m->name , m->boss );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|T|%d|%s" , m->id , m->text );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|J|%d|%d|%d" , m->id , m->band , m->maxLevel );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|P|%d|%d|%d|%d" , m->id , done , m->goal , m->fast );
		SendQuickMessage2( p , msg );
		if ( m->drops[0] ) { wsprintf( msg , "#PTDAILY|D|L|%d|%s" , m->id , m->drops ); SendQuickMessage2( p , msg ); }
		if ( done && m->memory[0] ) { wsprintf( msg , "#PTDAILY|D|H|%d|%s" , m->id , m->memory ); SendQuickMessage2( p , msg ); }
	}
	wsprintf( msg , "#PTDAILY|D|Z|%d|%d|%d|%d|%d|%d" , Bonus[0] , Bonus[1] , Bonus[2] , Prize[0] , Prize[1] , Prize[2] );
	SendQuickMessage2( p , msg );
	for ( int b=1; b<=BANDS; b++ ) for ( int mode=0; mode<2; mode++ ) for ( int i=0; i<3; i++ ) if ( Last[b][mode][i][0] ) {
		if ( b==BANDS ) wsprintf( msg , "#PTDAILY|D|X|%d|%d|%d|%s" , mode , i+1 , LastCls[b][mode][i] , Last[b][mode][i] );
		else wsprintf( msg , "#PTDAILY|D|U|%d|%d|%d|%d|%s" , b , mode , i+1 , LastCls[b][mode][i] , Last[b][mode][i] );
		SendQuickMessage2( p , msg );
	}
	char title[48];
	Masmorras_Title( p , title , sizeof(title) );
	wsprintf( msg , "#PTDAILY|D|Y|%d|%s" , Masmorras_ExpPercent( p ) , title );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|D|E|%d|%d" , BOSS_PRIZES-c.used , PartySize( p ) );
	SendQuickMessage2( p , msg );
	PayDay( p , &c );
}

static void SendMural( rsPLAYINFO *p , int d , int mode )
{
	char msg[260]; int row[ROWS];
	if ( mode!=1 ) mode = 0;
	CheckDay();
	int left = ( Today+1 )*1440 - Seconds()/60;
	wsprintf( msg , "#PTDAILY|D|B|%d|%d|%d" , d , mode , left );
	SendQuickMessage2( p , msg );
	for ( int col=0; col<( d>0 && d<=MS_MAX ? 2 : 1 ); col++ ) {
		int n = Top( d , mode , col , row , ROWS );
		for ( int i=0; i<n; i++ ) {
			sEN *e = &En[row[i]];
			wsprintf( msg , "#PTDAILY|D|R|%d|%d|%d|%d|%s" , col , i+1 , col ? e->best : e->runs , e->cls , e->name );
			SendQuickMessage2( p , msg );
		}
	}
	for ( int i=0; i<RecCount; i++ ) if ( Rec[i].d==d && Rec[i].mode==mode ) {
		wsprintf( msg , "#PTDAILY|D|O|%d|%d|%s|%s" , Rec[i].best , Rec[i].cls , RecDate[i] , Rec[i].name );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , (char *)"#PTDAILY|D|F" );
}

// takes the character in; FALSE when it can't go
static int Enter( rsPLAYINFO *p , int id )
{
	sMS *m = Find( id ); STG_AREA *lpArea = NULL; char t[160];
	if ( !m ) { Notice( p , u8"Esta masmorra está fechada." ); return FALSE; }
	if ( p->smCharInfo.Level<m->minLevel ) {
		wsprintf( t , u8"%s pede nível %d." , m->name , m->minLevel );
		Notice( p , t );
		return FALSE;
	}
	if ( p->smCharInfo.Life[0]<=0 ) { Notice( p , "Levante-se antes de viajar." ); return FALSE; }
	if ( p->EventMode ) { Notice( p , "Termine a arena antes de viajar." ); return FALSE; }
	if ( Pvp_IsField( (int)p->Position.Area ) ) { Notice( p , u8"Saia primeiro do mapa de PVP em que você está." ); return FALSE; }
	// Bless Castle and the arenas are left through their own ways only
	STG_AREA *lpNow = FindStageField( p->Position.x , p->Position.z );
	if ( lpNow && lpNow->lpField &&
		( lpNow->lpField->State==FIELD_STATE_CASTLE || rsIsSodField( lpNow->lpField->FieldCode ) ) ) {
		Notice( p , "Volte a uma cidade antes de viajar." );
		return FALSE;
	}
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==m->field ) { lpArea = &StageArea[i]; break; }
	if ( !lpArea ) { Notice( p , u8"Esta masmorra está fechada." ); return FALSE; }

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
	return TRUE;
}

// ---- the Desafio ----
// only the party's leader carries the count (PartySever.cpp)
static int PartySize( rsPLAYINFO *p )
{
	return p->dwPartyInfo && p->lpPartyMaster ? p->lpPartyMaster->PartyUserCount : 1;
}

#define RUN_MAX 64
#define RUN_LIMIT 3600000			// an hour
#define RUN_AWAY 180000				// nobody of the group inside for this long: it is over
struct sRUN {
	int on, id, mode, phase;		// phase 1 waiting for the first kill, 2 killing, 3 boss
	int kills, goal, n, prize;
	int over;						// somebody came above the dungeon's highest level: training only
	DWORD start, opened, seen, sent;
	smCHAR *boss; DWORD bossSerial;
	char name[PARTY_PLAYER_MAX][32];
};
static sRUN Runs[RUN_MAX];

static sRUN *RunOf( const char *name )
{
	for ( int i=0; i<RUN_MAX; i++ ) if ( Runs[i].on )
		for ( int k=0; k<Runs[i].n; k++ ) if ( !lstrcmpi( Runs[i].name[k] , name ) ) return &Runs[i];
	return NULL;
}

int Masmorras_Running( rsPLAYINFO *p ) { return RunOf( p->smCharInfo.szName )!=NULL; }		// OrdemProva.cpp

static int Inside( rsPLAYINFO *p , int id )
{
	sMS *m = Find( id );
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z );
	return m && a && a->lpField && a->lpField->FieldCode==m->field;
}

static void RunState( sRUN *r , int state , int points , int record , int ms )
{
	char msg[200];
	r->sent = GetTickCount();
	if ( !ms && r->start ) ms = (int)( r->sent-r->start );
	wsprintf( msg , "#PTDAILY|D|C|%d|%d|%d|%d|%d|%d|%d|%d" , state , r->id , r->mode , r->kills , r->goal , ms , points , record );
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( q ) SendQuickMessage2( q , msg );
	}
}

static void RunOver( sRUN *r , const char *why )
{
	RunState( r , 0 , 0 , 0 , 0 );
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( q ) Notice( q , why );
	}
	if ( r->boss && r->boss->Flag && r->boss->dwObjectSerial==r->bossSerial ) r->boss->smMonsterInfo.FallItemCount = 0;
	r->on = 0;
}

// a name with accents (UTF-8) for the game's own chat, which can't show them
void Plain( const char *in , char *out , int max )
{
	int n = 0;
	static const char *base = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";
	for ( const unsigned char *c=(const unsigned char *)in; *c && n<max-1; c++ )
		if ( *c==0xC3 && c[1]>=0x80 ) { out[n++] = base[c[1]-0x80]; c++; } else out[n++] = (char)*c;
	out[n] = 0;
}

// the level counts on the way in, so growing during the Desafio does not spoil it
static void Overlevel( sRUN *r , sMS *m , rsPLAYINFO *p )
{
	char t[200];
	if ( r->over || !m->maxLevel || p->smCharInfo.Level<=m->maxLevel ) return;
	r->over = 1;
	wsprintf( t , u8"%s passou do nível %d: este desafio vale como treino, sem prêmios nem Mural." , p->smCharInfo.szName , m->maxLevel );
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( q ) Notice( q , t );
	}
}

static void Challenge( rsPLAYINFO *p , int id )
{
	sMS *m = Find( id ); sRUN *r; sMC c;
	int team = PartySize( p )>1;
	if ( !m || m->goal<1 || !m->runBoss[0] ) { Notice( p , u8"Esta masmorra ainda não tem desafio." ); return; }
	r = RunOf( p->smCharInfo.szName );
	if ( r && r->id==id ) { if ( !Inside( p , id ) ) Enter( p , id ); RunState( r , r->phase , 0 , 0 , 0 ); return; }
	if ( r ) { Notice( p , "Termine ou desista do desafio atual antes de abrir outro." ); return; }
	if ( team ) for ( int i=0; i<RUN_MAX; i++ ) if ( Runs[i].on && Runs[i].id==id && Runs[i].mode==1 ) {
		// the party's Desafio is already open: go in with them
		int same = 0;
		for ( int k=0; k<Runs[i].n; k++ ) {
			rsPLAYINFO *q = FindUserFromName( Runs[i].name[k] );
			if ( q && PartySize( q )>1 && q->lpPartyMaster==p->lpPartyMaster ) same = 1;
		}
		if ( !same ) continue;
		if ( Runs[i].phase!=1 ) { Notice( p , u8"O desafio do seu grupo já começou. Entre no próximo." ); return; }
		if ( Runs[i].n>=PARTY_PLAYER_MAX || !Enter( p , id ) ) return;
		lstrcpyn( Runs[i].name[Runs[i].n++] , p->smCharInfo.szName , 32 );
		Overlevel( &Runs[i] , m , p );
		RunState( &Runs[i] , 1 , 0 , 0 , 0 );
		return;
	}
	for ( r=Runs; r<Runs+RUN_MAX; r++ ) if ( !r->on ) break;
	if ( r==Runs+RUN_MAX ) { Notice( p , u8"Há desafios demais agora. Tente em alguns minutos." ); return; }
	if ( !Enter( p , id ) ) return;
	CharLoad( p->smCharInfo.szName , &c );
	ZeroMemory( r , sizeof(sRUN) );
	r->on = 1; r->id = id; r->mode = team; r->phase = 1;
	r->goal = m->goal*( team ? 2 : 1 ); r->prize = c.used<BOSS_PRIZES;
	r->opened = r->seen = GetTickCount();
	lstrcpyn( r->name[r->n++] , p->smCharInfo.szName , 32 );
	Overlevel( r , m , p );
	RunState( r , 1 , 0 , 0 , 0 );
	if ( team ) for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *q = &rsPlayInfo[i]; char msg[120];
		if ( q==p || !q->lpsmSock || !q->smCharInfo.szName[0] || PartySize( q )<2 || q->lpPartyMaster!=p->lpPartyMaster ) continue;
		wsprintf( msg , "#PTDAILY|D|V|%d|%s" , id , p->smCharInfo.szName );
		SendQuickMessage2( q , msg );
	}
}

static void CallBoss( sRUN *r , rsPLAYINFO *p )
{
	sMS *m = Find( r->id );
	if ( !m ) return;
	r->boss = OpenMonsterFromName( m->runBoss , p->Position.x , p->Position.y , p->Position.z , NULL );
	r->bossSerial = r->boss ? r->boss->dwObjectSerial : 0;
	if ( r->boss && ( !r->prize || r->over ) ) r->boss->smMonsterInfo.FallItemCount = 0;		// past the day's prizes, or training
}

static void Finish( sRUN *r )
{
	sMS *m = Find( r->id ); char team[128] = "", t[260], plain[64], plainTeam[128]; sEN *e;
	int ms = (int)( GetTickCount()-r->start ), cls = 0, record = FALSE;
	if ( !m ) { r->on = 0; return; }
	CheckDay();
	for ( int k=0; k<r->n; k++ ) if ( Aura_IsGm( FindUserFromName( r->name[k] ) ) ) r->over = 1;		// a GM in the group: training only
	int points = r->over ? 0 : m->points;
	if ( m->fast && ms<=m->fast*60000 ) points += points/2;
	for ( int k=0; k<r->n; k++ ) {			// always in the same order, so a party is one line whoever opened it
		int best = -1;
		for ( int i=0; i<r->n; i++ ) {
			if ( k && lstrcmpi( r->name[i] , r->name[k-1] )<=0 ) continue;
			if ( best<0 || lstrcmpi( r->name[i] , r->name[best] )<0 ) best = i;
		}
		if ( best<0 ) break;
		if ( best!=k ) { char x[32]; lstrcpy( x , r->name[k] ); lstrcpy( r->name[k] , r->name[best] ); lstrcpy( r->name[best] , x ); }
		if ( lstrlen( team )+lstrlen( r->name[k] )+3<(int)sizeof(team) ) { if ( team[0] ) lstrcat( team , ", " ); lstrcat( team , r->name[k] ); }
	}
	int low = 10000, there = 0;					// the lowest level of who is there at the end, and how many
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *p = FindUserFromName( r->name[k] );
		if ( !p || !Inside( p , r->id ) ) continue;
		there++;
		if ( p->smCharInfo.Level<low ) low = p->smCharInfo.Level;
	}
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *p = FindUserFromName( r->name[k] ); sMC c, acc; char id[40];
		if ( !p || !Inside( p , r->id ) ) continue;			// only who is there at the end
		cls = p->smCharInfo.JOB_CODE;
		e = r->over ? NULL : Entry( r->id , r->mode , KIND_CHAR , r->name[k] );
		if ( e ) { e->runs++; e->cls = cls; if ( !e->best || ms<e->best ) e->best = ms; }
		e = r->over ? NULL : Entry( BandKey( m->band ) , r->mode , KIND_CHAR , r->name[k] );
		if ( e ) { e->runs += points; e->cls = cls; }
		CharLoad( r->name[k] , &c );
		if ( m->id>0 && m->id<=MS_MAX ) c.done[m->id]++;
		if ( !r->over && c.used<BOSS_PRIZES ) {
			c.used++;
			AccountName( p , id ); CharLoad( id , &acc );
			if ( acc.used<BOSS_PRIZES ) {
				acc.used++; CharSave( id , &acc ); Oferenda_AddLemb( p->szID , RUN_LEMB );
				Aventura_Prize( p , AV_DUNGEON , m->maxLevel , "Desafio da masmorra" );
			}
		}
		CharSave( r->name[k] , &c );
		if ( !r->over ) Cartas_On( p , "masmorra" , m->id );
		Chama_OnDungeon( p , low , there , !r->over );
		Ordem_OnDungeon( p , low , !r->over );			// a training counts when it helps someone of a lower level
		Divino_OnDungeon( p , low , !r->over );
	}
	if ( r->mode==1 && !r->over ) {
		cls = 0;
		e = Entry( r->id , 1 , KIND_TEAM , team );
		if ( e ) { e->runs++; if ( !e->best || ms<e->best ) e->best = ms; }
	}
	SaveDay();
	if ( !r->over ) record = NewRecord( r->id , r->mode , ms , cls , team );
	RunState( r , 4 , points , record , ms );
	if ( record ) {
		Plain( m->name , plain , sizeof(plain) ); Plain( team , plainTeam , sizeof(plainTeam) );
		wsprintf( t , "Novo recorde em %s (%s): %s em %d:%02d!" , plain , r->mode ? "Equipe" : "Solo" , plainTeam , ms/60000 , ms/1000%60 );
		t[180] = 0;
		rsSetNoticeMessage( t );
	}
	r->on = 0;
}

// Is this the boss of someone's Desafio? Ask before Masmorras_OnKill, which ends the run (TrajesDrop.cpp).
int Masmorras_FieldLevel( int field )		// Casamento.cpp: the level a dungeon on this map asks for, 0 no dungeon
{
	int level = 0;
	CheckLoad();
	for ( int i=0; i<MsCount; i++ ) if ( Ms[i].field==field && Ms[i].minLevel>level ) level = Ms[i].minLevel;
	return level;
}

int Masmorras_IsBoss( smCHAR *lpChar )
{
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ )
		if ( r->on && r->boss==lpChar && r->bossSerial==lpChar->dwObjectSerial ) return TRUE;
	return FALSE;
}

// The boss of a Desafio feels only who is in it (rsKS_CanHit, Svr_Damge.cpp, and the pets, Cacadas.cpp). Else a friend
// outside brings it down, the items fall, the Desafio goes on and the boss comes again with more, without end.
int Masmorras_CanHit( rsPLAYINFO *p , smCHAR *lpChar )
{
	static DWORD told[CONNECTMAX]; int i = p ? (int)( p-rsPlayInfo ) : -1; DWORD now = GetTickCount();
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ ) {
		if ( !r->on || !r->boss || r->boss!=lpChar || r->bossSerial!=lpChar->dwObjectSerial ) continue;
		if ( p && RunOf( p->smCharInfo.szName )==r ) return TRUE;
		if ( i>=0 && i<CONNECTMAX && ( !told[i] || now-told[i]>10000 ) ) {
			told[i] = now|1;
			SendQuickMessage2( p , (char *)"> Este chefe e do desafio de outro jogador. O seu golpe nao o fere." );
		}
		return FALSE;
	}
	return TRUE;
}

// Call where the kill is credited (OnSever.cpp, beside Contratos_OnKill).
void Masmorras_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	sRUN *r;
	if ( !p || !lpChar || !p->smCharInfo.szName[0] || lpChar->lpMasterPlayInfo ) return;
	r = RunOf( p->smCharInfo.szName );
	if ( !r || !Inside( p , r->id ) ) return;
	if ( r->mode==0 && PartySize( p )>1 ) { RunOver( r , u8"Você entrou em um grupo, então o desafio solo terminou." ); return; }
	if ( r->phase==3 ) {
		if ( lpChar==r->boss && lpChar->dwObjectSerial==r->bossSerial ) Finish( r );
		return;
	}
	if ( r->phase==1 ) { r->phase = 2; r->start = GetTickCount(); }
	r->kills++;
	if ( r->kills>=r->goal ) { r->phase = 3; CallBoss( r , p ); }
	RunState( r , r->phase , 0 , 0 , 0 );
}

// every server timer (OnSever.cpp, beside Mare_Tick)
void Masmorras_Tick()
{
	static DWORD last = 0; DWORD now = GetTickCount(); int day = Today;
	if ( now-last<3000 ) return;
	last = now;
	CheckLoad(); CheckDay();				// at midnight: yesterday's champions
	if ( day>=0 && day!=Today ) for ( int i=0; i<CONNECTMAX; i++ ) PayNow( &rsPlayInfo[i] );
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ ) {
		if ( !r->on ) continue;
		rsPLAYINFO *in = NULL;
		for ( int k=0; k<r->n; k++ ) {
			rsPLAYINFO *q = FindUserFromName( r->name[k] );
			if ( q && Inside( q , r->id ) ) { in = q; r->seen = now; }
		}
		if ( now-r->seen>RUN_AWAY ) { RunOver( r , u8"O desafio terminou: ninguém ficou na masmorra." ); continue; }
		if ( now-( r->start ? r->start : r->opened )>RUN_LIMIT ) { RunOver( r , "O desafio passou de uma hora e terminou." ); continue; }
		// the boss fell to someone else (or could not come): it answers the group again
		if ( r->phase==3 && in && ( !r->boss || !r->boss->Flag || r->boss->dwObjectSerial!=r->bossSerial ) ) CallBoss( r , in );
	}
}

int Masmorras_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->lpsmSock || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/diarias_dados" ) ) { CheckLoad(); CheckDay(); PayNow( p ); return FALSE; }		// the page asks as he comes in
	if ( !strncmp( szChatCommand , "/masmorras_dados" , 16 ) ) { CheckLoad(); SendList( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/masmorra_entrar " , 17 ) ) { CheckLoad(); Enter( p , atoi( szChatCommand+17 ) ); return TRUE; }
	if ( !strncmp( szChatCommand , "/masmorra_desafio " , 18 ) ) { CheckLoad(); Challenge( p , atoi( szChatCommand+18 ) ); return TRUE; }
	if ( !strncmp( szChatCommand , "/masmorra_desistir" , 18 ) ) {
		sRUN *r = RunOf( p->smCharInfo.szName );
		if ( r ) RunOver( r , "Desafio encerrado." );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/masmorra_mural " , 16 ) ) {
		int d = 0, mode = 0;
		sscanf( szChatCommand+16 , "%d %d" , &d , &mode );
		SendMural( p , d , mode );
		return TRUE;
	}
	return FALSE;
}
