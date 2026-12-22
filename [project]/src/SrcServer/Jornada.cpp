// Jornada.cpp - "A Mare do Esquecimento": chapters of hunting maps with Bronze / Silver / Gold seals.
// See jornada.md. Server side only.
//
// The server counts, per character, the monsters killed on each map of the Jornada (every monster
// counts, at any level; bosses also count as bosses). Reaching a map's limits gives its seals; a chapter
// is concluded when every map of it has Bronze, and mastered when every map has Gold. The prizes of a
// chapter go to the account's Item Distributor (rsAddPostBoxItem), like the daily chests.
//
// Chapters, maps, limits and prizes come from "Jornada.txt" in the server folder (UTF-8), read again
// every 5 minutes, so they can be changed without compiling or restarting. Progress is kept in
// DataServer\Jornada\<nn>\<character>.txt.
//
// The game page's Jornada window (site jornada.js) gets the data through the missions request
// (/diarias_dados, Daily.cpp): after the daily line, Jornada_SendData whispers lines that start with
// "#PTDAILY|J|", which the web client hands to the page (netplay.cpp). Each line has fewer than 8
// "|" fields, so an older missions window (daily.js) ignores them.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

#define JOR_CAP_MAX		16
#define JOR_MAP_MAX		96
#define JOR_PRIZE_MAX	96
#define JOR_KEYS		4
#define JOR_KILL_MAX	9999999

struct sJORCAP {
	int num;
	char name[64];
	char levels[48];
	char story[220];
};
struct sJORMAP {
	int cap;						// index in Caps
	char key[JOR_KEYS][32];			// stage names (file name without folder and extension); key[0] names the record
	char name[64];
	int need[3];					// monsters for Bronze, Silver, Gold
	int boss[3];					// bosses for Bronze, Silver, Gold
};
struct sJORPRIZE {
	int cap;
	int gold;						// 0 = on concluding (all Bronze), 1 = on mastering (all Gold)
	char code[32];					// item name in GameServer\OpenItem, or TITULO
	char label[96];
};

static sJORCAP Caps[JOR_CAP_MAX];
static sJORMAP Maps[JOR_MAP_MAX];
static sJORPRIZE Prizes[JOR_PRIZE_MAX];
static int CapCount = 0, MapCount = 0, PrizeCount = 0;
static int Loaded = 0;
static DWORD dwLoaded = 0;

