// Masmorras.cpp - the "Masmorras" window (site masmorras.js): dungeons without a gate, entered from the page; the
// Desafio (a timed run, alone or in a party) and the Mural das Masmorras (boards of the day and all-time records). See masmorras.md.
// Config dist/server/Masmorras.txt (UTF-8, re-read every 5 minutes), fields separated by "|":
//   masmorra ID | FIELD | MINLEVEL | LEVELS | X | Z | NAME | BOSS | BOSS HOURS (game hours) | TEXT
//   desafio ID | KILLS (a party needs twice as many) | FAST TIME IN MINUTES (under it: +50% points) | BOSS (*Name of its .inf)
//   faixa ID | BAND 1 to 4 | HIGHEST LEVEL (0 none) | POINTS     without it: band 4, no highest level, ID*10 points
//   drops ID | TEXT
//   memoria ID | TEXT            shown once the character has finished the Desafio there
//   etapa ID | TIPO | X | Z | QTD    one private room, in order (tools/masmorras/salas.py). TIPO: onda (waves), horda (all at
//                                  once), guardiao (with an elite), resistir (QTD = seconds), tempo (90 s), chefe (last)
//   regra ID | FIELD OF THE MONSTERS | LIVES | MINUTES
//   bau ID | ITEM CODES               goes to the Distribuidor with the day's boss prizes
//   pluma ID | N                      Plumas for the wing (Asas.cpp), half as many more under the fast time
//   limite N                          dungeons an account may win in a day; after that the door stays shut until midnight
//   premio 30 20 10              Lembrancas of the day's first three in points of each band (solo and party)
//   bonus 10 7 5                 and their extra EXP in percent, during the whole next day
//   titulo ID | TEXT             title of yesterday's fastest there (no accents: the game draws it)
// Files in DataServer\Masmorras: dia-<n>.txt (the day's entries; the day turns at midnight in Brasilia), recordes.txt, <hash>\<name>.txt per character.
// A dungeon run is private: the group gets a room number (SalaDe, onserver.h) and only sees the monsters, items and
// players of that room. It goes room by room, the monsters never come back, and at the end the dungeon closes and
// everybody is sent to town. "/masmorra_caca ID" (dungeons 1 to 4 only) is the old open map, for levelling.
// Page protocol ("/masmorras_dados", "/masmorra_entrar ID", "/masmorra_desafio ID", "/masmorra_desistir", "/masmorra_mural ID MODE"):
//   #PTDAILY|D|S|level|gameHour                                        start of the list
//   #PTDAILY|D|I|id|minLevel|levels|bossHours|name|boss
//   #PTDAILY|D|T|id|text      D|L|id|drops      D|H|id|memory
//   #PTDAILY|D|N|id|lives|minutes|type,type,...                        the rooms
//   #PTDAILY|D|J|id|band|highest level
//   #PTDAILY|D|P|id|times finished|kills|fast minutes|Plumas
//   #PTDAILY|D|E|dungeons left today|party size|how many a day         end of the list
//   #PTDAILY|D|M|text                                                  notice
//   #PTDAILY|D|G|id                                                    on the way (the page closes the window)
//   #PTDAILY|D|C|state|id|mode|kills|goal|elapsed ms|points|record     state 0 over, 1 getting ready, 2 fighting, 3 boss, 4 finished
//                                                                      then |room|rooms|lives|seconds left|room type
//                                                                      then |life bars left|life bars|percent of this bar   (boss of the tower)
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
#include "Titulo.h"
#include "Torre.h"

int CurSala = 0;		// onserver.h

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
int Asas_GivePlumes( rsPLAYINFO *p , int n , int loose , const char *why );	// Asas.cpp

#define MS_MAX 16			// highest number of a dungeon; the floors of the tower (Torre.cpp) are 201, 202...
#define MS_LIST ( MS_MAX+TORRE_FLOORS )
#define ET_MAX 6
enum { ET_ONDA , ET_HORDA , ET_GUARDIAO , ET_RESISTIR , ET_TEMPO , ET_CHEFE , ET_KINDS };
static const char *EtName[ET_KINDS] = { "onda" , "horda" , "guardiao" , "resistir" , "tempo" , "chefe" };
struct sET { int type, x, z, n; };
// what a boss of the tower does ("rigor"): takes a third of the damage while a guard lives, heals while a guard lives, grows furious
// every 40 s, calls guards every 35 s
enum { GIFT_SHIELD = 1 , GIFT_HEAL = 2 , GIFT_RAGE = 4 , GIFT_CALL = 8 };
struct sMS { int id, field, minLevel, x, z; char levels[16]; char name[48]; char boss[32]; char hours[48]; char text[200];
	int goal, fast; char runBoss[32]; char drops[200]; char memory[210]; char title[48];
	int band, maxLevel, points;		// over maxLevel: training only (no board, no prizes)
	int steps; sET et[ET_MAX]; int mobField, lives, minutes; char chest[120]; int plumes; sTORRE torre; };
#define BANDS 4
static sMS Ms[MS_LIST]; static int MsCount = 0;
static int Prize[3], Bonus[3];
static int Limit = 3;			// dungeons won in a day ("limite"), by account: each with its boss's items, chest, Lembrancas and Plumas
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

// ---- the tower measures who climbs it ----
// Lines "forca LEVEL | ..." (a monster) and "fchefe LEVEL | ..." (one life bar of a boss) of Torre.txt: life, attack, skill, defence,
// absorption and aim at that level. A floor's monsters take the numbers of its own level, or of a level nearer the group's when that is higher, so that the
// first floor is still a fight for a level 150. Never weaker than the monster was on its map.
#define FORCE_MAX 24
struct sFORCE { int level, v[8]; };
static sFORCE Force[2][FORCE_MAX]; static int ForceCount[2];

static int ForceLine( const char *line )
{
	sFORCE s; int k = !strncmp( line , "forca " , 6 ) ? 0 : !strncmp( line , "fchefe " , 7 ) ? 1 : -1;
	if ( k<0 ) return FALSE;
	if ( ForceCount[k]<FORCE_MAX && sscanf( line+( k ? 7 : 6 ) , "%d | %d | %d %d | %d %d | %d | %d | %d" , &s.level , &s.v[0] , &s.v[1] , &s.v[2] ,
		&s.v[3] , &s.v[4] , &s.v[5] , &s.v[6] , &s.v[7] )==9 ) Force[k][ForceCount[k]++] = s;
	return TRUE;
}

