// PaginaChat.cpp - the chat, group and clan windows drawn by the page (site chat.js, grupo.js, cla.js), web build only.
// See conversa.md at the site root.
//
// The page says which windows it has with PtWeb_PageUi (bits below); the game then stops drawing its own and hands over:
//   Module.ptChatLine(channel, bytes)      every line of the chat (cp1252), oldest first
//   Module.ptChatOpen(channel, name)       Enter was pressed; channel 'S' + name to whisper, 'C' clan, '' as it is
//   Module.ptParty(kind, bytes)            'U' members "serial;name;level;life%;x;z" by line, the leader first;
//                                          'P' the same without names, 'R' the group is over
//   Module.ptGrupoToggle(), ptClaOpen(), ptClaInvite(name), ptAmigoAdd(name)
//   Module.ptMissoesToggle(), ptMissaoAceita()   the missions window (site livro.js): key Q or its button, and a quest just taken
// and takes lines from it with PtWeb_LineChar, one cp1252 byte at a time and a 0 to send: like PtWeb_CmdChar, but long
// enough for a chat message, and without the 78 letters of the game's own box.
// Without the page's word (an older page, a server without Conversa.cpp) everything stays as the game draws it.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "sinbaram\\sinlinkheader.h"
#include "field.h"
#include "playsub.h"
#include "PaginaChat.h"

#ifdef PT_WEB
#include <emscripten.h>

#define PT_CHAT_MAX		256			// netplay.cpp CHATBUFF_MAX
extern CHATBUFF ChatBuff[PT_CHAT_MAX];
extern int ChatBuffCnt;
extern int GameMode;
int PtSendLine( char *szLine );		// netplay.cpp

int PtPageUi = 0;
static int PtChatSent = 0;

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_PageUi( int bits )
{
	if ( ( bits&PT_PAGE_CHAT ) && !( PtPageUi&PT_PAGE_CHAT ) ) PtChatSent = 0;		// what was said before too
	PtPageUi = bits;
	return bits;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_LineChar( int ch )
{
	static char szLine[250]; static int len = 0;
	if ( ch ) { if ( len<(int)sizeof(szLine)-1 ) szLine[len++] = (char)ch; return TRUE; }
	szLine[len] = 0; len = 0;
	if ( !lpCurPlayer || GameMode!=2 || szLine[0]!='/' ) return FALSE;
	return PtSendLine( szLine );
}

// each frame, before the interface is drawn
void PtPage_Frame()
{
	if ( !( PtPageUi&PT_PAGE_CHAT ) || !lpCurPlayer || GameMode!=2 ) return;
	cInterFace.ChatFlag = 0;
	if ( ChatBuffCnt<PtChatSent ) PtChatSent = 0;
	if ( ChatBuffCnt-PtChatSent>PT_CHAT_MAX ) PtChatSent = ChatBuffCnt-PT_CHAT_MAX;
	for ( ; PtChatSent<ChatBuffCnt; PtChatSent++ ) {
		CHATBUFF *b = &ChatBuff[PtChatSent&(PT_CHAT_MAX-1)];
		int n = lstrlen( lpCurPlayer->smCharInfo.szName );
		// what I said near me comes back from the server: my balloon
		if ( b->dwIP==smCHAR_STATE_USER && !strncmp( b->szMessage , lpCurPlayer->smCharInfo.szName , n ) && b->szMessage[n]==':' ) {
			lstrcpyn( lpCurPlayer->szChatMessage , b->szMessage , sizeof(lpCurPlayer->szChatMessage) );
			lpCurPlayer->dwChatMessageTimer = dwPlayTime+6000;
		}
		MAIN_THREAD_EM_ASM( { var f = Module['ptChatLine']; if ( f ) try { f( $0 , HEAPU8.slice( $1 , $1+$2 ) ); } catch ( e ) {} } ,
			b->dwIP<256 ? (int)b->dwIP : (int)smCHAR_STATE_USER , b->szMessage , lstrlen( b->szMessage ) );
	}
}

int PtPage_ChatOpen( const char *szChannel , const char *szName )
{
	if ( !( PtPageUi&PT_PAGE_CHAT ) ) return FALSE;
	MAIN_THREAD_EM_ASM( {
		var f = Module['ptChatOpen']; var e = $1; while ( HEAPU8[e] ) e++;
		if ( f ) try { f( UTF8ToString( $0 ) , new TextDecoder( 'windows-1252' ).decode( HEAPU8.slice( $1 , e ) ) ); } catch ( x ) {}
	} , szChannel , szName ? szName : "" );
	return TRUE;
}

// An NPC's words as a notice of the page (netplay.cpp NpcSay): the window its talk opens lies over the game's own box, and a
// phone has no chat on the screen
void PtPage_NpcSay( const char *szMsg )
{
	MAIN_THREAD_EM_ASM( {
		var f = Module['ptNpcSay'];
		if ( f ) try { f( new TextDecoder( 'windows-1252' ).decode( HEAPU8.slice( $0 , $0+$1 ) ) ); } catch ( e ) {}
	} , szMsg , lstrlen( szMsg ) );
}

int PtPage_Party( int Kind , const char *szData )
{
	if ( !( PtPageUi&PT_PAGE_GROUP ) ) return FALSE;
	MAIN_THREAD_EM_ASM( { var f = Module['ptParty']; if ( f ) try { f( String.fromCharCode( $0 ) , HEAPU8.slice( $1 , $1+$2 ) ); } catch ( e ) {} } ,
		Kind , szData , lstrlen( szData ) );
	return TRUE;
}

// TRUE: the page has that window and was called
int PtPage_Call( int Bit , const char *szFunc , const char *szName )
{
	if ( !( PtPageUi&Bit ) ) return FALSE;
	MAIN_THREAD_EM_ASM( {
		var f = Module[UTF8ToString( $0 )]; var e = $1; while ( HEAPU8[e] ) e++;
		if ( f ) try { f( new TextDecoder( 'windows-1252' ).decode( HEAPU8.slice( $1 , e ) ) ); } catch ( x ) {}
	} , szFunc , szName ? szName : "" );
	return TRUE;
}
#endif