// one character's progress
struct sJORREC { char key[32]; int kills, bosses, seal; };
struct sJORPLAYER {
	int firstSeal;					// the "Primeiro Selo" notice was given
	int recCount;
	sJORREC rec[JOR_MAP_MAX];
	int capDone[JOR_CAP_MAX][3];	// [n] = chapter number, concluded, mastered
	int capCount;
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Vip_AddFreeDays( rsPLAYINFO *p , int days , const char *szWhy );		// Vip.cpp

static const char *SealName[4] = { "", "Bronze", "Prata", "Ouro" };

// ---------- text helpers ----------

static char *Trim( char *s )
{
	char *e;
	while ( *s==' ' || *s=='\t' ) s++;
	e = s + lstrlen( s );
	while ( e>s && ( e[-1]==' ' || e[-1]=='\t' || e[-1]=='\r' || e[-1]=='\n' ) ) *--e = 0;
	return s;
}

// splits "a | b | c" in place; returns the number of parts
static int Split( char *s , char **part , int max , char sep )
{
	int n = 0;
	while ( n<max ) {
		char *p = strchr( s , sep );
		part[n++] = s;
		if ( !p ) break;
		*p = 0; s = p+1;
	}
	for ( int i=0; i<n; i++ ) part[i] = Trim( part[i] );
	return n;
}

// the wire uses | and ; as separators
static void Clean( char *s )
{
	for ( ; *s; s++ ) if ( *s=='|' || *s==';' ) *s = ',';
}

// chat lines: the game's chat font has no UTF-8, so accented letters become plain ones
static void Ascii( const char *src , char *dst , int size )
{
	static const char *from = "\xa0\xa1\xa2\xa3\xa4\xa7\xa8\xa9\xaa\xab\xac\xad\xae\xaf\xb2\xb3\xb4\xb5\xb6\xb9\xba\xbb\xbc\x80\x81\x82\x83\x87\x89\x8a\x8d\x93\x94\x95\x9a\x9c";
	static const char *to   = "aaaaaceeeeiiiiooooouuuuAAAACEEIOOOUU";
	int n = 0;
	while ( *src && n<size-1 ) {
		unsigned char c = (unsigned char)*src;
		if ( c==0xC3 && src[1] ) {
			const char *p = strchr( from , src[1] );
			dst[n++] = ( p && src[1] ) ? to[p-from] : '?';
			src += 2;
		}
		else if ( c>=0x80 ) {		// other UTF-8: skip the whole letter
			src++;
			while ( ( (unsigned char)*src & 0xC0 )==0x80 ) src++;
		}
		else dst[n++] = *src++;
	}
	dst[n] = 0;
}

// ---------- Jornada.txt ----------
//   capitulo NUM | NAME | LEVELS | STORY
//   mapa KEY[,KEY...] | NAME | BRONZE SILVER GOLD | BOSS_BRONZE BOSS_SILVER BOSS_GOLD
//   premio concluir|ouro CODE | LABEL          (CODE = item in GameServer\OpenItem, or TITULO)
// "mapa" and "premio" lines belong to the "capitulo" above them. Lines starting with // or # are ignored.
static void Load()
{
	FILE *fp; char line[512];
	dwLoaded = dwPlayServTime; Loaded = 1;
	CapCount = MapCount = PrizeCount = 0;
	fp = fopen( "Jornada.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *s = Trim( line ), *part[6]; int n;
		if ( (unsigned char)s[0]==0xEF && (unsigned char)s[1]==0xBB && (unsigned char)s[2]==0xBF ) s += 3;	// UTF-8 mark
		if ( !s[0] || s[0]=='/' || s[0]=='#' ) continue;
		if ( !_strnicmp( s , "capitulo " , 9 ) && CapCount<JOR_CAP_MAX ) {
			sJORCAP *c = &Caps[CapCount];
			n = Split( s+9 , part , 4 , '|' );
			ZeroMemory( c , sizeof(sJORCAP) );
			c->num = atoi( part[0] );
			if ( c->num<=0 ) continue;
			if ( n>1 ) lstrcpyn( c->name , part[1] , sizeof(c->name) );
			if ( n>2 ) lstrcpyn( c->levels , part[2] , sizeof(c->levels) );
			if ( n>3 ) lstrcpyn( c->story , part[3] , sizeof(c->story) );
			Clean( c->name ); Clean( c->levels ); Clean( c->story );
			CapCount++;
		}
		else if ( !_strnicmp( s , "mapa " , 5 ) && CapCount>0 && MapCount<JOR_MAP_MAX ) {
			sJORMAP *m = &Maps[MapCount]; char *keys[JOR_KEYS]; int k;
			n = Split( s+5 , part , 4 , '|' );
			if ( n<3 ) continue;
			ZeroMemory( m , sizeof(sJORMAP) );
			m->cap = CapCount-1;
			k = Split( part[0] , keys , JOR_KEYS , ',' );
			for ( int i=0; i<k; i++ ) lstrcpyn( m->key[i] , keys[i] , sizeof(m->key[i]) );
			lstrcpyn( m->name , part[1] , sizeof(m->name) );
			Clean( m->name );
			sscanf( part[2] , "%d %d %d" , &m->need[0] , &m->need[1] , &m->need[2] );
			if ( n>3 ) sscanf( part[3] , "%d %d %d" , &m->boss[0] , &m->boss[1] , &m->boss[2] );
			if ( !m->key[0][0] || m->need[0]<=0 ) continue;
			for ( int i=1; i<3; i++ ) if ( m->need[i]<m->need[i-1] ) m->need[i] = m->need[i-1];
			MapCount++;
		}
		else if ( !_strnicmp( s , "premio " , 7 ) && CapCount>0 && PrizeCount<JOR_PRIZE_MAX ) {
			sJORPRIZE *p = &Prizes[PrizeCount]; char kind[32], code[32];
			n = Split( s+7 , part , 2 , '|' );
			if ( sscanf( part[0] , "%31s %31s" , kind , code )!=2 ) continue;
			ZeroMemory( p , sizeof(sJORPRIZE) );
			p->cap = CapCount-1;
			p->gold = ( lstrcmpi( kind , "ouro" )==0 );
			lstrcpyn( p->code , code , sizeof(p->code) );
			lstrcpyn( p->label , n>1 ? part[1] : code , sizeof(p->label) );
			Clean( p->label );
			PrizeCount++;
		}
	}
	fclose( fp );
}

static void CheckLoad()
{
	if ( !Loaded || (dwPlayServTime-dwLoaded)>300000 ) Load();
}

// ---------- the character's file ----------

static void PlayerFile( rsPLAYINFO *lpPlayInfo , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0; char *p;
	for ( p=lpPlayInfo->smCharInfo.szName; *p && n<32; p++ ) {
		unsigned char c = (unsigned char)*p;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Jornada" , NULL );
	wsprintf( szFile , "DataServer\\Jornada\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Jornada\\%02d\\%s.txt" , h%100 , name );
}

static void PlayerLoad( rsPLAYINFO *lpPlayInfo , sJORPLAYER *pl )
{
	char szFile[128], line[160]; FILE *fp;
	ZeroMemory( pl , sizeof(sJORPLAYER) );
	PlayerFile( lpPlayInfo , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='F' ) sscanf( line+1 , "%d" , &pl->firstSeal );
		else if ( line[0]=='M' && pl->recCount<JOR_MAP_MAX ) {
			sJORREC *r = &pl->rec[pl->recCount];
			if ( sscanf( line+1 , "%31s %d %d %d" , r->key , &r->kills , &r->bosses , &r->seal )==4 ) pl->recCount++;
		}
		else if ( line[0]=='C' && pl->capCount<JOR_CAP_MAX ) {
			int *c = pl->capDone[pl->capCount];
			if ( sscanf( line+1 , "%d %d %d" , &c[0] , &c[1] , &c[2] )==3 ) pl->capCount++;
		}
	}
	fclose( fp );
}

static void PlayerSave( rsPLAYINFO *lpPlayInfo , sJORPLAYER *pl )
{
	char szFile[128]; FILE *fp;
	PlayerFile( lpPlayInfo , szFile );
	fp = fopen( szFile , "w" );
	if ( !fp ) return;
	fprintf( fp , "F %d\n" , pl->firstSeal );
	for ( int i=0; i<pl->recCount; i++ )
		fprintf( fp , "M %s %d %d %d\n" , pl->rec[i].key , pl->rec[i].kills , pl->rec[i].bosses , pl->rec[i].seal );
	for ( int i=0; i<pl->capCount; i++ )
		fprintf( fp , "C %d %d %d\n" , pl->capDone[i][0] , pl->capDone[i][1] , pl->capDone[i][2] );
	fclose( fp );
}

static sJORREC *FindRec( sJORPLAYER *pl , const char *key , int add )
{
	for ( int i=0; i<pl->recCount; i++ ) if ( lstrcmpi( pl->rec[i].key , key )==0 ) return &pl->rec[i];
	if ( !add || pl->recCount>=JOR_MAP_MAX ) return NULL;
	sJORREC *r = &pl->rec[pl->recCount++];
	ZeroMemory( r , sizeof(sJORREC) );
	lstrcpyn( r->key , key , sizeof(r->key) );
	return r;
}

static int *FindCap( sJORPLAYER *pl , int num , int add )
{
	for ( int i=0; i<pl->capCount; i++ ) if ( pl->capDone[i][0]==num ) return pl->capDone[i];
	if ( !add || pl->capCount>=JOR_CAP_MAX ) return NULL;
	int *c = pl->capDone[pl->capCount++];
	c[0] = num; c[1] = 0; c[2] = 0;
	return c;
}

// ---------- seals ----------

static int SealOf( sJORMAP *m , int kills , int bosses )
{
	int seal = 0;
	for ( int i=0; i<3; i++ ) if ( kills>=m->need[i] && bosses>=m->boss[i] ) seal = i+1;
	return seal;
}

static int MapSeal( sJORPLAYER *pl , sJORMAP *m )
{
	sJORREC *r = FindRec( pl , m->key[0] , 0 );
	return r ? r->seal : 0;
}

static void Notice( rsPLAYINFO *lpPlayInfo , const char *kind , const char *text )
{
	char msg[256], plain[200];
	wsprintf( msg , "#PTDAILY|J|N|%s;" , kind );
	lstrcpyn( msg+lstrlen( msg ) , text , 240-lstrlen( msg ) );
	SendQuickMessage2( lpPlayInfo , msg );
	Ascii( text , plain , sizeof(plain) );
	wsprintf( msg , "> Jornada: %s" , plain );
	SendQuickMessage2( lpPlayInfo , msg );
}

// a chapter is concluded with Bronze on every map, mastered with Gold on every map
static void CheckChapter( rsPLAYINFO *lpPlayInfo , sJORPLAYER *pl , int cap )
{
	int maps = 0, low = 3; char text[200], doc[128];
	for ( int i=0; i<MapCount; i++ ) {
		if ( Maps[i].cap!=cap ) continue;
		maps++;
		int s = MapSeal( pl , &Maps[i] );
		if ( s<low ) low = s;
	}
	if ( !maps || low<1 ) return;
	int *c = FindCap( pl , Caps[cap].num , 1 );
	if ( !c ) return;
	for ( int gold=0; gold<2; gold++ ) {
		if ( c[1+gold] || low<( gold ? 3 : 1 ) ) continue;
		c[1+gold] = 1;
		Ascii( Caps[cap].name , doc , 60 );
		wsprintf( text , gold ? "Capitulo %d dominado (Ouro em todos os mapas)! Premios no Distribuidor de Itens." :
			"Capitulo %d concluido! Premios no Distribuidor de Itens." , Caps[cap].num );
		lstrcat( doc , gold ? " - Ouro" : " - Jornada" );
		for ( int i=0; i<PrizeCount; i++ ) {
			if ( Prizes[i].cap!=cap || Prizes[i].gold!=gold ) continue;
			if ( lstrcmpi( Prizes[i].code , "TITULO" )==0 ) continue;		// titles are shown from the chapter flags
			rsAddPostBoxItem( lpPlayInfo , Prizes[i].code , doc );
		}
		if ( gold ) Vip_AddFreeDays( lpPlayInfo , 7 , "capitulo dominado" );		// 7 free days of the Passe, once per chapter (capped, Vip.cpp)
		Notice( lpPlayInfo , gold ? "dominado" : "capitulo" , text );
	}
}

static void StageKey( smCHAR *lpChar , char *key , int size )
{
	STG_AREA *lpArea = (STG_AREA *)lpChar->lpExt1;
	char *p, *b; int n = 0;
	key[0] = 0;
	if ( !lpArea || !lpArea->lpField ) return;
	b = p = lpArea->lpField->szName;
	for ( ; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<size-1 ) { key[n] = b[n]; n++; }
	key[n] = 0;
}

// Call when lpPlayInfo's character killed lpChar (OnSever.cpp, where the kill is credited).
void Mural_OnGold( rsPLAYINFO *p , const char *key , const char *mapName );		// Mural.cpp

// the maps of the Jornada, for the Mural: main key and display name; 0 when i is past the last map
int Jornada_MapInfo( int i , char *key , int ksize , char *name , int nsize )
{
	CheckLoad();
	if ( i<0 || i>=MapCount ) return 0;
	lstrcpyn( key , Maps[i].key[0] , ksize );
	lstrcpyn( name , Maps[i].name , nsize );
	return 1;
}

void Jornada_OnKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	char key[48], text[200]; sJORPLAYER *pl; sJORMAP *m = NULL; sJORREC *r;
	if ( !lpPlayInfo || !lpChar || !lpPlayInfo->smCharInfo.szName[0] ) return;
	if ( lpChar->lpMasterPlayInfo || !lpChar->lpExt1 ) return;		// summons, monsters without a map
	CheckLoad();
	if ( !MapCount ) return;
	StageKey( lpChar , key , sizeof(key) );
	if ( !key[0] ) return;
	for ( int i=0; i<MapCount && !m; i++ )
		for ( int k=0; k<JOR_KEYS && Maps[i].key[k][0]; k++ )
			if ( lstrcmpi( Maps[i].key[k] , key )==0 ) { m = &Maps[i]; break; }
	if ( !m ) return;

