// Segredos.cpp - things to find out: the Livro dos Segredos (say the right word in the right place), the secret of a
// married couple, the Enigma do Mes (several players say one word together), the rare creatures and the hidden
// merchants. See segredos.md. Server side; the page's window is segredos.js in the site.
//
// Segredos.txt (UTF-8, beside server.exe, read again every 5 minutes). It has the ANSWERS, so the real file lives only
// on the VPS: the repository has Segredos.exemplo.txt, with every line explained. Without the file all of this is off.
// The page learns the clue of a secret; its title, word and story go only to who has already found it.
//
// Segredos-extra.txt, when it is there, is read after it: more pages in the same format, so that new ones never touch the
// first file. "@parado" in the place of the words = nothing is said, one stands still there; "depois N | M" = page N only
// opens for who has found page M; "titulo_mercadores Text" = for who has met every merchant.
//
// Centelhas: small lights that buy clues (the map, the shape of the word, some letters), never strength. One a day for
// opening the book, one for each merchant met that day, two for helping against a rare creature, one for each secret found.
//
// Data, all in DataServer\Segredos:
//   achados.txt               id TAB name TAB class TAB yyyy-mm-dd, one line per find; the first of an id is its discoverer, forever
//   enigmas.txt               key TAB yyyy-mm-dd TAB names
//   <nn>\<character>.txt      C account / S id yyyy-mm-dd / T title
//   contas\<nn>\<account>.txt yyyymmdd and how many creature prizes that day
//   raros.txt                 creature TAB who TAB yyyy-mm-dd, one line per creature brought down
//   luz\<nn>\<character>.txt  C account / L centelhas, day, daily one taken, merchants met that day, day of the creature's, merchants met ever
//                             / D id clues bought / R creature TAB how many TAB last date
//
// Page lines ("SEG", a word, because the single letters are taken; texts go in pieces, in order):
//   #PTDAILY|SEG|S|secrets;found;night                     start of the answer to /segredos_dados
//   #PTDAILY|SEG|P|id;found;count;couple;first;class;date  one secret
//   #PTDAILY|SEG|C|id;text     clue        #PTDAILY|SEG|N|id;title;word;my date        #PTDAILY|SEG|H|id;text    story
//   #PTDAILY|SEG|E|key;verses open;days to the next;voices;solved date;names;title      the riddle of the month
//   #PTDAILY|SEG|V|n;text      verse       #PTDAILY|SEG|F|text    its story, once solved
//   #PTDAILY|SEG|M|name;rumour             a hidden merchant        #PTDAILY|SEG|T|n;title     prize titles
//   #PTDAILY|SEG|Z                         end: the window draws
//   #PTDAILY|SEG|A|id;title;first          just found            #PTDAILY|SEG|X|id;title     the couple's scene (H lines come before)
//   #PTDAILY|SEG|D|key;title               the riddle was solved
//   #PTDAILY|SEG|I|centelhas;most          #PTDAILY|SEG|K|id;clues;map file;hour;word's shape   what the centelhas showed
//   #PTDAILY|SEG|L|id;number               a page that waits for another one (0 = it is open)
//   #PTDAILY|SEG|B|heat;asleep             0 cold, 1 a secret on this map, 2 near, 3 this is the place (also by itself, when it changes)
//   #PTDAILY|SEG|G|how many;now;why        centelhas won: dia, mercador, raro, segredo
//   #PTDAILY|SEG|W|n                       the answer to /segredos_dizer: 0 nothing, 1 not here, 2 not now, 3 it was, 4 too fast, 5 already yours
//   #PTDAILY|SEG|VZ|voices                 how many have said the riddle's word by now
//   #PTDAILY|SEG|Q|key;date;names;title    a riddle of another month, solved        #PTDAILY|SEG|QF|key;text   its story
//   #PTDAILY|SEG|R|n;name;mine;my date;who;date;all    a rare creature (no name while nobody brought it down)
//   #PTDAILY|SEG|RN|1                      one of them walks in the world now
//   #PTDAILY|SEG|MF|name                   this merchant was met today
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <math.h>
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

#define SG_MAX		48		// secrets
#define SG_RIDDLES	24
#define SG_VERSES	4
#define SG_RARES	8
#define SG_ITEMS	24
#define SG_MERCH	12
#define SG_TITLES	6
#define SG_VOICES	8
#define SG_TEXT		900
#define SG_LIGHTS	9		// the most centelhas one can keep
#define SG_CLUES	3		// clues of each page: the n-th costs n
#define SG_WARM		800		// steps outside of the place where the book gets warm
#define SG_STILL	12000	// ms standing still, for "@parado"
#define SG_HELPERS	16
#define SG_PIECE	190		// bytes of text in one line to the page (a line holds 256)

struct sSG_PLACE { char maps[96]; int x, z, r, y; };		// r 0 = the whole map; y = lowest height
struct sSG_SECRET { int id, hour, couple, after, still; char title[64]; char words[160]; char clue[SG_TEXT]; char story[SG_TEXT]; char prize[48]; sSG_PLACE at; };
struct sSG_RIDDLE { char key[12]; char title[64]; int hour, need, minutes; char words[160]; char prize[48]; char verse[SG_VERSES][300]; char story[SG_TEXT]; sSG_PLACE at; };
struct sSG_RARE { char boss[32]; char name[48]; char title[48]; int weight; char say[400]; };
struct sSG_ITEM { char code[16]; int weight; };
struct sSG_MERCH { char file[64]; char maps[160]; char name[48]; char rumour[200]; };
struct sSG_TITLE { int count; char text[48]; };

struct sSG_CFG {
	int on;
	sSG_SECRET sec[SG_MAX]; int secCount;
	sSG_RIDDLE rid[SG_RIDDLES]; int ridCount;
	sSG_RARE rare[SG_RARES]; int rareCount;
	sSG_ITEM item[SG_ITEMS]; int itemCount;
	sSG_MERCH mer[SG_MERCH]; int merCount;
	sSG_TITLE tit[SG_TITLES]; int titCount;
	int waitMin, waitMax, stay, perDay;		// rare creatures: minutes between them, minutes on the map, prizes per account and day
	char rareMaps[600];
	char merTitle[48];
};
static sSG_CFG Cfg;
static DWORD dwLoaded = 0;

struct sSG_FIRST { int id, count; char name[72]; int cls; char date[12]; };
static sSG_FIRST First[SG_MAX]; static int FirstCount = 0, FirstRead = 0;
struct sSG_SOLVED { char key[12]; char date[12]; char names[200]; };
static sSG_SOLVED Solved[SG_RIDDLES]; static int SolvedCount = 0;

struct sSG_TROPHY { char boss[32]; char who[48]; char date[12]; int count; };		// the last time each creature fell
static sSG_TROPHY Trophy[SG_RARES]; static int TrophyCount = 0;

