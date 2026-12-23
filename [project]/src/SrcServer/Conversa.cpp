// Conversa.cpp - the chat channels of the page (site chat.js). See conversa.md.
//
// The page sends one line per message, before any other command looks at it (OnSever.cpp smTRANSCODE_CHATMESSAGE):
//   /fala <channel> <text>        channel: L local, G global, P group, C clan, T trade
//   /fala S <name> <text>         whisper
// and the message goes out as the game's own chat line, so every client shows it. dwIP says the channel:
//   0x80 local (with the speaker's serial: the balloon), 1 whisper "From> name: text" / "To> name: text",
//   4 group, 5 clan, 6 trade, 7 global ("name: text"), 0 a notice for one player
// The page shows the channels only after "#PTDAILY|CH|S|1;<seconds between globals>;<between trades>;<longest text>",
// which rides on /diarias_dados: with an older server the game's own chat stays.
// A GM (an account of *GM_ACCOUNT, or in admin mode) silences someone: /silenciar <name> <minutes>, 0 gives the voice back.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

#define FALA_TEXT_MAX	160
#define FALA_GLOBAL_MS	8000
#define FALA_TRADE_MS	15000
#define FALA_BURST		6			// messages in FALA_BURST_MS, all channels
#define FALA_BURST_MS	8000
#define FALA_REPEAT_MS	60000		// the same text again in global / trade
#define FALA_IP_LOCAL	0x80		// smCHAR_STATE_USER
#define MUDO_MAX		64
#define MUDO_FILE		"DataServer\\Silenciados.txt"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *FindUserFromName( char *szName );
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp
int Segredos_OnSay( rsPLAYINFO *p , const char *szSaid );		// Segredos.cpp
int rsFiltChatMsg( rsPLAYINFO *lpPlayInfo , char *szMsg , int len );		// OnSever.cpp
int rsEventSpawn_Order( rsPLAYINFO *lpPlayInfo , char *szChatMessage );
extern DWORD dwPlayServTime;

struct sFALA {
	DWORD	serial;				// who the slot belongs to now
	DWORD	last[2];			// global, trade
	DWORD	burst , burstTime;
	DWORD	hash[2] , hashTime[2];
};
static sFALA Fala[CONNECTMAX];

struct sMUDO { char name[32]; DWORD until; };		// time(), seconds
static sMUDO Mudos[MUDO_MAX];
static int MudosRead = 0;

// cp1252 -> UTF-8, for text that goes in a #PTDAILY| line (the game hands those to the page as UTF-8).
// '|' and ';' separate the fields, so they become '/' and ','.
void Conversa_Utf8( const char *in , char *out , int size )
{
	static const unsigned short hi[32] = {
		0x20AC,'?',0x201A,0x0192,0x201E,0x2026,0x2020,0x2021,0x02C6,0x2030,0x0160,0x2039,0x0152,'?',0x017D,'?',
		'?',0x2018,0x2019,0x201C,0x201D,0x2022,0x2013,0x2014,0x02DC,0x2122,0x0161,0x203A,0x0153,'?',0x017E,0x0178 };
	int n = 0;
	for ( const BYTE *p=(const BYTE *)in; *p && n<size-4; p++ ) {
		unsigned c = *p;
		if ( c=='|' ) c = '/';
		if ( c==';' ) c = ',';
		if ( c<0x20 ) c = ' ';
		if ( c>=0x80 && c<0xA0 ) c = hi[c-0x80];
		if ( c<0x80 ) out[n++] = (char)c;
		else if ( c<0x800 ) { out[n++] = (char)( 0xC0|(c>>6) ); out[n++] = (char)( 0x80|(c&63) ); }
		else { out[n++] = (char)( 0xE0|(c>>12) ); out[n++] = (char)( 0x80|((c>>6)&63) ); out[n++] = (char)( 0x80|(c&63) ); }
	}
	out[n] = 0;
}

static int IsGm( rsPLAYINFO *p ) { return p->AdminMode>0 || Aura_IsGm( p ); }

static void SendLine( rsPLAYINFO *to , const char *szLine , DWORD dwIP )
{
	TRANS_CHATMESSAGE t;
	if ( !to || !to->lpsmSock ) return;
	lstrcpyn( t.szMessage , szLine , 250 );
	t.code = smTRANSCODE_WHISPERMESSAGE;
	t.size = 32+lstrlen( t.szMessage );
	t.dwIP = dwIP;
	t.dwObjectSerial = 0;
	to->lpsmSock->Send( (char *)&t , t.size , TRUE );
}

//---------------------------- silenced by a GM ----------------------------

static void MudosLoad()
{
	char line[96]; FILE *fp; int n = 0;
	if ( MudosRead ) return;
	MudosRead = 1;
	fp = fopen( MUDO_FILE , "r" );
	if ( !fp ) return;
	while ( n<MUDO_MAX && fgets( line , sizeof(line) , fp ) ) {
		unsigned until = 0; char name[32];
		if ( sscanf( line , "%u %31s" , &until , name )==2 && until>(unsigned)time( NULL ) ) {
			lstrcpy( Mudos[n].name , name ); Mudos[n].until = until; n++;
		}
	}
	fclose( fp );
}