	pl = new sJORPLAYER;		// ~2 KB: kept off the stack of the server loop
	if ( !pl ) return;
	PlayerLoad( lpPlayInfo , pl );
	r = FindRec( pl , m->key[0] , 1 );
	if ( r ) {
		if ( r->kills<JOR_KILL_MAX ) r->kills++;
		if ( lpChar->smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS && r->bosses<JOR_KILL_MAX ) r->bosses++;
		int seal = SealOf( m , r->kills , r->bosses );
		if ( seal>r->seal ) {
			r->seal = seal;
			if ( !pl->firstSeal ) {
				pl->firstSeal = 1;
				wsprintf( text , "PRIMEIRO SELO! Bronze em %s. Abra a Jornada no Hub para ver seu caminho." , m->name );
				Notice( lpPlayInfo , "primeiro" , text );
			}
			else {
				wsprintf( text , "Selo de %s em %s!" , SealName[seal] , m->name );
				Notice( lpPlayInfo , "selo" , text );
			}
			if ( seal==3 ) { char pm[64]; Ascii( m->name , pm , sizeof(pm) ); Mural_OnGold( lpPlayInfo , m->key[0] , pm ); }
			CheckChapter( lpPlayInfo , pl , m->cap );
		}
		PlayerSave( lpPlayInfo , pl );
	}
	delete pl;
}