struct sSG_MINE { int id[SG_MAX]; char date[SG_MAX][12]; int count; char title[SG_RARES+SG_RIDDLES][48]; int titles; };

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );	// OnSever.cpp
extern int rsSetNoticeMessage( char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
rsPLAYINFO *Casamento_Spouse( rsPLAYINFO *p );		// Casamento.cpp: the spouse, when online
void Titulo_Refresh( rsPLAYINFO *p );				// Titulo.cpp

// ---- text ----
static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static int Split( char *s , char **part , int max )		// at '|'; the last part keeps the rest
{
	int n = 0;
	while ( n<max ) {
		char *bar = n<max-1 ? strchr( s , '|' ) : NULL;
		if ( bar ) *bar = 0;
		part[n++] = Trim( s );
		if ( !bar ) break;
		s = bar+1;
	}
	return n;
}

// One character of a text, UTF-8 or Windows-1252, without its accent.
static char Plain( const unsigned char *&s )
{
	static const char base[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
	unsigned c = *s++;
	if ( c<0x80 ) return (char)c;
	if ( c==0xC3 && *s>=0x80 && *s<0xC0 ) c = 0xC0 + ( *s++ & 0x3F );
	else if ( c==0xC2 && *s>=0x80 && *s<0xC0 ) { s++; return ' '; }
	else if ( c>=0xE2 && c<0xF0 && s[0]>=0x80 && s[0]<0xC0 && s[1]>=0x80 && s[1]<0xC0 ) { s += 2; return ' '; }		// quotes, dashes
	return c>=0xC0 ? base[c-0xC0] : ' ';
}

static void Ascii( const char *szIn , char *out , int size )		// for titles and server notices
{
	const unsigned char *s = (const unsigned char *)szIn; int n = 0;
	while ( *s && n<size-1 ) out[n++] = Plain( s );
	out[n] = 0;
}

// " bom dia a todos ": lower case, no accents or marks, one space around each word
static void Norm( const char *szIn , char *out , int size )
{
	const unsigned char *s = (const unsigned char *)szIn; int n = 0;
	out[n++] = ' ';
	while ( *s && n<size-2 ) {
		char c = (char)tolower( (unsigned char)Plain( s ) );
		if ( ( c>='a' && c<='z' ) || ( c>='0' && c<='9' ) ) out[n++] = c;
		else if ( out[n-1]!=' ' ) out[n++] = ' ';
	}
	if ( out[n-1]!=' ' ) out[n++] = ' ';
	out[n] = 0;
}

// 0 = none of the words, 1 = inside the phrase, 2 = the phrase is the word. "@nome" is the speaker's own name.
static int Said( rsPLAYINFO *p , const char *said , const char *words )
{
	char buf[160], want[160]; int best = 0;
	lstrcpyn( buf , words , sizeof(buf) );
	for ( char *t=strtok( buf , "," ); t; t=strtok( NULL , "," ) ) {
		t = Trim( t );
		int own = !lstrcmpi( t , "@nome" );
		Norm( own ? p->smCharInfo.szName : t , want , sizeof(want) );
		if ( !want[1] ) continue;
		if ( !lstrcmp( said , want ) ) { if ( !own ) return 2; best = 1; }
		else if ( strstr( said , want ) && best<1 ) best = 1;
	}
	return best;
}

// A long text to the page in pieces cut at spaces. "head" ends where the text begins.
static void SendText( rsPLAYINFO *p , const char *head , const char *text )
{
	char msg[256];
	while ( *text ) {
		int n = lstrlen( text );
		if ( n>SG_PIECE ) { n = SG_PIECE; while ( n>1 && text[n-1]!=' ' ) n--; if ( n<=1 ) return; }
		lstrcpy( msg , head );
		int h = lstrlen( msg );
		memcpy( msg+h , text , n ); msg[h+n] = 0;
		SendQuickMessage2( p , msg );
		text += n;
	}
}

static void Today( char *out ) { SYSTEMTIME st; GetLocalTime( &st ); wsprintf( out , "%04d-%02d-%02d" , st.wYear , st.wMonth , st.wDay ); }
static int DayCode() { SYSTEMTIME st; GetLocalTime( &st ); return st.wYear*10000+st.wMonth*100+st.wDay; }

// ---- settings ----
static int HourOf( const char *s ) { return !lstrcmpi( s , "noite" ) ? 1 : !lstrcmpi( s , "dia" ) ? 2 : 0; }
extern DWORD dwServ_NightDay;		// OnSever.cpp: the same night the players see
static int HourOk( int hour ) { int night = dwServ_NightDay!=0; return !hour || ( hour==1 )==( night!=0 ); }

static sSG_SECRET *SecretOf( int id )
{
	for ( int i=0; i<Cfg.secCount; i++ ) if ( Cfg.sec[i].id==id ) return &Cfg.sec[i];
	return NULL;
}
static sSG_RIDDLE *RiddleOf( const char *key )
{
	for ( int i=0; i<Cfg.ridCount; i++ ) if ( !lstrcmpi( Cfg.rid[i].key , key ) ) return &Cfg.rid[i];
	return NULL;
}

static void LoadFrom( FILE *fp )
{
	static char line[1400]; int a, b;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *s = Trim( line ), *word, *f[8]; int n;
		if ( (unsigned char)s[0]==0xEF ) s += 3;		// UTF-8 mark
		if ( !s[0] || s[0]=='/' || s[0]=='#' ) continue;
		word = s;
		while ( *s && *s!=' ' && *s!='\t' ) s++;
		if ( *s ) *s++ = 0;
		n = Split( s , f , 8 );
		if ( !lstrcmpi( word , "ligado" ) ) Cfg.on = atoi( f[0] );
		else if ( !lstrcmpi( word , "segredo" ) && n==6 && Cfg.secCount<SG_MAX && atoi( f[0] )>0 && !SecretOf( atoi( f[0] ) ) ) {
			sSG_SECRET *c = &Cfg.sec[Cfg.secCount++];
			c->id = atoi( f[0] ); c->hour = HourOf( f[3] ); c->couple = !lstrcmpi( f[4] , "casal" );
			lstrcpyn( c->title , f[1] , sizeof(c->title) );
			lstrcpyn( c->at.maps , f[2] , sizeof(c->at.maps) );
			lstrcpyn( c->words , f[5] , sizeof(c->words) );
			c->still = !lstrcmpi( c->words , "@parado" );
		}
		else if ( !lstrcmpi( word , "enigma" ) && n==8 && Cfg.ridCount<SG_RIDDLES ) {
			sSG_RIDDLE *r = &Cfg.rid[Cfg.ridCount++];
			lstrcpyn( r->key , f[0] , sizeof(r->key) );
			lstrcpyn( r->title , f[1] , sizeof(r->title) );
			lstrcpyn( r->at.maps , f[2] , sizeof(r->at.maps) );
			r->hour = HourOf( f[3] );
			r->need = atoi( f[4] ); if ( r->need<1 ) r->need = 1; if ( r->need>SG_VOICES ) r->need = SG_VOICES;
			r->minutes = atoi( f[5] ); if ( r->minutes<1 ) r->minutes = 5;
			Ascii( f[6] , r->prize , sizeof(r->prize) );
			lstrcpyn( r->words , f[7] , sizeof(r->words) );
		}
		else if ( !lstrcmpi( word , "titulo" ) && n==2 && Cfg.titCount<SG_TITLES ) {
			Cfg.tit[Cfg.titCount].count = atoi( f[0] );
			Ascii( f[1] , Cfg.tit[Cfg.titCount].text , 48 );
			if ( Cfg.tit[Cfg.titCount].count>0 ) Cfg.titCount++;
		}
		else if ( !lstrcmpi( word , "titulo_mercadores" ) ) Ascii( f[0] , Cfg.merTitle , sizeof(Cfg.merTitle) );
		else if ( !lstrcmpi( word , "raro" ) && n==5 && Cfg.rareCount<SG_RARES ) {
			sSG_RARE *r = &Cfg.rare[Cfg.rareCount++];
			lstrcpyn( r->boss , f[0] , sizeof(r->boss) );
			Ascii( f[1] , r->name , sizeof(r->name) );
			Ascii( f[2] , r->title , sizeof(r->title) );
			r->weight = atoi( f[3] ); if ( r->weight<0 ) r->weight = 0;
			Ascii( f[4] , r->say , sizeof(r->say) );
		}
		else if ( !lstrcmpi( word , "raro_mapas" ) ) lstrcpyn( Cfg.rareMaps , f[0] , sizeof(Cfg.rareMaps) );
		else if ( !lstrcmpi( word , "raro_minutos" ) && sscanf( f[0] , "%d %d" , &a , &b )==2 && a>0 && b>=a ) { Cfg.waitMin = a; Cfg.waitMax = b; }
		else if ( !lstrcmpi( word , "raro_fica" ) ) { a = atoi( f[0] ); if ( a>=2 && a<=180 ) Cfg.stay = a; }
		else if ( !lstrcmpi( word , "raro_por_dia" ) ) Cfg.perDay = atoi( f[0] );
		else if ( !lstrcmpi( word , "raro_item" ) && n==2 && Cfg.itemCount<SG_ITEMS && atoi( f[1] )>0 ) {
			lstrcpyn( Cfg.item[Cfg.itemCount].code , f[0] , 16 );
			Cfg.item[Cfg.itemCount++].weight = atoi( f[1] );
		}
		else if ( !lstrcmpi( word , "mercador" ) && n==4 && Cfg.merCount<SG_MERCH ) {
			sSG_MERCH *m = &Cfg.mer[Cfg.merCount++];
			lstrcpyn( m->file , f[0] , sizeof(m->file) );
			lstrcpyn( m->name , f[1] , sizeof(m->name) );
			lstrcpyn( m->maps , f[2] , sizeof(m->maps) );
			lstrcpyn( m->rumour , f[3] , sizeof(m->rumour) );
		}
		else {
			// lines that complete a secret or a riddle written above them
			sSG_SECRET *c = SecretOf( atoi( f[0] ) ); sSG_RIDDLE *r = RiddleOf( f[0] );
			if ( r ) c = NULL;
			sSG_PLACE *at = r ? &r->at : c ? &c->at : NULL;
			if ( !at || n<2 ) continue;
			if ( !lstrcmpi( word , "lugar" ) ) {
				if ( n==5 ) { at->x = atoi( f[1] ); at->z = atoi( f[2] ); at->r = atoi( f[3] ); at->y = atoi( f[4] ); }
			}
			else if ( !lstrcmpi( word , "pista" ) && c ) lstrcpyn( c->clue , f[1] , SG_TEXT );
			else if ( !lstrcmpi( word , "historia" ) ) lstrcpyn( r ? r->story : c->story , f[1] , SG_TEXT );
			else if ( !lstrcmpi( word , "depois" ) && c ) c->after = atoi( f[1] );
			else if ( !lstrcmpi( word , "premio" ) && c ) Ascii( f[1] , c->prize , sizeof(c->prize) );
			else if ( !lstrcmpi( word , "verso" ) && r && n>=3 ) {
				a = atoi( f[1] );
				if ( a>=1 && a<=SG_VERSES ) lstrcpyn( r->verse[a-1] , f[2] , sizeof(r->verse[0]) );
			}
		}
	}
	fclose( fp );
}

static void Load()
{
	FILE *fp;
	if ( dwLoaded && (GetTickCount()-dwLoaded)<300000 ) return;
	dwLoaded = GetTickCount();
	if ( !dwLoaded ) dwLoaded = 1;
	fp = fopen( "Segredos.txt" , "r" );
	ZeroMemory( &Cfg , sizeof(Cfg) );
	Cfg.waitMin = 90; Cfg.waitMax = 240; Cfg.stay = 20; Cfg.perDay = 1;
	if ( !fp ) return;
	Cfg.on = 1;
	LoadFrom( fp );
	fp = fopen( "Segredos-extra.txt" , "r" );
	if ( fp ) LoadFrom( fp );
	for ( int i=0; i<Cfg.secCount; i++ ) {		// a page that waits for itself or for one that is not there would never open
		sSG_SECRET *c = &Cfg.sec[i];
		if ( c->after && ( c->after==c->id || !SecretOf( c->after ) ) ) c->after = 0;
	}
}

// ---- places ----
static int KeyMatches( const char *keys , const char *szName )		// "fore-1,fore-2" has the map file "forest\fore-1.ase"
{
	char key[48], buf[600]; const char *b = szName, *p; int n = 0;
	for ( p=szName; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<47 ) { key[n] = b[n]; n++; }
	key[n] = 0;
	lstrcpyn( buf , keys , sizeof(buf) );
	for ( char *t=strtok( buf , "," ); t; t=strtok( NULL , "," ) ) if ( !lstrcmpi( Trim( t ) , key ) ) return TRUE;
	return FALSE;
}

static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

static int At( rsPLAYINFO *p , sSG_PLACE *at )
{
	int a = (int)p->Position.Area;
	if ( a<0 || a>=FIELD_MAX || !KeyMatches( at->maps , sField[a].szName ) ) return FALSE;
	if ( !at->r ) return TRUE;
	__int64 x = ( p->Position.x>>FLOATNS )-at->x, z = ( p->Position.z>>FLOATNS )-at->z;
	return x*x+z*z<=(__int64)at->r*at->r && ( p->Position.y>>FLOATNS )>=at->y;
}

static int RandomPoint( STG_AREA *a , int n , int *x , int *z )		// a place where monsters are born: the ground is good there
{
	int count = 0;
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state ) count++;
	if ( !count ) return FALSE;
	n = (int)( (unsigned)n%count );
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state && !n-- ) { *x = a->StartPoint[i].x; *z = a->StartPoint[i].z; return TRUE; }
	return FALSE;
}