static int ForceAt( int boss , int level , int *v )
{
	sFORCE *a = Force[boss]; int n = ForceCount[boss], i = 0;
	if ( !n ) return FALSE;
	while ( i<n-1 && a[i+1].level<=level ) i++;
	int j = i<n-1 && level>a[i].level ? i+1 : i, d = a[j].level-a[i].level;
	for ( int k=0; k<8; k++ ) v[k] = d ? a[i].v[k]+( a[j].v[k]-a[i].v[k] )*( level-a[i].level )/d : a[i].v[k];
	return TRUE;
}

static void ReadFile( FILE *fp , int tower )
{
	char line[600];
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *f[10]; int n = 0;
		if ( tower ) { Torre_Line( line ); if ( ForceLine( line ) ) continue; }
		if ( !strncmp( line , "premio " , 7 ) ) { sscanf( line+7 , "%d %d %d" , &Prize[0] , &Prize[1] , &Prize[2] ); continue; }
		if ( !strncmp( line , "bonus " , 6 ) ) { sscanf( line+6 , "%d %d %d" , &Bonus[0] , &Bonus[1] , &Bonus[2] ); continue; }
		if ( !strncmp( line , "limite " , 7 ) ) { if ( atoi( line+7 )>0 ) Limit = atoi( line+7 ); continue; }
		char *body = strchr( line , ' ' );
		if ( !body || !strchr( line , '|' ) || line[0]=='/' ) continue;
		*body++ = 0;
		f[n++] = body;
		for ( char *p=body; *p && n<10; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
		for ( int i=0; i<n; i++ ) f[i] = Trim( f[i] );
		sMS *m;
		if ( !lstrcmp( line , "masmorra" ) ) {
			if ( n<10 || MsCount>=MS_LIST || ( atoi( f[0] )>TORRE_ID )!=tower ) continue;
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
		if ( !lstrcmp( line , "etapa" ) && n>=5 && m->steps<ET_MAX ) {
			sET *e = &m->et[m->steps];
			for ( e->type=0; e->type<ET_KINDS; e->type++ ) if ( !lstrcmp( f[1] , EtName[e->type] ) ) break;
			if ( e->type<ET_KINDS ) { e->x = atoi( f[2] ); e->z = atoi( f[3] ); e->n = atoi( f[4] ); m->steps++; }
		}
		if ( !lstrcmp( line , "regra" ) && n>=4 ) { m->mobField = atoi( f[1] ); m->lives = atoi( f[2] ); m->minutes = atoi( f[3] ); }
		if ( !lstrcmp( line , "torre" ) && n>=4 ) { m->torre.bars = atoi( f[1] ); m->torre.guards = atoi( f[2] ); m->torre.fury = atoi( f[3] ); }
		if ( !lstrcmp( line , "rigor" ) && n>=5 ) { m->torre.level = atoi( f[1] ); m->torre.life = atoi( f[2] ); m->torre.attack = atoi( f[3] ); m->torre.gift = atoi( f[4] ); }
		if ( !lstrcmp( line , "final" ) ) lstrcpyn( m->torre.last , f[1] , sizeof(m->torre.last) );
		if ( !lstrcmp( line , "golpe" ) && n>=3 ) {
			int k = 0;
			m->torre.aging = atoi( f[1] );
			for ( char *q=strtok( f[2] , " " ); q && k<TORRE_CLASSES; q=strtok( NULL , " " ) ) lstrcpyn( m->torre.relic[k++] , q , sizeof(m->torre.relic[0]) );
		}
		if ( !lstrcmp( line , "bau" ) ) lstrcpyn( m->chest , f[1] , sizeof(m->chest) );
		if ( !lstrcmp( line , "pluma" ) ) m->plumes = atoi( f[1] );
		if ( !lstrcmp( line , "drops" ) ) lstrcpyn( m->drops , f[1] , sizeof(m->drops) );
		if ( !lstrcmp( line , "titulo" ) ) lstrcpyn( m->title , f[1] , sizeof(m->title) );
		if ( !lstrcmp( line , "memoria" ) ) lstrcpyn( m->memory , f[1] , sizeof(m->memory) );
	}
	fclose( fp );
}

static void CheckLoad()
{
	FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	fp = fopen( "Masmorras.txt" , "r" );
	if ( !fp ) return;
	MsCount = 0; ForceCount[0] = ForceCount[1] = 0; ZeroMemory( Ms , sizeof(Ms) ); ZeroMemory( Prize , sizeof(Prize) ); ZeroMemory( Bonus , sizeof(Bonus) );
	ReadFile( fp , FALSE );
	fp = fopen( "Torre.txt" , "r" );
	if ( fp ) ReadFile( fp , TRUE );
}

int Masmorras_TorreInfo( int floor , sTORRE_INFO *i )		// Torre.cpp
{
	CheckLoad();
	sMS *m = Find( TORRE_ID+floor );
	if ( !m || floor<1 || floor>TORRE_FLOORS ) return FALSE;
	i->minLevel = m->minLevel; i->lives = m->lives; i->minutes = m->minutes; i->name = m->name; i->boss = m->boss; i->levels = m->levels;
	i->text = m->text; i->drops = m->drops; i->memory = m->memory; i->chest = m->chest; i->t = &m->torre;
	return TRUE;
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

// Dungeons he may still win today: the account's count, or this character's own if it is ahead
static int LeftToday( rsPLAYINFO *p )
{
	sMC c, acc; char id[40];
	CharLoad( p->smCharInfo.szName , &c );
	AccountName( p , id ); CharLoad( id , &acc );
	int used = c.used>acc.used ? c.used : acc.used;
	return used<Limit ? Limit-used : 0;
}

// Asas.cpp, for the page's "Evoluir asa": how many dungeons he may still win today, and the one that gives him the most Plumas
int Masmorras_ForWings( rsPLAYINFO *p , int *limit , int *plumes , char *name , int size )
{
	CheckLoad();
	*limit = Limit; *plumes = 0; name[0] = 0;
	for ( int i=0; i<MsCount; i++ ) {
		sMS *m = &Ms[i];
		if ( m->id>TORRE_ID || m->plumes<=*plumes || p->smCharInfo.Level<m->minLevel || ( m->maxLevel && p->smCharInfo.Level>m->maxLevel ) ) continue;
		*plumes = m->plumes; lstrcpyn( name , m->name , size );
	}
	return LeftToday( p );
}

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

int Masmorras_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )		// Titulo.cpp: all but the one he carries today
{
	char mine[48]; int n = 0;
	Masmorras_Title( p , mine , sizeof(mine) );
	for ( int i=0; i<MsCount && n<max; i++ ) {
		sMS *m = &Ms[i];
		if ( !m->title[0] || m->id<1 || m->id>MS_MAX || !lstrcmpi( m->title , mine ) ) continue;
		sTITLE_LEFT *t = &out[n++];
		lstrcpyn( t->text , m->title , sizeof(t->text) ); lstrcpyn( t->what , m->name , sizeof(t->what) );
		t->src = TIT_MASMORRA; t->tier = TIT_EPICO; t->param = m->minLevel;
	}
	return n;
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
		if ( m->id>TORRE_ID ) continue;			// they have a window of their own
		int done = m->id<=MS_MAX ? c.done[m->id] : 0;
		wsprintf( msg , "#PTDAILY|D|I|%d|%d|%s|%s|%s|%s" , m->id , m->minLevel , m->levels , m->hours , m->name , m->boss );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|T|%d|%s" , m->id , m->text );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|J|%d|%d|%d" , m->id , m->band , m->maxLevel );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|D|P|%d|%d|%d|%d|%d" , m->id , done , m->goal , m->fast , m->plumes );
		SendQuickMessage2( p , msg );
		if ( m->steps ) {			// the rooms: D|N|id|lives|minutes|type,type,...
			wsprintf( msg , "#PTDAILY|D|N|%d|%d|%d|" , m->id , m->lives , m->minutes );
			for ( int k=0; k<m->steps; k++ ) { if ( k ) lstrcat( msg , "," ); lstrcat( msg , EtName[m->et[k].type] ); }
			SendQuickMessage2( p , msg );
		}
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
	wsprintf( msg , "#PTDAILY|D|E|%d|%d|%d" , LeftToday( p ) , PartySize( p ) , Limit );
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
static void Warp( rsPLAYINFO *p , int field , int x , int z )		// x, z in world units
{
	smTRANS_COMMAND cmd;
	ZeroMemory( &cmd , sizeof(cmd) );
	cmd.code = smTRANSCODE_WARPFIELD;
	cmd.size = sizeof( smTRANS_COMMAND );
	cmd.WParam = field;
	cmd.SParam = x*fONE;
	cmd.LParam = z*fONE;
	p->lpsmSock->Send2( (char *)&cmd , cmd.size , TRUE );
	p->Position.x = cmd.SParam;
	p->Position.z = cmd.LParam;
}

static int Enter( rsPLAYINFO *p , int id , int x , int z )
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

	wsprintf( t , "#PTDAILY|D|G|%d" , m->id );
	SendQuickMessage2( p , t );
	Warp( p , m->field , x , z );
	return TRUE;
}

