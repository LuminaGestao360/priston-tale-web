// Captura.cpp - the lost animals: pets of the class Raro and Prime that turn up on the maps at fixed hours, for each
// player to win the trust of. See captura.md. The young ones that fall from the monsters go on as before (Pets.cpp).
//
// Every CP_EVERY minutes of the clock three animals come at once, one for each part of the world (CP_LOW, CP_MID: Raro;
// CP_HIGH: Prime), and stay "fica" minutes. Which, where and on which spot comes only from the day and the hour, so a
// server that restarts has the same ones. An animal is no monster: nobody can hit it, and it is not in the server's
// world at all. The game of each player draws it (Pet.cpp, "the lost ones") and each has his own chance: whoever comes
// first takes nothing from the others.
//
// The guizo (a little bell): one is spent on every try. It comes only from the game: hunting (one for so many monsters)
// and one a day from the keepers of the Refugio. It is not an item of the bag and is never for sale.
//
// The try: a pointer runs round a ring and the player touches when it is over the bright arc. The server draws the
// arcs, the page (captura.js in the site) shows them and sends when he touched, and the server judges by the same sum.
// So many hits and the animal is his: a new pet, or a star for the one he has. Missing too often it runs off a little; a
// new try begins with half the trust already won. After so many tries it leaves, for him alone.
//
// Captura.txt (server folder, not needed; read again every 5 minutes) changes the numbers, see captura.md.
// DataServer\Captura\<nn>\<account>.txt:  day won prime gift / guizos hunted started / slot, and tries and trust of the three
//
// Commands and answers (after #PTDAILY|CAP|):
//   /captura_dados       S|minutes till the next;minutes these stay (0: none here);guizos;most guizos;hunted;monsters for one;won today;most;prime won;most prime;1 = today's gift is waiting
//                        B|part;kind;map file;level;x;z;state           for each: 0 it will come, 1 it is here, 2 won, 3 it left him
//                        Z
//   /captura_chamar N    J|part;kind;hits needed;misses allowed;trust to begin with|start:width:ms,...      or R|ERR|text
//   /captura_toque N MS  T|hits;misses left;1 hit        then   W|kind;1 new, 2 a star     or   L|part;tries left
//   /captura_sair        gives this try up: L
//   by themselves        A|part;kind;map;minutes   they are coming     R|OK|text
//   /captura_gm ja       a GM: a new three, now; /captura_gm guizos
// To the game, with the pets of the map (Pets_SendMap):   #PTPET|+|part;kind;x;z
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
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
#include "..\\sinbaram\\sinPetBonus.h"
#include "onserver.h"
#include "Guarda.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
extern DWORD dwPlayServTime;
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp
const char *Pets_KindName( int kind );					// Pets.cpp
int Pets_CanWin( rsPLAYINFO *p , int kind );
int Pets_Win( rsPLAYINFO *p , int kind );
void Pets_SendMap( rsPLAYINFO *p );

#define CP_EVERY	30			// minutes; a divisor of 60
#define CP_SLOTS	3
enum { CP_LOW, CP_MID, CP_HIGH };
#define CP_NEAR		260			// steps from him to it, to ring the bell...
#define CP_FAR		700			// ...and to go on
#define CP_ROUNDS	12
#define CP_SILENCE	30000		// a try with no answer for so long is over