// The Jornada window's data, after the missions line (Daily.cpp /diarias_dados).
//   #PTDAILY|J|A|chapters;maps                                        start
//   #PTDAILY|J|C|num;name;levels;concluded;mastered                   a chapter
//   #PTDAILY|J|H|num;story                                            its story
//   #PTDAILY|J|P|num;0=conclude 1=master;label;title(1/0)             a prize
//   #PTDAILY|J|M|num;key;name;kills;bosses;seal;b;s;g;cb;cs;cg        a map of chapter num
//   #PTDAILY|J|Z|firstSeal                                            end: the window draws
//   #PTDAILY|J|N|kind;text                                            a notice (seal, chapter), any time
void Jornada_SendData( rsPLAYINFO *lpPlayInfo )
{
	char msg[256]; sJORPLAYER *pl;
	if ( !lpPlayInfo || !lpPlayInfo->lpsmSock ) return;
	CheckLoad();
	if ( !CapCount ) return;		// no Jornada.txt: the window says it is not ready
	pl = new sJORPLAYER;
	if ( !pl ) return;
	PlayerLoad( lpPlayInfo , pl );
	wsprintf( msg , "#PTDAILY|J|A|%d;%d" , CapCount , MapCount );
	SendQuickMessage2( lpPlayInfo , msg );
	for ( int c=0; c<CapCount; c++ ) {
		int *done = FindCap( pl , Caps[c].num , 0 );
		wsprintf( msg , "#PTDAILY|J|C|%d;%s;%s;%d;%d" , Caps[c].num , Caps[c].name , Caps[c].levels ,
			done ? done[1] : 0 , done ? done[2] : 0 );
		SendQuickMessage2( lpPlayInfo , msg );
		if ( Caps[c].story[0] ) {
			wsprintf( msg , "#PTDAILY|J|H|%d;" , Caps[c].num );
			lstrcpyn( msg+lstrlen( msg ) , Caps[c].story , 250-lstrlen( msg ) );
			SendQuickMessage2( lpPlayInfo , msg );
		}
		for ( int i=0; i<PrizeCount; i++ ) {
			if ( Prizes[i].cap!=c || lstrcmp( Prizes[i].label , "-" )==0 ) continue;		// "-": an item counted in the line above
			wsprintf( msg , "#PTDAILY|J|P|%d;%d;%s;%d" , Caps[c].num , Prizes[i].gold , Prizes[i].label ,
				lstrcmpi( Prizes[i].code , "TITULO" )==0 ? 1 : 0 );
			SendQuickMessage2( lpPlayInfo , msg );
		}
		for ( int i=0; i<MapCount; i++ ) {
			sJORMAP *m = &Maps[i];
			if ( m->cap!=c ) continue;
			sJORREC *r = FindRec( pl , m->key[0] , 0 );
			wsprintf( msg , "#PTDAILY|J|M|%d;%s;%s;%d;%d;%d;%d;%d;%d;%d;%d;%d" , Caps[c].num , m->key[0] , m->name ,
				r ? r->kills : 0 , r ? r->bosses : 0 , r ? r->seal : 0 ,
				m->need[0] , m->need[1] , m->need[2] , m->boss[0] , m->boss[1] , m->boss[2] );
			SendQuickMessage2( lpPlayInfo , msg );
		}
	}
	wsprintf( msg , "#PTDAILY|J|Z|%d" , pl->firstSeal );
	SendQuickMessage2( lpPlayInfo , msg );
	delete pl;
}