// ---- the run: private rooms, one after another, then the dungeon closes ----
// only the party's leader carries the count (PartySever.cpp)
static int PartySize( rsPLAYINFO *p )
{
	return p->dwPartyInfo && p->lpPartyMaster ? p->lpPartyMaster->PartyUserCount : 1;
}

#define RUN_MAX 64
#define TRACK_MAX 32
#define LOBBY_SOLO 8000				// before the first room, so the screen loads
#define LOBBY_TEAM 30000			// and the party comes in
#define LOOT_TIME 30000				// after the boss, then everybody leaves
#define RUN_AWAY 120000				// nobody of the group inside for this long: it is over
#define LEASH 750					// farther than this from the room's middle: brought back
struct sRUN {
	int on, id, mode, phase;		// phase 1 getting ready, 2 fighting, 3 boss, 4 finished
	int sala, step, quota, killed, elite, lives, n, prize;
	int force, guards; DWORD rage, call;	// the tower: level its monsters fight at, the boss's guards alive, its next fury and its next call
	int bars, allBars, fury, attack[2], skill[2]; char last[32];		// the tower's boss: life bars left, its first strength, who gave the last blow
	int over;						// somebody came above the dungeon's highest level: training only
	DWORD start, opened, seen, stepStart, lastKill, endAt, nextAt;		// nextAt: room cleared, the group moves on then
	int ntrack; smCHAR *track[TRACK_MAX]; DWORD serial[TRACK_MAX];
	int dead[PARTY_PLAYER_MAX]; DWORD pulled[PARTY_PLAYER_MAX];
	char name[PARTY_PLAYER_MAX][32];
};
static sRUN Runs[RUN_MAX];
static int LastSala = 0;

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

static void Room( rsPLAYINFO *p , int sala ) { p->Sala = sala; p->SalaSerial = p->dwObjectSerial; }

static void RunState( sRUN *r , int state , int points , int record , int ms )
{
	char msg[260]; sMS *m = Find( r->id ); DWORD now = GetTickCount();
	if ( !m ) return;
	if ( !ms && r->start ) ms = (int)( now-r->start );
	sET *e = &m->et[r->step];
	int done = r->killed, goal = r->quota, left;
	if ( r->phase==1 ) left = ( r->mode ? LOBBY_TEAM : LOBBY_SOLO )-(int)( now-r->opened );
	else if ( r->phase==4 ) left = (int)( r->endAt-now );
	else if ( e->type==ET_RESISTIR ) { left = e->n*1000-(int)( now-r->stepStart ); done = goal = 0; }
	else if ( e->type==ET_TEMPO ) left = 90000-(int)( now-r->stepStart );
	else left = m->minutes*60000-(int)( now-r->start );
	if ( left<0 ) left = 0;
	wsprintf( msg , "#PTDAILY|D|C|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d|%s" , state , r->id , r->mode , done , goal , ms , points , record ,
		r->step+1 , m->steps , r->lives , left/1000 , EtName[e->type] );
	if ( r->id>TORRE_ID && r->phase==3 && r->ntrack && r->track[0]->smCharInfo.Life[1]>0 )
		wsprintf( msg+lstrlen( msg ) , "|%d|%d|%d" , r->bars , r->allBars , r->track[0]->smCharInfo.Life[0]*100/r->track[0]->smCharInfo.Life[1] );
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( q ) SendQuickMessage2( q , msg );
	}
}

static void Tell( sRUN *r , const char *text )
{
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( q ) Notice( q , text );
	}
}

static int Tracked( sRUN *r , int i ) { return r->track[i]->Flag && r->track[i]->dwObjectSerial==r->serial[i]; }