// The maps they get lost in: file, level a character should have there, name (Windows-1252). Those anybody of the level
// can walk into, one of each place (no towers, no boss's own room, no dungeon that charges to enter)
static const struct sCP_MAP { int part; const char *file; int level; const char *name; } Map[] = {
	{ CP_LOW , "fore-2" , 8 , "Floresta de Bambu" },
	{ CP_LOW , "forever-fall-02" , 9 , "Vale da Tranquilidade" },
	{ CP_LOW , "forever-fall-03" , 9 , "Terra do Crep\372sculo" },
	{ CP_LOW , "fore-3" , 12 , "Floresta Ac\341cia" },
	{ CP_LOW , "forever-fall-04" , 16 , "Floresta dos Esp\355ritos" },
	{ CP_LOW , "ruin-4" , 14 , "Ref\372gio dos Anci\365es" },
	{ CP_LOW , "ruin-3" , 20 , "Castelo dos Perdidos" },
	{ CP_LOW , "ruin-2" , 24 , "Vila Ruinen" },
	{ CP_LOW , "ruin-1" , 30 , "Terra Amaldi\347oada" },
	{ CP_MID , "de-1" , 36 , "Terra Esquecida" },
	{ CP_MID , "de-2" , 45 , "O\341sis" },
	{ CP_MID , "dun-1" , 45 , "Pris\343o Antiga 1" },
	{ CP_MID , "dun-2" , 50 , "Pris\343o Antiga 2" },
	{ CP_MID , "de-3" , 55 , "Campo de Batalha dos Anci\365es" },
	{ CP_MID , "tcave" , 55 , "Caverna dos Cogumelos" },
	{ CP_MID , "mcave" , 55 , "Caverna das Abelhas" },
	{ CP_MID , "de-4" , 60 , "Terra Proibida" },
	{ CP_MID , "dun-3" , 60 , "Pris\343o Antiga 3" },
	{ CP_MID , "dcave" , 65 , "Santu\341rio Sombrio" },
	{ CP_MID , "greedy" , 76 , "Lago da Gan\342ncia" },
	{ CP_HIGH , "ice1" , 95 , "Vale de Gallubia" },
	{ CP_HIGH , "ice_2" , 100 , "Santu\341rio Congelado" },
	{ CP_HIGH , "lostisland" , 102 , "Ilha Perdida" },
	{ CP_HIGH , "lost_temple" , 105 , "Templo Perdido" },
	{ CP_HIGH , "mine-1" , 114 , "Mina de Gelo" },
	{ CP_HIGH , "ancientw" , 117 , "Arma Ancestral" },
	{ CP_HIGH , "seaa" , 120 , "Mar do Abismo" },
	{ CP_HIGH , "heartoffire" , 127 , "Cora\347\343o de Fogo" },
	{ CP_HIGH , "crystalnest" , 130 , "Ninho de Cristal" },
	{ CP_HIGH , "landofnurwn" , 135 , "Terra de Nurwn" },
	{ CP_HIGH , "oblivion" , 140 , "Praia do Esquecimento" },
};
#define CP_MAPS	(int)( sizeof(Map)/sizeof(Map[0]) )

struct sCP_CFG { int on, stay, warn, day, prime, tries, monsters, most, first, gift; };
static sCP_CFG *Config()
{
	static sCP_CFG c; static DWORD dwRead = 0; static int read = 0;
	char line[160], k[32]; int v; FILE *fp;
	if ( read && GetTickCount()-dwRead<300000 ) return &c;
	read = 1; dwRead = GetTickCount();
	c.on = 1; c.stay = 12; c.warn = 10; c.day = 2; c.prime = 1; c.tries = 3; c.monsters = 250; c.most = 5; c.first = 3; c.gift = 1;
	fp = fopen( "Captura.txt" , "r" );
	if ( !fp ) return &c;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%31s %d" , k , &v )!=2 || v<0 || v>100000 ) continue;
		if ( !lstrcmpi( k , "ligado" ) ) c.on = v;
		else if ( !lstrcmpi( k , "fica" ) && v>=2 && v<=CP_EVERY-1 ) c.stay = v;
		else if ( !lstrcmpi( k , "aviso" ) && v<CP_EVERY ) c.warn = v;
		else if ( !lstrcmpi( k , "por_dia" ) ) c.day = v;
		else if ( !lstrcmpi( k , "prime_por_dia" ) ) c.prime = v;
		else if ( !lstrcmpi( k , "tentativas" ) && v>=1 ) c.tries = v;
		else if ( !lstrcmpi( k , "guizo_monstros" ) ) c.monsters = v;
		else if ( !lstrcmpi( k , "guizo_maximo" ) && v>=1 ) c.most = v;
		else if ( !lstrcmpi( k , "guizo_inicio" ) ) c.first = v;
		else if ( !lstrcmpi( k , "guizo_refugio" ) ) c.gift = v;
	}
	fclose( fp );
	return &c;
}