// ---- who found what ----
static void TrophyAdd( const char *boss , const char *who , const char *date );
static void FirstsLoad()
{
	char line[320], *f[4]; FILE *fp;
	if ( FirstRead ) return;
	FirstRead = 1;
	CreateDirectory( "DataServer\\Segredos" , NULL );
	fp = fopen( "DataServer\\Segredos\\achados.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int n = 0, i; char *t = line;
			line[strcspn( line , "\r\n" )] = 0;
			while ( n<4 ) { f[n++] = t; t = strchr( t , '\t' ); if ( !t ) break; *t++ = 0; }
			if ( n<4 ) continue;
			for ( i=0; i<FirstCount; i++ ) if ( First[i].id==atoi( f[0] ) ) break;
			if ( i==FirstCount ) {
				if ( FirstCount>=SG_MAX ) continue;
				FirstCount++;
				First[i].id = atoi( f[0] ); First[i].cls = atoi( f[2] );
				lstrcpyn( First[i].name , f[1] , sizeof(First[0].name) ); lstrcpyn( First[i].date , f[3] , 12 );
			}
			First[i].count++;
		}
		fclose( fp );
	}
	fp = fopen( "DataServer\\Segredos\\enigmas.txt" , "r" );
	if ( fp ) {
		while ( SolvedCount<SG_RIDDLES && fgets( line , sizeof(line) , fp ) ) {
			line[strcspn( line , "\r\n" )] = 0;
			char *d = strchr( line , '\t' ), *n = d ? strchr( d+1 , '\t' ) : NULL;
			if ( !n ) continue;
			*d++ = 0; *n++ = 0;
			sSG_SOLVED *s = &Solved[SolvedCount++];
			lstrcpyn( s->key , line , 12 ); lstrcpyn( s->date , d , 12 ); lstrcpyn( s->names , n , 200 );
		}
		fclose( fp );
	}
	fp = fopen( "DataServer\\Segredos\\raros.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			line[strcspn( line , "\r\n" )] = 0;
			char *w = strchr( line , '\t' ), *d = w ? strchr( w+1 , '\t' ) : NULL;
			if ( !d ) continue;
			*w++ = 0; *d++ = 0;
			TrophyAdd( line , w , d );
		}
		fclose( fp );
	}
}
static void TrophyAdd( const char *boss , const char *who , const char *date )
{
	int i;
	for ( i=0; i<TrophyCount; i++ ) if ( !lstrcmpi( Trophy[i].boss , boss ) ) break;
	if ( i==TrophyCount ) {
		if ( TrophyCount>=SG_RARES ) return;
		ZeroMemory( &Trophy[TrophyCount++] , sizeof(Trophy[0]) );
		lstrcpyn( Trophy[i].boss , boss , 32 );
	}
	lstrcpyn( Trophy[i].who , who , 48 ); lstrcpyn( Trophy[i].date , date , 12 );
	Trophy[i].count++;
}
static sSG_FIRST *FirstOf( int id )
{
	for ( int i=0; i<FirstCount; i++ ) if ( First[i].id==id ) return &First[i];
	return NULL;
}
static sSG_SOLVED *SolvedOf( const char *key )
{
	for ( int i=0; i<SolvedCount; i++ ) if ( !lstrcmpi( Solved[i].key , key ) ) return &Solved[i];
	return NULL;
}

static void FileOf( const char *folder , const char *name , char *out )
{
	unsigned h = 0; char safe[40]; int n = 0;
	for ( const char *q=name; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		safe[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	safe[n] = 0;
	CreateDirectory( "DataServer\\Segredos" , NULL );
	if ( folder[0] ) { wsprintf( out , "DataServer\\Segredos\\%s" , folder ); CreateDirectory( out , NULL ); }
	wsprintf( out , "DataServer\\Segredos\\%s%s%02d" , folder , folder[0] ? "\\" : "" , h%100 );
	CreateDirectory( out , NULL );
	wsprintf( out+lstrlen( out ) , "\\%s.txt" , safe );
}

// The character's own book. The account must match: a name may be used again after a deletion.
static int MineLoad( rsPLAYINFO *p , sSG_MINE *m , char *file )
{
	char line[120]; FILE *fp; int owner = FALSE;
	ZeroMemory( m , sizeof(*m) );
	FileOf( "" , p->smCharInfo.szName , file );
	fp = fopen( file , "r" );
	if ( !fp ) return FALSE;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *s = Trim( line ), *v = s+1; char date[12];
		if ( s[0] && s[1]==' ' ) v = s+2;
		if ( s[0]=='C' ) owner = !lstrcmpi( v , p->szID );
		else if ( !owner ) continue;
		else if ( s[0]=='S' && m->count<SG_MAX && sscanf( v , "%d %11s" , &m->id[m->count] , date )==2 ) lstrcpy( m->date[m->count++] , date );
		else if ( s[0]=='T' && m->titles<SG_RARES+SG_RIDDLES ) lstrcpyn( m->title[m->titles++] , v , 48 );
	}
	fclose( fp );
	return owner;
}
static int MineAdd( rsPLAYINFO *p , const char *szLine )
{
	sSG_MINE m; char file[128]; FILE *fp; int bad;
	int mine = MineLoad( p , &m , file );
	fp = fopen( file , mine ? "a" : "w" );
	if ( !fp ) return FALSE;
	if ( !mine ) fprintf( fp , "C %s\n" , p->szID );
	fprintf( fp , "%s\n" , szLine );
	bad = ferror( fp );
	return !fclose( fp ) && !bad;
}
static const char *MineHas( sSG_MINE *m , int id )
{
	for ( int i=0; i<m->count; i++ ) if ( m->id[i]==id ) return m->date[i];
	return NULL;
}
static int Closed( sSG_MINE *m , sSG_SECRET *c ) { return c->after && !MineHas( m , c->after ); }

// The number the players see: the place in the book, and not the id of the file.
static int NumberOf( sSG_SECRET *c )
{
	int n = 1;
	for ( sSG_SECRET *o=Cfg.sec; o<c; o++ ) if ( !o->couple ) n++;
	return n;
}

// ---- centelhas ----
struct sSG_LIGHT { int sparks, day, gift, met, rareDay, ever; int id[SG_MAX], clues[SG_MAX], pages; char boss[SG_RARES][32], date[SG_RARES][12]; int kills[SG_RARES], bosses; };

static int LightLoad( rsPLAYINFO *p , sSG_LIGHT *l , char *file )
{
	char line[120]; FILE *fp; int owner = FALSE, today = DayCode();
	ZeroMemory( l , sizeof(*l) );
	FileOf( "luz" , p->smCharInfo.szName , file );
	fp = fopen( file , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			char *s = Trim( line ), *v = s+1;
			if ( s[0] && s[1]==' ' ) v = s+2;
			if ( s[0]=='C' ) owner = !lstrcmpi( v , p->szID );
			else if ( !owner ) continue;
			else if ( s[0]=='L' ) sscanf( v , "%d %d %d %d %d %d" , &l->sparks , &l->day , &l->gift , &l->met , &l->rareDay , &l->ever );
			else if ( s[0]=='D' && l->pages<SG_MAX && sscanf( v , "%d %d" , &l->id[l->pages] , &l->clues[l->pages] )==2 ) l->pages++;
			else if ( s[0]=='R' && l->bosses<SG_RARES ) {
				char *n = strchr( v , '\t' ), *d = n ? strchr( n+1 , '\t' ) : NULL;
				if ( !d ) continue;
				*n++ = 0; *d++ = 0;
				lstrcpyn( l->boss[l->bosses] , v , 32 ); l->kills[l->bosses] = atoi( n ); lstrcpyn( l->date[l->bosses++] , d , 12 );
			}
		}
		fclose( fp );
	}
	if ( l->day!=today ) { l->day = today; l->gift = 0; l->met = 0; }
	return owner;
}
static int LightSave( rsPLAYINFO *p , sSG_LIGHT *l , const char *file )
{
	FILE *fp = Guarda_Abrir( file );
	if ( !fp ) return FALSE;
	fprintf( fp , "C %s\nL %d %d %d %d %d %d\n" , p->szID , l->sparks , l->day , l->gift , l->met , l->rareDay , l->ever );
	for ( int i=0; i<l->pages; i++ ) fprintf( fp , "D %d %d\n" , l->id[i] , l->clues[i] );
	for ( int i=0; i<l->bosses; i++ ) fprintf( fp , "R %s\t%d\t%s\n" , l->boss[i] , l->kills[i] , l->date[i] );
	return Guarda_Fechar( fp , file );
}
static int CluesOf( sSG_LIGHT *l , int id )
{
	for ( int i=0; i<l->pages; i++ ) if ( l->id[i]==id ) return l->clues[i];
	return 0;
}
// the caller saves first and tells after: a light that was not written down is not announced
static int Kindle( sSG_LIGHT *l , int n ) { int was = l->sparks; l->sparks += n; if ( l->sparks>SG_LIGHTS ) l->sparks = SG_LIGHTS; return l->sparks-was; }
static void KindleTell( rsPLAYINFO *p , sSG_LIGHT *l , int n , const char *why )
{
	char msg[80];
	if ( n<=0 ) return;
	wsprintf( msg , "#PTDAILY|SEG|G|%d;%d;%s" , n , l->sparks , why );
	SendQuickMessage2( p , msg );
}