static void Remove( smCHAR *c )
{
	STG_AREA *a = (STG_AREA *)c->lpExt1;
	c->Close();
	if ( a ) { a->MonsterCount--; a->DeleteMonTable( c ); }
}

// every monster of the room goes (also the ones the monsters called). Not all: the fallen stay, with their items and
// EXP still to give (srAutoCharMain)
static void Clear( sRUN *r , int all=FALSE )
{
	for ( int i=0; i<AUTOPLAYER_MAX; i++ )
		if ( chrAutoPlayer[i].Flag && chrAutoPlayer[i].Sala==r->sala && !chrAutoPlayer[i].lpMasterPlayInfo &&
			( all || !chrAutoPlayer[i].MotionInfo || chrAutoPlayer[i].MotionInfo->State!=CHRMOTION_STATE_DEAD ) ) Remove( &chrAutoPlayer[i] );
	r->ntrack = 0;
}

// the dungeon closes: nothing of the room is left and whoever is inside goes to town
static void Close( sRUN *r )
{
	sMS *m = Find( r->id );
	Clear( r , TRUE );
	for ( int a=0; a<STAGE_AREA_MAX; a++ ) if ( m && StageArea[a].lpField && StageArea[a].lpField->FieldCode==m->field )
		for ( int i=0; i<STG_ITEM_MAX; i++ )
			if ( StageArea[a].StgItems[i].state && StageArea[a].StgItems[i].Sala==r->sala ) StageArea[a].DeleteItem( &StageArea[a].StgItems[i] );
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( !q || !q->lpsmSock ) continue;
		if ( Inside( q , r->id ) ) {
			if ( JOB_IS_TEMPSKRON( q->smCharInfo.JOB_CODE ) ) Warp( q , START_FIELD_NUM , 746752/fONE , -4464384/fONE );
			else Warp( q , START_FIELD_MORYON , 505344/fONE , 18948864/fONE );
		}
		Room( q , 0 );
	}
	r->on = 0;
}

static void RunOver( sRUN *r , const char *why )
{
	RunState( r , 0 , 0 , 0 , 0 );
	Tell( r , why );
	Close( r );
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
	sMS *m = Find( id ); sRUN *r;
	int team = PartySize( p )>1;
	if ( !m || m->steps<1 || !m->runBoss[0] ) { Notice( p , u8"Este lugar está fechado agora." ); return; }
	r = RunOf( p->smCharInfo.szName );
	if ( r && r->id==id ) {			// back in (died and went to town, or left by mistake)
		if ( !Inside( p , id ) && !Enter( p , id , m->et[r->step].x , m->et[r->step].z ) ) return;
		Room( p , r->sala );
		RunState( r , r->phase , 0 , 0 , 0 );
		return;
	}
	if ( r ) { Notice( p , u8"Termine ou abandone o desafio atual antes de abrir outro." ); return; }
	if ( id>TORRE_ID && !Torre_CanEnter( p , id-TORRE_ID ) ) return;
	if ( team ) for ( int i=0; i<RUN_MAX; i++ ) if ( Runs[i].on && Runs[i].id==id && Runs[i].mode==1 ) {
		// the party's dungeon is already open: go in with them
		int same = 0;
		for ( int k=0; k<Runs[i].n; k++ ) {
			rsPLAYINFO *q = FindUserFromName( Runs[i].name[k] );
			if ( q && PartySize( q )>1 && q->lpPartyMaster==p->lpPartyMaster ) same = 1;
		}
		if ( !same ) continue;
		if ( Runs[i].phase!=1 ) { Notice( p , u8"O desafio do seu grupo já começou. Entre no próximo." ); return; }
		if ( Runs[i].n>=PARTY_PLAYER_MAX || !Enter( p , id , m->et[0].x , m->et[0].z ) ) return;
		lstrcpyn( Runs[i].name[Runs[i].n++] , p->smCharInfo.szName , 32 );
		Room( p , Runs[i].sala );
		Overlevel( &Runs[i] , m , p );
		RunState( &Runs[i] , 1 , 0 , 0 , 0 );
		return;
	}
	// the day's limit. Going in with a party that is already open (above) stays free: he helps, and gets no prizes
	int left = LeftToday( p );
	if ( id<=TORRE_ID && !left && !Aura_IsGm( p ) ) {		// the tower has its own count (Torre_Prize)
		char t[200];
		wsprintf( t , u8"Você já venceu as %d masmorras de hoje. As portas abrem de novo à meia-noite. Para ajudar um amigo, entre na masmorra que ele abrir." , Limit );
		Notice( p , t );
		return;
	}
	for ( r=Runs; r<Runs+RUN_MAX; r++ ) if ( !r->on ) break;
	if ( r==Runs+RUN_MAX ) { Notice( p , u8"Há masmorras abertas demais agora. Tente em alguns minutos." ); return; }
	if ( !Enter( p , id , m->et[0].x , m->et[0].z ) ) return;
	ZeroMemory( r , sizeof(sRUN) );
	r->on = 1; r->id = id; r->mode = team; r->phase = 1; r->sala = ++LastSala;
	r->lives = m->lives; r->prize = id>TORRE_ID ? Torre_Prize( p , id-TORRE_ID ) : left>0;
	r->opened = r->seen = GetTickCount();
	lstrcpyn( r->name[r->n++] , p->smCharInfo.szName , 32 );
	Room( p , r->sala );
	Overlevel( r , m , p );
	RunState( r , 1 , 0 , 0 , 0 );
	if ( team ) for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *q = &rsPlayInfo[i]; char msg[120];
		if ( q==p || !q->lpsmSock || !q->smCharInfo.szName[0] || PartySize( q )<2 || q->lpPartyMaster!=p->lpPartyMaster ) continue;
		wsprintf( msg , "#PTDAILY|D|V|%d|%s" , id , p->smCharInfo.szName );
		SendQuickMessage2( q , msg );
	}
}

// one monster in the room, near its middle. name NULL: one of the dungeon's map
// the level of the floor; for a stronger group (the average of who is there), 60% of the way from there to its own level. Why not all of it:
// every floor would be the same fight for them, instead of each one harder than the last
static int ForceLevel( sRUN *r , sMS *m )
{
	int sum = 0, n = 0;
	for ( int k=0; k<r->n; k++ ) { rsPLAYINFO *q = FindUserFromName( r->name[k] ); if ( q && q->lpsmSock ) { sum += q->smCharInfo.Level; n++; } }
	return n && sum/n>m->torre.level ? m->torre.level+( sum/n-m->torre.level )*3/5 : m->torre.level;
}

