// Guarda.cpp - keeps what the players have: files that are never left half written, prizes that wait for room in the
// Item Distributor, and what belonged to a deleted character. See guarda.md.
//
//   DataServer\Guardados\<nn>\<account>.txt			prizes that did not fit: "CODE<TAB>where it came from", oldest first
//   DataServer\Apagados\<date-time>-<character>\		the files of a deleted character, as they were, and conta.txt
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
#include "Guarda.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp

// ---- files -------------------------------------------------------------------------------------
// The new text goes to <file>.new and only when it is whole takes the place of the old one: a server that falls in the
// middle, or a full disk, leaves what was there before.
FILE *Guarda_Abrir( const char *szFile )
{
	static const char *volatile szMark = "GUARDA-1";		// lets the update script check that this server.exe has it
	char szTemp[200];
	(void)szMark;
	wsprintf( szTemp , "%s.new" , szFile );
	return fopen( szTemp , "w" );
}

int Guarda_Trocar( const char *szTemp , const char *szFile )
{
#ifdef __EMSCRIPTEN__
	DeleteFile( szFile );
	int ok = MoveFile( szTemp , szFile )!=0;
#else
	int ok = MoveFileExA( szTemp , szFile , MOVEFILE_REPLACE_EXISTING )!=0;
#endif
	if ( !ok ) DeleteFile( szTemp );
	return ok;
}

int Guarda_Fechar( FILE *fp , const char *szFile )
{
	char szTemp[200];
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	wsprintf( szTemp , "%s.new" , szFile );
	if ( !ok ) { DeleteFile( szTemp ); return FALSE; }
	return Guarda_Trocar( szTemp , szFile );
}

// ---- prizes ------------------------------------------------------------------------------------
static int WaitFile( const char *szID , char *szFile )
{
	unsigned h = 0;
	if ( !szID[0] || lstrlen( szID )>31 || strpbrk( szID , "\\/:*?\"<>|" ) ) return FALSE;
	for ( const char *q=szID; *q; q++ ) h = h*31 + (unsigned char)tolower( (unsigned char)*q );
	CreateDirectory( "DataServer\\Guardados" , NULL );
	wsprintf( szFile , "DataServer\\Guardados\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Guardados\\%02d\\%s.txt" , h%100 , szID );
	return TRUE;
}

static int KnownItem( const char *szCode )
{
	for ( int i=0; i<MAX_ITEM; i++ ) if ( !lstrcmpi( sItem[i].LastCategory , szCode ) ) return sItem[i].CODE!=0;
	return FALSE;
}

int Premio_Dar( rsPLAYINFO *p , const char *szCode , const char *szDoc )
{
	static DWORD dwTold[CONNECTMAX];
	char szFile[128]; FILE *fp; int i = (int)( p-rsPlayInfo );
	if ( rsPostBoxFree( p )>0 ) return rsAddPostBoxItem( p , (char *)szCode , (char *)szDoc );
	if ( !szCode[0] || !KnownItem( szCode ) || !WaitFile( p->szID , szFile ) ) return FALSE;
	fp = fopen( szFile , "a" );
	if ( !fp ) return FALSE;
	int ok = fprintf( fp , "%s\t%.100s\n" , szCode , szDoc )>0;
	if ( fclose( fp ) ) ok = FALSE;
	if ( ok && i>=0 && i<CONNECTMAX && ( !dwTold[i] || GetTickCount()-dwTold[i]>5000 ) ) {		// once for a whole chest
		dwTold[i] = GetTickCount()|1;
		SendQuickMessage2( p , (char *)"> O Distribuidor de Itens esta cheio. O premio ficou guardado e chega quando voce retirar alguns itens." );
	}
	return ok;
}

#define WAIT_LINE	160
void Premio_Entregar( rsPLAYINFO *p )
{
	static char take[POST_ITEM_MAX][WAIT_LINE];
	char szFile[128], line[WAIT_LINE]; FILE *in, *out; int room, n = 0, left = 0;
	if ( !WaitFile( p->szID , szFile ) || GetFileAttributes( szFile )==0xFFFFFFFF ) return;
	room = rsPostBoxFree( p );
	if ( room<=0 ) return;
	in = fopen( szFile , "r" );
	if ( !in ) return;
	out = Guarda_Abrir( szFile );
	if ( !out ) { fclose( in ); return; }
	while ( fgets( line , sizeof(line) , in ) ) {
		if ( n<room && n<POST_ITEM_MAX ) lstrcpy( take[n++] , line );
		else { fputs( line , out ); left++; }
	}
	fclose( in );
	if ( !Guarda_Fechar( out , szFile ) ) return;		// before the items: never twice
	if ( !left ) DeleteFile( szFile );
	for ( int i=0; i<n; i++ ) {
		take[i][strcspn( take[i] , "\r\n" )] = 0;
		char *doc = strchr( take[i] , '\t' );
		if ( doc ) *doc++ = 0;
		rsAddPostBoxItem( p , take[i] , doc ? doc : (char *)"Premio guardado" );
	}
	if ( n ) SendQuickMessage2( p , (char *)"> Os premios que estavam guardados chegaram ao Distribuidor de Itens." );
}