// ---- the three of now ----
struct sCP_ONE { int kind, map, field, x, z; };		// kind 0: none (its map is not open on this server)
static int Extra = 0;				// a GM asked for another three
static int ForcedSlot = -1;			// and they are here until this slot ends
static sCP_ONE Now[CP_SLOTS];		// what One() gives, kept

static int DayCode( SYSTEMTIME *st )	{ return st->wYear*10000+st->wMonth*100+st->wDay; }
static unsigned Mix( unsigned h , unsigned v )
{
	for ( int i=0; i<4; i++ ) { h = ( h^( v&255 ) )*16777619u; v >>= 8; }
	h ^= h>>15; h *= 2246822519u; h ^= h>>13;
	return h;
}

static STG_AREA *AreaOf( const char *file )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i]; char key[48]; int n = 0;
		if ( !a->lpStage || !a->lpField ) continue;
		const char *b = a->lpField->szName;
		for ( const char *s=b; *s; s++ ) if ( *s=='\\' || *s=='/' ) b = s+1;
		while ( b[n] && b[n]!='.' && n<47 ) { key[n] = b[n]; n++; }
		key[n] = 0;
		if ( !lstrcmpi( key , file ) ) return a;
	}
	return NULL;
}

// A spot where monsters are born, for the ground is good there; of six picked, the one with the fewest others around
static int Spot( STG_AREA *a , unsigned h , int *x , int *z )
{
	int on[STG_START_POINT_MAX], n = 0, best = 1<<30;
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].x || a->StartPoint[i].z ) on[n++] = i;		// (a closed one too: the hidden merchants close some for the day)
	if ( !n ) return FALSE;
	for ( int k=0; k<6; k++ ) {
		h = Mix( h , k );
		STG_START_POINT *s = &a->StartPoint[on[h%n]]; int near_ = 0;
		for ( int i=0; i<n; i++ ) if ( abs( a->StartPoint[on[i]].x-s->x )<400 && abs( a->StartPoint[on[i]].z-s->z )<400 ) near_++;
		if ( near_<best ) { best = near_; *x = s->x; *z = s->z; }
	}
	return TRUE;
}

static void One( unsigned slot , int part , int not_ , sCP_ONE *o )			// not_: the one that is already in another part
{
	unsigned h = Mix( Mix( 2166136261u , slot ) , part*7+1 ); int count = 0;
	ZeroMemory( o , sizeof(*o) );
	for ( int i=0; i<CP_MAPS; i++ ) if ( Map[i].part==part ) count++;
	int first = 0; while ( Map[first].part!=part ) first++;
	for ( int k=0; k<count; k++ ) {			// a map this server does not open: the next one
		int m = first+( h+k )%count;
		STG_AREA *a = AreaOf( Map[m].file );
		if ( !a || !Spot( a , h , &o->x , &o->z ) ) continue;
		o->map = m; o->field = a->lpField->FieldCode;
		h = Mix( h , 99 ); count = 0;
		int want = part==CP_HIGH ? PET_PRIME : PET_RARO;
		for ( int i=PET_STARTERS+1; i<=PET_KINDS; i++ ) if ( sinPetBonus[i].Rarity==want && i!=not_ ) count++;
		if ( !count ) return;
		h %= count;
		for ( int i=PET_STARTERS+1; i<=PET_KINDS; i++ ) if ( sinPetBonus[i].Rarity==want && i!=not_ && !h-- ) { o->kind = i; break; }
		return;
	}
}

// The three of a slot (its number grows for ever), and how many minutes to its beginning (negative: they came so long ago)
static int SlotOf( int *minute )
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	*minute = st.wMinute%CP_EVERY;
	int y = st.wYear, m = st.wMonth;			// days since the year 0, with the year beginning in March
	if ( m<3 ) { y--; m += 12; }
	int day = 365*y + y/4 - y/100 + y/400 + ( 153*( m-3 )+2 )/5 + st.wDay;
	return ( day-730000 )*( 24*60/CP_EVERY ) + ( st.wHour*60+st.wMinute )/CP_EVERY;
}