// times: percent of life of an elite
static void Harden( sRUN *r , sMS *m , smCHAR *c , int boss , int times )
{
	int v[8]; smCHAR_INFO *i = &c->smCharInfo; smCHAR_MONSTER_INFO *s = &c->smMonsterInfo;
	if ( !r->force ) r->force = ForceLevel( r , m );
	if ( r->id<=TORRE_ID || !m->torre.level || !ForceAt( boss , r->force , v ) ) return;
	int hit = m->torre.attack*( times>100 ? 120 : 100 )/100;
	double life = v[0]*( m->torre.life/100. )*( times/100. ); int ab = v[6];
	if ( life>32000 ) { ab = (int)( 100-( 100-ab )*32000./life+.5 ); life = 32000; if ( ab>95 ) ab = 95; }		// the life field is short: the rest becomes absorption
	if ( life/( 100-ab )>i->Life[1]/(double)( i->Absorption<99 ? 100-i->Absorption : 1 ) ) { i->Life[0] = i->Life[1] = (short)life; i->Absorption = ab; }
	for ( int k=0; k<2; k++ ) {			// who only shoots, or only strikes, stays so
		int a = v[1+k]*hit/100, b = v[3+k]*hit/100;
		if ( i->Attack_Damage[k]>0 && a>i->Attack_Damage[k] ) i->Attack_Damage[k] = a;
		if ( s->SkillDamage[k]>0 && b>s->SkillDamage[k] ) s->SkillDamage[k] = (short)( b>32000 ? 32000 : b );
	}
	if ( v[5]>i->Defence ) i->Defence = v[5];
	if ( v[7]>i->Attack_Rating ) i->Attack_Rating = v[7];
}

static smCHAR *Spawn( sRUN *r , sMS *m , rsPLAYINFO *in , char *name , int spread )
{
	STG_AREA *src = NULL; sET *e = &m->et[r->step]; int boss = name!=NULL;
	if ( r->ntrack>=TRACK_MAX ) return NULL;
	if ( !name ) {
		for ( int i=0; i<STAGE_AREA_MAX; i++ )
			if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==m->mobField ) { src = &StageArea[i]; break; }
		if ( !src || src->rsMonsterList.Counter<1 ) return NULL;
		smCHAR_INFO *info = src->rsMonsterList.rsMonster[rand()%src->rsMonsterList.Counter].lpCharInfo;
		if ( !info ) return NULL;
		name = info->szName;
	}
	CurSala = r->sala;
	smCHAR *c = OpenMonsterFromName( name , ( e->x + ( spread ? rand()%( spread*2 )-spread : 0 ) )*fONE , in->Position.y ,
		( e->z + ( spread ? rand()%( spread*2 )-spread : 0 ) )*fONE , NULL );
	CurSala = 0;
	if ( !c ) return NULL;
	if ( r->id>TORRE_ID ) Harden( r , m , c , boss , !boss && ( r->killed+r->ntrack )%6==5 ? 220 : 100 );		// one in six is an elite
	r->track[r->ntrack] = c; r->serial[r->ntrack] = c->dwObjectSerial; r->ntrack++;
	return c;
}

static int Scaled( sRUN *r , int n )		// half as many more for each friend
{
	n = n*( r->n+1 )/2;
	return n>24 ? 24 : n;
}

static void BeginStep( sRUN *r , sMS *m , int step )
{
	sET *e = &m->et[step];
	r->step = step; r->killed = 0; r->elite = 0; r->ntrack = 0;
	r->quota = e->type==ET_CHEFE ? 1 : e->type==ET_RESISTIR ? 0 : Scaled( r , e->n );
	r->phase = e->type==ET_CHEFE ? 3 : 2;
	r->stepStart = r->lastKill = GetTickCount();
}
// the EXP of the prize is that of the dungeon's levels, also for who is stronger (dungeons 1 to 4 have no "faixa" line)
static int XpLevel( sMS *m )
{
	const char *d = strchr( m->levels , '-' );
	return m->maxLevel ? m->maxLevel : d ? atoi( d+1 ) : 0;
}

// the tower's boss: at 15% of a life bar it drinks the next one, stronger, and calls guards. Every server timer, not every second:
// a strong group takes a bar in a moment
static void BossBars( sRUN *r , sMS *m )
{
	smCHAR *c = r->track[0]; char t[160]; rsPLAYINFO *in = NULL;
	if ( !r->ntrack || r->bars<2 || !Tracked( r , 0 ) || c->smCharInfo.Life[0]<=0 || (int)c->smCharInfo.Life[0]*100>=(int)c->smCharInfo.Life[1]*15 ) return;
	c->smCharInfo.Life[0] = c->smCharInfo.Life[1];
	r->bars--; r->fury += m->torre.fury;
	for ( int i=0; i<2; i++ ) {
		c->smCharInfo.Attack_Damage[i] = r->attack[i]*( 100+r->fury )/100;
		c->smMonsterInfo.SkillDamage[i] = (short)( r->skill[i]*( 100+r->fury )/100 );
	}
	for ( int k=0; k<r->n && !in; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( q && q->lpsmSock && Inside( q , r->id ) && q->smCharInfo.Life[0]>0 ) in = q;
	}
	int alive = 0, room = r->ntrack;
	for ( int i=0; i<AUTOPLAYER_MAX; i++ ) if ( chrAutoPlayer[i].Flag && chrAutoPlayer[i].Sala==r->sala && chrAutoPlayer[i].smCharInfo.Life[0]>0 ) alive++;
	for ( int i=0; in && i<m->torre.guards && alive+i<12; i++ ) Spawn( r , m , in , NULL , 200 );
	r->ntrack = room;					// only the boss counts: the guards leave with it
	r->guards = 1;						// just called: BossGifts counts them every second
	if ( r->bars>1 ) wsprintf( t , u8"%s quebrou a corrente e chamou guardas! Faltam %d barras de vida." , m->boss , r->bars );
	else wsprintf( t , u8"%s está na última barra de vida! Quem dará o Golpe Final?" , m->boss );
	Tell( r , t );
}