// The shape of the word: "____ __" with two clues; with three, the first and the last letter of each of its words.
static void Shape( rsPLAYINFO *p , sSG_SECRET *c , int clues , char *out , int size )
{
	char word[64], norm[80]; int n = (int)strcspn( c->words , "," );
	if ( c->still ) { lstrcpyn( out , "@parado" , size ); return; }
	lstrcpyn( word , c->words , n<63 ? n+1 : 64 );
	Norm( !lstrcmpi( Trim( word ) , "@nome" ) ? p->smCharInfo.szName : word , norm , sizeof(norm) );
	n = 0;
	for ( char *s=norm+1; *s && n<size-1; s++ ) {
		if ( *s==' ' ) { if ( s[1] ) out[n++] = ' '; continue; }
		out[n++] = clues>=3 && ( s[-1]==' ' || s[1]==' ' ) ? *s : '_';
	}
	out[n] = 0;
}

// A secret he has not found and can say now, less than SG_SMELL steps outside of its place: its id, and to which side, in
// degrees and roughly. For the companion that smells it (Pets.cpp): neither the place nor the word leave the server. 0 = none
#define SG_SMELL	260
int Segredos_Near( rsPLAYINFO *p , int *degrees )
{
	sSG_MINE m; char file[128]; int read = FALSE;
	if ( !Cfg.on || !Ready( p ) ) return 0;
	for ( int i=0; i<Cfg.secCount; i++ ) {
		sSG_SECRET *c = &Cfg.sec[i]; sSG_PLACE wide = c->at;
		if ( c->couple || !wide.r || !HourOk( c->hour ) ) continue;
		wide.r += SG_SMELL; wide.y -= 200;
		if ( !At( p , &wide ) ) continue;
		if ( !read ) { MineLoad( p , &m , file ); read = TRUE; }
		if ( MineHas( &m , c->id ) || Closed( &m , c ) ) continue;
		double a = atan2( (double)( c->at.x-( p->Position.x>>FLOATNS ) ) , (double)( c->at.z-( p->Position.z>>FLOATNS ) ) )*180/3.14159265;
		*degrees = ( ( (int)( a+360+22.5 )/45 )*45 )%360;
		return c->id;
	}
	return 0;
}
static int MineCount( sSG_MINE *m )		// the couple's pages do not count for the ten
{
	int n = 0;
	for ( int i=0; i<m->count; i++ ) { sSG_SECRET *c = SecretOf( m->id[i] ); if ( c && !c->couple ) n++; }
	return n;
}
static int AddTitle( rsPLAYINFO *p , const char *title )
{
	sSG_MINE m; char file[128], line[64];
	if ( !title[0] ) return FALSE;
	MineLoad( p , &m , file );
	for ( int i=0; i<m.titles; i++ ) if ( !lstrcmpi( m.title[i] , title ) ) return FALSE;
	wsprintf( line , "T %s" , title );
	return MineAdd( p , line );
}

// Titulo.cpp: the titles of this character that come from here; returns how many
int Segredos_Titles( rsPLAYINFO *p , char out[][48] , int max )
{
	sSG_MINE m; char file[128]; int n = 0, found;
	Load();
	if ( max<=0 || !Cfg.on ) return 0;
	MineLoad( p , &m , file );
	for ( int i=0; i<m.titles && n<max; i++ ) lstrcpy( out[n++] , m.title[i] );
	found = MineCount( &m );
	for ( int i=0; i<Cfg.titCount && n<max; i++ ) if ( found>=Cfg.tit[i].count ) lstrcpy( out[n++] , Cfg.tit[i].text );
	return n;
}

static void WalkForget( rsPLAYINFO *p );
static void Found( rsPLAYINFO *p , sSG_SECRET *c , rsPLAYINFO *with )		// with = the spouse, in a couple's secret
{
	char who[72];
	char line[200], date[12], title[64], msg[256]; sSG_MINE m; int first = FALSE, n;
	Today( date );
	wsprintf( line , "S %d %s" , c->id , date );
	if ( !MineAdd( p , line ) ) return;		// not written down: it can be found again
	if ( !p->AdminMode ) {					// a GM who tries the secrets is never the discoverer
		sSG_FIRST *f = FirstOf( c->id );
		if ( with && !f ) wsprintf( who , "%s e %s" , p->smCharInfo.szName , with->smCharInfo.szName );
		else lstrcpy( who , p->smCharInfo.szName );
		FILE *fp = fopen( "DataServer\\Segredos\\achados.txt" , "a" );
		if ( fp ) { fprintf( fp , "%d\t%s\t%d\t%s\n" , c->id , who , (int)p->smCharInfo.JOB_CODE , date ); fclose( fp ); }
		if ( !f && FirstCount<SG_MAX ) {
			f = &First[FirstCount++];
			f->id = c->id; f->cls = p->smCharInfo.JOB_CODE; f->count = 0;
			lstrcpy( f->name , who ); lstrcpy( f->date , date );
			first = TRUE;
		}
		if ( f ) f->count++;
	}
	AddTitle( p , c->prize );
	Ascii( c->title , title , sizeof(title) );
	wsprintf( msg , "> Segredo revelado: %s. Leia a historia no Livro dos Segredos." , title );
	SendQuickMessage2( p , msg );
	if ( !c->couple ) {
		char head[40];		// the story first: the page tells it at once
		wsprintf( head , "#PTDAILY|SEG|H|%d;" , c->id );
		SendText( p , head , c->story );
		wsprintf( msg , "#PTDAILY|SEG|A|%d;%s;%d" , c->id , c->title , first );
		SendQuickMessage2( p , msg );
	}
	if ( first ) {
		if ( with ) wsprintf( msg , "%s descobriram a pagina do casal no Livro dos Segredos! Os nomes ficam la para sempre." , who );
		else wsprintf( msg , "%s foi o primeiro nome no Segredo %d do Livro! Fica escrito para sempre." , who , NumberOf( c ) );
		rsSetNoticeMessage( msg );
	}
	char file[128]; sSG_LIGHT l;
	LightLoad( p , &l , file );
	n = c->couple ? 0 : Kindle( &l , 1 );
	if ( n && LightSave( p , &l , file ) ) KindleTell( p , &l , n , "segredo" );
	MineLoad( p , &m , file );
	n = MineCount( &m );
	for ( int i=0; i<Cfg.titCount; i++ ) if ( !c->couple && Cfg.tit[i].count==n ) {
		wsprintf( msg , "> Novo titulo: %s. Escolha em Meus titulos." , Cfg.tit[i].text );
		SendQuickMessage2( p , msg );
	}
	WalkForget( p );
	Titulo_Refresh( p );
}

// ---- the riddle of the month ----
static struct { char key[12]; int slot[SG_VOICES]; DWORD serial[SG_VOICES]; char id[SG_VOICES][32]; DWORD when[SG_VOICES]; int count; } Voice;

static sSG_RIDDLE *RiddleNow( int *open , int *next )		// verses open: one on each of the days 1, 8, 15 and 22
{
	SYSTEMTIME st; char key[12];
	GetLocalTime( &st );
	wsprintf( key , "%04d-%02d" , st.wYear , st.wMonth );
	*open = ( st.wDay-1 )/7+1; *next = 0;
	if ( *open>=SG_VERSES ) *open = SG_VERSES;
	else *next = *open*7+1-st.wDay;
	return RiddleOf( key );
}

static void VoicesClean( sSG_RIDDLE *r )
{
	if ( lstrcmp( Voice.key , r->key ) ) { ZeroMemory( &Voice , sizeof(Voice) ); lstrcpy( Voice.key , r->key ); }
	for ( int i=0; i<Voice.count; ) {
		rsPLAYINFO *o = &rsPlayInfo[Voice.slot[i]];
		if ( Ready( o ) && o->dwObjectSerial==Voice.serial[i] && !lstrcmpi( o->szID , Voice.id[i] ) &&
			(dwPlayServTime-Voice.when[i])<(DWORD)r->minutes*60000 ) { i++; continue; }
		if ( i==--Voice.count ) break;
		Voice.slot[i] = Voice.slot[Voice.count]; Voice.serial[i] = Voice.serial[Voice.count]; Voice.when[i] = Voice.when[Voice.count];
		lstrcpy( Voice.id[i] , Voice.id[Voice.count] );
	}
}

static void RiddleSolved( sSG_RIDDLE *r )
{
	char msg[256], title[64]; sSG_SOLVED *s; FILE *fp;
	if ( SolvedCount>=SG_RIDDLES ) memmove( Solved , Solved+1 , sizeof(Solved[0])*--SolvedCount );
	s = &Solved[SolvedCount++];
	ZeroMemory( s , sizeof(*s) );
	lstrcpy( s->key , r->key ); Today( s->date );
	for ( int i=0; i<Voice.count; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[Voice.slot[i]];
		if ( lstrlen( s->names )+34<(int)sizeof(s->names) ) { if ( i ) lstrcat( s->names , ", " ); lstrcat( s->names , p->smCharInfo.szName ); }
		if ( AddTitle( p , r->prize ) ) {
			wsprintf( msg , "> Novo titulo: %s. Escolha em Meus titulos." , r->prize );
			SendQuickMessage2( p , msg );
			Titulo_Refresh( p );
		}
	}
	CreateDirectory( "DataServer\\Segredos" , NULL );
	fp = fopen( "DataServer\\Segredos\\enigmas.txt" , "a" );
	if ( fp ) { fprintf( fp , "%s\t%s\t%s\n" , s->key , s->date , s->names ); fclose( fp ); }
	Ascii( r->title , title , sizeof(title) );
	wsprintf( msg , "O Enigma do Mes foi decifrado! %s: %.110s. A historia esta no Livro dos Segredos." , title , s->names );
	rsSetNoticeMessage( msg );
	wsprintf( msg , "#PTDAILY|SEG|D|%s;%s" , r->key , r->title );
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) ) SendQuickMessage2( &rsPlayInfo[i] , msg );
	Voice.count = 0;
}