static unsigned Seed( int slot )	{ return (unsigned)( slot*8 + ( slot==ForcedSlot ? Extra&7 : 0 ) ); }		// what a player's tries are written under

// The ones to show now: those that are here, or else the next three. here: minutes they still stay, 0 = not here yet
static sCP_ONE *Shown( unsigned *seed , int *here , int *next )
{
	static unsigned Made = 0; static int made = FALSE;
	int minute, slot = SlotOf( &minute ), stay = Config()->stay;
	*next = CP_EVERY-minute;
	*here = slot==ForcedSlot ? CP_EVERY-minute : minute<stay ? stay-minute : 0;
	if ( !*here ) slot++;
	*seed = Seed( slot );
	if ( !made || Made!=*seed ) { made = TRUE; Made = *seed; for ( int i=0; i<CP_SLOTS; i++ ) One( *seed , i , i ? Now[i-1].kind : 0 , &Now[i] ); }
	return Now;
}

// ---- what an account has ----
struct sCP_MINE {
	char id[32]; int dirty; DWORD dwSaved;
	int day, won, prime, gift, guizos, hunted, begun;
	unsigned seed; int tries[CP_SLOTS], trust[CP_SLOTS], done[CP_SLOTS];
	// the try going on
	int on, part, kind, need, left, hits, round; sCP_ONE at; int start[CP_ROUNDS], width[CP_ROUNDS], ms[CP_ROUNDS];
	DWORD dwBegan, dwLast, spent;
};
static sCP_MINE Mine[CONNECTMAX];