// a floor of the tower: the open floors, the wall and the prizes are Torre.cpp's
static void FinishFloor( sRUN *r , sMS *m )
{
	rsPLAYINFO *who[PARTY_PLAYER_MAX]; int n = 0, low = 10000, ms = (int)( GetTickCount()-r->start );
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *p = FindUserFromName( r->name[k] );
		if ( Aura_IsGm( p ) ) r->over = 1;			// a GM in the group: training only
		if ( !p || !p->lpsmSock || !Inside( p , r->id ) ) continue;		// only who is there at the end
		who[n++] = p;
		if ( p->smCharInfo.Level<low ) low = p->smCharInfo.Level;
	}
	if ( !r->last[0] && n ) lstrcpyn( r->last , who[0]->smCharInfo.szName , sizeof(r->last) );
	r->phase = 4; r->endAt = GetTickCount()+LOOT_TIME;
	RunState( r , 4 , 0 , 0 , ms );
	Torre_Won( who , n , r->id-TORRE_ID , ms , r->last , r->over );
	for ( int k=0; k<n; k++ ) {
		Chama_OnDungeon( who[k] , low , n , !r->over );
		Ordem_OnDungeon( who[k] , low , !r->over );
		Divino_OnDungeon( who[k] , low , !r->over );
	}
}

static void Finish( sRUN *r )
{
	sMS *m = Find( r->id ); char team[128] = "", t[260], plain[64], plainTeam[128]; sEN *e;
	int ms = (int)( GetTickCount()-r->start ), cls = 0, record = FALSE;
	if ( !m ) { Close( r ); return; }
	if ( r->id>TORRE_ID ) { FinishFloor( r , m ); return; }
	CheckDay();
	for ( int k=0; k<r->n; k++ ) if ( Aura_IsGm( FindUserFromName( r->name[k] ) ) ) r->over = 1;		// a GM in the group: training only
	int points = r->over ? 0 : m->points;
	if ( !r->over && m->fast && ms<=m->fast*60000 ) points += points/2;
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
		int counts = !r->over && LeftToday( p )>0;			// past the day's limit he only helped: no points nor prizes for him
		e = !counts ? NULL : Entry( r->id , r->mode , KIND_CHAR , r->name[k] );
		if ( e ) { e->runs++; e->cls = cls; if ( !e->best || ms<e->best ) e->best = ms; }
		e = !counts ? NULL : Entry( BandKey( m->band ) , r->mode , KIND_CHAR , r->name[k] );
		if ( e ) { e->runs += points; e->cls = cls; }
		CharLoad( r->name[k] , &c );
		if ( m->id>0 && m->id<=MS_MAX ) c.done[m->id]++;
		if ( counts ) {
			c.used++;
			AccountName( p , id ); CharLoad( id , &acc );
			{
				acc.used++; CharSave( id , &acc ); Oferenda_AddLemb( p->szID , RUN_LEMB );
				Aventura_Prize( p , AV_DUNGEON , XpLevel( m ) , "Desafio da masmorra" );
				char codes[120]; lstrcpyn( codes , m->chest , sizeof(codes) );
				for ( char *q=strtok( codes , " " ); q; q=strtok( NULL , " " ) ) Premio_Dar( p , q , "Bau da masmorra" );
				Asas_GivePlumes( p , m->fast && ms<=m->fast*60000 ? m->plumes+m->plumes/2 : m->plumes , FALSE , "masmorra vencida" );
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
	r->phase = 4; r->endAt = GetTickCount()+LOOT_TIME;
	RunState( r , 4 , points , record , ms );
	Tell( r , u8"Masmorra concluída! Pegue os itens: ela fecha em 30 segundos." );
	if ( record ) {
		Plain( m->name , plain , sizeof(plain) ); Plain( team , plainTeam , sizeof(plainTeam) );
		wsprintf( t , "Novo recorde em %s (%s): %s em %d:%02d!" , plain , r->mode ? "Equipe" : "Solo" , plainTeam , ms/60000 , ms/1000%60 );
		t[180] = 0;
		rsSetNoticeMessage( t );
	}
}

// Is this the boss of someone's run? (TrajesDrop.cpp, Pets.cpp)
int Masmorras_FieldLevel( int field )		// Casamento.cpp: the level a dungeon on this map asks for, 0 no dungeon
{
	int level = 0;
	CheckLoad();
	for ( int i=0; i<MsCount; i++ ) if ( Ms[i].id<10 && Ms[i].field==field && Ms[i].minLevel>level ) level = Ms[i].minLevel;
	return level;
}

int Masmorras_IsBoss( smCHAR *lpChar )
{
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ )
		if ( r->on && r->phase>=3 && lpChar->Sala==r->sala && r->serial[0]==lpChar->dwObjectSerial ) return TRUE;
	return FALSE;
}

// The tower's boss: no single blow takes more than 8% of a life bar, and none jumps over the bars that are left (BossBars
// gives the next one). For the hunter's hits and the pets' (Cacadas_Damage, Cacadas.cpp); any other monster keeps the damage.
int Masmorras_Damage( smCHAR *lpChar , int damage )
{
	if ( damage<=0 || !lpChar->Sala ) return damage;
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ ) {
		if ( !r->on || r->id<=TORRE_ID || r->phase!=3 || r->sala!=lpChar->Sala || r->serial[0]!=lpChar->dwObjectSerial ) continue;
		int most = lpChar->smCharInfo.Life[1]*8/100, life = lpChar->smCharInfo.Life[0]; sMS *m = Find( r->id );
		damage = (int)( (INT64)damage*100/( 100+35*( r->n-1 ) ) );		// friends help, but the boss measures them too
		if ( m && ( m->torre.gift&GIFT_SHIELD ) && r->guards>0 ) damage /= 3;
		if ( damage<1 ) damage = 1;
		if ( most<1 ) most = 1;
		if ( damage>most ) damage = most;
		if ( r->bars>1 && damage>=life ) damage = life>1 ? life-1 : 0;
		break;
	}
	return damage;
}

// A monster of a room is hit only from inside it (rsKS_CanHit, Svr_Damge.cpp, and the pets, Cacadas.cpp), and whoever
// is inside a room hits nothing outside.
int Masmorras_CanHit( rsPLAYINFO *p , smCHAR *lpChar )
{
	return !p || !lpChar || lpChar->Sala==SalaDe( p );
}

// the kills are counted by watching the room (RunStep), so a pet's or a friend's blow counts the same
void Masmorras_OnKill( rsPLAYINFO *p , smCHAR *lpChar ) {}