static void VoiceAdd( rsPLAYINFO *p , sSG_RIDDLE *r )
{
	char msg[200]; int i;
	VoicesClean( r );
	for ( i=0; i<Voice.count; i++ ) if ( !lstrcmpi( Voice.id[i] , p->szID ) ) break;		// one voice per account
	if ( i==Voice.count ) {
		if ( i>=SG_VOICES ) return;
		Voice.count++;
	}
	Voice.slot[i] = (int)( p-rsPlayInfo ); Voice.serial[i] = p->dwObjectSerial; Voice.when[i] = dwPlayServTime;
	lstrcpyn( Voice.id[i] , p->szID , 32 );
	if ( Voice.count>=r->need ) { RiddleSolved( r ); return; }
	wsprintf( msg , "> A palavra ecoa. Vozes juntas: %d de %d. Faltam outras, em ate %d minutos." , Voice.count , r->need , r->minutes );
	for ( i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) && rsPlayInfo[i].Position.Area==p->Position.Area ) SendQuickMessage2( &rsPlayInfo[i] , msg );
}

// What he said, from the chat or from the page's box. 0 = nothing, 1 = the word, but not here, 2 = here, but not now,
// 3 = it was an answer, 5 = one that he already has
static int Answer( rsPLAYINFO *p , const char *szSaid )
{
	char said[256]; sSG_MINE m; char file[128]; int read = FALSE, hint = 0, old = FALSE, open, next;
	Norm( szSaid , said , sizeof(said) );
	if ( !said[1] ) return 0;
	for ( int i=0; i<Cfg.secCount; i++ ) {
		sSG_SECRET *c = &Cfg.sec[i];
		int hit = c->couple || c->still ? 0 : Said( p , said , c->words );
		if ( !hit ) continue;
		int here = At( p , &c->at ), now = HourOk( c->hour );
		if ( !( here && now ) && hit<2 ) continue;
		if ( !read ) { FirstsLoad(); MineLoad( p , &m , file ); read = TRUE; }
		if ( MineHas( &m , c->id ) ) { if ( hit==2 ) old = TRUE; continue; }
		if ( Closed( &m , c ) ) continue;
		if ( here && now ) { Found( p , c , NULL ); return 3; }
		if ( hint<( here ? 2 : 1 ) ) hint = here ? 2 : 1;
	}
	sSG_RIDDLE *r = RiddleNow( &open , &next );
	FirstsLoad();
	if ( r && !SolvedOf( r->key ) && Said( p , said , r->words ) && At( p , &r->at ) && HourOk( r->hour ) ) { VoiceAdd( p , r ); return 3; }
	return hint ? hint : old ? 5 : 0;
}

// Something said in the open chat (OnSever.cpp). TRUE = it was an answer: the others do not hear it.
int Segredos_OnSay( rsPLAYINFO *p , const char *szSaid )
{
	if ( !Ready( p ) || !szSaid ) return FALSE;
	Load();
	if ( !Cfg.on ) return FALSE;
	const char *text = strstr( szSaid , ": " );		// the game sends "Name: what was said"
	int a = Answer( p , text && text-szSaid<64 ? text+2 : szSaid );
	if ( a==2 ) SendQuickMessage2( p , "> O lugar e este e a palavra tambem. Falta a hora certa do dia." );
	else if ( a==1 ) SendQuickMessage2( p , "> A palavra tem forca, mas nao aqui." );
	return a==3;
}

// ---- the warmth of the book, and the places where one only stands still ----
static struct { DWORD serial; int read, ids[SG_MAX], count, heat, asleep, x, z; DWORD still; int met, metDay; } Walk[CONNECTMAX];

// what he found has changed: read it again at the next step
static void WalkForget( rsPLAYINFO *p ) { Walk[p-rsPlayInfo].read = FALSE; }

static void HeatTell( rsPLAYINFO *p , int heat , int asleep )
{
	char msg[40];
	wsprintf( msg , "#PTDAILY|SEG|B|%d;%d" , heat , asleep );
	SendQuickMessage2( p , msg );
}

static void MerchantMet( rsPLAYINFO *p , int k );

static void WalkTick()
{
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i]; int heat = 0, asleep = 0, a;
		if ( !Ready( p ) ) continue;
		if ( Walk[i].serial!=p->dwObjectSerial ) { ZeroMemory( &Walk[i] , sizeof(Walk[0]) ); Walk[i].serial = p->dwObjectSerial; }
		a = (int)p->Position.Area;
		if ( a<0 || a>=FIELD_MAX ) continue;
		int x = p->Position.x>>FLOATNS, z = p->Position.z>>FLOATNS;
		if ( !Walk[i].still || abs( x-Walk[i].x )>8 || abs( z-Walk[i].z )>8 ) { Walk[i].x = x; Walk[i].z = z; Walk[i].still = dwPlayServTime ? dwPlayServTime : 1; }
		for ( int k=0; k<Cfg.secCount; k++ ) {
			sSG_SECRET *c = &Cfg.sec[k]; int h, n, has = FALSE, open = !c->after;
			if ( c->couple || !KeyMatches( c->at.maps , sField[a].szName ) ) continue;
			if ( !Walk[i].read ) {
				sSG_MINE m; char file[128];
				MineLoad( p , &m , file );
				memcpy( Walk[i].ids , m.id , sizeof(m.id) ); Walk[i].count = m.count; Walk[i].read = TRUE;
			}
			for ( n=0; n<Walk[i].count; n++ ) { if ( Walk[i].ids[n]==c->id ) has = TRUE; if ( Walk[i].ids[n]==c->after ) open = TRUE; }
			if ( has || !open ) continue;
			sSG_PLACE wide = c->at;
			wide.r += SG_WARM; wide.y -= 400;
			h = At( p , &c->at ) ? 3 : At( p , &wide ) ? 2 : 1;
			int now = HourOk( c->hour );
			if ( h==3 && now && c->still && c->at.r && (dwPlayServTime-Walk[i].still)>=SG_STILL ) {
				FirstsLoad();
				Found( p , c , NULL );
				Walk[i].still = dwPlayServTime ? dwPlayServTime : 1;
				break;
			}
			if ( h>heat || ( h==heat && asleep && now ) ) { heat = h; asleep = !now; }		// of two as near, the one that is awake
		}
		if ( heat!=Walk[i].heat || asleep!=Walk[i].asleep ) { Walk[i].heat = heat; Walk[i].asleep = asleep; HeatTell( p , heat , asleep ); }
		MerchantMet( p , i );
	}
}

// ---- a secret for two ----
static void CoupleTick()
{
	static struct { DWORD serial, since, seen; } Pair[CONNECTMAX];
	for ( int k=0; k<Cfg.secCount; k++ ) {
		sSG_SECRET *c = &Cfg.sec[k];
		if ( !c->couple ) continue;
		int now = HourOk( c->hour );
		for ( int i=0; i<CONNECTMAX; i++ ) {
			rsPLAYINFO *p = &rsPlayInfo[i], *o = NULL;
			if ( now && Ready( p ) && At( p , &c->at ) ) { o = Casamento_Spouse( p ); if ( o && ( !Ready( o ) || !At( o , &c->at ) ) ) o = NULL; }
			if ( !o ) { Pair[i].since = 0; continue; }
			if ( Pair[i].serial!=p->dwObjectSerial ) { Pair[i].serial = p->dwObjectSerial; Pair[i].since = 0; Pair[i].seen = 0; }
			if ( !Pair[i].since ) { Pair[i].since = dwPlayServTime ? dwPlayServTime : 1; continue; }
			if ( (dwPlayServTime-Pair[i].since)<8000 || ( Pair[i].seen && (dwPlayServTime-Pair[i].seen)<900000 ) ) continue;
			Pair[i].seen = dwPlayServTime ? dwPlayServTime : 1;
			char head[40], msg[200], file[128]; sSG_MINE m;
			wsprintf( head , "#PTDAILY|SEG|H|%d;" , c->id );
			SendText( p , head , c->story );
			wsprintf( msg , "#PTDAILY|SEG|X|%d;%s" , c->id , c->title );
			SendQuickMessage2( p , msg );
			FirstsLoad();
			MineLoad( p , &m , file );
			if ( !MineHas( &m , c->id ) ) Found( p , c , o );
		}
		return;		// one couple's secret at a time
	}
}

// ---- rare creatures ----
static struct { int kind; smCHAR *who; DWORD serial, born, talk, fell; int field; } Rare;
static DWORD Helper[SG_HELPERS]; static int HelperCount = 0;		// who hit it three times or more
static DWORD RareNext = 0;		// when the next one may come, 0 = not decided

static void RareWait() { RareNext = dwPlayServTime + (DWORD)( Cfg.waitMin+rand()%( Cfg.waitMax-Cfg.waitMin+1 ) )*60000; if ( !RareNext ) RareNext = 1; }
static int RareIs( smCHAR *c ) { return Rare.who && c==Rare.who && c->dwObjectSerial==Rare.serial; }