// ---- a deleted character -----------------------------------------------------------------------
// The name is free again, and these files are found by the name: whoever took it would have the wings, the companions and
// the seals. They are moved away, not deleted, so that a character brought back can have them again.
void Asas_Forget( const char *szName );
void Pets_Forget( const char *szName );
void Ordem_Forget( const char *szName );
void Mes_Forget( const char *szName );			// OrdemCasas.cpp
void Contratos_Forget( const char *szName );
void Cartas_Forget( const char *szName );
void Titulo_Forget( const char *szName );
void Novidades_Forget( const char *szName );
void Elos_Forget( const char *szName );
void Chama_Forget( const char *szName );
void Companhia_Forget( const char *szName );
void Divino_Forget( const char *szName );
const char *Basicas_Key( int i );
void Torre_Forget( const char *szName );

void Personagem_Apagado( const char *szID , const char *szName )
{
	static const struct { const char *dir , *ext; } Of[] = {
		{ "Asas" , "txt" } , { "Asas" , "evo" } , { "Pets" , "txt" } , { "Jornada" , "txt" } , { "Ordem" , "txt" } ,
		{ "Contratos" , "txt" } , { "Cartas" , "txt" } , { "Titulo" , "txt" } , { "Novidades" , "txt" } ,
		{ "Masmorras" , "txt" } , { "Boas" , "txt" } , { "Divino" , "txt" } ,
		{ "Elos" , "txt" } , { "Chama" , "txt" } , { "Companhia" , "txt" } };
	unsigned h = 0; char name[40], dir[128], from[160], to[200]; int n = 0; SYSTEMTIME st; FILE *fp;
	if ( !szName || !szName[0] ) return;

	// first what is in memory, or it would be written again
	Asas_Forget( szName ); Pets_Forget( szName ); Ordem_Forget( szName ); Mes_Forget( szName );
	Contratos_Forget( szName ); Cartas_Forget( szName ); Titulo_Forget( szName ); Novidades_Forget( szName );
	Elos_Forget( szName ); Chama_Forget( szName ); Companhia_Forget( szName );
	Divino_Forget( szName ); Torre_Forget( szName );

	for ( const char *q=szName; *q && n<32; q++ ) {		// as each of them makes its file's name
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	GetLocalTime( &st );
	CreateDirectory( "DataServer\\Apagados" , NULL );
	wsprintf( dir , "DataServer\\Apagados\\%04d%02d%02d-%02d%02d%02d-%s" , st.wYear , st.wMonth , st.wDay , st.wHour , st.wMinute , st.wSecond , name );
	CreateDirectory( dir , NULL );
	wsprintf( to , "%s\\conta.txt" , dir );
	fp = fopen( to , "w" );
	if ( fp ) { fprintf( fp , "%s\n%s\n" , szID , szName ); fclose( fp ); }
	for ( int i=0; i<(int)( sizeof(Of)/sizeof(Of[0]) ); i++ ) {
		wsprintf( from , "DataServer\\%s\\%02d\\%s.%s" , Of[i].dir , h%100 , name , Of[i].ext );
		if ( GetFileAttributes( from )==0xFFFFFFFF ) continue;
		wsprintf( to , "%s\\%s.%s" , dir , Of[i].dir , Of[i].ext );
		if ( !MoveFile( from , to ) ) DeleteFile( from );
	}
	for ( int level=1; level<=CHAR_LEVEL_MAX; level++ ) {		// the class kits already given (Boas.cpp)
		wsprintf( from , "DataServer\\Boas\\%02d\\%s.txt.n%d" , h%100 , name , level );
		if ( GetFileAttributes( from )==0xFFFFFFFF ) continue;
		wsprintf( to , "%s\\Boas.txt.n%d" , dir , level );
		if ( !MoveFile( from , to ) ) DeleteFile( from );
	}
	for ( int q=0; Basicas_Key( q ); q++ )		// the prizes of the game's own quests (Basicas.cpp)
		for ( int x=0; x<2; x++ ) {
			wsprintf( from , "DataServer\\Boas\\%02d\\%s.txt.m%s%s" , h%100 , name , x ? "x" : "" , Basicas_Key( q ) );
			if ( GetFileAttributes( from )==0xFFFFFFFF ) continue;
			wsprintf( to , "%s\\Boas.txt.m%s%s" , dir , x ? "x" : "" , Basicas_Key( q ) );
			if ( !MoveFile( from , to ) ) DeleteFile( from );
		}
}