// The titles this character has earned (chapter concluded / mastered, prizes with code TITULO), as plain
// text without the "Titulo:" lead, for Titulo.cpp. Returns how many were written to out[i] (size 48).
int Jornada_EarnedTitles( rsPLAYINFO *lpPlayInfo , char out[][48] , int max )
{
	int n = 0; sJORPLAYER *pl;
	if ( !lpPlayInfo ) return 0;
	CheckLoad();
	if ( !CapCount ) return 0;
	pl = new sJORPLAYER;
	if ( !pl ) return 0;
	PlayerLoad( lpPlayInfo , pl );
	for ( int i=0; i<PrizeCount && n<max; i++ ) {
		if ( lstrcmpi( Prizes[i].code , "TITULO" )!=0 ) continue;
		int *c = FindCap( pl , Caps[Prizes[i].cap].num , 0 );
		if ( !c || !c[1+( Prizes[i].gold ? 1 : 0 )] ) continue;
		char plain[96]; const char *t = Prizes[i].label, *colon = strchr( t , ':' );
		if ( colon ) t = colon+1;
		while ( *t==' ' ) t++;
		Ascii( t , plain , sizeof(plain) );
		lstrcpyn( out[n] , plain , 48 );
		if ( out[n][0] ) n++;
	}
	delete pl;
	return n;
}