static int RareCall( int kind , int area )		// area -1 = any map of the list with somebody on it
{
	int total = 0, count = 0, x, z; static int maps[CONNECTMAX];
	if ( Rare.who || !Cfg.rareCount ) return FALSE;
	if ( kind<0 ) {
		for ( int i=0; i<Cfg.rareCount; i++ ) total += Cfg.rare[i].weight;
		if ( !total ) return FALSE;
		int pick = rand()%total;
		for ( kind=0; kind<Cfg.rareCount-1; kind++ ) { pick -= Cfg.rare[kind].weight; if ( pick<0 ) break; }
	}
	for ( int i=0; i<CONNECTMAX && area<0; i++ ) {
		int a = (int)rsPlayInfo[i].Position.Area, k;
		if ( !Ready( &rsPlayInfo[i] ) || a<0 || a>=FIELD_MAX || !KeyMatches( Cfg.rareMaps , sField[a].szName ) ) continue;
		for ( k=0; k<count; k++ ) if ( maps[k]==a ) break;		// a crowded map is not more likely
		if ( k==count ) maps[count++] = a;
	}
	if ( area<0 ) { if ( !count ) return FALSE; area = maps[rand()%count]; }
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i];
		if ( !a->lpStage || !a->lpField || a->lpField->FieldCode!=area ) continue;
		if ( !RandomPoint( a , rand() , &x , &z ) ) return FALSE;
		x <<= FLOATNS; z <<= FLOATNS;
		smCHAR *c = OpenMonsterFromName( Cfg.rare[kind].boss , x , a->lpStage->GetHeight( x , z ) , z , NULL );
		if ( !c ) return FALSE;
		c->dwUpdateCharInfoTime = 0; c->ReopenCount = 1000;
		if ( !c->lpAttackDamageList ) {		// the server keeps who hit it (rsRecordCharDamage): whoever helped is remembered too
			c->lpAttackDamageList = new ATTACK_DAMAGE_LIST[ ATTACK_DAMAGE_LIST_MAX ];
			if ( c->lpAttackDamageList ) ZeroMemory( c->lpAttackDamageList , sizeof(ATTACK_DAMAGE_LIST)*ATTACK_DAMAGE_LIST_MAX );
		}
		HelperCount = 0;
		for ( int k=0; k<CONNECTMAX; k++ ) if ( Ready( &rsPlayInfo[k] ) && (int)rsPlayInfo[k].Position.Area==area )
			SendQuickMessage2( &rsPlayInfo[k] , (char *)"> O ar mudou por aqui. Alguma coisa que nao devia estar neste mapa acabou de chegar." );
		Rare.kind = kind; Rare.who = c; Rare.serial = c->dwObjectSerial; Rare.field = area;
		Rare.born = Rare.talk = dwPlayServTime; Rare.fell = 0;
		return TRUE;
	}
	return FALSE;
}

static void RareTalk()
{
	TRANS_CHATMESSAGE t; char buf[400], *say[12]; int n = 0;
	lstrcpyn( buf , Cfg.rare[Rare.kind].say , sizeof(buf) );
	for ( char *s=strtok( buf , "/" ); s && n<12; s=strtok( NULL , "/" ) ) { s = Trim( s ); if ( *s ) say[n++] = s; }
	if ( !n ) return;
	wsprintf( t.szMessage , "%s: %.180s" , Rare.who->smCharInfo.szName , say[rand()%n] );
	t.code = smTRANSCODE_WHISPERMESSAGE; t.size = 32+lstrlen( t.szMessage );
	t.dwIP = 0; t.dwObjectSerial = Rare.serial;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) || p->Position.Area!=Rare.field ) continue;
		__int64 x = ( p->Position.x-Rare.who->pX )>>FLOATNS, z = ( p->Position.z-Rare.who->pZ )>>FLOATNS;
		if ( x*x+z*z<640*640 ) p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	}
}

static void RareTick()
{
	if ( Rare.who ) {
		smCHAR *c = Rare.who;
		if ( !c->Flag || c->dwObjectSerial!=Rare.serial ) { Rare.who = NULL; RareWait(); return; }
		if ( c->smCharInfo.Life[0]<=0 ) {		// falling: Segredos_OnKill comes a moment later
			if ( !Rare.fell ) Rare.fell = dwPlayServTime ? dwPlayServTime : 1;
			else if ( (dwPlayServTime-Rare.fell)>60000 ) { Rare.who = NULL; RareWait(); }
			return;
		}
		if ( Rare.kind>=Cfg.rareCount || (dwPlayServTime-Rare.born)>(DWORD)Cfg.stay*60000 ) {		// it got tired of waiting
			c->lpExt2 = 0;
			if ( c->lpAttackDamageList ) { delete [] c->lpAttackDamageList; c->lpAttackDamageList = 0; }		// nobody won: no list of the best
			c->smCharInfo.Life[0] = 0;
			c->SetMotionFromCode( CHRMOTION_STATE_DEAD );
			Rare.who = NULL; RareWait();
			return;
		}
		c->ReopenCount = 1000;
		if ( (dwPlayServTime-Rare.talk)>9000 ) { Rare.talk = dwPlayServTime; RareTalk(); }
		return;
	}
	if ( !RareNext ) RareWait();
	if ( (int)( dwPlayServTime-RareNext )>=0 && !RareCall( -1 , -1 ) ) RareNext = dwPlayServTime+60000;		// nobody on those maps: look again soon
}

// What a hit does to a rare creature: 2 to 5 percent of its life, whoever hits. So a beginner can bring it down
// and the strongest needs 20 hits too. (Cacadas_Damage and Cacadas_PetDamage.)
int Segredos_Damage( smCHAR *c , int damage )
{
	if ( damage<=0 || !RareIs( c ) ) return damage;
	int life = c->smCharInfo.Life[1], least = life*2/100, most = life*5/100;
	if ( damage<least ) damage = least;
	if ( damage>most ) damage = most;
	return damage>0 ? damage : 1;
}

static int RarePrize( rsPLAYINFO *p )		// index of the item given, -1 = none today
{
	char file[128]; int day = 0, taken = 0, today = DayCode(), total = 0, pick, i; FILE *fp;
	for ( i=0; i<Cfg.itemCount; i++ ) total += Cfg.item[i].weight;
	if ( !total ) return -1;
	FileOf( "contas" , p->szID , file );
	fp = fopen( file , "r" );
	if ( fp ) { if ( fscanf( fp , "%d %d" , &day , &taken )!=2 ) day = 0; fclose( fp ); }
	if ( day!=today ) taken = 0;
	if ( taken>=Cfg.perDay ) return -1;
	fp = fopen( file , "w" );
	if ( !fp ) return -1;		// not written down: no prize, or it could be taken again
	fprintf( fp , "%d %d\n" , today , taken+1 );
	fclose( fp );
	pick = rand()%total;
	for ( i=0; i<Cfg.itemCount-1; i++ ) { pick -= Cfg.item[i].weight; if ( pick<0 ) break; }
	return Premio_Dar( p , Cfg.item[i].code , "Criatura rara" ) ? i : -1;
}

// It is falling (OnSever.cpp, before the list of who hit it is thrown away). Called again for as long as it falls.
void Segredos_OnDeath( smCHAR *c )
{
	if ( !RareIs( c ) || !c->lpAttackDamageList ) return;
	HelperCount = 0;
	for ( int i=0; i<ATTACK_DAMAGE_LIST_MAX && HelperCount<SG_HELPERS; i++ )
		if ( c->lpAttackDamageList[i].dwUserCode && c->lpAttackDamageList[i].Count>=3 ) Helper[HelperCount++] = c->lpAttackDamageList[i].dwUserCode;
	delete [] c->lpAttackDamageList;		// without it the list of the ten best does not show, as with the bosses of the maps
	c->lpAttackDamageList = 0;
}

// Fame, title, centelhas and the item of the day, for each one who took part.
static void RareCredit( rsPLAYINFO *p , sSG_RARE *r , const char *date )
{
	char msg[256], file[128]; sSG_LIGHT l; int i, n = 0;
	LightLoad( p , &l , file );
	for ( i=0; i<l.bosses; i++ ) if ( !lstrcmpi( l.boss[i] , r->boss ) ) break;
	if ( i==l.bosses && i<SG_RARES ) { l.bosses++; lstrcpyn( l.boss[i] , r->boss , 32 ); l.kills[i] = 0; }
	if ( i<SG_RARES ) { l.kills[i]++; lstrcpyn( l.date[i] , date , 12 ); }
	if ( l.rareDay!=l.day ) { l.rareDay = l.day; n = Kindle( &l , 2 ); }
	if ( LightSave( p , &l , file ) ) KindleTell( p , &l , n , "raro" );
	if ( AddTitle( p , r->title ) ) {
		wsprintf( msg , "> Novo titulo: %s. Escolha em Meus titulos." , r->title );
		SendQuickMessage2( p , msg );
		Titulo_Refresh( p );
	}
	SendQuickMessage2( p , (char *)( RarePrize( p )>=0 ? "> A criatura deixou um item da Loja: esta no Distribuidor de Itens." : "> Voce ja levou o item da criatura rara de hoje. A fama continua sendo sua." ) );
}