// one second of a run
static void BossGifts( sRUN *r , sMS *m , rsPLAYINFO *in , DWORD now )
{
	smCHAR *c = r->track[0]; char t[200]; int g = m->torre.gift, alive = 0;
	if ( !in || !r->ntrack || !r->bars || !Tracked( r , 0 ) || c->smCharInfo.Life[0]<=0 ) return;
	for ( int i=0; i<AUTOPLAYER_MAX; i++ ) if ( &chrAutoPlayer[i]!=c && chrAutoPlayer[i].Flag && chrAutoPlayer[i].Sala==r->sala && chrAutoPlayer[i].smCharInfo.Life[0]>0 ) alive++;
	if ( r->guards>0 && !alive && ( g&( GIFT_SHIELD|GIFT_HEAL ) ) ) { wsprintf( t , u8"Os guardas caíram: %s está sem proteção. Ataquem!" , m->boss ); Tell( r , t ); }
	r->guards = alive;
	if ( ( g&GIFT_HEAL ) && alive ) {
		int life = c->smCharInfo.Life[0]+c->smCharInfo.Life[1]*3/200+1;		// 1.5% of the bar a second
		c->smCharInfo.Life[0] = (short)( life>c->smCharInfo.Life[1] ? c->smCharInfo.Life[1] : life );
	}
	if ( ( g&GIFT_RAGE ) && (int)( now-r->rage )>=0 ) {
		r->rage = now+40000;
		if ( r->fury<150 ) {
			r->fury += 8;
			for ( int i=0; i<2; i++ ) {
				c->smCharInfo.Attack_Damage[i] = r->attack[i]*( 100+r->fury )/100;
				c->smMonsterInfo.SkillDamage[i] = (short)( r->skill[i]*( 100+r->fury )/100 );
			}
			wsprintf( t , u8"A fúria de %s cresceu: ele bate %d%% mais forte." , m->boss , r->fury ); Tell( r , t );
		}
	}
	if ( ( g&GIFT_CALL ) && (int)( now-r->call )>=0 ) {
		int room = r->ntrack;
		r->call = now+35000;
		for ( int i=0; i<m->torre.guards && alive+i<8; i++ ) if ( Spawn( r , m , in , NULL , 200 ) ) r->guards++;
		r->ntrack = room;				// only the boss counts
	}
}

static void RunStep( sRUN *r , DWORD now )
{
	sMS *m = Find( r->id ); rsPLAYINFO *in = NULL, *here[PARTY_PLAYER_MAX]; int n = 0;
	if ( !m || r->step>=m->steps ) { Close( r ); return; }
	sET *e = &m->et[r->step];
	for ( int k=0; k<r->n; k++ ) {
		rsPLAYINFO *q = FindUserFromName( r->name[k] );
		if ( !q || !q->lpsmSock ) continue;
		if ( !Inside( q , r->id ) ) { Room( q , 0 ); continue; }
		Room( q , r->sala );
		r->seen = now;
		if ( q->smCharInfo.Life[0]<=0 ) {
			if ( !r->dead[k] && r->phase<4 ) {
				r->dead[k] = 1; r->lives--;
				if ( r->lives<0 ) { RunOver( r , r->id>TORRE_ID ? u8"Vocês ficaram sem vidas. A torre os devolveu ao chão." : u8"Vocês ficaram sem vidas. A masmorra fechou." ); return; }
				char t[120]; wsprintf( t , u8"%s caiu. Vidas do grupo: %d." , q->smCharInfo.szName , r->lives ); Tell( r , t );
			}
			continue;
		}
		in = q; here[n++] = q;
		INT64 dx = ( q->Position.x>>FLOATNS )-e->x, dz = ( q->Position.z>>FLOATNS )-e->z;
		if ( ( r->dead[k] || dx*dx+dz*dz>LEASH*LEASH ) && now-r->pulled[k]>6000 ) {
			r->dead[k] = 0; r->pulled[k] = now;
			Warp( q , m->field , e->x , e->z );
		}
	}
	if ( r->phase==4 ) {
		if ( (int)( now-r->endAt )>=0 || now-r->seen>5000 ) Close( r );
		return;
	}
	if ( now-r->seen>RUN_AWAY ) { RunOver( r , r->id>TORRE_ID ? u8"O andar fechou: ninguém ficou lá dentro." : u8"A masmorra fechou: ninguém ficou lá dentro." ); return; }
	if ( r->phase==1 ) {
		if ( in && now-r->opened>(DWORD)( r->mode ? LOBBY_TEAM : LOBBY_SOLO ) ) { r->start = now; BeginStep( r , m , 0 ); }
		RunState( r , r->phase , 0 , 0 , 0 );
		return;
	}
	if ( now-r->start>(DWORD)m->minutes*60000 ) { RunOver( r , r->id>TORRE_ID ? u8"O tempo acabou. A torre os devolveu ao chão." : u8"O tempo acabou. A masmorra fechou." ); return; }
	for ( int i=0; i<r->ntrack; i++ ) {
		int mine = Tracked( r , i ), fell = mine && ( r->track[i]->smCharInfo.Life[0]<=0 ||
			( r->track[i]->MotionInfo && r->track[i]->MotionInfo->State==CHRMOTION_STATE_DEAD ) );		// its prizes still come
		if ( mine && !fell ) continue;
		if ( fell && e->type==ET_CHEFE ) {			// the Golpe Final: whose blow it was (a pet's is its owner's)
			for ( int k=0; k<r->n; k++ ) {
				rsPLAYINFO *q = FindUserFromName( r->name[k] );
				if ( q && q==(rsPLAYINFO *)r->track[i]->lpExt2 ) lstrcpyn( r->last , r->name[k] , sizeof(r->last) );
			}
		}
		if ( fell ) { r->killed++; r->lastKill = now; }		// a lost one (not fallen) comes again
		r->ntrack--; r->track[i] = r->track[r->ntrack]; r->serial[i] = r->serial[r->ntrack]; i--;
	}
	if ( e->type==ET_TEMPO && r->killed<r->quota && (int)( now-r->stepStart )>90000 ) {
		if ( --r->lives<0 ) { RunOver( r , r->id>TORRE_ID ? u8"O tempo da sala acabou e não há mais vidas. A torre os devolveu ao chão." : u8"O tempo da sala acabou e não há mais vidas. A masmorra fechou." ); return; }
		Tell( r , u8"O tempo da sala acabou: perderam uma vida e a sala recomeça." );
		Clear( r ); BeginStep( r , m , r->step );
	}
	// stepStart is 3 s ahead when a room begins: signed, or the survival room would end (and the timed one take a life) at once
	int done = e->type==ET_RESISTIR ? (int)( now-r->stepStart )>e->n*1000 : r->killed>=r->quota;
	if ( done && !r->nextAt ) {
		Clear( r );
		if ( r->step+1>=m->steps || e->type==ET_CHEFE ) { Finish( r ); return; }
		r->nextAt = now+8000;			// time to pick up what fell
		Tell( r , u8"Sala limpa! A próxima em 8 segundos." );
	}
	if ( r->nextAt ) {
		if ( (int)( now-r->nextAt )<0 ) { RunState( r , r->phase , 0 , 0 , 0 ); return; }
		r->nextAt = 0;
		BeginStep( r , m , r->step+1 );
		r->stepStart = r->lastKill = now+3000;
		for ( int k=0; k<n; k++ ) Warp( here[k] , m->field , m->et[r->step].x , m->et[r->step].z );
		RunState( r , r->phase , 0 , 0 , 0 );
		return;
	}
	if ( r->phase==3 && r->id>TORRE_ID ) BossGifts( r , m , in , now );
	if ( in && (int)( now-r->stepStart )>=0 ) {		// 3 s for the screen after a new room
		int need = r->quota-r->killed-r->ntrack;
		if ( e->type==ET_CHEFE ) {
			if ( !r->ntrack ) {
				smCHAR *c = Spawn( r , m , in , m->runBoss , 80 );
				if ( c && ( !r->prize || r->over ) ) c->smMonsterInfo.FallItemCount = 0;		// past the day's prizes, or training
				if ( c && r->id>TORRE_ID ) {
					r->bars = r->allBars = m->torre.bars+( r->n-1 )/2; r->fury = 0;		// 3 or 4 people: one more, 5 or 6: two
					for ( int i=0; i<2; i++ ) { r->attack[i] = c->smCharInfo.Attack_Damage[i]; r->skill[i] = c->smMonsterInfo.SkillDamage[i]; }
					r->guards = 0; r->rage = now+40000; r->call = now+20000;
					char t[260]; int g = m->torre.gift;
					wsprintf( t , u8"%s:%s%s%s%s" , m->boss , g&GIFT_SHIELD ? u8" os guardas o protegem, derrube-os primeiro." : "" , g&GIFT_HEAL ? u8" enquanto houver guardas, ele se cura." : "" ,
						g&GIFT_RAGE ? u8" quanto mais a luta demora, mais forte ele bate." : "" , g&GIFT_CALL ? u8" ele não para de chamar guardas." : "" );
					if ( g ) Tell( r , t );
				}
			}
		}
		else if ( e->type==ET_RESISTIR ) {
			if ( r->ntrack<=2 ) for ( int i=0; i<Scaled( r , 5 ); i++ ) Spawn( r , m , in , NULL , 260 );
		}
		else if ( e->type==ET_ONDA ) {
			int wave = ( r->quota+2 )/3;
			if ( r->ntrack<=1 ) for ( int i=0; i<wave && i<need; i++ ) Spawn( r , m , in , NULL , 260 );
		}
		else {
			if ( !r->ntrack && need>0 ) {
				for ( int i=0; i<need; i++ ) {
					smCHAR *c = Spawn( r , m , in , NULL , 280 );
					if ( c && e->type==ET_GUARDIAO && !r->elite ) {		// the guardian: three times the life
						r->elite = 1;
						int life = c->smCharInfo.Life[1]*( r->id>TORRE_ID ? 5 : 3 );		// the field holds 32767: above it the guardian came out weak
						c->smCharInfo.Life[0] = c->smCharInfo.Life[1] = (short)( life>32000 ? 32000 : life );
					}
				}
			}
		}
		if ( r->ntrack && now-r->lastKill>25000 ) {		// stuck somewhere: they come to the group
			for ( int i=0; i<r->ntrack; i++ ) if ( Tracked( r , i ) ) {
				smCHAR *c = r->track[i];
				c->pX = in->Position.x + ( rand()%121-60 )*fONE; c->pY = in->Position.y; c->pZ = in->Position.z + ( rand()%121-60 )*fONE;
			}
			r->lastKill = now;
		}
	}
	RunState( r , r->phase , 0 , 0 , 0 );
}

