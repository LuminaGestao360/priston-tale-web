// Cromas.cpp - the cromas of the mounts, sold for gems (montarias.md). A croma belongs to the account: every character of
// it wears it. Prices: the "croma" lines of Montarias.txt (MontariasDrop.cpp). What the account bought is in
// DataServer\Cromas\<hash>\<account>.txt, one number for each mount in the order of MountList (Mount.cpp), a bit for each croma.
//
// The mounts are the account's too: keeping one takes its item from the bag and opens the mount, for ever, to every
// character. They are in DataServer\Cromas\<hash>\<account>.montarias.txt, a bit for each.
//
// Commands typed by the site's Montaria window (montarias.js):
//   /cromas_dados                 the state line
//   /croma_comprar MOUNT CROMA    mount 0.., croma 1..7
//   /montaria_guardar MOUNT       the item in the bag becomes the account's mount
// Lines (the game reads the first one too, Mount_CromasLine in Mount.cpp):
//   #PTDAILY|MC|S|gems|price of each croma, by comma|bits of each mount, by comma     also as he comes into the world
//   #PTDAILY|MC|M|bits                             the mounts the account has; with the line above
//   #PTDAILY|MC|R|OK or ERR|text|mount|croma
//   #PTDAILY|MC|G|OK or ERR|text|mount             the answer to /montaria_guardar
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
#include "..\\Mount.h"
#include "Guarda.h"

int BetaAberto_On();			// BetaAberto.cpp: the open beta lends every mount and every croma

#define CM_MOUNTS	16			// MOUNT_SAVED in Mount.cpp
#define CM_COUNT	14			// mounts of MountList: a croma is sold for these

int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int Loja_GetGems( const char *szID );								// Loja.cpp
int Loja_SpendGems( rsPLAYINFO *p , int price , const char *szWhat );
int MontariasDrop_CromaPrice( int croma );							// MontariasDrop.cpp

int	rsDeleteInvenItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );	// OnSever.cpp
int	rsDeleteClientItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );
int SaveThrowItem2( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwKey , DWORD dwSum );

struct sCROMAS { DWORD serial; char id[32]; BYTE has[CM_MOUNTS]; DWORD mounts; int broken; };
static sCROMAS Has[CONNECTMAX];			// read from the file once per visit