// /jornada : a short summary in the chat. Returns TRUE when the message was this command.
int Jornada_ChatCommand( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	char msg[256], plain[120]; sJORPLAYER *pl;
	if ( lstrcmpi( szChatCommand , "/jornada" )!=0 ) return FALSE;
	CheckLoad();
	if ( !CapCount ) {
		SendQuickMessage2( lpPlayInfo , "> Jornada: em breve." );
		return TRUE;
	}
	pl = new sJORPLAYER;
	if ( !pl ) return TRUE;
	PlayerLoad( lpPlayInfo , pl );
	for ( int c=0; c<CapCount; c++ ) {
		int n[4] = { 0, 0, 0, 0 }, maps = 0;
		for ( int i=0; i<MapCount; i++ ) {
			if ( Maps[i].cap!=c ) continue;
			maps++; n[ MapSeal( pl , &Maps[i] ) ]++;
		}
		Ascii( Caps[c].name , plain , sizeof(plain) );
		wsprintf( msg , "> Jornada cap. %d - %s: %d mapas | Bronze %d, Prata %d, Ouro %d" , Caps[c].num , plain , maps ,
			n[1]+n[2]+n[3] , n[2]+n[3] , n[3] );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	SendQuickMessage2( lpPlayInfo , "> Abra a Jornada pela gema do Hub para ver cada mapa." );
	delete pl;
	return TRUE;
}