static void FileOf( const char *id , char *out )
{
	unsigned h = 0; char safe[40]; int n = 0;
	for ( const char *q=id; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)tolower( (unsigned char)*q );
		h = h*31 + c;
		safe[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	safe[n] = 0;
	CreateDirectory( "DataServer\\Captura" , NULL );
	wsprintf( out , "DataServer\\Captura\\%02d" , h%100 );
	CreateDirectory( out , NULL );
	wsprintf( out , "DataServer\\Captura\\%02d\\%s.txt" , h%100 , safe );
}

static int Save( sCP_MINE *m )
{
	char file[128], temp[140]; FILE *fp;
	if ( !m->id[0] ) return FALSE;
	FileOf( m->id , file );
	wsprintf( temp , "%s.tmp" , file );
	fp = fopen( temp , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d %d %d\n%d %d %d\n%u" , m->day , m->won , m->prime , m->gift , m->guizos , m->hunted , m->begun , m->seed );
	for ( int i=0; i<CP_SLOTS; i++ ) fprintf( fp , " %d %d %d" , m->tries[i] , m->trust[i] , m->done[i] );
	fprintf( fp , "\n" );
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	if ( !ok ) { DeleteFile( temp ); return FALSE; }
	if ( !Guarda_Trocar( temp , file ) ) return FALSE;
	m->dirty = 0; m->dwSaved = GetTickCount();
	return TRUE;
}

static int Ready( rsPLAYINFO *p )	{ return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

static sCP_MINE *Get( rsPLAYINFO *p )
{
	int slot = Ready( p ) ? (int)( p-rsPlayInfo ) : -1;
	if ( slot<0 || slot>=CONNECTMAX ) return NULL;
	sCP_MINE *m = &Mine[slot];
	if ( lstrcmpi( m->id , p->szID ) ) {
		if ( m->dirty ) Save( m );
		for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Mine[i].id , p->szID ) ) { if ( Mine[i].dirty ) Save( &Mine[i] ); Mine[i].id[0] = 0; }
		ZeroMemory( m , sizeof(*m) );
		lstrcpyn( m->id , p->szID , sizeof(m->id) );
		m->dwSaved = GetTickCount();
		char file[128]; FILE *fp;
		FileOf( m->id , file );
		fp = fopen( file , "r" );
		if ( fp ) {
			if ( fscanf( fp , "%d %d %d %d %d %d %d %u" , &m->day , &m->won , &m->prime , &m->gift , &m->guizos , &m->hunted , &m->begun , &m->seed )!=8 ) m->begun = m->guizos = m->hunted = 0;
			else for ( int i=0; i<CP_SLOTS; i++ ) if ( fscanf( fp , "%d %d %d" , &m->tries[i] , &m->trust[i] , &m->done[i] )!=3 ) break;
			fclose( fp );
		}
		if ( !m->begun ) { m->begun = 1; m->guizos = Config()->first; m->dirty = 1; }
		if ( m->guizos<0 ) m->guizos = 0;
	}
	SYSTEMTIME st;
	GetLocalTime( &st );
	if ( m->day!=DayCode( &st ) ) { m->day = DayCode( &st ); m->won = m->prime = m->gift = 0; m->dirty = 1; }
	return m;
}

static void Fresh( sCP_MINE *m , unsigned seed )		// other animals: the tries begin again
{
	if ( m->seed==seed ) return;
	m->seed = seed;
	for ( int i=0; i<CP_SLOTS; i++ ) m->tries[i] = m->trust[i] = m->done[i] = 0;
}

// ---- answers ----
static const char *Utf8( const char *s , char *out )
{
	int n = 0;
	for ( ; *s; s++ ) {
		unsigned char c = (unsigned char)*s;
		if ( c<128 ) out[n++] = (char)c;
		else { out[n++] = (char)( 0xC0|( c>>6 ) ); out[n++] = (char)( 0x80|( c&63 ) ); }
	}
	out[n] = 0;
	return out;
}

static void Result( rsPLAYINFO *p , int ok , const char *text )		// Windows-1252
{
	char msg[256], page[400];
	wsprintf( msg , "#PTDAILY|CAP|R|%s|%.220s" , ok ? "OK" : "ERR" , Utf8( text , page ) );
	SendQuickMessage2( p , msg );
}

static int StateOf( sCP_MINE *m , int part , int here )
{
	return !here ? 0 : m->done[part] ? 2 : m->tries[part]>=Config()->tries ? 3 : 1;
}

static void SendData( rsPLAYINFO *p , sCP_MINE *m )
{
	char msg[256]; sCP_CFG *c = Config(); unsigned seed; int here, next;
	if ( c->on ) {
		sCP_ONE *o = Shown( &seed , &here , &next );
		if ( here ) Fresh( m , seed );
		wsprintf( msg , "#PTDAILY|CAP|S|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , next , here , m->guizos , c->most , m->hunted , c->monsters , m->won , c->day , m->prime , c->prime , c->gift && !m->gift );
		SendQuickMessage2( p , msg );
		for ( int i=0; i<CP_SLOTS; i++ ) if ( o[i].kind ) {
			wsprintf( msg , "#PTDAILY|CAP|B|%d;%d;%s;%d;%d;%d;%d" , i , o[i].kind , Map[o[i].map].file , Map[o[i].map].level , o[i].x , o[i].z , StateOf( m , i , here ) );
			SendQuickMessage2( p , msg );
		}
	}
	SendQuickMessage2( p , "#PTDAILY|CAP|Z" );
}

// Pets.cpp, after the pets of the map: the lost ones that are here for him
void Captura_SendMap( rsPLAYINFO *p )
{
	char msg[80]; unsigned seed; int here, next; sCP_MINE *m = Config()->on ? Get( p ) : NULL;
	if ( !m ) return;
	sCP_ONE *o = Shown( &seed , &here , &next );
	if ( !here ) return;
	Fresh( m , seed );
	for ( int i=0; i<CP_SLOTS; i++ ) {
		if ( !o[i].kind || o[i].field!=(int)p->Position.Area || StateOf( m , i , here )!=1 ) continue;
		wsprintf( msg , "#PTPET|+|%d;%d;%d;%d" , i , o[i].kind , o[i].x , o[i].z );
		SendQuickMessage2( p , msg );
	}
}

// ---- the try ----
static int Away( rsPLAYINFO *p , sCP_ONE *o , int most )
{
	__int64 x = ( p->Position.x>>FLOATNS )-o->x, z = ( p->Position.z>>FLOATNS )-o->z;
	return (int)p->Position.Area!=o->field || x*x+z*z>(__int64)most*most;
}

static void Lost( rsPLAYINFO *p , sCP_MINE *m )
{
	char msg[80]; int part = m->part, left = Config()->tries-m->tries[part];
	m->on = FALSE;
	m->trust[part] = m->hits/2;			// it remembers half of it
	Save( m );
	wsprintf( msg , "#PTDAILY|CAP|L|%d;%d" , part , left<0 ? 0 : left );
	SendQuickMessage2( p , msg );
	if ( left<=0 ) Pets_SendMap( p );
	SendData( p , m );
}

static void WonIt( rsPLAYINFO *p , sCP_MINE *m )
{
	char msg[200]; int kind = m->kind, how;
	m->on = FALSE;
	how = Pets_Win( p , kind );
	if ( !how ) {						// not written: the bell comes back, and the trust stays
		m->tries[m->part]--; m->guizos++; m->trust[m->part] = m->need-1;
		if ( !Save( m ) ) m->dirty = 1;
		wsprintf( msg , "#PTDAILY|CAP|L|%d;%d" , m->part , Config()->tries-m->tries[m->part] );
		SendQuickMessage2( p , msg );
		Result( p , FALSE , "N\343o consegui guardar agora. O guizo voltou para voc\352: tente de novo." );
		return;
	}
	m->done[m->part] = 1; m->trust[m->part] = 0;
	m->won++;
	if ( sinPetBonus[kind].Rarity==PET_PRIME ) m->prime++;
	if ( !Save( m ) ) m->dirty = 1;
	wsprintf( msg , "#PTDAILY|CAP|W|%d;%d" , kind , how );
	SendQuickMessage2( p , msg );
	SendData( p , m );
	Pets_SendMap( p );
}

static void Call( rsPLAYINFO *p , sCP_MINE *m , int part )
{
	char msg[256]; sCP_CFG *c = Config(); unsigned seed; int here, next, gm = Aura_IsGm( p );
	if ( !c->on || part<0 || part>=CP_SLOTS || m->on ) return;
	sCP_ONE *o = Shown( &seed , &here , &next )+part;
	if ( here ) Fresh( m , seed );
	int state = StateOf( m , part , here ), prime = sinPetBonus[o->kind].Rarity==PET_PRIME;
	if ( !o->kind || state==0 || state==3 ) { Result( p , FALSE , "Ele j\341 foi embora. Logo aparece outro." ); return; }
	if ( state==2 ) { Result( p , FALSE , "Este j\341 confia em voc\352." ); return; }
	if ( Away( p , o , CP_NEAR ) ) { Result( p , FALSE , "Chegue mais perto dele para tocar o guizo." ); return; }
	if ( !Pets_CanWin( p , o->kind ) ) { Result( p , FALSE , "O seu j\341 tem as 5 estrelas. Deixe este para outra pessoa." ); return; }
	if ( !gm && m->won>=c->day ) { Result( p , FALSE , "Voc\352 j\341 levou os animais de hoje. Amanh\343 tem mais." ); return; }
	if ( !gm && prime && m->prime>=c->prime ) { Result( p , FALSE , "Voc\352 j\341 levou um Prime hoje. Amanh\343 tem mais." ); return; }
	if ( m->guizos<1 ) { Result( p , FALSE , "Voc\352 est\341 sem guizos. Ganhe mais ca\347ando, ou pe\347a o de hoje no Ref\372gio." ); return; }
	m->guizos--; m->tries[part]++;
	if ( !Save( m ) ) { m->guizos++; m->tries[part]--; Result( p , FALSE , "N\343o consegui guardar agora. Tente de novo." ); return; }
	m->on = TRUE; m->part = part; m->kind = o->kind; m->at = *o;
	m->need = prime ? 7 : 5; m->left = 3; m->round = 0;
	m->hits = m->trust[part]<m->need ? m->trust[part] : m->need-1;
	m->dwBegan = m->dwLast = GetTickCount(); m->spent = 0;
	wsprintf( msg , "#PTDAILY|CAP|J|%d;%d;%d;%d;%d|" , part , m->kind , m->need , m->left , m->hits );
	for ( int i=0; i<CP_ROUNDS; i++ ) {			// each round a little narrower and quicker
		int hard = i<m->need ? i : m->need;
		m->width[i] = ( prime ? 58 : 72 )-hard*( prime ? 4 : 5 );
		m->ms[i] = ( prime ? 1900 : 2200 )-hard*( prime ? 90 : 100 );
		m->start[i] = 70+rand()%( 350-70-m->width[i] );		// never right where the pointer begins
		wsprintf( msg+lstrlen( msg ) , "%d:%d:%d," , m->start[i] , m->width[i] , m->ms[i] );
	}
	SendQuickMessage2( p , msg );
}

// He touched "ms" after round "n" began on his screen
static void Touch( rsPLAYINFO *p , sCP_MINE *m , int n , int ms )
{
	char msg[80]; DWORD now = GetTickCount();
	if ( !m->on || n!=m->round || n<0 || n>=CP_ROUNDS || ms<0 ) return;
	if ( ms>20000 ) ms = 20000;
	m->spent += ms;
	int angle = (int)( (__int64)ms*360/m->ms[n]%360 );
	int hit = ms<m->ms[n]*3 && angle>=m->start[n] && angle<=m->start[n]+m->width[n];		// three times round, then it loses interest
	if ( now-m->dwBegan+1500<m->spent ) hit = FALSE;			// more time than has passed
	m->dwLast = now; m->round++;
	if ( hit ) m->hits++; else m->left--;
	wsprintf( msg , "#PTDAILY|CAP|T|%d;%d;%d" , m->hits , m->left , hit );
	SendQuickMessage2( p , msg );
	if ( m->hits>=m->need ) WonIt( p , m );
	else if ( m->left<=0 || m->round>=CP_ROUNDS ) Lost( p , m );
}

// ---- the guizos ----
void Captura_OnKill( rsPLAYINFO *p , smCHAR *c )
{
	sCP_CFG *g = Config(); sCP_MINE *m;
	if ( !g->on || g->monsters<1 || !c || !c->lpExt1 || c->lpMasterPlayInfo || !c->smMonsterInfo.FallItemCount ) return;
	if ( c->smCharInfo.Level+30<p->smCharInfo.Level || !( m = Get( p ) ) || m->guizos>=g->most ) return;
	m->dirty = 1;
	if ( ++m->hunted<g->monsters ) return;
	m->hunted = 0; m->guizos++;
	if ( Save( m ) ) SendData( p , m );
	char msg[120];
	wsprintf( msg , "> Voc\352 achou um guizo! Agora tem %d. Serve para chamar os animais perdidos." , m->guizos );
	SendQuickMessage2( p , msg );
}

void Captura_OnRefuge( rsPLAYINFO *p )		// Pets.cpp: a keeper was clicked
{
	sCP_CFG *g = Config(); sCP_MINE *m = g->on ? Get( p ) : NULL; char msg[120];
	if ( !m || !g->gift || m->gift || m->guizos>=g->most ) return;
	m->gift = 1; m->guizos++;
	if ( !Save( m ) ) { m->gift = 0; m->guizos--; return; }
	wsprintf( msg , "O guizo de hoje \351 seu, presente do Ref\372gio. Agora voc\352 tem %d." , m->guizos );
	Result( p , TRUE , msg );
	SendData( p , m );
}

// ---- once per timer tick (OnSever.cpp) ----
static void Tell( rsPLAYINFO *p , sCP_ONE *o , int minutes )		// the one nearest to his level; the others are in the window
{
	char msg[256]; int best = -1;
	for ( int i=0; i<CP_SLOTS; i++ ) if ( o[i].kind && ( best<0 || Map[o[i].map].level<=p->smCharInfo.Level ) ) best = i;
	if ( best<0 || p->smCharInfo.Level+2<Map[o[best].map].level ) return;		// a beginner cannot go there yet
	if ( minutes ) wsprintf( msg , "> Um animal perdido (%s) vai aparecer em %d minutos: %s." , Pets_KindName( o[best].kind ) , minutes , Map[o[best].map].name );
	else wsprintf( msg , "> Um animal perdido (%s) apareceu: %s. Leve um guizo." , Pets_KindName( o[best].kind ) , Map[o[best].map].name );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|CAP|A|%d;%d;%s;%d" , best , o[best].kind , Map[o[best].map].file , minutes );
	SendQuickMessage2( p , msg );
}

void Captura_Tick()
{
	static DWORD last = 0; static int told = -1, came = -1, gone = -1, begun = FALSE;
	DWORD now = GetTickCount(); sCP_CFG *c = Config();
	if ( now-last<1000 ) return;
	last = now;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		sCP_MINE *m = &Mine[i]; rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !m->id[0] ) continue;
		int here = Ready( p ) && !lstrcmpi( p->szID , m->id );
		if ( m->on ) {
			if ( !here ) { m->on = FALSE; m->trust[m->part] = m->hits/2; m->dirty = 1; }
			else if ( now-m->dwLast>CP_SILENCE || p->smCharInfo.Life[0]<=0 || Away( p , &m->at , CP_FAR ) ) Lost( p , m );
		}
		if ( m->dirty && ( !here || now-m->dwSaved>60000 ) ) Save( m );
		if ( !here && !m->dirty ) m->id[0] = 0;
	}
	if ( !c->on ) return;
	unsigned seed; int here, next; sCP_ONE *o = Shown( &seed , &here , &next );
	if ( !begun ) { begun = TRUE; if ( here ) came = (int)seed; else if ( next<c->warn ) told = (int)seed; gone = (int)seed; }		// the server has just opened: no notice in the middle
	if ( here ? came!=(int)seed : c->warn && next<=c->warn && told!=(int)seed ) {
		if ( here ) came = (int)seed; else told = (int)seed;
		for ( int i=0; i<CONNECTMAX; i++ ) {
			rsPLAYINFO *p = &rsPlayInfo[i]; sCP_MINE *m = Ready( p ) ? Get( p ) : NULL;
			if ( !m ) continue;
			Tell( p , o , here ? 0 : next );
			SendData( p , m );
			for ( int k=0; k<CP_SLOTS && here; k++ ) if ( o[k].kind && o[k].field==(int)p->Position.Area ) { Pets_SendMap( p ); break; }
		}
	}
	if ( gone!=(int)seed ) {					// those of before have left: off the screens, and the marks off the maps
		gone = (int)seed;
		if ( !here ) for ( int i=0; i<CONNECTMAX; i++ ) {
			sCP_MINE *m = Ready( &rsPlayInfo[i] ) ? Get( &rsPlayInfo[i] ) : NULL;
			if ( m && !m->on ) { SendData( &rsPlayInfo[i] , m ); Pets_SendMap( &rsPlayInfo[i] ); }
		}
	}
}

int Captura_ChatCommand( rsPLAYINFO *p , char *s )
{
	sCP_MINE *m; int a = 0, b = 0;
	if ( !p || !p->szID[0] || strncmp( s , "/captura" , 8 ) || !( m = Get( p ) ) ) return FALSE;
	if ( !lstrcmpi( s , "/captura_dados" ) ) SendData( p , m );
	else if ( sscanf( s , "/captura_chamar %d" , &a )==1 ) Call( p , m , a );
	else if ( sscanf( s , "/captura_toque %d %d" , &a , &b )==2 ) Touch( p , m , a , b );
	else if ( !lstrcmpi( s , "/captura_sair" ) ) { if ( m->on ) Lost( p , m ); }
	else if ( !strncmp( s , "/captura_gm" , 11 ) && Aura_IsGm( p ) ) {
		if ( strstr( s , "guizos" ) ) { m->guizos = Config()->most; m->won = m->prime = 0; Save( m ); }
		else if ( strstr( s , "ja" ) ) { int minute; ForcedSlot = SlotOf( &minute ); Extra++; }
		SendData( p , m );
	}
	else return FALSE;
	return TRUE;
}