static void MudosSave()
{
	FILE *fp = fopen( MUDO_FILE , "w" );
	if ( !fp ) return;
	for ( int i=0; i<MUDO_MAX; i++ )
		if ( Mudos[i].name[0] && Mudos[i].until>(DWORD)time( NULL ) ) fprintf( fp , "%u %s\n" , (unsigned)Mudos[i].until , Mudos[i].name );
	fclose( fp );
}

static int MudoMinutes( rsPLAYINFO *p )		// minutes left, 0 = may speak
{
	DWORD now = (DWORD)time( NULL );
	MudosLoad();
	for ( int i=0; i<MUDO_MAX; i++ )
		if ( Mudos[i].name[0] && Mudos[i].until>now && !lstrcmpi( Mudos[i].name , p->smCharInfo.szName ) ) return ( Mudos[i].until-now+59 )/60;
	return 0;
}

static void Silence( rsPLAYINFO *gm , const char *args )
{
	char name[32] , msg[160]; int minutes = -1 , i , free = -1;
	DWORD now = (DWORD)time( NULL );
	name[0] = 0;
	sscanf( args , "%31s %d" , name , &minutes );
	if ( !name[0] || minutes<0 ) { SendLine( gm , "> Use: /silenciar Nome minutos (0 devolve a voz)" , 0 ); return; }
	if ( minutes>43200 ) minutes = 43200;		// 30 days
	MudosLoad();
	for ( i=0; i<MUDO_MAX; i++ ) {
		if ( !lstrcmpi( Mudos[i].name , name ) ) break;
		if ( free<0 && ( !Mudos[i].name[0] || Mudos[i].until<=now ) ) free = i;
	}
	if ( i==MUDO_MAX ) i = free;
	if ( i<0 ) { SendLine( gm , "> A lista de silenciados est\341 cheia." , 0 ); return; }
	lstrcpy( Mudos[i].name , name );
	Mudos[i].until = now+minutes*60;
	MudosSave();
	if ( minutes ) wsprintf( msg , "> %s fica em sil\352ncio por %d min." , name , minutes );
	else wsprintf( msg , "> %s pode falar de novo." , name );
	SendLine( gm , msg , 0 );
	rsPLAYINFO *p = FindUserFromName( name );
	if ( !p ) return;
	if ( minutes ) wsprintf( msg , "> Um GM deixou voc\352 em sil\352ncio por %d min." , minutes );
	else lstrcpy( msg , "> Voc\352 pode falar de novo." );
	SendLine( p , msg , 0 );
}

//---------------------------- speaking ----------------------------

static DWORD Hash( const char *s )
{
	DWORD h = 5381;
	for ( ; *s; s++ ) if ( *s!=' ' ) h = h*33 + (BYTE)tolower( (BYTE)*s );
	return h;
}

// may this player speak now? kind: 0 global, 1 trade, -1 the other channels. Says why not.
static int MaySpeak( rsPLAYINFO *p , int kind , const char *text )
{
	static const DWORD wait[2] = { FALA_GLOBAL_MS , FALA_TRADE_MS };
	static const char *name[2] = { "Global" , "Troca" };
	char msg[160]; DWORD now = GetCurrentTime(); int m = MudoMinutes( p );
	if ( m ) { wsprintf( msg , "> Voc\352 est\341 em sil\352ncio por mais %d min." , m ); SendLine( p , msg , 0 ); return FALSE; }
	if ( IsGm( p ) ) return TRUE;

	sFALA *f = &Fala[p-rsPlayInfo];
	if ( f->serial!=p->dwObjectSerial ) { ZeroMemory( f , sizeof(sFALA) ); f->serial = p->dwObjectSerial; }
	if ( now-f->burstTime>FALA_BURST_MS ) { f->burstTime = now; f->burst = 0; }
	if ( f->burst>=FALA_BURST ) { SendLine( p , "> Calma! Espere alguns segundos para falar de novo." , 0 ); return FALSE; }
	if ( kind>=0 ) {
		DWORD h = Hash( text );
		if ( f->last[kind] && now-f->last[kind]<wait[kind] ) {
			wsprintf( msg , "> Espere %d s para falar de novo no canal %s." , ( wait[kind]-( now-f->last[kind] )+999 )/1000 , name[kind] );
			SendLine( p , msg , 0 );
			return FALSE;
		}
		if ( f->hash[kind]==h && f->hashTime[kind] && now-f->hashTime[kind]<FALA_REPEAT_MS ) {
			SendLine( p , "> Voc\352 acabou de mandar essa mesma mensagem." , 0 );
			return FALSE;
		}
		f->last[kind] = f->hashTime[kind] = now ? now : 1;
		f->hash[kind] = h;
	}
	f->burst++;
	return TRUE;
}

static void ToAll( const char *line , DWORD dwIP )
{
	for ( int i=0; i<CONNECTMAX; i++ )
		if ( rsPlayInfo[i].lpsmSock && rsPlayInfo[i].dwObjectSerial ) SendLine( &rsPlayInfo[i] , line , dwIP );
}

