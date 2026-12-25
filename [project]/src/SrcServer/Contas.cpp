// Contas.cpp - a new account is born on the site. The game's login has no list of accounts: the first password typed for
// an ID used to become its password, so any ID made an account. Now the server asks the site first. See contas.md.
//
// The one who talks to the site is a small program on the VPS (tools/contas/contas.py); the two meet in a folder:
//   DataServer\contas\vivo				the time (seconds) the site last answered: without it nobody is asked, as before
//   DataServer\contas\pede\<n>.txt		"ID SHA256(id:password)", written here
//   DataServer\contas\diz\<n>.txt		the answer: site (this is the account's password), senha (it is another), livre (nobody has the ID)
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "Contas.h"

#define CONTAS_LIVE		180			// seconds since the site last answered
#define CONTAS_WAIT		6000		// ms for one answer; the login thread waits

static DWORD ShaRotate( DWORD v , int n ) { return ( v>>n )|( v<<( 32-n ) ); }

// SHA-256 of a short text (under 119 letters), in hex
static void Sha256( const char *szText , char *szOut )
{
	static const DWORD K[64] = {
		0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
		0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
		0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
		0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
		0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
		0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
		0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
		0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2 };
	DWORD h[8] = { 0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19 };
	unsigned char b[128];
	int len = (int)strlen( szText );
	if ( len>118 ) len = 118;
	int size = len+9<=64 ? 64 : 128;
	memset( b , 0 , sizeof(b) );
	memcpy( b , szText , len );
	b[len] = 0x80;
	b[size-2] = (unsigned char)( ( len*8 )>>8 );
	b[size-1] = (unsigned char)( len*8 );
	for ( int at=0; at<size; at+=64 ) {
		DWORD w[64] , v[8];
		for ( int i=0; i<16; i++ ) w[i] = ( (DWORD)b[at+i*4]<<24 )|( (DWORD)b[at+i*4+1]<<16 )|( (DWORD)b[at+i*4+2]<<8 )|b[at+i*4+3];
		for ( int i=16; i<64; i++ )
			w[i] = w[i-16]+w[i-7]+( ShaRotate( w[i-15] , 7 )^ShaRotate( w[i-15] , 18 )^( w[i-15]>>3 ) )
				+( ShaRotate( w[i-2] , 17 )^ShaRotate( w[i-2] , 19 )^( w[i-2]>>10 ) );
		memcpy( v , h , sizeof(v) );
		for ( int i=0; i<64; i++ ) {
			DWORD t1 = v[7]+( ShaRotate( v[4] , 6 )^ShaRotate( v[4] , 11 )^ShaRotate( v[4] , 25 ) )+( ( v[4]&v[5] )^( ~v[4]&v[6] ) )+K[i]+w[i];
			DWORD t2 = ( ShaRotate( v[0] , 2 )^ShaRotate( v[0] , 13 )^ShaRotate( v[0] , 22 ) )+( ( v[0]&v[1] )^( v[0]&v[2] )^( v[1]&v[2] ) );
			memmove( v+1 , v , 7*sizeof(DWORD) );
			v[4] += t1;
			v[0] = t1+t2;
		}
		for ( int i=0; i<8; i++ ) h[i] += v[i];
	}
	for ( int i=0; i<8; i++ ) sprintf( szOut+i*8 , "%08x" , (unsigned int)h[i] );
}

static int ContasLive()
{
	char s[32] = "";
	FILE *fp = fopen( "DataServer\\contas\\vivo" , "rb" );
	if ( !fp ) return FALSE;
	fread( s , 1 , sizeof(s)-1 , fp );
	fclose( fp );
	int ago = (int)( (unsigned int)time( NULL )-(unsigned int)strtoul( s , NULL , 10 ) );
	return ago>-60 && ago<CONTAS_LIVE;
}

int Contas_Ask( const char *szID , const char *szPassword )
{
	static const char *volatile szMark = "CONTAS-1";		// lets the update script check that this server.exe has it
	static volatile LONG Count;
	char szLow[40] , szText[100] , szHash[68] , szNew[80] , szAsk[80] , szSay[80] , s[16];
	(void)szMark;
	if ( !ContasLive() ) return CONTAS_OFF;
	if ( strlen( szID )>=sizeof(szLow) || strlen( szPassword )>=48 ) return CONTAS_FREE;
	int i = 0;
	for ( ; szID[i]; i++ ) szLow[i] = szID[i]>='A' && szID[i]<='Z' ? szID[i]+32 : szID[i];
	szLow[i] = 0;
	sprintf( szText , "%s:%s" , szLow , szPassword );
	Sha256( szText , szHash );

	unsigned int n = (unsigned int)time( NULL );
	int c = (int)( InterlockedIncrement( &Count )&0xFFFF );
	sprintf( szNew , "DataServer\\contas\\pede\\%08x%04x.new" , n , c );
	sprintf( szAsk , "DataServer\\contas\\pede\\%08x%04x.txt" , n , c );
	sprintf( szSay , "DataServer\\contas\\diz\\%08x%04x.txt" , n , c );
	FILE *fp = fopen( szNew , "wb" );
	if ( !fp ) return CONTAS_WAITING;
	fprintf( fp , "%s %s\n" , szLow , szHash );
	fclose( fp );
	if ( !MoveFile( szNew , szAsk ) ) { DeleteFile( szNew ); return CONTAS_WAITING; }

	DWORD dwStart = GetTickCount();
	while ( GetTickCount()-dwStart<CONTAS_WAIT ) {
		Sleep( 50 );
		fp = fopen( szSay , "rb" );
		if ( !fp ) continue;
		memset( s , 0 , sizeof(s) );
		fread( s , 1 , sizeof(s)-1 , fp );
		fclose( fp );
		DeleteFile( szSay );
		if ( !strncmp( s , "site" , 4 ) ) return CONTAS_YES;
		if ( !strncmp( s , "senha" , 5 ) ) return CONTAS_PASSWORD;
		if ( !strncmp( s , "livre" , 5 ) ) return CONTAS_FREE;
		return CONTAS_WAITING;
	}
	DeleteFile( szAsk );
	return CONTAS_WAITING;
}