// every server timer (OnSever.cpp, beside Mare_Tick)
void Masmorras_Tick()
{
	static DWORD last = 0, run = 0; DWORD now = GetTickCount(); int day = Today;
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ ) if ( r->on && r->phase==3 && r->id>TORRE_ID ) { sMS *m = Find( r->id ); if ( m ) BossBars( r , m ); }
	if ( now-run<1000 ) return;
	run = now;
	CheckLoad();
	for ( sRUN *r=Runs; r<Runs+RUN_MAX; r++ ) if ( r->on ) RunStep( r , now );
	if ( now-last<3000 ) return;
	last = now;
	CheckDay();								// at midnight: yesterday's champions
	if ( day>=0 && day!=Today ) for ( int i=0; i<CONNECTMAX; i++ ) PayNow( &rsPlayInfo[i] );
}
int Masmorras_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->lpsmSock || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/diarias_dados" ) ) { CheckLoad(); CheckDay(); PayNow( p ); return FALSE; }		// the page asks as he comes in
	if ( !strncmp( szChatCommand , "/masmorras_dados" , 16 ) ) { CheckLoad(); SendList( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/masmorra_entrar " , 17 ) ) { CheckLoad(); Challenge( p , atoi( szChatCommand+17 ) ); return TRUE; }
	if ( !strncmp( szChatCommand , "/masmorra_caca " , 15 ) ) {		// the open map, only where the dungeon's map is also a levelling map
		CheckLoad();
		sMS *m = Find( atoi( szChatCommand+15 ) );
		if ( m && m->id<10 && !RunOf( p->smCharInfo.szName ) ) Enter( p , m->id , m->x , m->z );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/masmorra_desafio " , 18 ) ) { CheckLoad(); Challenge( p , atoi( szChatCommand+18 ) ); return TRUE; }
	if ( !lstrcmpi( szChatCommand , "/masmorra_pular" ) && Aura_IsGm( p ) ) {		// a GM's training: the room is done, on to the next
		sRUN *r = RunOf( p->smCharInfo.szName );
		if ( r && r->phase==2 ) { r->killed = r->quota; r->stepStart = GetTickCount()-600000; }
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/masmorra_desistir" , 18 ) ) {
		sRUN *r = RunOf( p->smCharInfo.szName );
		if ( r ) RunOver( r , r->id>TORRE_ID ? "Andar abandonado." : "Masmorra abandonada." );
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