// A monster fell to this player (OnSever.cpp).
void Segredos_OnKill( rsPLAYINFO *p , smCHAR *c )
{
	char msg[256], who[48], date[12]; int others = 0;
	if ( !RareIs( c ) || Rare.kind>=Cfg.rareCount ) return;
	sSG_RARE *r = &Cfg.rare[Rare.kind];
	Rare.who = NULL; RareWait();
	Today( date );
	RareCredit( p , r , date );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( o==p || !Ready( o ) || (int)o->Position.Area!=Rare.field ) continue;
		for ( int k=0; k<HelperCount; k++ ) if ( Helper[k]==o->dwObjectSerial ) { RareCredit( o , r , date ); others++; break; }
	}
	HelperCount = 0;
	lstrcpyn( who , p->smCharInfo.szName , 33 );
	if ( others ) wsprintf( who+lstrlen( who ) , " e mais %d" , others );
	wsprintf( msg , "%s %s %s! Criatura rara: ninguem sabe quando volta." , who , others ? "encontraram e derrotaram" : "encontrou e derrotou" , r->name );
	rsSetNoticeMessage( msg );
	FirstsLoad();
	TrophyAdd( r->boss , who , date );
	FILE *fp = fopen( "DataServer\\Segredos\\raros.txt" , "a" );
	if ( fp ) { fprintf( fp , "%s\t%s\t%s\n" , r->boss , who , date ); fclose( fp ); }
}

// ---- hidden merchants ----
static DWORD MerSerial[SG_MERCH]; static int MerField[SG_MERCH]; static unsigned MerSet = 0;

// No monster is born on top of a merchant: the birth places around are closed while the merchant is there.
#define SG_CLOSED	64
#define SG_CLEAR	250
static struct { int area, point, state; } Shut[SG_CLOSED]; static int ClosedCount = 0;

void Segredos_PointsReopen()
{
	for ( int i=0; i<ClosedCount; i++ ) {
		STG_START_POINT *s = &StageArea[Shut[i].area].StartPoint[Shut[i].point];
		if ( !s->state ) s->state = Shut[i].state;
	}
	ClosedCount = 0;
}
static void PointsClose( int area , int x , int z )
{
	STG_AREA *a = &StageArea[area]; int count = 0, shut = 0;
	for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state ) count++;
	for ( int i=0; i<STG_START_POINT_MAX && ClosedCount<SG_CLOSED && shut<count/3; i++ ) {		// most of the map keeps its monsters
		STG_START_POINT *s = &a->StartPoint[i];
		int dx = s->x-x, dz = s->z-z;
		if ( !s->state || abs( dx )>SG_CLEAR || abs( dz )>SG_CLEAR || dx*dx+dz*dz>SG_CLEAR*SG_CLEAR ) continue;
		Shut[ClosedCount].area = area; Shut[ClosedCount].point = i; Shut[ClosedCount].state = s->state;
		ClosedCount++; shut++; s->state = 0;
	}
}

static unsigned Hash( unsigned h , const char *s ) { while ( *s ) h = ( h^(unsigned char)*s++ )*16777619u; return h; }

static void MerchantOpen( int i , unsigned seed )
{
	sSG_MERCH *m = &Cfg.mer[i]; static smTRNAS_PLAYERINFO t; int area[24], count = 0, x, z;
	MerSerial[i] = 0; MerField[i] = -1;
	if ( GetFileAttributes( m->file )==INVALID_FILE_ATTRIBUTES ) return;
	for ( int a=0; a<STAGE_AREA_MAX && count<24; a++ )
		if ( StageArea[a].lpStage && StageArea[a].lpField && KeyMatches( m->maps , StageArea[a].lpField->szName ) ) area[count++] = a;
	if ( !count ) return;
	seed = Hash( seed , m->file );
	STG_AREA *a = &StageArea[area[seed%count]];
	if ( !RandomPoint( a , (int)( ( seed/count )&0x7FFFFFFF ) , &x , &z ) ) return;
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t); t.code = smTRANSCODE_PLAYERINFO;
	t.smCharInfo.State = smCHAR_STATE_NPC;
	t.smCharInfo.Life[0] = t.smCharInfo.Life[1] = 100;		// like the fixed NPCs: with no life the game takes it for dead and nobody can talk to it
	lstrcpyn( t.smCharInfo.szModelName2 , m->file , sizeof(t.smCharInfo.szModelName2) );
	t.x = x<<FLOATNS; t.z = z<<FLOATNS;
	t.y = a->lpStage->GetHeight( t.x , t.z );
	t.ay = ( seed>>8 )&ANGCLIP;
	if ( a->OpenNpc( &t ) ) { MerSerial[i] = t.dwObjectSerial; MerField[i] = a->lpField->FieldCode; PointsClose( area[seed%count] , x , z ); }
}

// Each day every merchant is in another place, the same one all day even if the server restarts.
static void MerchantTick()
{
	unsigned set = 2166136261u^(unsigned)DayCode();
	for ( int i=0; i<Cfg.merCount; i++ ) set = Hash( Hash( set , Cfg.mer[i].file ) , Cfg.mer[i].maps );
	if ( set==MerSet ) return;
	MerSet = set;
	for ( int i=0; i<SG_MERCH; i++ ) if ( MerSerial[i] ) {
		smCHAR *c = srFindCharFromSerial( MerSerial[i] );
		if ( c && c->smCharInfo.State==smCHAR_STATE_NPC ) c->Close();
		MerSerial[i] = 0;
	}
	Segredos_PointsReopen();
	for ( int i=0; i<Cfg.merCount; i++ ) MerchantOpen( i , 2166136261u^(unsigned)DayCode() );
}

// He came close to a merchant: a centelha, once a day for each of them.
static void MerchantMet( rsPLAYINFO *p , int slot )
{
	int today = DayCode(), a = (int)p->Position.Area;
	if ( Walk[slot].metDay!=today ) { Walk[slot].metDay = today; Walk[slot].met = 0; }
	for ( int i=0; i<Cfg.merCount; i++ ) {
		if ( !MerSerial[i] || MerField[i]!=a || ( Walk[slot].met&( 1<<i ) ) ) continue;
		smCHAR *c = srFindCharFromSerial( MerSerial[i] );
		if ( !c ) continue;
		__int64 x = ( p->Position.x-c->pX )>>FLOATNS, z = ( p->Position.z-c->pZ )>>FLOATNS;
		if ( x*x+z*z>200*200 ) continue;
		char msg[200], name[48], file[128]; sSG_LIGHT l; int n;
		Walk[slot].met |= 1<<i;
		LightLoad( p , &l , file );
		if ( l.met&( 1<<i ) ) continue;		// before he left and came back
		l.met |= 1<<i; l.ever |= 1<<i;
		n = Kindle( &l , 1 );
		if ( !LightSave( p , &l , file ) ) continue;
		Ascii( Cfg.mer[i].name , name , sizeof(name) );
		wsprintf( msg , "> Voce achou %s! Amanha estara em outro lugar." , name );
		SendQuickMessage2( p , msg );
		KindleTell( p , &l , n , "mercador" );
		if ( l.ever==( 1<<Cfg.merCount )-1 && AddTitle( p , Cfg.merTitle ) ) {
			wsprintf( msg , "> Novo titulo: %s. Escolha em Meus titulos." , Cfg.merTitle );
			SendQuickMessage2( p , msg );
			Titulo_Refresh( p );
		}
	}
}

// Where, on his map, the falcon sees the rare creature (rare) or the spirits feel a secret he has not found (Classes.cpp)
int Segredos_Near( rsPLAYINFO *p , int rare , int *x , int *z )
{
	int a = (int)p->Position.Area; __int64 best = -1; sSG_MINE m; char file[128];
	Load();
	if ( !Cfg.on || !Ready( p ) || a<0 || a>=FIELD_MAX ) return FALSE;
	if ( rare ) {
		if ( !Rare.who || Rare.fell || Rare.field!=a || Rare.who->dwObjectSerial!=Rare.serial ) return FALSE;
		*x = Rare.who->pX>>FLOATNS; *z = Rare.who->pZ>>FLOATNS;
		return TRUE;
	}
	MineLoad( p , &m , file );
	for ( int i=0; i<Cfg.secCount; i++ ) {
		sSG_SECRET *c = &Cfg.sec[i];
		if ( c->couple || !c->at.r || MineHas( &m , c->id ) || Closed( &m , c ) || !KeyMatches( c->at.maps , sField[a].szName ) ) continue;
		__int64 dx = ( p->Position.x>>FLOATNS )-c->at.x, dz = ( p->Position.z>>FLOATNS )-c->at.z;
		if ( best<0 || dx*dx+dz*dz<best ) { best = dx*dx+dz*dz; *x = c->at.x; *z = c->at.z; }
	}
	return best>=0;
}

// Once per timer tick, from OnSever.cpp beside Mare_Tick.
void Segredos_Tick()
{
	static DWORD dwLast = 0;
	if ( (dwPlayServTime-dwLast)<2000 ) return;
	dwLast = dwPlayServTime;
	Load();
	MerchantTick();		// (without the file it also sends the merchants away)
	if ( !Cfg.on ) return;
	RareTick();
	CoupleTick();
	WalkTick();
}

