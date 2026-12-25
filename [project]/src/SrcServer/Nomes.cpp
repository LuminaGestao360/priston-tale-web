// Nomes.cpp - the names the player sees, in Portuguese (traducao.md).
// Nomes.txt (server dir, UTF-8, read once when the server starts), one per line:  item|English|Portuguese
// (also monstro| and npc|). Only what is shown changes. The names used as keys stay as they are in the files: the
// spawn lists match the monsters before ConvertMonsterNames, and a name asked for later in English (Masmorras.txt,
// the castle's crystals, a GM's command) is found through Nomes_Same.
// Items already in a bag keep the name they were saved with: it is part of the item's check sum (playsub.cpp).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "Nomes.h"

#define NM_MAX	3000
#define NM_TO	32			// smCHAR_INFO.szName and sITEMINFO.ItemName
struct sNM { char kind; char from[40], to[NM_TO]; };
static sNM *Nm = NULL;
static int NmCount = 0;

// UTF-8 to the game's Windows-1252 (only letters up to U+00FF are used)
static void Latin( char *s )
{
	unsigned char *r = (unsigned char *)s, *w = r;
	while ( *r ) {
		if ( ( *r==0xC2 || *r==0xC3 ) && ( r[1]&0xC0 )==0x80 ) { *w++ = (unsigned char)( ( ( *r&3 )<<6 )|( r[1]&0x3F ) ); r += 2; }
		else *w++ = *r++;
	}
	*w = 0;
}

void Nomes_Latin( char *s ) { Latin( s ); }

static void Load()
{
	static int Loaded = 0; FILE *fp; char line[200];
	if ( Loaded ) return;
	Loaded = 1;
	fp = fopen( "Nomes.txt" , "r" );
	if ( !fp ) return;
	Nm = (sNM *)calloc( NM_MAX , sizeof(sNM) );
	while ( Nm && NmCount<NM_MAX && fgets( line , sizeof(line) , fp ) ) {
		char *from, *to; char kind;
		line[strcspn( line , "\r\n" )] = 0;
		if ( line[0]=='/' || ( from = strchr( line , '|' ) )==NULL ) continue;
		*from++ = 0;
		if ( ( to = strchr( from , '|' ) )==NULL ) continue;
		*to++ = 0;
		kind = !strcmp( line , "item" ) ? NOMES_ITEM : !strcmp( line , "monstro" ) ? NOMES_MONSTER : !strcmp( line , "npc" ) ? NOMES_NPC : 0;
		Latin( from ); Latin( to );
		if ( !kind || !from[0] || !to[0] || strlen( from )>=sizeof(Nm[0].from) || strlen( to )>=NM_TO ) continue;
		Nm[NmCount].kind = kind;
		strcpy( Nm[NmCount].from , from );
		strcpy( Nm[NmCount].to , to );
		NmCount++;
	}
	fclose( fp );
}

// name has 32 bytes. The files write some monsters with spaces around the name; one in front marks the event's
// version of a monster (OnSever.cpp, szName[0]!=' ') and stays.
void Nomes_Apply( char kind , char *name )
{
	char key[NM_TO]; int lead = 0, n;
	Load();
	while ( lead<NM_TO-1 && name[lead]==' ' ) lead++;
	n = (int)strlen( name+lead );
	if ( n>=NM_TO ) return;
	memcpy( key , name+lead , n+1 );
	while ( n>0 && key[n-1]==' ' ) key[--n] = 0;
	for ( int i=0; i<NmCount; i++ ) {
		if ( Nm[i].kind!=kind || strcmp( Nm[i].from , key ) ) continue;
		if ( lead && strlen( Nm[i].to )+1>=NM_TO ) return;
		memset( name , 0 , NM_TO );			// the bytes after an item's name say whether a core is linked (sinItem.cpp)
		if ( lead ) name[0] = ' ';
		strcat( name , Nm[i].to );
		return;
	}
}

// Is this shown name the one asked for, in the files' language or in Portuguese?
int Nomes_Same( char kind , const char *name , const char *want )
{
	char pt[NM_TO];
	if ( !want ) return 0;
	if ( !strcmp( name , want ) ) return 1;
	if ( strlen( want )>=NM_TO ) return 0;
	memset( pt , 0 , sizeof(pt) );
	strcpy( pt , want );
	Nomes_Apply( kind , pt );
	return !strcmp( name , pt );
}

// Falas.txt (server dir, UTF-8, read once): what the NPCs say, one per line:  English without its spaces|Portuguese
// The files pad their lines with spaces for the 36-letter rows of the speech box, so spaces do not count in the search.
#define FL_MAX	800
#define FL_TO	241				// TRANS_CHATMESSAGE.szMessage and smCHAR.szChatMessage have 256
struct sFL { char *from; char to[FL_TO]; };
static sFL *Fl = NULL;
static int FlCount = 0;

static void NoSpaces( char *s )
{
	char *w = s;
	for ( ; *s; s++ ) if ( *s!=' ' && *s!='\t' ) *w++ = *s;
	*w = 0;
}

static void LoadFalas()
{
	static int Loaded = 0; FILE *fp; char line[1200];
	if ( Loaded ) return;
	Loaded = 1;
	fp = fopen( "Falas.txt" , "r" );
	if ( !fp ) return;
	Fl = (sFL *)calloc( FL_MAX , sizeof(sFL) );
	while ( Fl && FlCount<FL_MAX && fgets( line , sizeof(line) , fp ) ) {
		char *to;
		line[strcspn( line , "\r\n" )] = 0;
		if ( line[0]=='/' || ( to = strchr( line , '|' ) )==NULL ) continue;
		*to++ = 0;
		Latin( line ); Latin( to );
		NoSpaces( line );
		if ( !line[0] || !to[0] || strlen( to )>=FL_TO || ( Fl[FlCount].from = _strdup( line ) )==NULL ) continue;
		strcpy( Fl[FlCount].to , to );
		FlCount++;
	}
	fclose( fp );
}

const char *Falas_Get( const char *msg )
{
	char key[512];
	LoadFalas();
	if ( !msg || !msg[0] || strlen( msg )>=sizeof(key) ) return NULL;
	strcpy( key , msg );
	NoSpaces( key );
	for ( int i=0; i<FlCount; i++ ) if ( !strcmp( Fl[i].from , key ) ) return Fl[i].to;
	return NULL;
}

// A sheet whose name file is missing would show its Korean name: take the *Name of the sheet itself.
void Nomes_NoKorean( const char *file , const char *name , char *out )
{
	const unsigned char *k = (const unsigned char *)name; FILE *fp; char line[256];
	while ( *k && !( k[0]>=0xB0 && k[0]<=0xC8 && k[1]>=0xA1 ) ) k++;
	if ( !*k || ( fp = fopen( file , "rb" ) )==NULL ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *a, *b;
		if ( _strnicmp( line , "*Name" , 5 ) || ( line[5]!=' ' && line[5]!='\t' ) ) continue;
		if ( ( a = strchr( line , '"' ) )==NULL || ( b = strchr( a+1 , '"' ) )==NULL ) break;
		*b = 0;
		if ( a[1] && strlen( a+1 )<NM_TO ) { memset( out , 0 , NM_TO ); strcpy( out , a+1 ); }
		break;
	}
	fclose( fp );
}