static void Whisper( rsPLAYINFO *p , char *text )
{
	char name[32] , line[256]; int n = 0;
	while ( *text==' ' ) text++;
	while ( *text && *text!=' ' && n<31 ) name[n++] = *text++;
	name[n] = 0;
	while ( *text==' ' ) text++;
	if ( !name[0] || !*text ) return;
	rsPLAYINFO *to = FindUserFromName( name );
	if ( !to || !to->lpsmSock || ( to->HideMode && !IsGm( p ) ) ) {
		wsprintf( line , "> %s n\343o est\341 no jogo agora." , name );
		SendLine( p , line , 0 );
		return;
	}
	if ( to==p ) { SendLine( p , "> Esse \351 voc\352." , 0 ); return; }
	if ( to->WhisperMode && !IsGm( p ) ) {
		wsprintf( line , "> %s n\343o est\341 recebendo sussurros." , to->smCharInfo.szName );
		SendLine( p , line , 0 );
		return;
	}
	if ( !MaySpeak( p , -1 , text ) ) return;
	wsprintf( line , "To> %s: %s" , to->smCharInfo.szName , text );
	SendLine( p , line , 1 );
	wsprintf( line , "From> %s: %s" , p->smCharInfo.szName , text );
	SendLine( to , line , 1 );
}

static void Speak( rsPLAYINFO *p , char channel , char *text )
{
	char line[256]; int i;
	while ( *text==' ' ) text++;
	if ( !*text ) return;
	// a GM who is not hiding is seen as one where everybody reads
	wsprintf( line , "%s%s: %s" , ( channel=='G' || channel=='T' ) && Aura_IsGm( p ) && !p->HideMode ? "[GM] " : "" , p->smCharInfo.szName , text );

	switch ( channel ) {
	case 'G':
		if ( MaySpeak( p , 0 , text ) ) ToAll( line , 7 );
		break;
	case 'T':
		if ( MaySpeak( p , 1 , text ) ) ToAll( line , 6 );
		break;
	case 'P':
		if ( !p->lpPartyMaster ) { SendLine( p , "> Voc\352 n\343o est\341 em um grupo." , 0 ); break; }
		if ( !MaySpeak( p , -1 , text ) ) break;
		for ( i=0; i<PARTY_PLAYER_MAX; i++ ) SendLine( p->lpPartyMaster->lpPartyPlayers[i] , line , 4 );
		break;
	case 'C':
		if ( !p->dwClanCode ) { SendLine( p , "> Voc\352 n\343o est\341 em um cl\343." , 0 ); break; }
		if ( !MaySpeak( p , -1 , text ) ) break;
		for ( i=0; i<CONNECTMAX; i++ )
			if ( rsPlayInfo[i].lpsmSock && rsPlayInfo[i].dwClanCode==p->dwClanCode ) SendLine( &rsPlayInfo[i] , line , 5 );
		break;
	default:		// local: those near hear it, with the balloon over the head (OnSever.cpp sends szChatMessage)
		if ( Segredos_OnSay( p , line ) ) break;		// the answer to a secret: nobody else hears it
		if ( !MaySpeak( p , -1 , text ) ) break;
		SendLine( p , line , FALA_IP_LOCAL );
		lstrcpy( p->szChatMessage , line );
		p->ChatMsgMode = 0;
		if ( rsEventSpawn_Order( p , line ) ) rsFiltChatMsg( p , line , lstrlen( line ) );
	}
}

// TRUE: the line was for the chat (nothing else may read it: a whisper must not reach the command log)
int Conversa_OnLine( rsPLAYINFO *p , char *szLine )
{
	char text[FALA_TEXT_MAX+40]; int size;
	if ( szLine[0]!='/' ) return FALSE;
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !strncmp( szLine , "/silenciar" , 10 ) && ( szLine[10]==' ' || !szLine[10] ) ) {
		if ( !IsGm( p ) ) return FALSE;
		Silence( p , szLine+10 );
		return TRUE;
	}
	if ( strncmp( szLine , "/fala " , 6 ) || !szLine[6] || szLine[7]!=' ' ) return FALSE;
	// a whisper carries the name too
	size = szLine[6]=='S' ? (int)sizeof(text) : FALA_TEXT_MAX+1;
	lstrcpyn( text , szLine+8 , size );
	for ( BYTE *q=(BYTE *)text; *q; q++ ) if ( *q<0x20 ) *q = ' ';
	for ( int n=lstrlen( text ); n>0 && text[n-1]==' '; ) text[--n] = 0;
	p->dwMacroTime = dwPlayServTime;		// whoever talks is there
	if ( szLine[6]=='S' ) Whisper( p , text );
	else Speak( p , szLine[6] , text );
	return TRUE;
}

int Conversa_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char msg[80];
	if ( !p || lstrcmpi( szChatCommand , "/diarias_dados" ) ) return FALSE;
	wsprintf( msg , "#PTDAILY|CH|S|1;%d;%d;%d" , FALA_GLOBAL_MS/1000 , FALA_TRADE_MS/1000 , FALA_TEXT_MAX );
	SendQuickMessage2( p , msg );
	return FALSE;
}