static int CromaFile( const char *szID , char *szFile , const char *szEnd = "" )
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
	wsprintf( szFile , "DataServer\\Cromas\\%02d\\%s%s.txt" , h%100 , szID , szEnd );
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
		if ( CromaFile( p->szID , szFile , ".montarias" ) && ( fp = fopen( szFile , "r" ) ) ) {
			unsigned bits = 0;
			if ( fscanf( fp , "%u" , &bits )==1 ) w->mounts = bits;
			else w->broken = TRUE;			// never written over: what was there is not known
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

static int SaveMounts( sCROMAS *w )
{
	char szFile[128]; FILE *fp;
	if ( w->broken || !CromaFile( w->id , szFile , ".montarias" ) || !( fp = Guarda_Abrir( szFile ) ) ) return FALSE;
	fprintf( fp , "%u\n" , (unsigned)w->mounts );
	return Guarda_Fechar( fp , szFile );
}

#define CROMA_LENT	( ( 1<<( CROMA_MAX+1 ) )-2 )		// bits 1 to CROMA_MAX

static void SendState( rsPLAYINFO *p , sCROMAS *w )
{
	char msg[240]; int i, beta = BetaAberto_On();		// lent: told to the game, never written in the account
	wsprintf( msg , "#PTDAILY|MC|S|%d|" , Loja_GetGems( p->szID ) );
	for ( i=1; i<=CROMA_MAX; i++ ) wsprintf( msg+lstrlen( msg ) , i>1 ? ",%d" : "%d" , MontariasDrop_CromaPrice( i ) );
	lstrcat( msg , "|" );
	for ( i=0; i<CM_COUNT; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , w->has[i] | ( beta ? CROMA_LENT : 0 ) );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|MC|M|%u" , (unsigned)( w->mounts | ( beta ? ( 1u<<CM_COUNT )-1 : 0 ) ) );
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

static void Kept( rsPLAYINFO *p , int ok , const char *szText , int mount )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|MC|G|%s|%s|%d" , ok ? "OK" : "ERR" , szText , mount );
	SendQuickMessage2( p , msg );
}

// The item leaves the bag and the mount is the account's. Only an item in the server's own list counts, whatever the client
// says; the account's file is written first, so a failure never takes the item without giving the mount.
static void Keep( rsPLAYINFO *p , sCROMAS *w , int mount )
{
	DWORD code = mount>=0 && mount<CM_COUNT ? Mount_ItemCode( mount ) : 0;
	int n;
	if ( !code ) { Kept( p , FALSE , "Essa montaria nao existe." , mount ); return; }
	if ( w->mounts & ( 1u<<mount ) ) { SendState( p , w ); Kept( p , FALSE , "Sua conta ja tem essa montaria. O item continua na bolsa e pode ser trocado." , mount ); return; }
	for ( n=0; n<INVEN_ITEM_INFO_MAX && p->InvenItemInfo[n].dwCode!=code; n++ );
	if ( n==INVEN_ITEM_INFO_MAX ) { Kept( p , FALSE , "O item dessa montaria nao esta na sua bolsa." , mount ); return; }
	DWORD head = p->InvenItemInfo[n].dwKey, sum = p->InvenItemInfo[n].dwSum;
	w->mounts |= 1u<<mount;
	if ( !SaveMounts( w ) ) { w->mounts &= ~( 1u<<mount ); Kept( p , FALSE , "Nao consegui salvar. O item continua na bolsa." , mount ); return; }
	rsDeleteInvenItem( p , code , head , sum );
	SaveThrowItem2( p , code , head , sum );			// a save that left before this still has it
	rsDeleteClientItem( p , code , head , sum );
	SendState( p , w );
	Kept( p , TRUE , "Montaria guardada! Ela e sua em todos os personagens." , mount );
}

// The colour that came with his movement, before the others see it: one that was not bought becomes the original.
// It is also how the server notices that he came into the world.
void Cromas_Check( rsPLAYINFO *p , BYTE mount , BYTE *lpCroma )
{
	int fresh;
	sCROMAS *w = Get( p , &fresh );
	if ( !w ) return;
	if ( fresh ) SendState( p , w );
	if ( *lpCroma && ( mount<1 || mount>CM_MOUNTS || *lpCroma>CROMA_MAX || ( !( w->has[mount-1] & ( 1<<*lpCroma ) ) && !BetaAberto_On() ) ) ) *lpCroma = 0;
}

// The open beta was turned on or off: what he may ride changed
void Cromas_Again( rsPLAYINFO *p )
{
	int fresh; sCROMAS *w = Get( p , &fresh );
	if ( w ) SendState( p , w );
}

// A command of the collection
static int MountCommand( rsPLAYINFO *p , char *szChatCommand )
{
	int fresh, mount = -1; sCROMAS *w;
	if ( sscanf( szChatCommand , "/montaria_guardar %d" , &mount )!=1 || !( w = Get( p , &fresh ) ) ) return FALSE;
	Keep( p , w , mount );
	return TRUE;
}

int Cromas_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	int fresh, mount = -1, croma = 0; sCROMAS *w;
	if ( p && !strncmp( szChatCommand , "/montaria_guardar" , 17 ) ) return MountCommand( p , szChatCommand );
	if ( !p || strncmp( szChatCommand , "/croma" , 6 ) || !( w = Get( p , &fresh ) ) ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/cromas_dados" ) ) SendState( p , w );
	else if ( sscanf( szChatCommand , "/croma_comprar %d %d" , &mount , &croma )==2 ) Buy( p , w , mount , croma );
	else return FALSE;
	return TRUE;
}
