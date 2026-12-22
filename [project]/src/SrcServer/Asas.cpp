// Asas.cpp - wings on the characters' backs, seen by everyone on the map. See asas.md.
// Looks only: they give no EXP, gold, damage, defence or speed, and are not an item.
//
//   1 Folha       level 40            4 Estrela     the star of the class (Aura.cpp, renewed at midnight)
//   2 Andorinha   level 80            5 Castelo     the clan that holds the Bless Castle
//   3 Cristal     level 120           6 Brasa       a clan placed 1st to 3rd in the SOD
//   7 Masmorra    placed in the week's Masmorras      8 Gloria   Torneio champion      9 Mestre   *GM_ACCOUNT
// The ones by level are for good; the others last as long as the feat (as the auras do) and come back
// by themselves if it is won again. A GM account may use every one.
//
// The player picks one in the page's Guarda-roupa. The choice is a small file, DataServer\Asas\<hash>\<character>.txt
// (the wings' number); it is checked against what the character may use every time it is shown, so the file alone
// gives nothing. Nothing goes in the character's save.
//   /asas_dados   answers  #PTDAILY|S|chosen|mask|level1|level2|level3     (bit n of mask: wings n may be used)
//   /asa_usar N   picks (0: none) and answers the same
// Who wears what goes to the game in the auras' answer (Aura.cpp, /auras_mapa).
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

#define ASA_KINDS	9

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Aura_IsGm( rsPLAYINFO *p );			// Aura.cpp
int Aura_Mask( rsPLAYINFO *p );
void Aura_SendMap( rsPLAYINFO *p );

static const int AsaLevel[3] = { 40, 80, 120 };
static const char *AsaName[ASA_KINDS+1] = { "", "Asas de Folha", "Asas de Andorinha", "Asas de Cristal", "Asas da Estrela",
	"Asas do Castelo", "Asas de Brasa", "Asas da Masmorra", "Asas da Gloria", "Asas do Mestre" };

static BYTE Choice[CONNECTMAX];			// read from the file once per character
static char ChoiceOf[CONNECTMAX][32];

static int AsaSlot( rsPLAYINFO *p )
{
	int i = (int)( p-rsPlayInfo );
	return ( i>=0 && i<CONNECTMAX ) ? i : -1;
}

static void AsaFile( rsPLAYINFO *p , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( char *q=p->smCharInfo.szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Asas" , NULL );
	wsprintf( szFile , "DataServer\\Asas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Asas\\%02d\\%s.txt" , h%100 , name );
}

static int AsaChosen( rsPLAYINFO *p )
{
	int slot = AsaSlot( p );
	if ( slot<0 ) return 0;
	if ( lstrcmpi( ChoiceOf[slot] , p->smCharInfo.szName ) ) {
		char szFile[128]; FILE *fp; int n = 0;
		AsaFile( p , szFile );
		fp = fopen( szFile , "r" );
		if ( fp ) { if ( fscanf( fp , "%d" , &n )!=1 ) n = 0; fclose( fp ); }
		Choice[slot] = (BYTE)( n>=1 && n<=ASA_KINDS ? n : 0 );
		lstrcpyn( ChoiceOf[slot] , p->smCharInfo.szName , sizeof(ChoiceOf[slot]) );
	}
	return Choice[slot];
}

// bit n: the character may use wings n now
static int AsaMask( rsPLAYINFO *p )
{
	int mask = 0, a = Aura_Mask( p );
	if ( Aura_IsGm( p ) ) return ( 1<<(ASA_KINDS+1) )-2;
	for ( int i=0; i<3; i++ ) if ( p->smCharInfo.Level>=AsaLevel[i] ) mask |= 1<<(i+1);
	if ( a & (1<<2) ) mask |= 1<<4;
	if ( a & (1<<3) ) mask |= 1<<5;
	if ( a & ((1<<4)|(1<<5)) ) mask |= 1<<6;
	if ( a & (1<<6) ) mask |= 1<<7;
	if ( a & (1<<1) ) mask |= 1<<8;
	return mask;
}

// The wings to draw on p (0 none)
int Asa_Of( rsPLAYINFO *p )
{
	int n;
	if ( !p || !p->smCharInfo.szName[0] ) return 0;
	n = AsaChosen( p );
	return n && ( AsaMask( p ) & (1<<n) ) ? n : 0;
}

static void AsaSend( rsPLAYINFO *p )
{
	char msg[96];
	wsprintf( msg , "#PTDAILY|S|%d|%d|%d|%d|%d" , AsaChosen( p ) , AsaMask( p ) , AsaLevel[0] , AsaLevel[1] , AsaLevel[2] );
	SendQuickMessage2( p , msg );
}

int Asa_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/asas_dados" )==0 ) { AsaSend( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/asa_usar " , 10 ) ) {
		int n = atoi( szChatCommand+10 ), slot = AsaSlot( p );
		char msg[128];
		if ( slot<0 || n<0 || n>ASA_KINDS ) return TRUE;
		if ( n && !( AsaMask( p ) & (1<<n) ) ) {
			wsprintf( msg , "> Voce ainda nao pode usar as %s." , AsaName[n] );
			SendQuickMessage2( p , msg );
		}
		else if ( n!=AsaChosen( p ) ) {
			char szFile[128]; FILE *fp;
			AsaFile( p , szFile );
			fp = fopen( szFile , "w" );
			if ( fp ) { fprintf( fp , "%d\n" , n ); fclose( fp ); }
			Choice[slot] = (BYTE)n;
			Aura_SendMap( p );		// at once on his own screen; the others see it at their next question
		}
		AsaSend( p );
		return TRUE;
	}
	return FALSE;
}
