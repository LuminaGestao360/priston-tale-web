// Mural.cpp - the Mural dos Guardioes: for every map of the Jornada, the characters that earned its Gold seal,
// in order. The first is the "Primeiro Guardiao" of that map, forever. See mural.md.
// File per map: DataServer\Mural\<map key>.txt, one guardian per line: name TAB class TAB yyyy-mm-dd.
// The page asks with "/mural_dados" and gets
//   #PTDAILY|G|M|key;map name;total guardians      one per map that has guardians
//   #PTDAILY|G|P|key;position;name;class;date      its first 5 guardians
//   #PTDAILY|G|E|                                  end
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
extern int rsSetNoticeMessage( char *szMessage );
int Jornada_MapInfo( int i , char *key , int ksize , char *name , int nsize );		// Jornada.cpp

#define MUR_SHOW 5
#define MUR_MAX  400

static void MapFile( const char *key , char *out )
{
	char k[40]; int n = 0;
	for ( const char *c=key; *c && n<32; c++ ) k[n++] = ( isalnum( (unsigned char)*c ) || *c=='-' ) ? *c : '_';
	k[n] = 0;
	CreateDirectory( "DataServer\\Mural" , NULL );
	wsprintf( out , "DataServer\\Mural\\%s.txt" , k );
}

void Mural_OnGold( rsPLAYINFO *p , const char *key , const char *mapName )
{
	char file[128], line[160], msg[200]; FILE *fp; int count = 0;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	MapFile( key , file );
	fp = fopen( file , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			char *t = strchr( line , '\t' );
			if ( t ) { *t = 0; if ( lstrcmpi( line , p->smCharInfo.szName )==0 ) { fclose( fp ); return; } }
			count++;
		}
		fclose( fp );
	}
	if ( count>=MUR_MAX ) return;
	SYSTEMTIME st; GetLocalTime( &st );
	fp = fopen( file , "a" );
	if ( !fp ) return;
	fprintf( fp , "%s\t%d\t%04d-%02d-%02d\n" , p->smCharInfo.szName , (int)p->smCharInfo.JOB_CODE , st.wYear , st.wMonth , st.wDay );
	fclose( fp );
	if ( count==0 ) wsprintf( msg , "%s e o Primeiro Guardiao de %s!" , p->smCharInfo.szName , mapName );
	else wsprintf( msg , "%s tornou-se Guardiao de %s (%do)." , p->smCharInfo.szName , mapName , count+1 );
	rsSetNoticeMessage( msg );
}

static void SendMural( rsPLAYINFO *p )
{
	char key[40], name[64], file[128], line[160], msg[256];
	for ( int i=0; Jornada_MapInfo( i , key , sizeof(key) , name , sizeof(name) ); i++ ) {
		MapFile( key , file );
		FILE *fp = fopen( file , "r" );
		if ( !fp ) continue;
		int total = 0; char rows[MUR_SHOW][120];
		while ( fgets( line , sizeof(line) , fp ) ) {
			line[strcspn( line , "\r\n" )] = 0;
			if ( total<MUR_SHOW ) lstrcpyn( rows[total] , line , sizeof(rows[0]) );
			total++;
		}
		fclose( fp );
		if ( !total ) continue;
		wsprintf( msg , "#PTDAILY|G|M|%s;%s;%d" , key , name , total );
		SendQuickMessage2( p , msg );
		for ( int r=0; r<total && r<MUR_SHOW; r++ ) {
			char *c1 = strchr( rows[r] , '\t' ), *c2 = NULL;
			if ( c1 ) { *c1++ = 0; c2 = strchr( c1 , '\t' ); }
			if ( c2 ) *c2++ = 0;
			if ( !c1 || !c2 ) continue;
			wsprintf( msg , "#PTDAILY|G|P|%s;%d;%s;%s;%s" , key , r+1 , rows[r] , c1 , c2 );
			SendQuickMessage2( p , msg );
		}
	}
	SendQuickMessage2( p , "#PTDAILY|G|E|" );
}

int Mural_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/mural_dados" )==0 ) { SendMural( p ); return TRUE; }
	return FALSE;
}
