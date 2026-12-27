// Cromas.cpp - the cromas of the mounts, sold for gems (montarias.md). A croma belongs to the account: every character of
// it wears it. Prices: the "croma" lines of Montarias.txt (MontariasDrop.cpp). What the account bought is in
// DataServer\Cromas\<hash>\<account>.txt, one number for each mount in the order of MountList (Mount.cpp), a bit for each croma.
//
// Commands typed by the site's Montaria window (montarias.js):
//   /cromas_dados                 the state line
//   /croma_comprar MOUNT CROMA    mount 0.., croma 1..7
// Lines (the game reads the first one too, Mount_CromasLine in Mount.cpp):
//   #PTDAILY|MC|S|gems|price of each croma, by comma|bits of each mount, by comma     also as he comes into the world
//   #PTDAILY|MC|R|OK or ERR|text|mount|croma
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
#include "..\\MontariaPintura.h"
#include "onserver.h"
#include "Guarda.h"

#define CM_MOUNTS	16			// MOUNT_SAVED in Mount.cpp
#define CM_COUNT	14			// mounts of MountList: a croma is sold for these

int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int Loja_GetGems( const char *szID );								// Loja.cpp
int Loja_SpendGems( rsPLAYINFO *p , int price , const char *szWhat );
int MontariasDrop_CromaPrice( int croma );							// MontariasDrop.cpp

struct sCROMAS { DWORD serial; char id[32]; BYTE has[CM_MOUNTS]; };
static sCROMAS Has[CONNECTMAX];			// read from the file once per visit

static int CromaFile( const char *szID , char *szFile )
{
	unsigned h = 0;
	if ( !szID[0] || lstrlen( szID )>31 ) return FALSE;
	for ( const char *q=szID; *q; q++ ) {
		unsigned char c = (unsigned char)*q;
		if ( !isalnum( c ) && c!='_' && c!='-' ) return FALSE;
		h = h*31 + (unsigned char)tolower( c );
	}
	CreateDirectory( "DataServer\\Cromas" , NULL );
	wsprintf( szFile , "DataServer\\Cromas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Cromas\\%02d\\%s.txt" , h%100 , szID );
	return TRUE;
}

// What the account has (NULL: not a player in the game). fresh: read from the file just now
static sCROMAS *Get( rsPLAYINFO *p , int *fresh )
{
	int slot = (int)( p-rsPlayInfo );
	if ( slot<0 || slot>=CONNECTMAX || !p->szID[0] ) return NULL;
	sCROMAS *w = &Has[slot];
	*fresh = w->serial!=p->dwObjectSerial || lstrcmpi( w->id , p->szID );
	if ( *fresh ) {
		char szFile[128]; int n;
		ZeroMemory( w , sizeof(*w) );
		w->serial = p->dwObjectSerial;
		lstrcpyn( w->id , p->szID , sizeof(w->id) );
		FILE *fp = CromaFile( p->szID , szFile ) ? fopen( szFile , "r" ) : NULL;
		if ( fp ) {
			for ( int i=0; i<CM_MOUNTS && fscanf( fp , "%d" , &n )==1; i++ ) w->has[i] = (BYTE)n;
			fclose( fp );
		}
	}
	return w;
}

static int Save( sCROMAS *w )
{
	char szFile[128]; FILE *fp;
	if ( !CromaFile( w->id , szFile ) || !( fp = Guarda_Abrir( szFile ) ) ) return FALSE;
	for ( int i=0; i<CM_MOUNTS; i++ ) fprintf( fp , "%d " , w->has[i] );
	fprintf( fp , "\n" );
	return Guarda_Fechar( fp , szFile );
}

static void SendState( rsPLAYINFO *p , sCROMAS *w )
{
	char msg[240]; int i;
	wsprintf( msg , "#PTDAILY|MC|S|%d|" , Loja_GetGems( p->szID ) );
	for ( i=1; i<=CROMA_MAX; i++ ) wsprintf( msg+lstrlen( msg ) , i>1 ? ",%d" : "%d" , MontariasDrop_CromaPrice( i ) );
	lstrcat( msg , "|" );
	for ( i=0; i<CM_COUNT; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , w->has[i] );
	SendQuickMessage2( p , msg );
}

static void Result( rsPLAYINFO *p , int ok , const char *szText , int mount , int croma )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|MC|R|%s|%s|%d|%d" , ok ? "OK" : "ERR" , szText , mount , croma );
	SendQuickMessage2( p , msg );
}

static void Buy( rsPLAYINFO *p , sCROMAS *w , int mount , int croma )
{
	char what[40];
	int price = croma>=1 && croma<=CROMA_MAX ? MontariasDrop_CromaPrice( croma ) : 0;
	if ( mount<0 || mount>=CM_COUNT || price<=0 ) { Result( p , FALSE , "Esse croma nao esta a venda." , mount , croma ); return; }
	if ( w->has[mount] & ( 1<<croma ) ) { SendState( p , w ); Result( p , TRUE , "Voce ja tem esse croma." , mount , croma ); return; }
	if ( Loja_GetGems( p->szID )<price ) { Result( p , FALSE , "Gemas insuficientes." , mount , croma ); return; }
	w->has[mount] |= 1<<croma;
	if ( !Save( w ) ) { w->has[mount] &= ~( 1<<croma ); Result( p , FALSE , "Nao consegui salvar. Nada foi cobrado." , mount , croma ); return; }
	wsprintf( what , "croma-%d-%d" , mount , croma );
	if ( !Loja_SpendGems( p , price , what ) ) {
		w->has[mount] &= ~( 1<<croma ); Save( w );
		Result( p , FALSE , "Nao consegui cobrar as gemas. Nada mudou." , mount , croma );
		return;
	}
	SendState( p , w );			// first: the game wears only what this line opened
	Result( p , TRUE , "Croma comprado!" , mount , croma );
}

// The colour that came with his movement, before the others see it: one that was not bought becomes the original.
// It is also how the server notices that he came into the world.
void Cromas_Check( rsPLAYINFO *p , BYTE mount , BYTE *lpCroma )
{
	int fresh;
	sCROMAS *w = Get( p , &fresh );
	if ( !w ) return;
	if ( fresh ) SendState( p , w );
	if ( *lpCroma && ( mount<1 || mount>CM_MOUNTS || *lpCroma>CROMA_MAX || !( w->has[mount-1] & ( 1<<*lpCroma ) ) ) ) *lpCroma = 0;
}

int Cromas_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	int fresh, mount = -1, croma = 0; sCROMAS *w;
	if ( !p || strncmp( szChatCommand , "/croma" , 6 ) || !( w = Get( p , &fresh ) ) ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/cromas_dados" ) ) SendState( p , w );
	else if ( sscanf( szChatCommand , "/croma_comprar %d %d" , &mount , &croma )==2 ) Buy( p , w , mount , croma );
	else return FALSE;
	return TRUE;
}