// ---- the page ----
static void SendData( rsPLAYINFO *p )
{
	char msg[256], head[48], file[128]; sSG_MINE m; sSG_LIGHT l; int open, next, total = 0, gift = 0;
	Load();
	if ( !Cfg.on ) { SendQuickMessage2( p , "#PTDAILY|SEG|Z" ); return; }
	FirstsLoad();
	MineLoad( p , &m , file );
	for ( int i=0; i<Cfg.secCount; i++ ) if ( !Cfg.sec[i].couple ) total++;
	wsprintf( msg , "#PTDAILY|SEG|S|%d;%d;%d" , total , MineCount( &m ) , HourOk( 1 ) );
	SendQuickMessage2( p , msg );
	LightLoad( p , &l , file );
	if ( !l.gift ) {		// the light of the day, for opening the book
		l.gift = 1; gift = Kindle( &l , 1 );
		if ( !LightSave( p , &l , file ) ) { l.sparks -= gift; gift = 0; }
	}
	wsprintf( msg , "#PTDAILY|SEG|I|%d;%d" , l.sparks , SG_LIGHTS );
	SendQuickMessage2( p , msg );
	HeatTell( p , Walk[p-rsPlayInfo].heat , Walk[p-rsPlayInfo].asleep );
	for ( int i=0; i<Cfg.secCount; i++ ) {
		sSG_SECRET *c = &Cfg.sec[i]; sSG_FIRST *f = FirstOf( c->id ); const char *mine = MineHas( &m , c->id );
		wsprintf( msg , "#PTDAILY|SEG|P|%d;%d;%d;%d;%s;%d;%s" , c->id , mine ? 1 : 0 , f ? f->count : 0 , c->couple , f ? f->name : "" , f ? f->cls : 0 , f ? f->date : "" );
		SendQuickMessage2( p , msg );
		if ( !mine && Closed( &m , c ) ) {
			wsprintf( msg , "#PTDAILY|SEG|L|%d;%d" , c->id , NumberOf( SecretOf( c->after ) ) );
			SendQuickMessage2( p , msg );
			continue;
		}
		wsprintf( head , "#PTDAILY|SEG|C|%d;" , c->id );
		SendText( p , head , c->clue );
		if ( !mine ) {
			int clues = c->couple ? 0 : CluesOf( &l , c->id );
			if ( clues ) {
				char shape[64] = "", map[48]; int k = (int)strcspn( c->at.maps , "," );
				lstrcpyn( map , c->at.maps , k<47 ? k+1 : 48 );
				if ( clues>1 ) Shape( p , c , clues , shape , sizeof(shape) );
				wsprintf( msg , "#PTDAILY|SEG|K|%d;%d;%s;%d;%s" , c->id , clues , Trim( map ) , clues>1 ? c->hour : 0 , shape );
				SendQuickMessage2( p , msg );
			}
			continue;
		}
		char word[48]; int n = (int)strcspn( c->words , "," );
		lstrcpyn( word , c->words , n<47 ? n+1 : 48 );
		wsprintf( msg , "#PTDAILY|SEG|N|%d;%s;%s;%s" , c->id , c->title , c->couple || c->still ? "" : !lstrcmpi( Trim( word ) , "@nome" ) ? p->smCharInfo.szName : Trim( word ) , mine );
		SendQuickMessage2( p , msg );
		wsprintf( head , "#PTDAILY|SEG|H|%d;" , c->id );
		SendText( p , head , c->story );
	}
	sSG_RIDDLE *r = RiddleNow( &open , &next );
	if ( r ) {
		sSG_SOLVED *s = SolvedOf( r->key );
		VoicesClean( r );
		wsprintf( msg , "#PTDAILY|SEG|E|%s;%d;%d;%d;%s;%s;" , r->key , open , next , r->need , s ? s->date : "" , s ? s->names : "" );
		if ( lstrlen( msg )+lstrlen( r->title )<250 ) lstrcat( msg , r->title );
		SendQuickMessage2( p , msg );
		for ( int i=0; i<open; i++ ) { wsprintf( head , "#PTDAILY|SEG|V|%d;" , i+1 ); SendText( p , head , r->verse[i] ); }
		if ( s ) SendText( p , "#PTDAILY|SEG|F|" , r->story );
		else if ( Voice.count ) { wsprintf( msg , "#PTDAILY|SEG|VZ|%d" , Voice.count ); SendQuickMessage2( p , msg ); }
	}
	for ( int i=SolvedCount-1, k=0; i>=0 && k<6; i-- ) {		// the last ones of other months
		sSG_RIDDLE *o = RiddleOf( Solved[i].key );
		if ( !o || o==r ) continue;
		wsprintf( msg , "#PTDAILY|SEG|Q|%s;%s;%.110s;%s" , o->key , Solved[i].date , Solved[i].names , o->title );
		SendQuickMessage2( p , msg );
		wsprintf( head , "#PTDAILY|SEG|QF|%s;" , o->key );
		SendText( p , head , o->story );
		k++;
	}
	for ( int i=0; i<Cfg.rareCount; i++ ) {
		sSG_TROPHY *t = NULL; int mine = -1;
		for ( int k=0; k<TrophyCount; k++ ) if ( !lstrcmpi( Trophy[k].boss , Cfg.rare[i].boss ) ) t = &Trophy[k];
		for ( int k=0; k<l.bosses; k++ ) if ( !lstrcmpi( l.boss[k] , Cfg.rare[i].boss ) ) mine = k;
		wsprintf( msg , "#PTDAILY|SEG|R|%d;%s;%d;%s;%s;%s;%d" , i+1 , t ? Cfg.rare[i].name : "" , mine<0 ? 0 : l.kills[mine] , mine<0 ? "" : l.date[mine] ,
			t ? t->who : "" , t ? t->date : "" , t ? t->count : 0 );
		SendQuickMessage2( p , msg );
	}
	if ( Rare.who && !Rare.fell ) SendQuickMessage2( p , "#PTDAILY|SEG|RN|1" );
	for ( int i=0; i<Cfg.merCount; i++ ) if ( MerSerial[i] ) {
		wsprintf( head , "#PTDAILY|SEG|M|" );
		wsprintf( msg , "%s%s;%s" , head , Cfg.mer[i].name , Cfg.mer[i].rumour );
		if ( lstrlen( msg )<250 ) SendQuickMessage2( p , msg );
		if ( l.met&( 1<<i ) ) { wsprintf( msg , "#PTDAILY|SEG|MF|%s" , Cfg.mer[i].name ); SendQuickMessage2( p , msg ); }
	}
	for ( int i=0; i<Cfg.titCount; i++ ) { wsprintf( msg , "#PTDAILY|SEG|T|%d;%s" , Cfg.tit[i].count , Cfg.tit[i].text ); SendQuickMessage2( p , msg ); }
	SendQuickMessage2( p , "#PTDAILY|SEG|Z" );
	KindleTell( p , &l , gift , "dia" );
}

// He spends centelhas on the next clue of a page.
static void Clue( rsPLAYINFO *p , int id )
{
	sSG_LIGHT l; sSG_MINE m; char file[128]; int i;
	Load();
	sSG_SECRET *c = Cfg.on ? SecretOf( id ) : NULL;
	if ( !c || c->couple ) return;
	MineLoad( p , &m , file );
	if ( MineHas( &m , id ) || Closed( &m , c ) ) return;
	LightLoad( p , &l , file );
	for ( i=0; i<l.pages; i++ ) if ( l.id[i]==id ) break;
	if ( i==l.pages ) {
		if ( i>=SG_MAX ) return;
		l.id[i] = id; l.clues[i] = 0; l.pages++;
	}
	if ( l.clues[i]>=( c->still ? 2 : SG_CLUES ) || l.sparks<l.clues[i]+1 ) return;		// (standing still has no letters to show)
	l.sparks -= ++l.clues[i];
	LightSave( p , &l , file );
}

int Segredos_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char msg[256];
	if ( !p || !p->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/segredos_dados" )==0 ) { SendData( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/segredos_centelha " , 19 ) ) {
		if ( Ready( p ) ) { Clue( p , atoi( szChatCommand+19 ) ); SendData( p ); }
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/segredos_dizer " , 16 ) ) {		// the box of the page; nobody hears it
		static DWORD said[CONNECTMAX]; int i = (int)( p-rsPlayInfo ), a = 4;
		if ( !Ready( p ) ) return TRUE;
		Load();
		if ( !said[i] || (GetTickCount()-said[i])>=2000 ) { said[i] = GetTickCount()|1; a = Cfg.on ? Answer( p , szChatCommand+16 ) : 0; }
		wsprintf( msg , "#PTDAILY|SEG|W|%d" , a );
		SendQuickMessage2( p , msg );
		return TRUE;
	}
	if ( strncmp( szChatCommand , "/segredos_gm" , 12 ) ) return FALSE;
	// to try it, for the GM (the same rule as the Torneio's commands)
	if ( !( p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) ) ) ) return FALSE;
	char *s = Trim( szChatCommand+12 );
	if ( !strncmp( s , "reler" , 5 ) ) {
		dwLoaded = 0; Load();
		wsprintf( msg , "> Segredos: ligado %d, %d segredos, %d enigmas, %d criaturas, %d mercadores." , Cfg.on , Cfg.secCount , Cfg.ridCount , Cfg.rareCount , Cfg.merCount );
	}
	else if ( !strncmp( s , "raro" , 4 ) ) {		// /segredos_gm raro 2 = the second of the file, on the GM's map
		int n = atoi( s+4 );
		Load();
		if ( n<1 || n>Cfg.rareCount ) n = 1;
		int came = RareCall( n-1 , (int)p->Position.Area );
		if ( came ) wsprintf( msg , "> %s chegou neste mapa: x %d z %d." , Cfg.rare[n-1].name , Rare.who->pX>>FLOATNS , Rare.who->pZ>>FLOATNS );
		else lstrcpy( msg , "> Nao veio: ja ha uma criatura rara no mundo, o mapa nao tem monstros ou falta o arquivo dela." );
	}
	else if ( !strncmp( s , "mercadores" , 10 ) ) {
		for ( int i=0; i<Cfg.merCount; i++ ) {
			char name[48]; smCHAR *c = MerSerial[i] ? srFindCharFromSerial( MerSerial[i] ) : NULL;
			Ascii( Cfg.mer[i].name , name , sizeof(name) );
			if ( c ) wsprintf( msg , "> %s: mapa %d, x %d z %d." , name , MerField[i] , c->pX>>FLOATNS , c->pZ>>FLOATNS );
			else wsprintf( msg , "> %s: nao abriu (falta o arquivo ou o mapa)." , name );
			SendQuickMessage2( p , msg );
		}
		return TRUE;
	}
	else lstrcpy( msg , "> /segredos_gm reler, /segredos_gm raro N, /segredos_gm mercadores" );
	SendQuickMessage2( p , msg );
	return TRUE;
}
