// In-game clans: no clan website, no ASP/ASPX, no SQL. See ClanInGame.h and clan.md (site root).
//
// Client: the clan menu's worker thread (WebDB, auth.cpp) calls ClanWeb_Request() with the URL it
// used to fetch from the clan site. The game's main thread sends it to the game server
// (smTRANSCODE_CLAN_WEBREQ) - only the main thread may send, the packet counter is not thread safe -
// and the worker waits for the reply (smTRANSCODE_CLAN_WEBREPLY, in parts).
//
// Server: rsClanWeb_Request() answers with the same text the old ASP pages wrote (the copy in
// [old]\clan.pristonworld.com\[old]\ServerMain), from DataServer\Clan\clans.txt. Clan marks are
// DataServer\Clan\Mark\<mark number>.bmp (32x32 24-bit). Ranks: owners (up to *CLAN_MAX_OWNERS, the
// founder first), vice leaders (up to *CLAN_MAX_VICES) and members (*CLAN_MAX_MEMBERS, 0 = no limit).
//
// Clan mark number (the character's ClassClan): 1 VV CCCCCC - "1" for this server, VV the mark
// version (changes with each new mark so every client fetches it again), CCCCCC the clan's id.
// GetClanCode() drops VV, so the clan code stays the same when the mark changes.

#define _WIN32_WINNT    0x0601
#define _WIN32_WINDOWS  0x040a

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <ctype.h>
#include <vector>
#include <string>

#include "resource.h"
#include "smwsock.h"
#include "smlib3d\\smd3d.h"
#include "character.h"
#include "fileread.h"
#include "playmain.h"
#include "field.h"
#include "sinbaram\\sinlinkheader.h"
#include "language.h"
#include "SrcServer\\onserver.h"
#include "ClanInGame.h"
#include "SrcServer\\SodScore.h"

#ifdef PT_WEB
#include <emscripten.h>
#endif

// The error codes ISAOCHECK expects (TJBOY\isaocheck\isaocheck.h)
#define CLANWEB_OK				1001	// ISAO_ERR_WINSOCK_NOERR
#define CLANWEB_ERR_CONNECT		1004	// ISAO_ERR_TCP_CONNECT
#define CLANWEB_ERR_TIMEOUT		1006	// ISAO_ERR_SSL_TIMEOUT

extern rsSERVER_CONFIG	rsServerConfig;

//=====================================================================================
//  Client
//=====================================================================================

extern smWINSOCK	*smWsockServer;
extern smWINSOCK	*smWsockDataServer;
extern HWND			hwnd;

int g_ClanMakeLevel = 40;		// replaced by the server's *CLAN_MAKE_LEVEL (CLevel= in its reply)
int g_ClanInGame = FALSE;		// set in auth.cpp when the server names its clan server "ingame"
int g_ClanMinCount = 6;			// the server's *CLAN_MIN_COUNT (0: no rule) - CMinCnt= in its replies
int g_ClanRemoveDays = 10;		// the server's *CLAN_REMOVE_DAYS - CRemoveDays=

// The clan's vice leaders, from the member list (CVices=a,b,c): the leader menu's Sub Chief list
// releases a vice leader and appoints anyone else.
static char ClanVices[512] = "";
void ClanWeb_ParseVices( const char *lpReply )
{
	const char *p = lpReply ? strstr( lpReply , "CVices=" ) : NULL;
	ClanVices[0] = 0;
	if ( !p ) return;
	p += 7;
	int n = 0;
	while ( *p && *p!='\r' && *p!='\n' && n<(int)sizeof(ClanVices)-2 ) ClanVices[n++] = *p++;
	ClanVices[n] = 0;
}

int ClanWeb_IsVice( const char *szName )
{
	int len = lstrlen( szName );
	if ( !len ) return FALSE;
	for ( const char *p = ClanVices; *p; ) {
		const char *e = strchr( p , ',' );
		int l = e ? (int)( e-p ) : lstrlen( p );
		if ( l==len && _strnicmp( p , szName , len )==0 ) return TRUE;
		if ( !e ) break;
		p = e+1;
	}
	return FALSE;
}

void ClanWeb_ParseRules( const char *lpReply )
{
	const char *p;
	int Min = g_ClanMinCount, Days = g_ClanRemoveDays;
	if ( !lpReply ) return;
	if ( ( p = strstr( lpReply , "CMinCnt=" ) )!=NULL ) Min = atoi( p+8 );
	if ( ( p = strstr( lpReply , "CRemoveDays=" ) )!=NULL ) Days = atoi( p+12 );
	if ( Min<0 ) Min = 0;
	if ( Days<1 ) Days = 1;
	if ( Min!=g_ClanMinCount || Days!=g_ClanRemoveDays ) {
		g_ClanMinCount = Min;
		g_ClanRemoveDays = Days;
		if ( g_ClanInGame ) ClanWeb_SetTexts();
	}
}

static CRITICAL_SECTION	csClanWeb;		// guards the request below
static CRITICAL_SECTION	csClanWebCall;	// one request at a time
static CRITICAL_SECTION	csClans;		// server: the clan list
static volatile int		ClanWebInit = 0;
static volatile int		ReqState = 0;	// 0 idle, 1 waiting for the main thread, 2 sent, 3 reply complete
static int				ReqID = 0;
static char				ReqUrl[CLAN_WEB_DATA_MAX];
static char				*ReplyBuf = NULL;
static int				ReplyMax = 0;
static int				ReplyGot = 0;
static int				ReplyTotal = -1;

// the locks are made before main() runs, so no thread can race to make them
static struct CLANWEB_INIT_ONCE {
	CLANWEB_INIT_ONCE() {
		InitializeCriticalSection( &csClanWeb );
		InitializeCriticalSection( &csClanWebCall );
		InitializeCriticalSection( &csClans );
		ClanWebInit = 2;
	}
} ClanWebInitOnce;

static void ClanWeb_Init()
{
}

static smWINSOCK *ClanWeb_Sock()
{
	if ( smWsockServer ) return smWsockServer;
	return smWsockDataServer;
}

int ClanWeb_Request( const char *szUrl , char *lpReply , int MaxReply , int *lpReplyLen )
{
	int cnt, Result;

	ClanWeb_Init();
	if ( lpReplyLen ) *lpReplyLen = 0;
	if ( lpReply && MaxReply>0 ) lpReply[0] = 0;
	if ( !ClanWeb_Sock() ) return CLANWEB_ERR_CONNECT;

	// Only the part after the host: "/ServerMain/isClanMember.asp?userid=..."
	const char *lpPath = strstr( szUrl , "://" );
	lpPath = lpPath ? strchr( lpPath+3 , '/' ) : szUrl;
	if ( !lpPath ) lpPath = "/";
	while ( *lpPath==' ' ) lpPath++;

	EnterCriticalSection( &csClanWebCall );

	EnterCriticalSection( &csClanWeb );
	ReqID++;
	lstrcpyn( ReqUrl , lpPath , sizeof(ReqUrl) );
	// strip what the old raw-socket requests added ("GET ...\r\n\r\n")
	for ( cnt=0; ReqUrl[cnt]; cnt++ ) if ( ReqUrl[cnt]=='\r' || ReqUrl[cnt]=='\n' ) { ReqUrl[cnt] = 0; break; }
	ReplyBuf = lpReply;
	ReplyMax = MaxReply;
	ReplyGot = 0;
	ReplyTotal = -1;
	ReqState = 1;
	LeaveCriticalSection( &csClanWeb );

	if ( hwnd ) PostMessage( hwnd , SWM_CLANWEB , 0 , 0 );

	Result = CLANWEB_ERR_TIMEOUT;
	for ( cnt=0; cnt<1500; cnt++ ) {			// 15 s
		if ( ReqState==3 ) { Result = CLANWEB_OK; break; }
		if ( cnt && (cnt%100)==0 && ReqState==1 && hwnd ) PostMessage( hwnd , SWM_CLANWEB , 0 , 0 );
		Sleep( 10 );
	}

	EnterCriticalSection( &csClanWeb );
	if ( Result==CLANWEB_OK ) {
		if ( lpReplyLen ) *lpReplyLen = ReplyGot;
		if ( lpReply && ReplyGot<MaxReply ) lpReply[ReplyGot] = 0;
	}
	else {
		// the page log (F12 console): a clan menu error after this line is a timeout, not a refusal
		printf( "[clan] no answer from the server in 15 s (state %d): %s\n" , ReqState , ReqUrl );
	}
	ReplyBuf = NULL;
	ReplyMax = 0;
	ReqState = 0;
	LeaveCriticalSection( &csClanWeb );

	LeaveCriticalSection( &csClanWebCall );
	return Result;
}

// Clan mark chosen in the browser: bytes waiting to be sent (main thread only)
static BYTE		MarkBuff[CLAN_MARK_FILE_SIZE+2];
static int		MarkLen = 0;

void ClanWeb_Pump()
{
	smWINSOCK *lpsmSock;
	TRANS_CLAN_WEB	TransClanWeb;

	if ( ClanWebInit!=2 ) return;

#ifdef PT_WEB
	// a clan mark made by the page (ClanWeb_PickMark): copy it out of JavaScript
	if ( !MarkLen ) {
		int len = EM_ASM_INT( {
			var b = Module['ptClanMark'];
			if ( !b ) return 0;
			delete Module['ptClanMark'];
			if ( b.length>$1 ) return 0;
			HEAPU8.set( b , $0 );
			return b.length;
		}, MarkBuff, (int)sizeof(MarkBuff) );
		if ( len==CLAN_MARK_FILE_SIZE ) MarkLen = len;
	}
#endif
#ifdef PT_WEB
	// the clan window (web\clan.js) left a request in Module.ptClanUiReq: "list", "rank ..." (ASCII)
	{
		static char UiReq[512];
		static int UiReqID = 0;
		int len = EM_ASM_INT( {
			var s = Module['ptClanUiReq'];
			if ( !s ) return 0;
			delete Module['ptClanUiReq'];
			s = String( s );
			var n = Math.min( s.length, $1 - 1 );
			for ( var i = 0; i < n; i++ ) HEAPU8[$0 + i] = s.charCodeAt( i ) & 0x7F;
			return n;
		}, UiReq, (int)sizeof(UiReq) );
		lpsmSock = len>0 ? ClanWeb_Sock() : NULL;
		if ( lpsmSock ) {
			ZeroMemory( &TransClanWeb , 24 );
			TransClanWeb.code = smTRANSCODE_CLAN_UIREQ;
			TransClanWeb.ReqID = ++UiReqID;
			memcpy( TransClanWeb.Data , UiReq , len );
			TransClanWeb.Data[len] = 0;
			TransClanWeb.Len = len+1;
			TransClanWeb.size = ( 24 + TransClanWeb.Len + 3 )&~3;
			lpsmSock->Send2( (char *)&TransClanWeb , TransClanWeb.size , TRUE );
		}
	}
#endif

	if ( MarkLen ) {
		lpsmSock = ClanWeb_Sock();
		if ( lpsmSock ) {
			TRANS_CLAN_MARK TransClanMark;
			ZeroMemory( &TransClanMark , sizeof(TransClanMark) );
			TransClanMark.code = smTRANSCODE_CLAN_MARKUP;
			TransClanMark.Len = MarkLen;
			memcpy( TransClanMark.Data , MarkBuff , MarkLen );
			TransClanMark.size = (int)( sizeof(TRANS_CLAN_MARK)-sizeof(TransClanMark.Data) ) + MarkLen;
			lpsmSock->Send2( (char *)&TransClanMark , TransClanMark.size , TRUE );
		}
		MarkLen = 0;
	}

	if ( ReqState!=1 ) return;

	EnterCriticalSection( &csClanWeb );
	if ( ReqState==1 ) {
		lpsmSock = ClanWeb_Sock();
		if ( lpsmSock ) {
			ZeroMemory( &TransClanWeb , 24 );
			TransClanWeb.code = smTRANSCODE_CLAN_WEBREQ;
			TransClanWeb.ReqID = ReqID;
			TransClanWeb.Len = lstrlen( ReqUrl )+1;
			memcpy( TransClanWeb.Data , ReqUrl , TransClanWeb.Len );
			TransClanWeb.size = 24 + TransClanWeb.Len;
			TransClanWeb.size = (TransClanWeb.size+3)&~3;
			lpsmSock->Send2( (char *)&TransClanWeb , TransClanWeb.size , TRUE );
			ReqState = 2;
		}
	}
	LeaveCriticalSection( &csClanWeb );
}

int ClanWeb_RecvReply( TRANS_CLAN_WEB *lpPacket )
{
	if ( ClanWebInit!=2 ) return FALSE;

	EnterCriticalSection( &csClanWeb );
	if ( ReqState==2 && lpPacket->ReqID==ReqID ) {
		int len = lpPacket->Len;
		int ofs = lpPacket->Offset;
		if ( len<0 ) len = 0;
		if ( len>CLAN_WEB_DATA_MAX ) len = CLAN_WEB_DATA_MAX;
		ReplyTotal = lpPacket->Total;
		if ( ReplyBuf && ofs>=0 && ofs<ReplyMax ) {
			if ( ofs+len>ReplyMax ) len = ReplyMax-ofs;
			memcpy( ReplyBuf+ofs , lpPacket->Data , len );
		}
		ReplyGot += lpPacket->Len;
		if ( ReplyGot>=ReplyTotal ) {
			if ( ReplyGot>ReplyMax ) ReplyGot = ReplyMax;
			ReqState = 3;
		}
	}
	LeaveCriticalSection( &csClanWeb );
	return TRUE;
}

// The clan window's data from the server (JSON, cp949) - put back together and handed to the page
int ClanWeb_RecvUi( TRANS_CLAN_WEB *lpPacket )
{
	static char UiBuf[65536];
	static int UiGot = 0, UiTotal = 0, UiID = -1;
	int len = lpPacket->Len, ofs = lpPacket->Offset;

	if ( ofs==0 || lpPacket->ReqID!=UiID ) { UiGot = 0; UiID = lpPacket->ReqID; }
	UiTotal = lpPacket->Total;
	if ( UiTotal<0 || UiTotal>(int)sizeof(UiBuf) ) return FALSE;
	if ( len<0 ) len = 0;
	if ( len>CLAN_WEB_DATA_MAX ) len = CLAN_WEB_DATA_MAX;
	if ( ofs<0 || ofs+len>UiTotal ) return FALSE;
	memcpy( UiBuf+ofs , lpPacket->Data , len );
	UiGot += len;
	if ( UiGot<UiTotal ) return TRUE;
	UiGot = 0;
#ifdef PT_WEB
	EM_ASM( {
		var b = HEAPU8.slice( $0, $0 + $1 );
		if ( Module['ptClanUi'] ) Module['ptClanUi']( b );
		else Module['ptClanUiPending'] = b;		/* clan.js not loaded yet */
	}, UiBuf, UiTotal );
#endif
	return TRUE;
}

// Clan menu "Clan mark" button (owners): pick a picture (bmp / jpg / png / gif / webp). The page
// scales it to 32x32 (whole picture, centred on black), makes the 24-bit BMP the clan mark needs
// and leaves it in Module.ptClanMark; ClanWeb_Pump() sends it. The server checks the sender may.
int ClanWeb_PickMark()
{
	ClanWeb_Init();
#ifdef PT_WEB
	EM_ASM( {
		/* web\clan.js has the same picker (and its window shows the result): use that one */
		if ( Module['ptClanPickMark'] ) { Module['ptClanPickMark'](); return; }
		var input = document.createElement( 'input' );
		input.type = 'file';
		input.accept = 'image/png,image/jpeg,image/bmp,image/gif,image/webp,.bmp,.png,.jpg,.jpeg,.gif,.webp';
		input.style.display = 'none';
		document.body.appendChild( input );
		input.addEventListener( 'change', function() {
			var f = input.files && input.files[0];
			document.body.removeChild( input );
			if ( !f ) return;
			if ( f.size > 20*1024*1024 ) { alert( 'That picture is too big (20 MB at most).' ); return; }
			var url = URL.createObjectURL( f );
			var img = new Image();
			img.onload = function() {
				var S = 32;
				var c = document.createElement( 'canvas' );
				c.width = S; c.height = S;
				var g = c.getContext( '2d' );
				g.fillStyle = '#000';
				g.fillRect( 0, 0, S, S );
				g.imageSmoothingEnabled = true;
				g.imageSmoothingQuality = 'high';
				var w = img.naturalWidth || img.width, h = img.naturalHeight || img.height;
				var k = Math.min( S/w, S/h );
				var dw = Math.max( 1, Math.round( w*k ) ), dh = Math.max( 1, Math.round( h*k ) );
				/* big pictures shrink in halves first: one 2D-canvas step from (say) 1024 to 32 looks grainy */
				var src = img, sw = w, sh = h;
				while ( sw/2 >= dw*2 && sh/2 >= dh*2 ) {
					var t = document.createElement( 'canvas' );
					t.width = Math.round( sw/2 ); t.height = Math.round( sh/2 );
					var tg = t.getContext( '2d' );
					tg.imageSmoothingEnabled = true; tg.imageSmoothingQuality = 'high';
					tg.drawImage( src, 0, 0, sw, sh, 0, 0, t.width, t.height );
					src = t; sw = t.width; sh = t.height;
				}
				g.drawImage( src, 0, 0, sw, sh, Math.floor( (S-dw)/2 ), Math.floor( (S-dh)/2 ), dw, dh );
				URL.revokeObjectURL( url );
				var px = g.getImageData( 0, 0, S, S ).data;
				var size = 54 + S*S*3;
				var b = new Uint8Array( size );
				var dv = new DataView( b.buffer );
				b[0] = 66; b[1] = 77;					/* 'BM' */
				dv.setUint32( 2, size, true );
				dv.setUint32( 10, 54, true );
				dv.setUint32( 14, 40, true );
				dv.setInt32( 18, S, true );
				dv.setInt32( 22, S, true );				/* bottom-up rows */
				dv.setUint16( 26, 1, true );
				dv.setUint16( 28, 24, true );
				dv.setUint32( 34, S*S*3, true );
				dv.setInt32( 38, 2835, true );
				dv.setInt32( 42, 2835, true );
				var o = 54;
				for ( var y = S-1; y >= 0; y-- ) {
					for ( var x = 0; x < S; x++ ) {
						var i = ( y*S + x )*4, a = px[i+3]/255;
						b[o++] = Math.round( px[i+2]*a );	/* B */
						b[o++] = Math.round( px[i+1]*a );	/* G */
						b[o++] = Math.round( px[i]*a );		/* R */
					}
				}
				Module['ptClanMark'] = b;
			};
			img.onerror = function() { URL.revokeObjectURL( url ); alert( 'That file could not be read as a picture. Use a BMP, JPG or PNG.' ); };
			img.src = url;
		} );
		input.click();
	} );
	return TRUE;
#else
	return FALSE;		// Windows client: not available (the browser game is the one players use)
#endif
}


//=====================================================================================
//  Server
//=====================================================================================

#define	CLAN_RANK_MEMBER	0
#define	CLAN_RANK_VICE		1
#define	CLAN_RANK_OWNER		2

#define	CLAN_DIR			"DataServer\\Clan"
#define	CLAN_MARK_DIR		"DataServer\\Clan\\Mark"
#define	CLAN_FILE			"DataServer\\Clan\\clans.txt"
#define	CLAN_FILE_TMP		"DataServer\\Clan\\clans.tmp"
#define	CLAN_FILE_BAK		"DataServer\\Clan\\clans.bak"
#define	CLAN_LIST_MAX		99			// names in a member list: the client keeps 100 (CLANWON_MAX)

struct CLAN_MEMBER {
	char	szName[32];
	char	szID[32];
	int		Rank;
	int		JobCode;
	int		Level;
	DWORD	dwJoinTime;
	DWORD	dwLast;				// last seen in the game
	int		Contrib;			// points this member's hunting gave the clan
};

struct CLAN_ASK {				// someone who asks to enter (the clan window)
	char	szName[32];
	char	szID[32];
	int		JobCode;
	int		Level;
	DWORD	dwTime;
};

struct CLAN_DATA {
	int		ClanID;				// 1 - 999999
	int		MarkVer;			// 0 - 99
	char	szName[32];
	char	szNote[128];
	char	szFounder[32];
	DWORD	dwRegiTime;
	int		ClanMoney;
	int		Point;
	DWORD	dwBelowSince;		// when it went under *CLAN_MIN_COUNT members (0: it has enough)
	char	szAviso[160];		// the leaders' notice to the members
	int		Recruit;			// 1: in the list of clans that take members
	int		RecLevel;			// from this level
	char	szRec[100];			// and what they say there
	int		Exp;				// hunting points of all members: the clan's level (ClanLevels)
	std::vector<CLAN_MEMBER>	Members;
	std::vector<CLAN_ASK>		Asks;
	CLAN_DATA() {
		ClanID = MarkVer = ClanMoney = Point = Recruit = RecLevel = Exp = 0;
		dwRegiTime = dwBelowSince = 0;
		szName[0] = szNote[0] = szFounder[0] = szAviso[0] = szRec[0] = 0;
	}
};

// Points for each clan level (1 needs none). The level is only shown: it gives no advantage in the game.
static const int ClanLevels[] = { 4000 , 12000 , 28000 , 60000 , 120000 , 250000 , 500000 , 1000000 , 2000000 };
#define	CLAN_LEVEL_MAX		(int)( sizeof(ClanLevels)/sizeof(ClanLevels[0])+1 )
static int ClanLevel( int Exp )
{
	int lv = 1;
	while ( lv<CLAN_LEVEL_MAX && Exp>=ClanLevels[lv-1] ) lv++;
	return lv;
}
#define	CLAN_ASK_MAX		30			// people waiting for an answer, per clan
static int		ClansDirty = FALSE;		// hunting points not in the file yet (saved each minute)

static std::vector<CLAN_DATA *>	Clans;
static int		NextClanID = 1;
static int		ClansLoaded = FALSE;

rsPLAYINFO *FindUserFromName( char *szName );
static void ClanDelete( CLAN_DATA *c );
static void ClanDropAsks( const char *szName );

static DWORD ClanMarkNum( CLAN_DATA *c )
{
	return 100000000 + (DWORD)(c->MarkVer%100)*1000000 + (DWORD)c->ClanID;
}

static int ClanCountRank( CLAN_DATA *c , int Rank )
{
	int n = 0;
	for ( size_t i=0; i<c->Members.size(); i++ ) if ( c->Members[i].Rank==Rank ) n++;
	return n;
}

static CLAN_DATA *FindClanByName( const char *szName )
{
	if ( !szName || !szName[0] ) return NULL;
	for ( size_t i=0; i<Clans.size(); i++ )
		if ( lstrcmpi( Clans[i]->szName , szName )==0 ) return Clans[i];
	return NULL;
}

static CLAN_DATA *FindClanByNum( DWORD dwNum )
{
	int id = (int)( dwNum%1000000 );
	for ( size_t i=0; i<Clans.size(); i++ )
		if ( Clans[i]->ClanID==id ) return Clans[i];
	return NULL;
}

static CLAN_MEMBER *FindMember( const char *szName , CLAN_DATA **lppClan )
{
	if ( lppClan ) *lppClan = NULL;
	if ( !szName || !szName[0] ) return NULL;
	for ( size_t i=0; i<Clans.size(); i++ ) {
		for ( size_t m=0; m<Clans[i]->Members.size(); m++ ) {
			if ( lstrcmpi( Clans[i]->Members[m].szName , szName )==0 ) {
				if ( lppClan ) *lppClan = Clans[i];
				return &Clans[i]->Members[m];
			}
		}
	}
	return NULL;
}

static int IsFounder( CLAN_DATA *c , CLAN_MEMBER *m )
{
	return m && m->Rank==CLAN_RANK_OWNER && lstrcmpi( c->szFounder , m->szName )==0;
}

// the founder left the owners (only by the founder's own choice): the next owner becomes founder
static void ClanFixFounder( CLAN_DATA *c )
{
	for ( size_t i=0; i<c->Members.size(); i++ )
		if ( c->Members[i].Rank==CLAN_RANK_OWNER && lstrcmpi( c->Members[i].szName , c->szFounder )==0 ) return;
	for ( size_t i=0; i<c->Members.size(); i++ )
		if ( c->Members[i].Rank==CLAN_RANK_OWNER ) { lstrcpy( c->szFounder , c->Members[i].szName ); return; }
	c->szFounder[0] = 0;
}

static void CopyField( char *lpDest , const char *lpSrc , int Max )
{
	lstrcpyn( lpDest , lpSrc ? lpSrc : "" , Max );
	for ( char *p=lpDest; *p; p++ ) if ( *p=='\t' || *p=='\r' || *p=='\n' ) *p = ' ';
}

// The clan making box sends the Korean placeholder "설명없음." ("no description") as the note:
// shown as garbage in the English game. Such a note becomes the clan's name.
static void ClanFixNote( char *szNote , const char *szName )
{
	if ( !szNote[0] || strcmp( szNote , "\xBC\xB3\xB8\xED\xBE\xF8\xC0\xBD\x2E" )==0 ||
		strcmp( szNote , "\xBC\xB3\xB8\xED\xBE\xF8\xC0\xBD" )==0 )
		lstrcpyn( szNote , szName , 128 );
}

//---------------------------- keeping a clan: *CLAN_MIN_COUNT / *CLAN_REMOVE_DAYS ----------------------------

static int ClanMinRuleOn()
{
	return rsServerConfig.ClanMinCount>1 && rsServerConfig.ClanRemoveDays>0;
}

// Starts the countdown when a clan is under the minimum, clears it when it has enough again.
// Returns TRUE when it changed.
static int ClanUpdateMinState( CLAN_DATA *c , DWORD dwNow )
{
	if ( ClanMinRuleOn() && (int)c->Members.size()<rsServerConfig.ClanMinCount ) {
		if ( !c->dwBelowSince ) { c->dwBelowSince = dwNow; return TRUE; }
		return FALSE;
	}
	if ( c->dwBelowSince ) { c->dwBelowSince = 0; return TRUE; }
	return FALSE;
}

// seconds left before the clan is removed (only while it is under the minimum)
static int ClanSecondsLeft( CLAN_DATA *c , DWORD dwNow )
{
	if ( !c->dwBelowSince ) return 0x7FFFFFFF;
	int Left = rsServerConfig.ClanRemoveDays*86400 - (int)( dwNow-c->dwBelowSince );
	return Left>0 ? Left : 0;
}

//---------------------------- file ----------------------------

static void ClanSaveAll()
{
	FILE *fp;
	DWORD dwNow = (DWORD)time( NULL );

	for ( size_t i=0; i<Clans.size(); i++ ) ClanUpdateMinState( Clans[i] , dwNow );

	CreateDirectory( CLAN_DIR , NULL );
	fp = fopen( CLAN_FILE_TMP , "wb" );
	if ( !fp ) return;

	fprintf( fp , "// In-game clans (ClanInGame.cpp, clan.md). server.exe rewrites this file: edit it only while the server is stopped.\r\n" );
	fprintf( fp , "// MEMBER rank: 2 owner, 1 vice leader, 0 member\r\n" );
	fprintf( fp , "NEXTID\t%d\r\n" , NextClanID );
	for ( size_t i=0; i<Clans.size(); i++ ) {
		CLAN_DATA *c = Clans[i];
		fprintf( fp , "CLAN\t%d\t%d\t%u\t%d\t%d\t%s\r\n" , c->ClanID , c->MarkVer , (unsigned)c->dwRegiTime , c->ClanMoney , c->Point , c->szName );
		fprintf( fp , "NOTE\t%s\r\n" , c->szNote );
		fprintf( fp , "FOUNDER\t%s\r\n" , c->szFounder );
		if ( c->dwBelowSince ) fprintf( fp , "BELOW\t%u\r\n" , (unsigned)c->dwBelowSince );	// under *CLAN_MIN_COUNT since
		if ( c->Exp ) fprintf( fp , "EXP\t%d\r\n" , c->Exp );
		if ( c->szAviso[0] ) fprintf( fp , "AVISO\t%s\r\n" , c->szAviso );
		if ( c->Recruit || c->szRec[0] ) fprintf( fp , "RECRUIT\t%d\t%d\t%s\r\n" , c->Recruit , c->RecLevel , c->szRec );
		for ( size_t m=0; m<c->Members.size(); m++ ) {
			CLAN_MEMBER *lpM = &c->Members[m];
			fprintf( fp , "MEMBER\t%d\t%d\t%d\t%u\t%s\t%s\r\n" , lpM->Rank , lpM->JobCode , lpM->Level , (unsigned)lpM->dwJoinTime , lpM->szID , lpM->szName );
			if ( lpM->Contrib || lpM->dwLast ) fprintf( fp , "MX\t%d\t%u\r\n" , lpM->Contrib , (unsigned)lpM->dwLast );		// of the MEMBER above
		}
		for ( size_t k=0; k<c->Asks.size(); k++ )
			fprintf( fp , "ASK\t%u\t%d\t%d\t%s\t%s\r\n" , (unsigned)c->Asks[k].dwTime , c->Asks[k].JobCode , c->Asks[k].Level , c->Asks[k].szID , c->Asks[k].szName );
		fprintf( fp , "END\r\n" );
	}
	fclose( fp );

	// clans.txt -> clans.bak, clans.tmp -> clans.txt
	remove( CLAN_FILE_BAK );
	rename( CLAN_FILE , CLAN_FILE_BAK );
	rename( CLAN_FILE_TMP , CLAN_FILE );
	ClansDirty = FALSE;
}

// split a line at tabs: up to Max fields, the last one keeps the rest of the line
static int SplitTabs( char *lpLine , char **lpFields , int Max )
{
	int n = 0;
	char *p = lpLine;
	while ( n<Max ) {
		lpFields[n++] = p;
		if ( n==Max ) break;
		char *t = strchr( p , '\t' );
		if ( !t ) break;
		*t = 0;
		p = t+1;
	}
	return n;
}

static void ClanLoad()
{
	FILE *fp;
	char szLine[512];
	char *f[8];
	int MemberRead = FALSE;				// the last MEMBER line was taken: MX belongs to it
	CLAN_DATA *c = NULL;

	if ( ClansLoaded ) return;
	ClansLoaded = TRUE;

	CreateDirectory( CLAN_DIR , NULL );
	CreateDirectory( CLAN_MARK_DIR , NULL );

	fp = fopen( CLAN_FILE , "rb" );
	if ( !fp ) fp = fopen( CLAN_FILE_BAK , "rb" );		// the server stopped between the two renames
	if ( !fp ) return;

	while ( fgets( szLine , sizeof(szLine) , fp ) ) {
		int len = lstrlen( szLine );
		while ( len>0 && ( szLine[len-1]=='\r' || szLine[len-1]=='\n' ) ) szLine[--len] = 0;
		if ( !szLine[0] || ( szLine[0]=='/' && szLine[1]=='/' ) ) continue;

		if ( strncmp( szLine , "NEXTID\t" , 7 )==0 ) {
			NextClanID = atoi( szLine+7 );
		}
		else if ( strncmp( szLine , "CLAN\t" , 5 )==0 ) {
			if ( SplitTabs( szLine+5 , f , 6 )<6 ) { c = NULL; continue; }
			c = new CLAN_DATA;
			c->ClanID = atoi( f[0] );
			c->MarkVer = atoi( f[1] )%100;
			c->dwRegiTime = (DWORD)strtoul( f[2] , NULL , 10 );
			c->ClanMoney = atoi( f[3] );
			c->Point = atoi( f[4] );
			CopyField( c->szName , f[5] , sizeof(c->szName) );
			c->szNote[0] = 0;
			c->szFounder[0] = 0;
			c->dwBelowSince = 0;
			if ( c->ClanID<=0 || c->ClanID>999999 || FindClanByName( c->szName ) ) { delete c; c = NULL; continue; }
			Clans.push_back( c );
			if ( c->ClanID>=NextClanID ) NextClanID = c->ClanID+1;
		}
		else if ( c && strncmp( szLine , "NOTE\t" , 5 )==0 ) {
			CopyField( c->szNote , szLine+5 , sizeof(c->szNote) );
		}
		else if ( c && strncmp( szLine , "FOUNDER\t" , 8 )==0 ) {
			CopyField( c->szFounder , szLine+8 , sizeof(c->szFounder) );
		}
		else if ( c && strncmp( szLine , "BELOW\t" , 6 )==0 ) {
			c->dwBelowSince = (DWORD)strtoul( szLine+6 , NULL , 10 );
		}
		else if ( c && strncmp( szLine , "EXP\t" , 4 )==0 ) c->Exp = atoi( szLine+4 );
		else if ( c && strncmp( szLine , "AVISO\t" , 6 )==0 ) CopyField( c->szAviso , szLine+6 , sizeof(c->szAviso) );
		else if ( c && strncmp( szLine , "RECRUIT\t" , 8 )==0 ) {
			if ( SplitTabs( szLine+8 , f , 3 )<3 ) continue;
			c->Recruit = atoi( f[0] )!=0;
			c->RecLevel = atoi( f[1] );
			CopyField( c->szRec , f[2] , sizeof(c->szRec) );
		}
		else if ( c && strncmp( szLine , "MX\t" , 3 )==0 ) {
			if ( SplitTabs( szLine+3 , f , 2 )<2 || !MemberRead ) continue;
			c->Members.back().Contrib = atoi( f[0] );
			c->Members.back().dwLast = (DWORD)strtoul( f[1] , NULL , 10 );
		}
		else if ( c && strncmp( szLine , "ASK\t" , 4 )==0 ) {
			if ( SplitTabs( szLine+4 , f , 5 )<5 || c->Asks.size()>=CLAN_ASK_MAX ) continue;
			CLAN_ASK k;
			k.dwTime = (DWORD)strtoul( f[0] , NULL , 10 );
			k.JobCode = atoi( f[1] );
			k.Level = atoi( f[2] );
			CopyField( k.szID , f[3] , sizeof(k.szID) );
			CopyField( k.szName , f[4] , sizeof(k.szName) );
			c->Asks.push_back( k );
		}
		else if ( c && strncmp( szLine , "MEMBER\t" , 7 )==0 ) {
			MemberRead = FALSE;
			if ( SplitTabs( szLine+7 , f , 6 )<6 ) continue;
			CLAN_MEMBER m;
			ZeroMemory( &m , sizeof(m) );
			m.Rank = atoi( f[0] );
			if ( m.Rank<CLAN_RANK_MEMBER || m.Rank>CLAN_RANK_OWNER ) m.Rank = CLAN_RANK_MEMBER;
			m.JobCode = atoi( f[1] );
			m.Level = atoi( f[2] );
			m.dwJoinTime = (DWORD)strtoul( f[3] , NULL , 10 );
			CopyField( m.szID , f[4] , sizeof(m.szID) );
			CopyField( m.szName , f[5] , sizeof(m.szName) );
			if ( m.szName[0] && !FindMember( m.szName , NULL ) ) { c->Members.push_back( m ); MemberRead = TRUE; }
		}
		else if ( strcmp( szLine , "END" )==0 ) {
			if ( c ) { ClanFixFounder( c ); ClanFixNote( c->szNote , c->szName ); }
			c = NULL;
		}
	}
	fclose( fp );
	if ( NextClanID<1 ) NextClanID = 1;
}

//---------------------------- clan marks ----------------------------

static void ClanMarkPath( char *lpPath , DWORD dwNum )
{
	wsprintf( lpPath , "%s\\%u.bmp" , CLAN_MARK_DIR , dwNum );
}

static int ReadMarkFile( DWORD dwNum , BYTE *lpBuff , int Max )
{
	char szPath[MAX_PATH];
	ClanMarkPath( szPath , dwNum );
	FILE *fp = fopen( szPath , "rb" );
	if ( !fp ) return 0;
	int len = (int)fread( lpBuff , 1 , Max , fp );
	fclose( fp );
	return len;
}

static int WriteMarkFile( DWORD dwNum , const BYTE *lpData , int len )
{
	char szPath[MAX_PATH];
	CreateDirectory( CLAN_DIR , NULL );
	CreateDirectory( CLAN_MARK_DIR , NULL );
	ClanMarkPath( szPath , dwNum );
	FILE *fp = fopen( szPath , "wb" );
	if ( !fp ) return FALSE;
	fwrite( lpData , 1 , len , fp );
	fclose( fp );
	return TRUE;
}

static void DeleteMarkFile( DWORD dwNum )
{
	char szPath[MAX_PATH];
	ClanMarkPath( szPath , dwNum );
	remove( szPath );
}

static void PutLE( BYTE *p , DWORD v , int n ) { for ( int i=0; i<n; i++ ) p[i] = (BYTE)( v>>(i*8) ); }
static DWORD GetLE( const BYTE *p , int n ) { DWORD v = 0; for ( int i=n-1; i>=0; i-- ) v = (v<<8)|p[i]; return v; }

static void MakeBmpHeader( BYTE *b )
{
	ZeroMemory( b , 54 );
	b[0] = 'B'; b[1] = 'M';
	PutLE( b+2 , CLAN_MARK_FILE_SIZE , 4 );
	PutLE( b+10 , 54 , 4 );
	PutLE( b+14 , 40 , 4 );
	PutLE( b+18 , 32 , 4 );
	PutLE( b+22 , 32 , 4 );
	PutLE( b+26 , 1 , 2 );
	PutLE( b+28 , 24 , 2 );
	PutLE( b+34 , 32*32*3 , 4 );
	PutLE( b+38 , 2835 , 4 );
	PutLE( b+42 , 2835 , 4 );
}

// a new clan's mark until an owner uploads one: a shield in a colour taken from the clan's name
static void MakeDefaultMark( CLAN_DATA *c , BYTE *b )
{
	DWORD h = 2166136261u;
	for ( const char *p=c->szName; *p; p++ ) h = ( h^(BYTE)*p )*16777619u;
	int r = 60+(h&0x7F), g = 60+((h>>8)&0x7F), bl = 60+((h>>16)&0x7F);

	MakeBmpHeader( b );
	for ( int y=0; y<32; y++ ) {						// y counts from the top
		BYTE *row = b+54+(31-y)*96;
		for ( int x=0; x<32; x++ ) {
			int dx = x<16 ? 15-x : x-16;				// distance from the centre line
			int edge = y<20 ? 14 : 14-((y-20)*14)/11;	// shield: straight sides, pointed bottom
			int R=0, G=0, B=0;
			if ( y>=2 && y<=30 && dx<=edge ) {
				int border = ( y<=3 || dx>=edge-1 );
				int stripe = ( dx<=2 );
				if ( border ) { R = 230; G = 200; B = 90; }
				else if ( stripe ) { R = r/2; G = g/2; B = bl/2; }
				else { R = r; G = g; B = bl; }
			}
			row[x*3+0] = (BYTE)B; row[x*3+1] = (BYTE)G; row[x*3+2] = (BYTE)R;
		}
	}
}

static int CheckMarkBmp( const BYTE *b , int len )
{
	if ( len!=CLAN_MARK_FILE_SIZE ) return FALSE;
	if ( b[0]!='B' || b[1]!='M' ) return FALSE;
	if ( GetLE( b+10 , 4 )!=54 || GetLE( b+14 , 4 )!=40 ) return FALSE;
	if ( GetLE( b+18 , 4 )!=32 || GetLE( b+22 , 4 )!=32 ) return FALSE;
	if ( GetLE( b+26 , 2 )!=1 || GetLE( b+28 , 2 )!=24 || GetLE( b+30 , 4 )!=0 ) return FALSE;
	return TRUE;
}

//---------------------------- talking to players ----------------------------

static void ClanWhisper( rsPLAYINFO *lpPlayInfo , const char *szMsg )
{
	TRANS_CHATMESSAGE	TransChatMessage;
	if ( !lpPlayInfo || !lpPlayInfo->lpsmSock ) return;
	ZeroMemory( &TransChatMessage , sizeof(TransChatMessage) );
	lstrcpyn( TransChatMessage.szMessage , szMsg , 200 );
	TransChatMessage.code = smTRANSCODE_WHISPERMESSAGE;
	TransChatMessage.size = 32+lstrlen(TransChatMessage.szMessage);
	TransChatMessage.dwIP = 0;
	TransChatMessage.dwObjectSerial = 0;
	lpPlayInfo->lpsmSock->Send( (char *)&TransChatMessage , TransChatMessage.size , TRUE );
}

static void ClanWhisperName( const char *szName , const char *szMsg )
{
	rsPLAYINFO *lpPlayInfo = FindUserFromName( (char *)szName );
	if ( lpPlayInfo ) ClanWhisper( lpPlayInfo , szMsg );
}

// online members (and anyone just removed) read their clan again: the client asks isClanMember
static void ClanRefreshPlayer( const char *szName )
{
	smTRANS_COMMAND	smTransCommand;
	rsPLAYINFO *lpPlayInfo = FindUserFromName( (char *)szName );
	if ( !lpPlayInfo || !lpPlayInfo->lpsmSock ) return;
	ZeroMemory( &smTransCommand , sizeof(smTransCommand) );
	smTransCommand.code = smTRANSCODE_CLAN_UPDATE;
	smTransCommand.size = sizeof(smTRANS_COMMAND);
	smTransCommand.WParam = lpPlayInfo->dwObjectSerial;
	lpPlayInfo->lpsmSock->Send2( (char *)&smTransCommand , smTransCommand.size , TRUE );
}

static void ClanRefreshAll( CLAN_DATA *c )
{
	for ( size_t i=0; i<c->Members.size(); i++ ) ClanRefreshPlayer( c->Members[i].szName );
}

static void ClanTellAll( CLAN_DATA *c , const char *szMsg )
{
	for ( size_t i=0; i<c->Members.size(); i++ ) ClanWhisperName( c->Members[i].szName , szMsg );
}

//---------------------------- requests ----------------------------

struct CLAN_ARGS {
	int		Count;
	char	szKey[24][16];
	char	szVal[24][64];
};

// '&' starts the next argument only when "name=" follows it: clan names may contain '&'
// (they can't contain '=' or spaces, ClanNameOk), so "clName=Tom&Jerry&expl=..." is one name.
static char *NextArg( char *p )
{
	for ( char *amp = strchr( p , '&' ); amp; amp = strchr( amp+1 , '&' ) ) {
		char *k = amp+1;
		while ( ( *k>='A' && *k<='Z' ) || ( *k>='a' && *k<='z' ) || ( *k>='0' && *k<='9' ) || *k=='_' ) k++;
		if ( k>amp+1 && *k=='=' ) return amp;
	}
	return NULL;
}

static void ParseArgs( char *lpQuery , CLAN_ARGS *lpArgs )
{
	lpArgs->Count = 0;
	char *p = lpQuery;
	while ( p && *p && lpArgs->Count<24 ) {
		char *amp = NextArg( p );
		if ( amp ) *amp = 0;
		char *eq = strchr( p , '=' );
		if ( eq ) {
			*eq = 0;
			lstrcpyn( lpArgs->szKey[lpArgs->Count] , p , 16 );
			lstrcpyn( lpArgs->szVal[lpArgs->Count] , eq+1 , 64 );
			// trim spaces like the old pages (Trim(Request(...)))
			char *v = lpArgs->szVal[lpArgs->Count];
			int len = lstrlen( v );
			while ( len>0 && v[len-1]==' ' ) v[--len] = 0;
			while ( *v==' ' ) memmove( v , v+1 , lstrlen(v) );
			lpArgs->Count++;
		}
		p = amp ? amp+1 : NULL;
	}
}

static const char *Arg( CLAN_ARGS *lpArgs , const char *szKey )
{
	for ( int i=0; i<lpArgs->Count; i++ )
		if ( lstrcmpi( lpArgs->szKey[i] , szKey )==0 ) return lpArgs->szVal[i];
	return "";
}

struct CLAN_REPLY {
	char	*Buff;
	int		Len;
	int		Max;
};

static void Put( CLAN_REPLY *r , const char *fmt , ... )
{
	char szBuff[1024];
	va_list args;
	va_start( args , fmt );
	vsnprintf( szBuff , sizeof(szBuff)-1 , fmt , args );
	va_end( args );
	szBuff[sizeof(szBuff)-1] = 0;
	int len = lstrlen( szBuff );
	if ( r->Len+len>=r->Max ) len = r->Max-r->Len-1;
	if ( len<=0 ) return;
	memcpy( r->Buff+r->Len , szBuff , len );
	r->Len += len;
	r->Buff[r->Len] = 0;
}

static void FormatDay( char *lpBuff , DWORD dwTime )
{
	time_t t = (time_t)dwTime;
	struct tm *lpTm = localtime( &t );
	if ( lpTm ) wsprintf( lpBuff , "%d-%02d-%02d" , lpTm->tm_year+1900 , lpTm->tm_mon+1 , lpTm->tm_mday );
	else lstrcpy( lpBuff , "2026-01-01" );
}

// CNFlag: the clan's SOD crowns from the last closed season (SodScore.cpp): its place 1-3 in
// Bellatra in bits 0-3, in Ardor in bits 4-7. The client draws the crown next to members' names.
static int ClanRankOrder( CLAN_DATA *c )
{
	return SodLedger_ClanFlag( c->ClanID );
}

// The character a request is about must be this player's: the one in the world, or (at character
// select, where the client checks a character before deleting it) one of this account's.
static int ClanOwnsChar( rsPLAYINFO *lpPlayInfo , const char *szChaName )
{
	CLAN_MEMBER *m;
	if ( !szChaName[0] ) return FALSE;
	if ( lpPlayInfo->smCharInfo.szName[0] )
		return lstrcmpi( lpPlayInfo->smCharInfo.szName , szChaName )==0;
	m = FindMember( szChaName , NULL );
	if ( !m ) return TRUE;					// not in a clan: nothing to protect
	return lpPlayInfo->szID[0] && lstrcmpi( m->szID , lpPlayInfo->szID )==0;
}

// Who is doing a request. The clan menu often sends another name than its own: members and vice
// leaders read the member list with the leader's name (ReadClan( ..., cldata.ClanZang_Name ) -
// refused, that was error 45), and the leader menu passes the leader's name for invites. So in the
// world it is always the player's own character; at character select (deleting a character) it is
// the named character, if it is one of this account's. NULL: nobody allowed.
static const char *ClanActor( rsPLAYINFO *lpPlayInfo , const char *szChaName )
{
	if ( lpPlayInfo->smCharInfo.szName[0] ) return lpPlayInfo->smCharInfo.szName;
	return ( szChaName[0] && ClanOwnsChar( lpPlayInfo , szChaName ) ) ? szChaName : NULL;
}

static void Page_isClanMember( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = ClanActor( lpPlayInfo , Arg( a , "chname" ) );
	CLAN_DATA *c;
	CLAN_MEMBER *m;
	char szRegi[32];

	if ( !chname ) { Put( r , "Code=100\r" ); return; }
	m = FindMember( chname , &c );
	if ( !m ) {
		// not in a clan: what making one costs (the client's g_ClanMakeMoney / g_ClanMakeLevel)
		Put( r , "Code=0\rCMoney=%d\rCNFlag=0\rCLevel=%d\r" , rsServerConfig.ClanMakeMoney , rsServerConfig.ClanMakeLevel );
		Put( r , "CMinCnt=%d\rCRemoveDays=%d\r" , ClanMinRuleOn() ? rsServerConfig.ClanMinCount : 0 , rsServerConfig.ClanRemoveDays );
		return;
	}

	// Owners all get the leader's menu: the client takes CZang as the leader, so every owner
	// sees their own name there. Vice leaders see their own name as the sub-chief.
	int Code = m->Rank==CLAN_RANK_OWNER ? 2 : ( m->Rank==CLAN_RANK_VICE ? 5 : 1 );
	const char *lpZang = m->Rank==CLAN_RANK_OWNER ? m->szName : c->szFounder;
	const char *lpSub = "";
	if ( m->Rank==CLAN_RANK_VICE ) lpSub = m->szName;
	else {
		for ( size_t i=0; i<c->Members.size(); i++ )
			if ( c->Members[i].Rank==CLAN_RANK_VICE ) { lpSub = c->Members[i].szName; break; }
	}
	FormatDay( szRegi , c->dwRegiTime );

	Put( r , "Code=%d\rCName=%s\rCNote=%s\rCZang=%s\r" , Code , c->szName , c->szNote , lpZang );
	if ( lpSub[0] ) Put( r , "CSubChip=%s\r" , lpSub );
	// Under *CLAN_MIN_COUNT members: CStats=0 (the client's "not officially registered yet", which
	// shows the days left at the clan NPC and greys out Hand over / Appoint sub-chief). The client
	// counts 10 days from CSec (days left = 10 - CSec/86400; on the last day hours and minutes are
	// 864000 - CSec), so CSec is set to give the real time left whatever *CLAN_REMOVE_DAYS is.
	DWORD dwNow = (DWORD)time( NULL );
	ClanUpdateMinState( c , dwNow );
	int Stats = c->dwBelowSince ? 0 : 1;
	int Sec = Stats ? 60 : 864000 - ClanSecondsLeft( c , dwNow );
	Put( r , "CStats=%d\rCMCnt=%d\rCIMG=%u\rCSec=%d\rCRegiD=%s\rCLimitD=%s\rCDelActive=1\r" ,
		Stats , (int)c->Members.size() , ClanMarkNum( c ) , Sec , szRegi , "2099-12-31" );
	Put( r , "CMinCnt=%d\rCRemoveDays=%d\r" , ClanMinRuleOn() ? rsServerConfig.ClanMinCount : 0 , rsServerConfig.ClanRemoveDays );
	Put( r , "CPFlag=0\rCKFlag=0\rCMoney=%d\rCNFlag=%d\r" , c->ClanMoney , ClanRankOrder( c ) );
}

static void Page_isCheckClanJang( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	// "does this account already lead a clan": only the founder counts, so an owner's other
	// characters may still make their own clan
	for ( size_t i=0; i<Clans.size() && lpPlayInfo->szID[0]; i++ ) {
		CLAN_MEMBER *m = FindMember( Clans[i]->szFounder , NULL );
		if ( m && lstrcmpi( m->szID , lpPlayInfo->szID )==0 ) {
			Put( r , "Code=1\r" );
			return;
		}
	}
	Put( r , "Code=0\r" );
}

// A clan name: 2-19 bytes (the client keeps 20 with the end mark). Any symbol (there is no SQL),
// Korean too; only what the reply format can't carry is refused: spaces and control characters
// (the client reads each "Key=value" up to a space) and '=' (the key/value mark).
static int ClanNameOk( const char *szName )
{
	int len = lstrlen( szName );
	if ( len<2 || len>19 ) return FALSE;
	for ( const BYTE *p=(const BYTE *)szName; *p; p++ ) {
		if ( *p<=' ' || *p==0x7F || *p=='=' ) return FALSE;
	}
	return TRUE;
}

static void Page_isCheckClanName( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *clname = Arg( a , "ClName" );
	if ( !clname[0] ) { Put( r , "Code=100\r" ); return; }
	if ( !ClanNameOk( clname ) )
		ClanWhisper( lpPlayInfo , "> O nome do cl\343 tem de 2 a 19 letras, sem espa\347o e sem o sinal =." );
	// a name that cannot be used is answered like a name that is taken
	Put( r , ( FindClanByName( clname ) || !ClanNameOk( clname ) ) ? "Code=1\r" : "Code=0\r" );
}

static void Page_isCheckClanNum( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *num = Arg( a , "num" );
	CLAN_DATA *c = num[0] ? FindClanByNum( (DWORD)strtoul( num , NULL , 10 ) ) : NULL;
	if ( !num[0] ) { Put( r , "Code=100\r" ); return; }
	if ( !c ) { Put( r , "Code=0\r" ); return; }
	Put( r , "Code=1\rCName=%s\rCNote=%s\r" , c->szName , c->szNote );
}

static void Page_clanInsert( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = Arg( a , "chname" );
	const char *clname = Arg( a , "clName" );
	const char *expl = Arg( a , "expl" );
	char szMsg[256];

	// only the character in the world, at the clan NPC
	if ( !chname[0] || !clname[0] || !lpPlayInfo->smCharInfo.szName[0] ||
		lstrcmpi( lpPlayInfo->smCharInfo.szName , chname )!=0 ) { Put( r , "Code=100\r" ); return; }

	if ( FindMember( chname , NULL ) ) { Put( r , "Code=2\rCMoney=0\r" ); return; }			// already in a clan
	if ( FindClanByName( clname ) || !ClanNameOk( clname ) ) {
		if ( !ClanNameOk( clname ) )
			ClanWhisper( lpPlayInfo , "> O nome do cl\343 tem de 2 a 19 letras, sem espa\347o e sem o sinal =." );
		Put( r , "Code=3\rCMoney=0\r" );
		return;
	}
	if ( lpPlayInfo->smCharInfo.Level<rsServerConfig.ClanMakeLevel ) {
		wsprintf( szMsg , "> Voc\352 precisa do n\355vel %d para criar um cl\343." , rsServerConfig.ClanMakeLevel );
		ClanWhisper( lpPlayInfo , szMsg );
		Put( r , "Code=100\r" );
		return;
	}
	if ( NextClanID>999999 ) { Put( r , "Code=100\r" ); return; }

	CLAN_DATA *c = new CLAN_DATA;
	c->ClanID = NextClanID++;
	c->MarkVer = 0;
	CopyField( c->szName , clname , sizeof(c->szName) );
	CopyField( c->szNote , expl , sizeof(c->szNote) );
	for ( char *p=c->szNote; *p; p++ ) if ( *p=='&' || *p=='=' ) *p = ' ';
	ClanFixNote( c->szNote , c->szName );
	lstrcpy( c->szFounder , lpPlayInfo->smCharInfo.szName );
	c->dwRegiTime = (DWORD)time( NULL );
	c->ClanMoney = 0;
	c->Point = 0;
	c->dwBelowSince = 0;			// ClanSaveAll starts the *CLAN_MIN_COUNT countdown if it applies

	CLAN_MEMBER m;
	ZeroMemory( &m , sizeof(m) );
	lstrcpy( m.szName , lpPlayInfo->smCharInfo.szName );
	lstrcpyn( m.szID , lpPlayInfo->szID , sizeof(m.szID) );
	m.Rank = CLAN_RANK_OWNER;
	m.JobCode = (int)lpPlayInfo->smCharInfo.JOB_CODE;
	m.Level = lpPlayInfo->smCharInfo.Level;
	m.dwJoinTime = c->dwRegiTime;
	m.dwLast = c->dwRegiTime;
	c->Members.push_back( m );
	Clans.push_back( c );
	ClanDropAsks( m.szName );

	BYTE Mark[CLAN_MARK_FILE_SIZE];
	MakeDefaultMark( c , Mark );
	WriteMarkFile( ClanMarkNum( c ) , Mark , CLAN_MARK_FILE_SIZE );
	ClanSaveAll();

	// the client takes the gold itself (g_ClanMakeMoney, from CMoney= in isClanMember's answer);
	// from the clan window it was paid before (rsClan_Paid)
	Put( r , "Code=1\rCMoney=%d\r" , rsServerConfig.ClanMakeMoney );

	wsprintf( szMsg , "> O cl\343 [%s] foi criado. Escolha o emblema na janela do cl\343 (Alt+C)." , c->szName );
	ClanWhisper( lpPlayInfo , szMsg );
	if ( c->dwBelowSince ) {
		wsprintf( szMsg , "> Um cl\343 precisa de %d membros para continuar. Voc\352 tem %d dias para recrutar, ou ele \351 desfeito." ,
			rsServerConfig.ClanMinCount , rsServerConfig.ClanRemoveDays );
		ClanWhisper( lpPlayInfo , szMsg );
	}
}

// Every minute (rsClanWeb_Tick): clans under *CLAN_MIN_COUNT members for *CLAN_REMOVE_DAYS are removed.
static void ClanRemoveExpired()
{
	DWORD dwNow = (DWORD)time( NULL );
	int Changed = 0;
	char szMsg[256];

	for ( size_t i=0; i<Clans.size(); i++ ) Changed |= ClanUpdateMinState( Clans[i] , dwNow );

	for ( size_t i=0; i<Clans.size(); ) {
		CLAN_DATA *c = Clans[i];
		if ( !c->dwBelowSince || ClanSecondsLeft( c , dwNow )>0 ) { i++; continue; }

		std::vector<CLAN_MEMBER> Old = c->Members;
		wsprintf( szMsg , "> O cl\343 [%s] foi desfeito: ficou com menos de %d membros por %d dias." ,
			c->szName , rsServerConfig.ClanMinCount , rsServerConfig.ClanRemoveDays );

		// a line in DataServer\Clan\removed.log for each removed clan
		FILE *fp = fopen( CLAN_DIR "\\removed.log" , "ab" );
		if ( fp ) {
			char szDay[32];
			FormatDay( szDay , dwNow );
			fprintf( fp , "%s clan [%s] id %d removed: %d members (minimum %d) since %u, founder %s\r\n" , szDay , c->szName ,
				c->ClanID , (int)c->Members.size() , rsServerConfig.ClanMinCount , (unsigned)c->dwBelowSince , c->szFounder );
			fclose( fp );
		}

		ClanDelete( c );			// takes it out of Clans: i now points at the next one
		Changed = 1;
		for ( size_t m=0; m<Old.size(); m++ ) {
			ClanWhisperName( Old[m].szName , szMsg );
			ClanRefreshPlayer( Old[m].szName );
		}
	}
	if ( Changed ) ClanSaveAll();
}

// server.exe's timer (OnSever.cpp WM_TIMER): looks at the clans once a minute
void rsClanWeb_Tick()
{
	static DWORD dwLast = 0;
	DWORD dwNow = GetCurrentTime();
	if ( !rsServerConfig.ClanInGame ) return;
	if ( dwLast && dwNow-dwLast<60000 ) return;
	dwLast = dwNow;
	ClanLoad();
	EnterCriticalSection( &csClans );
	DWORD dwTime = (DWORD)time( NULL );
	for ( size_t i=0; i<Clans.size(); i++ ) {
		for ( size_t m=0; m<Clans[i]->Members.size(); m++ ) {
			if ( !FindUserFromName( Clans[i]->Members[m].szName ) ) continue;
			Clans[i]->Members[m].dwLast = dwTime;
			ClansDirty = TRUE;
		}
	}
	if ( ClansDirty ) ClanSaveAll();
	ClanRemoveExpired();
	LeaveCriticalSection( &csClans );
}

// in a clan now: what this character asked of others no longer counts
static void ClanDropAsks( const char *szName )
{
	for ( size_t i=0; i<Clans.size(); i++ )
		for ( size_t k=Clans[i]->Asks.size(); k>0; k-- )
			if ( !lstrcmpi( Clans[i]->Asks[k-1].szName , szName ) ) Clans[i]->Asks.erase( Clans[i]->Asks.begin()+( k-1 ) );
}

static void Page_clanInsertClanWon( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = ClanActor( lpPlayInfo , Arg( a , "chname" ) );		// the owner / vice leader inviting
	const char *clname = Arg( a , "clName" );
	const char *clwon = Arg( a , "clwon" );
	CLAN_DATA *c, *c2;
	CLAN_MEMBER *lpLeader;
	char szMsg[256];

	if ( !chname || !clname[0] || !clwon[0] ) { Put( r , "Code=100\r" ); return; }
	lpLeader = FindMember( chname , &c );
	if ( !lpLeader || lstrcmpi( c->szName , clname )!=0 || lpLeader->Rank==CLAN_RANK_MEMBER ) { Put( r , "Code=0\r" ); return; }
	if ( FindMember( clwon , &c2 ) ) { Put( r , "Code=0\r" ); return; }		// already in a clan

	// the new member must be in the world (they have just said yes to the invitation)
	rsPLAYINFO *lpTarget = FindUserFromName( (char *)clwon );
	if ( !lpTarget ) { Put( r , "Code=0\r" ); return; }

	if ( rsServerConfig.ClanMaxMembers>0 && (int)c->Members.size()>=rsServerConfig.ClanMaxMembers ) {
		wsprintf( szMsg , "> O cl\343 [%s] est\341 cheio (%d membros)." , c->szName , rsServerConfig.ClanMaxMembers );
		ClanWhisper( lpPlayInfo , szMsg );
		Put( r , "Code=4\r" );
		return;
	}

	CLAN_MEMBER m;
	ZeroMemory( &m , sizeof(m) );
	lstrcpyn( m.szName , lpTarget->smCharInfo.szName , sizeof(m.szName) );
	lstrcpyn( m.szID , lpTarget->szID , sizeof(m.szID) );
	m.Rank = CLAN_RANK_MEMBER;
	m.JobCode = (int)lpTarget->smCharInfo.JOB_CODE;
	m.Level = lpTarget->smCharInfo.Level;
	m.dwJoinTime = m.dwLast = (DWORD)time( NULL );
	c->Members.push_back( m );
	ClanDropAsks( m.szName );
	ClanSaveAll();

	Put( r , "Code=1\r" );
}

static void Page_GetAllMyClanMember( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	// Members and vice leaders ask with the leader's name (cldata.ClanZang_Name): the list is
	// given to anyone in the same clan as the name asked about.
	const char *lpAsked = Arg( a , "chname" );
	const char *chname = ClanActor( lpPlayInfo , lpAsked );
	CLAN_DATA *c, *c2;
	CLAN_MEMBER *m;
	int n = 0, pass;

	if ( !chname ) { Put( r , "Code=100\r" ); return; }
	m = FindMember( chname , &c );
	if ( !m ) { Put( r , "Code=0\r" ); return; }
	if ( lpAsked[0] && lstrcmpi( lpAsked , chname )!=0 && ( !FindMember( lpAsked , &c2 ) || c2!=c ) ) { Put( r , "Code=0\r" ); return; }

	Put( r , "Code=1\rCClanName=%s\rCClanZang=%s\r" , c->szName , m->Rank==CLAN_RANK_OWNER ? m->szName : c->szFounder );
	// the vice leaders, for the leader menu's Sub Chief list (which one to release, ClanWeb_IsVice).
	// Before the CMem= lines: the client reads every line after the first CMem= as a name.
	Put( r , "CVices=" );
	for ( size_t i=0, k=0; i<c->Members.size(); i++ ) {
		if ( c->Members[i].Rank!=CLAN_RANK_VICE ) continue;
		Put( r , k++ ? ",%s" : "%s" , c->Members[i].szName );
	}
	Put( r , "\r" );
	// owners, then vice leaders, then members. The client keeps 100 names and copies the reply into
	// 2048 bytes (ParsigClanWon), so the list stops before either is reached.
	for ( pass=CLAN_RANK_OWNER; pass>=CLAN_RANK_MEMBER; pass-- ) {
		for ( size_t i=0; i<c->Members.size() && n<CLAN_LIST_MAX; i++ ) {
			if ( c->Members[i].Rank!=pass ) continue;
			if ( r->Len+6+lstrlen( c->Members[i].szName )+1>=2000 ) break;
			Put( r , "CMem=%s\r" , c->Members[i].szName );
			n++;
		}
	}
}

static void ClanDelete( CLAN_DATA *c )
{
	for ( size_t i=0; i<Clans.size(); i++ ) {
		if ( Clans[i]==c ) { Clans.erase( Clans.begin()+i ); break; }
	}
	DeleteMarkFile( ClanMarkNum( c ) );
	delete c;
}

static void ClanRemoveMember( CLAN_DATA *c , const char *szName )
{
	for ( size_t i=0; i<c->Members.size(); i++ ) {
		if ( lstrcmpi( c->Members[i].szName , szName )==0 ) { c->Members.erase( c->Members.begin()+i ); break; }
	}
	ClanFixFounder( c );
}

static void Page_clanRemove( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = ClanActor( lpPlayInfo , Arg( a , "chname" ) );
	const char *clname = Arg( a , "clName" );
	CLAN_DATA *c;
	CLAN_MEMBER *m;
	char szMsg[256];

	if ( !chname || !clname[0] ) { Put( r , "Code=100\r" ); return; }
	m = FindMember( chname , &c );
	if ( !m || lstrcmpi( c->szName , clname )!=0 || m->Rank!=CLAN_RANK_OWNER ) { Put( r , "Code=0\r" ); return; }

	if ( !IsFounder( c , m ) ) {
		// Another owner (also: deleting an owner's character). Only the founder disbands the
		// clan: this owner just leaves it.
		ClanRemoveMember( c , chname );
		ClanSaveAll();
		wsprintf( szMsg , "> %s saiu do cl\343 [%s]." , chname , c->szName );
		ClanTellAll( c , szMsg );
		ClanRefreshAll( c );
		Put( r , "Code=1\r" );
		return;
	}

	std::vector<CLAN_MEMBER> Old = c->Members;
	wsprintf( szMsg , "> O cl\343 [%s] foi desfeito." , c->szName );
	ClanDelete( c );
	ClanSaveAll();
	for ( size_t i=0; i<Old.size(); i++ ) {
		if ( lstrcmpi( Old[i].szName , chname )==0 ) continue;
		ClanWhisperName( Old[i].szName , szMsg );
		ClanRefreshPlayer( Old[i].szName );
	}
	Put( r , "Code=1\r" );
}

static void Page_clanWonRelease( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = ClanActor( lpPlayInfo , Arg( a , "chname" ) );
	const char *clname = Arg( a , "clName" );
	CLAN_DATA *c, *c2;
	CLAN_MEMBER *lpMe, *lpTarget;
	int Removed = 0, Refused = 0;
	char szMsg[256];
	std::vector<std::string> Gone;

	if ( !chname || !clname[0] ) { Put( r , "Code=100\r" ); return; }
	lpMe = FindMember( chname , &c );
	if ( !lpMe || lstrcmpi( c->szName , clname )!=0 || lpMe->Rank==CLAN_RANK_MEMBER ) { Put( r , "Code=0\r" ); return; }
	int MeFounder = IsFounder( c , lpMe );
	int MeRank = lpMe->Rank;

	// clwon1=...&clwon2=... : everyone the leader ticked
	for ( int i=0; i<a->Count; i++ ) {
		if ( _strnicmp( a->szKey[i] , "clwon" , 5 )!=0 || !a->szVal[i][0] ) continue;
		lpTarget = FindMember( a->szVal[i] , &c2 );
		if ( !lpTarget || c2!=c ) continue;
		if ( lstrcmpi( lpTarget->szName , chname )==0 ) { Refused++; continue; }
		// owners remove vice leaders and members, vice leaders only members, the founder anyone
		if ( IsFounder( c , lpTarget ) ||
			( lpTarget->Rank==CLAN_RANK_OWNER && !MeFounder ) ||
			( lpTarget->Rank==CLAN_RANK_VICE && MeRank!=CLAN_RANK_OWNER ) ) { Refused++; continue; }
		Gone.push_back( lpTarget->szName );
		ClanRemoveMember( c , lpTarget->szName );
		Removed++;
	}
	if ( Removed ) ClanSaveAll();
	for ( size_t i=0; i<Gone.size(); i++ ) {
		wsprintf( szMsg , "> Voc\352 foi removido do cl\343 [%s]." , c->szName );
		ClanWhisperName( Gone[i].c_str() , szMsg );
		ClanRefreshPlayer( Gone[i].c_str() );
	}
	if ( Refused ) ClanWhisper( lpPlayInfo , "> Alguns n\343o foram removidos: s\363 o fundador remove l\355deres, e s\363 l\355deres removem vice-l\355deres." );
	if ( Removed ) ClanRefreshAll( c );
	Put( r , Removed ? "Code=1\r" : ( Refused ? "Code=4\r" : "Code=0\r" ) );
}

static void Page_clanWonSelfLeave( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = ClanActor( lpPlayInfo , Arg( a , "chname" ) );		// the one leaving
	const char *clname = Arg( a , "clName" );
	CLAN_DATA *c;
	CLAN_MEMBER *m;
	char szMsg[256];

	if ( !chname || !clname[0] ) { Put( r , "Code=100\r" ); return; }
	m = FindMember( chname , &c );
	if ( !m || lstrcmpi( c->szName , clname )!=0 ) { Put( r , "Code=0\r" ); return; }
	if ( IsFounder( c , m ) ) { Put( r , "Code=4\r" ); return; }		// the founder disbands instead

	ClanRemoveMember( c , chname );
	ClanSaveAll();
	wsprintf( szMsg , "> %s saiu do cl\343 [%s]." , chname , c->szName );
	ClanTellAll( c , szMsg );
	ClanRefreshAll( c );
	Put( r , "Code=1\r" );
}

// who may change ranks: an owner of the same clan (only the founder changes another owner)
static CLAN_MEMBER *ClanRankRequester( rsPLAYINFO *lpPlayInfo , CLAN_DATA **lppClan )
{
	CLAN_MEMBER *m;
	if ( !lpPlayInfo->smCharInfo.szName[0] ) return NULL;
	m = FindMember( lpPlayInfo->smCharInfo.szName , lppClan );
	if ( !m || m->Rank!=CLAN_RANK_OWNER ) return NULL;
	return m;
}

// Set a member's rank. Returns 1 done, 0 not allowed / not a member, 3 that rank is full.
static int ClanSetRank( rsPLAYINFO *lpPlayInfo , const char *szTarget , int NewRank , char *lpMsg )
{
	CLAN_DATA *c, *c2;
	CLAN_MEMBER *lpMe, *lpTarget;
	static const char *szRankName[3] = { "membro" , "vice-l\355der" , "l\355der" };

	lpMsg[0] = 0;
	lpMe = ClanRankRequester( lpPlayInfo , &c );
	if ( !lpMe ) { lstrcpy( lpMsg , "> S\363 os l\355deres do cl\343 mudam os cargos." ); return 0; }
	lpTarget = FindMember( szTarget , &c2 );
	if ( !lpTarget || c2!=c ) { wsprintf( lpMsg , "> %s n\343o est\341 no cl\343 [%s]." , szTarget , c->szName ); return 0; }
	if ( lpTarget->Rank==NewRank ) { wsprintf( lpMsg , "> %s j\341 \351 %s." , lpTarget->szName , szRankName[NewRank] ); return 1; }
	if ( IsFounder( c , lpTarget ) ) { lstrcpy( lpMsg , "> O cargo do fundador n\343o muda." ); return 0; }
	if ( lpTarget->Rank==CLAN_RANK_OWNER && !IsFounder( c , lpMe ) ) { lstrcpy( lpMsg , "> S\363 o fundador muda o cargo de outro l\355der." ); return 0; }
	if ( NewRank==CLAN_RANK_OWNER && ClanCountRank( c , CLAN_RANK_OWNER )>=rsServerConfig.ClanMaxOwners ) {
		wsprintf( lpMsg , "> O cl\343 [%s] j\341 tem %d l\355deres." , c->szName , rsServerConfig.ClanMaxOwners );
		return 3;
	}
	if ( NewRank==CLAN_RANK_VICE && ClanCountRank( c , CLAN_RANK_VICE )>=rsServerConfig.ClanMaxVices ) {
		wsprintf( lpMsg , "> O cl\343 [%s] j\341 tem %d vice-l\355deres." , c->szName , rsServerConfig.ClanMaxVices );
		return 3;
	}
	lpTarget->Rank = NewRank;
	ClanSaveAll();
	wsprintf( lpMsg , "> %s agora \351 %s do cl\343 [%s]." , lpTarget->szName , szRankName[NewRank] , c->szName );
	ClanTellAll( c , lpMsg );
	ClanRefreshAll( c );
	lpMsg[0] = 0;		// everyone was told already
	return 1;
}

// "Appoint sub-chief" in the leader menu: one more vice leader (up to *CLAN_MAX_VICES)
static void Page_ClanSubChipUpdate( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	char szMsg[256];
	int ret = ClanSetRank( lpPlayInfo , Arg( a , "chname" ) , CLAN_RANK_VICE , szMsg );
	if ( szMsg[0] ) ClanWhisper( lpPlayInfo , szMsg );
	Put( r , "Code=%d\r" , ret );
}

// "Release sub-chief": that vice leader goes back to member
static void Page_ClanSubChipRelease( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	char szMsg[256];
	CLAN_DATA *c;
	CLAN_MEMBER *m = FindMember( Arg( a , "chname" ) , &c );
	if ( m && m->Rank!=CLAN_RANK_VICE ) { Put( r , "Code=2\r" ); return; }
	int ret = ClanSetRank( lpPlayInfo , Arg( a , "chname" ) , CLAN_RANK_MEMBER , szMsg );
	if ( szMsg[0] ) ClanWhisper( lpPlayInfo , szMsg );
	Put( r , "Code=%d\r" , ret ? 1 : 0 );
}

// "Hand over" in the leader menu: that member becomes another owner (up to *CLAN_MAX_OWNERS).
// The one handing over stays an owner and pays nothing.
static void Page_clanChipChange( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	char szMsg[256];
	CLAN_DATA *c;
	CLAN_MEMBER *m = FindMember( Arg( a , "chname" ) , &c );
	if ( !m ) { Put( r , "Code=2\r" ); return; }
	int ret = ClanSetRank( lpPlayInfo , Arg( a , "chname" ) , CLAN_RANK_OWNER , szMsg );
	if ( szMsg[0] ) ClanWhisper( lpPlayInfo , szMsg );
	Put( r , "Code=%d\r" , ret==1 ? 1 : 5 );
}

static void Page_isFlag( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	// the old pages only said whether the character is in a clan
	const char *chname = Arg( a , "chname" );
	if ( !chname[0] ) chname = Arg( a , "chName" );
	Put( r , FindMember( chname , NULL ) ? "Code=1\r" : "Code=0\r" );
}

static void Page_sod2info( rsPLAYINFO *lpPlayInfo , CLAN_ARGS *a , CLAN_REPLY *r )
{
	const char *chname = Arg( a , "chname" );
	int index = atoi( Arg( a , "index" ) );
	char szDay[32];

	// the arena of the Karina this player talked to (Svr_Damge.cpp sets SodKarinaArena)
	int Arena = ( lpPlayInfo->SodKarinaArena==1 && rsServerConfig.SodRookie ) ? 1 : 0;
	int OwnerID = SodLedger_OwnerClan( Arena , 0 );
	CLAN_DATA *lpTop = OwnerID ? FindClanByNum( (DWORD)OwnerID ) : NULL;

	if ( index==1 ) {
		// the arena page: the owner clan (last season's best), and what this character is to it
		CLAN_DATA *c;
		CLAN_MEMBER *m = FindMember( chname , &c );
		int Tax = SodLedger_TaxRate( Arena );
		if ( !lpTop ) {
			// no owner yet. A clan leader with clan money left (from an earlier ownership) may still take it.
			if ( m && m->Rank==CLAN_RANK_OWNER && c->ClanMoney>0 )
				Put( r , "Code=4|CClanMoney=%d|CTax=%d|CName=%s|CNote=%s|CZang=%s|CIMG=%u|" , c->ClanMoney , Tax ,
					"(sem dono ainda)" , "O cl\343 com mais pontos no fim da semana fica dono da arena." , "-" , ClanMarkNum( c ) );
			else
				Put( r , "Code=0|CClanMoney=0|CTax=%d|CName=%s|CNote=%s|CZang=%s|CIMG=0|" , Tax ,
					"(sem dono ainda)" , "O cl\343 com mais pontos no fim da semana fica dono da arena." , "-" );
			return;
		}
		int Code = 0;
		if ( m && c==lpTop ) Code = m->Rank==CLAN_RANK_OWNER ? 1 : ( m->Rank==CLAN_RANK_VICE ? 2 : 3 );
		else if ( m ) Code = m->Rank==CLAN_RANK_OWNER ? ( c->ClanMoney>0 ? 4 : 5 ) : ( m->Rank==CLAN_RANK_VICE ? 5 : 6 );
		Put( r , "Code=%d|CClanMoney=%d|CTax=%d|CName=%s|CNote=%s|CZang=%s|CIMG=%u|" , Code ,
			Code==1 ? lpTop->ClanMoney : ( Code==4 ? c->ClanMoney : 0 ) , Tax , lpTop->szName , lpTop->szNote , lpTop->szFounder , ClanMarkNum( lpTop ) );
		// TotalEMoney: the tax paid to the owner this season; TotalMoney: the clan's money now
		if ( Code>=1 && Code<=3 ) Put( r , "TotalEMoney=%d|TotalMoney=%d|" , SodLedger_SeasonTax( Arena ) , lpTop->ClanMoney );
		return;
	}
	if ( index==3 ) {
		// this season's ten best clans in this arena
		int Id[10] , Pts[10];
		int n = SodLedger_SeasonClans( Arena , Id , Pts , 10 );
		int Shown = 0;
		for ( int i=0; i<n; i++ ) {
			CLAN_DATA *c = FindClanByNum( (DWORD)Id[i] );
			if ( !c ) continue;
			if ( !Shown ) Put( r , "Code=1\r" );
			FormatDay( szDay , c->dwRegiTime );
			Put( r , "CIMG=%u\rCName=%s\rCPoint=%d\rCRegistDay=%s\r" , ClanMarkNum( c ) , c->szName , Pts[i] , szDay );
			Shown++;
		}
		if ( !Shown ) Put( r , "Code=0" );
		return;
	}
	Put( r , "Code=104" );
}

// LogDebug\Clan.log: every clan request and its answer, so a clan menu error number can be traced
// to what was asked and answered (clan.md has the table of error numbers). Rolls over at 5 MB.
static void ClanLogRequest( rsPLAYINFO *lpPlayInfo , const char *szPage , const char *szQuery , const char *lpReply , int ReplyLen , int Binary )
{
	char szLine[1200];
	SYSTEMTIME st;
	int n;

	FILE *fp = fopen( "LogDebug\\Clan.log" , "ab" );
	if ( !fp ) return;
	fseek( fp , 0 , SEEK_END );
	if ( ftell( fp )>5*1024*1024 ) {
		fclose( fp );
		remove( "LogDebug\\Clan.old.log" );
		rename( "LogDebug\\Clan.log" , "LogDebug\\Clan.old.log" );
		fp = fopen( "LogDebug\\Clan.log" , "ab" );
		if ( !fp ) return;
	}
	GetLocalTime( &st );
	n = snprintf( szLine , sizeof(szLine)-1 , "%02d:%02d:%02d %s/%s %s?%s -> " , st.wHour , st.wMinute , st.wSecond ,
		lpPlayInfo->szID , lpPlayInfo->smCharInfo.szName[0] ? lpPlayInfo->smCharInfo.szName : "-" , szPage , szQuery ? szQuery : "" );
	if ( n<0 ) n = sizeof(szLine)-1;
	if ( Binary ) n += snprintf( szLine+n , sizeof(szLine)-1-n , "%d bytes" , ReplyLen );
	else {
		for ( int i=0; i<ReplyLen && n<(int)sizeof(szLine)-4; i++ )
			szLine[n++] = ( lpReply[i]=='\r' || lpReply[i]=='\n' ) ? '|' : lpReply[i];
	}
	szLine[n++] = '\r'; szLine[n++] = '\n';
	fwrite( szLine , 1 , n , fp );
	fclose( fp );
}

// Send a reply to the client in parts
static void ClanSendReply( rsPLAYINFO *lpPlayInfo , int ReqID , const char *lpData , int Total , DWORD dwCode = smTRANSCODE_CLAN_WEBREPLY )
{
	TRANS_CLAN_WEB	TransClanWeb;
	int ofs = 0;

	if ( !lpPlayInfo->lpsmSock ) return;
	do {
		int len = Total-ofs;
		if ( len>CLAN_WEB_DATA_MAX ) len = CLAN_WEB_DATA_MAX;
		ZeroMemory( &TransClanWeb , 24 );
		TransClanWeb.code = dwCode;
		TransClanWeb.ReqID = ReqID;
		TransClanWeb.Total = Total;
		TransClanWeb.Offset = ofs;
		TransClanWeb.Len = len;
		if ( len>0 ) memcpy( TransClanWeb.Data , lpData+ofs , len );
		TransClanWeb.size = ( 24+len+3 )&~3;
		lpPlayInfo->lpsmSock->Send2( (char *)&TransClanWeb , TransClanWeb.size , TRUE );
		ofs += len;
	} while ( ofs<Total );
}

int rsClanWeb_Request( rsPLAYINFO *lpPlayInfo , TRANS_CLAN_WEB *lpPacket )
{
	char szUrl[CLAN_WEB_DATA_MAX+1];
	char szPage[64];
	static char ReplyBuff[16384];
	CLAN_REPLY Reply;
	CLAN_ARGS Args;
	int len;

	if ( !rsServerConfig.ClanInGame || !lpPlayInfo || !lpPlayInfo->lpsmSock ) return FALSE;
	ClanLoad();

	len = lpPacket->Len;
	if ( len<0 ) len = 0;
	if ( len>CLAN_WEB_DATA_MAX ) len = CLAN_WEB_DATA_MAX;
	if ( len>lpPacket->size-24 ) len = lpPacket->size-24;
	if ( len<0 ) len = 0;
	memcpy( szUrl , lpPacket->Data , len );
	szUrl[len] = 0;

	// page = the last part of the path, without ".asp"/".aspx"/".bmp"; query after '?'
	char *lpQuery = strchr( szUrl , '?' );
	if ( lpQuery ) *lpQuery++ = 0;
	char *lpName = strrchr( szUrl , '/' );
	lpName = lpName ? lpName+1 : szUrl;
	lstrcpyn( szPage , lpName , sizeof(szPage) );
	char *lpDot = strrchr( szPage , '.' );
	char szExt[16] = "";
	if ( lpDot ) { lstrcpyn( szExt , lpDot+1 , sizeof(szExt) ); *lpDot = 0; }
	static char szQueryLog[CLAN_WEB_DATA_MAX+1];		// for LogDebug\Clan.log (ParseArgs cuts the query up)
	lstrcpyn( szQueryLog , lpQuery ? lpQuery : "" , sizeof(szQueryLog) );
	ParseArgs( lpQuery , &Args );

	EnterCriticalSection( &csClans );

	// a clan mark: the 24-bit BMP itself
	if ( lstrcmpi( szExt , "bmp" )==0 ) {
		BYTE Mark[CLAN_MARK_FILE_SIZE+16];
		DWORD dwNum = (DWORD)strtoul( szPage , NULL , 10 );
		int MarkLen = 0;
		CLAN_DATA *c = FindClanByNum( dwNum );
		if ( c ) {
			MarkLen = ReadMarkFile( ClanMarkNum( c ) , Mark , sizeof(Mark) );
			if ( MarkLen<=0 ) {		// lost: give it the default again
				MakeDefaultMark( c , Mark );
				MarkLen = CLAN_MARK_FILE_SIZE;
				WriteMarkFile( ClanMarkNum( c ) , Mark , MarkLen );
			}
		}
		LeaveCriticalSection( &csClans );
		ClanLogRequest( lpPlayInfo , szPage , "(mark)" , NULL , MarkLen , TRUE );
		ClanSendReply( lpPlayInfo , lpPacket->ReqID , (char *)Mark , MarkLen );
		return TRUE;
	}

	Reply.Buff = ReplyBuff;
	Reply.Len = 0;
	Reply.Max = sizeof(ReplyBuff);
	ReplyBuff[0] = 0;

	if		( lstrcmpi( szPage , "isClanMember" )==0 )			Page_isClanMember( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "isCheckClanJang" )==0 )		Page_isCheckClanJang( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "isCheckClanName" )==0 )		Page_isCheckClanName( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "isCheckClanNum" )==0 )		Page_isCheckClanNum( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "isCheckClanwon" )==0 )		Put( &Reply , "Code=1\r" );
	else if ( lstrcmpi( szPage , "clanInsert" )==0 )			Page_clanInsert( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "clanInsertClanWon" )==0 )		Page_clanInsertClanWon( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "GetAllMyClanMember" )==0 )	Page_GetAllMyClanMember( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "clanRemove" )==0 )			Page_clanRemove( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "clanWonRelease" )==0 )		Page_clanWonRelease( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "clanWonSelfLeave" )==0 )		Page_clanWonSelfLeave( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "ClanSubChipUpdate" )==0 )		Page_ClanSubChipUpdate( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "ClanSubChipRelease" )==0 )	Page_ClanSubChipRelease( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "clanChipChange" )==0 )		Page_clanChipChange( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "isKflag" )==0 || lstrcmpi( szPage , "isPFlag" )==0 ) Page_isFlag( lpPlayInfo , &Args , &Reply );
	else if ( lstrcmpi( szPage , "sod2info" )==0 )				Page_sod2info( lpPlayInfo , &Args , &Reply );
	else														Put( &Reply , "Code=0\r" );		// notices, login checks: nothing

	LeaveCriticalSection( &csClans );

	ClanLogRequest( lpPlayInfo , szPage , szQueryLog , ReplyBuff , Reply.Len , FALSE );
	ClanSendReply( lpPlayInfo , lpPacket->ReqID , ReplyBuff , Reply.Len );
	return TRUE;
}

// A new clan mark from an owner (or a vice leader with *CLAN_MARK_VICE): the page made the
// 32x32 24-bit BMP. The mark number's version goes up, so every client fetches the new picture.
int rsClanWeb_RecvMark( rsPLAYINFO *lpPlayInfo , TRANS_CLAN_MARK *lpPacket )
{
	CLAN_DATA *c;
	CLAN_MEMBER *m;
	char szMsg[256];

	if ( !rsServerConfig.ClanInGame || !lpPlayInfo || !lpPlayInfo->smCharInfo.szName[0] ) return FALSE;
	ClanLoad();

	if ( lpPacket->size<(int)( sizeof(TRANS_CLAN_MARK)-sizeof(lpPacket->Data) )+CLAN_MARK_FILE_SIZE ||
		!CheckMarkBmp( (BYTE *)lpPacket->Data , lpPacket->Len ) ) {
		ClanWhisper( lpPlayInfo , "> N\343o foi poss\355vel usar esse emblema." );
		return FALSE;
	}

	EnterCriticalSection( &csClans );
	m = FindMember( lpPlayInfo->smCharInfo.szName , &c );
	if ( !m || ( m->Rank!=CLAN_RANK_OWNER && !( m->Rank==CLAN_RANK_VICE && rsServerConfig.ClanMarkVice ) ) ) {
		LeaveCriticalSection( &csClans );
		ClanWhisper( lpPlayInfo , rsServerConfig.ClanMarkVice ? "> S\363 l\355deres e vice-l\355deres mudam o emblema do cl\343." :
			"> S\363 os l\355deres mudam o emblema do cl\343." );
		return FALSE;
	}
	DWORD dwOld = ClanMarkNum( c );
	c->MarkVer = ( c->MarkVer+1 )%100;
	if ( !WriteMarkFile( ClanMarkNum( c ) , (BYTE *)lpPacket->Data , CLAN_MARK_FILE_SIZE ) ) {
		c->MarkVer = ( c->MarkVer+99 )%100;
		LeaveCriticalSection( &csClans );
		ClanWhisper( lpPlayInfo , "> N\343o foi poss\355vel guardar o emblema no servidor." );
		return FALSE;
	}
	DeleteMarkFile( dwOld );
	ClanSaveAll();
	wsprintf( szMsg , "> %s mudou o emblema do cl\343 [%s]." , lpPlayInfo->smCharInfo.szName , c->szName );
	ClanTellAll( c , szMsg );
	ClanRefreshAll( c );
	LeaveCriticalSection( &csClans );
	return TRUE;
}

//---------------------------- the clan window (web\clan.js) ----------------------------
// The page asks with smTRANSCODE_CLAN_UIREQ ("list", "rank <hex name> <rank>", "kick <hex name>",
// "leave", "disband") and gets the whole clan back as JSON (cp949 text; the page decodes it as
// euc-kr). Names go back and forth as hex of their bytes, so the page never has to write cp949.
// The actions use the same Page_* functions and rank rules as the clan menu.

static void PutRaw( CLAN_REPLY *r , const char *p , int n )
{
	if ( r->Len+n>=r->Max ) n = r->Max-r->Len-1;
	if ( n<=0 ) return;
	memcpy( r->Buff+r->Len , p , n );
	r->Len += n;
	r->Buff[r->Len] = 0;
}

static void PutJsonStr( CLAN_REPLY *r , const char *s )
{
	char c[2];
	PutRaw( r , "\"" , 1 );
	for ( const BYTE *p=(const BYTE *)( s ? s : "" ); *p; p++ ) {
		if ( *p=='"' || *p=='\\' ) { c[0] = '\\'; c[1] = (char)*p; PutRaw( r , c , 2 ); }
		else if ( *p<0x20 ) PutRaw( r , " " , 1 );
		else PutRaw( r , (const char *)p , 1 );
	}
	PutRaw( r , "\"" , 1 );
}

static void PutHex( CLAN_REPLY *r , const char *s )
{
	static const char hx[] = "0123456789abcdef";
	char c[2];
	for ( const BYTE *p=(const BYTE *)s; *p; p++ ) { c[0] = hx[*p>>4]; c[1] = hx[*p&15]; PutRaw( r , c , 2 ); }
}

static void PutBase64( CLAN_REPLY *r , const BYTE *d , int n )
{
	static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	char o[4];
	for ( int i=0; i<n; i+=3 ) {
		DWORD v = ( (DWORD)d[i]<<16 ) | ( i+1<n ? (DWORD)d[i+1]<<8 : 0 ) | ( i+2<n ? d[i+2] : 0 );
		o[0] = b64[(v>>18)&63]; o[1] = b64[(v>>12)&63];
		o[2] = i+1<n ? b64[(v>>6)&63] : '=';
		o[3] = i+2<n ? b64[v&63] : '=';
		PutRaw( r , o , 4 );
	}
}

static int HexToStr( const char *szHex , char *lpOut , int Max )
{
	int n = 0;
	for ( const char *p=szHex; p[0] && p[1] && n<Max-1; p+=2 ) {
		int hi = isxdigit( (BYTE)p[0] ) ? ( isdigit( (BYTE)p[0] ) ? p[0]-'0' : ( tolower( p[0] )-'a'+10 ) ) : -1;
		int lo = isxdigit( (BYTE)p[1] ) ? ( isdigit( (BYTE)p[1] ) ? p[1]-'0' : ( tolower( p[1] )-'a'+10 ) ) : -1;
		if ( hi<0 || lo<0 ) break;
		lpOut[n++] = (char)( hi*16+lo );
	}
	lpOut[n] = 0;
	return n;
}

//---------------------------- the clan window: invitations, notice, recruiting, clan level ----------------------------

struct CLAN_INVITE { DWORD dwTo; int ClanID; char szFrom[32]; DWORD dwTime; };		// dwTo: the player's object serial
static std::vector<CLAN_INVITE>	Invites;
#define	CLAN_INVITE_SEC		120
#define	CLAN_PAY_ID			1900000001		// LParam of the gold for a new clan (netplay.cpp "#PTAPOSTA|")

struct CLAN_MAKING { DWORD dwWho; char szName[32]; char szNote[100]; DWORD dwTime; };	// waiting for the gold
static std::vector<CLAN_MAKING>	Making;

void Conversa_Utf8( const char *in , char *out , int size );		// SrcServer\Conversa.cpp
int rsSendMoneyToUser( rsPLAYINFO *lpPlayInfo , int Money );
int Jornada_IsBoss( smCHAR *lpChar );								// SrcServer\Jornada.cpp
extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );

// a line for the page: "I|clan;from;level;members;seconds" an invitation (seconds 0: it is over), "U|" ask again, "P|n" people waiting
static void ClanLine( rsPLAYINFO *lpPlayInfo , const char *szLine )
{
	char szMsg[256];
	if ( !lpPlayInfo || !lpPlayInfo->lpsmSock ) return;
	wsprintf( szMsg , "#PTDAILY|CLA|%s" , szLine );
	SendQuickMessage2( lpPlayInfo , szMsg );
}

static void ClanInviteLine( rsPLAYINFO *lpPlayInfo , CLAN_DATA *c , const char *szFrom , int Sec )
{
	char szA[80] , szB[80] , szLine[220];
	Conversa_Utf8( c->szName , szA , sizeof(szA) );
	Conversa_Utf8( szFrom , szB , sizeof(szB) );
	wsprintf( szLine , "I|%s;%s;%d;%d;%d" , szA , szB , ClanLevel( c->Exp ) , (int)c->Members.size() , Sec );
	ClanLine( lpPlayInfo , szLine );
}

static void ClanUpdateLine( CLAN_DATA *c , int LeadersOnly )
{
	char szLine[32];
	wsprintf( szLine , "P|%d" , (int)c->Asks.size() );
	for ( size_t i=0; i<c->Members.size(); i++ ) {
		if ( LeadersOnly && c->Members[i].Rank==CLAN_RANK_MEMBER ) continue;
		rsPLAYINFO *p = FindUserFromName( c->Members[i].szName );
		if ( p ) ClanLine( p , LeadersOnly ? szLine : "U|" );
	}
}

static int ClanInviteFind( rsPLAYINFO *lpPlayInfo , int ClanID )
{
	DWORD dwNow = (DWORD)time( NULL );
	for ( size_t i=Invites.size(); i>0; i-- ) if ( dwNow-Invites[i-1].dwTime>CLAN_INVITE_SEC ) Invites.erase( Invites.begin()+( i-1 ) );
	for ( size_t i=0; i<Invites.size(); i++ ) if ( Invites[i].dwTo==lpPlayInfo->dwObjectSerial && Invites[i].ClanID==ClanID ) return (int)i;
	return -1;
}

static int ClanFull( CLAN_DATA *c ) { return rsServerConfig.ClanMaxMembers>0 && (int)c->Members.size()>=rsServerConfig.ClanMaxMembers; }

// a new member, in the game or not
static void ClanAdd( CLAN_DATA *c , const char *szName , const char *szID , int Job , int Level )
{
	CLAN_MEMBER m; char szMsg[256];
	ZeroMemory( &m , sizeof(m) );
	lstrcpyn( m.szName , szName , sizeof(m.szName) );
	lstrcpyn( m.szID , szID , sizeof(m.szID) );
	m.Rank = CLAN_RANK_MEMBER;
	m.JobCode = Job;
	m.Level = Level;
	m.dwJoinTime = (DWORD)time( NULL );
	c->Members.push_back( m );
	ClanDropAsks( m.szName );
	ClanSaveAll();
	wsprintf( szMsg , "> %s entrou no cl\343 [%s]." , m.szName , c->szName );
	ClanTellAll( c , szMsg );
	ClanRefreshAll( c );
	ClanUpdateLine( c , FALSE );
}

static void ClanText( const char *szHex , char *lpOut , int Max )
{
	HexToStr( szHex , lpOut , Max );
	for ( BYTE *p=(BYTE *)lpOut; *p; p++ ) if ( *p<0x20 ) *p = ' ';
}

// The verbs of the window that the old clan menu did not have. TRUE: it was one of them.
static int ClanUiVerb( rsPLAYINFO *lpPlayInfo , CLAN_DATA *c , CLAN_MEMBER *me , const char *szVerb , const char *szArg1 , const char *szArg2 , const char *szArg3 , char *szMsg , int *lpList )
{
	char szName[64] , szText[256] , szLine[256];
	HexToStr( szArg1 , szName , 32 );
	int Leader = me && me->Rank!=CLAN_RANK_MEMBER;

	if ( !lstrcmpi( szVerb , "clans" ) ) { *lpList = TRUE; return TRUE; }

	if ( !lstrcmpi( szVerb , "make" ) ) {
		int Money = rsServerConfig.ClanMakeMoney;
		if ( me ) { lstrcpy( szMsg , "Voc\352 j\341 est\341 em um cl\343." ); return TRUE; }
		if ( !ClanNameOk( szName ) ) { lstrcpy( szMsg , "O nome do cl\343 tem de 2 a 19 letras, sem espa\347o e sem o sinal =." ); return TRUE; }
		if ( FindClanByName( szName ) ) { lstrcpy( szMsg , "J\341 existe um cl\343 com esse nome." ); return TRUE; }
		if ( lpPlayInfo->smCharInfo.Level<rsServerConfig.ClanMakeLevel ) { wsprintf( szMsg , "Voc\352 precisa do n\355vel %d para criar um cl\343." , rsServerConfig.ClanMakeLevel ); return TRUE; }
		if ( Money>0 && lpPlayInfo->ServerMoney<Money ) { wsprintf( szMsg , "Criar um cl\343 custa %d de gold." , Money ); return TRUE; }
		CLAN_MAKING k;
		k.dwWho = lpPlayInfo->dwObjectSerial;
		k.dwTime = (DWORD)time( NULL );
		CopyField( k.szName , szName , sizeof(k.szName) );
		ClanText( szArg2 , k.szNote , sizeof(k.szNote) );
		for ( size_t i=Making.size(); i>0; i-- ) if ( Making[i-1].dwWho==k.dwWho || k.dwTime-Making[i-1].dwTime>60 ) Making.erase( Making.begin()+( i-1 ) );
		Making.push_back( k );
		if ( Money>0 ) {			// his game takes the gold and answers: rsClan_Paid
			wsprintf( szLine , "#PTAPOSTA|%d|%d" , Money , CLAN_PAY_ID );
			SendQuickMessage2( lpPlayInfo , szLine );
			lstrcpy( szMsg , "Criando o cl\343..." );
		}
		else rsClan_Paid( lpPlayInfo , 0 );
		return TRUE;
	}

	if ( !lstrcmpi( szVerb , "join" ) || !lstrcmpi( szVerb , "refuse" ) ) {
		CLAN_DATA *t = FindClanByName( szName );
		int i = t ? ClanInviteFind( lpPlayInfo , t->ClanID ) : -1;
		if ( i<0 ) { lstrcpy( szMsg , "Esse convite j\341 passou do tempo." ); return TRUE; }
		CLAN_INVITE Inv = Invites[i];
		Invites.erase( Invites.begin()+i );
		ClanInviteLine( lpPlayInfo , t , Inv.szFrom , 0 );
		if ( !lstrcmpi( szVerb , "refuse" ) ) {
			wsprintf( szLine , "> %s recusou o convite para o cl\343." , lpPlayInfo->smCharInfo.szName );
			ClanWhisperName( Inv.szFrom , szLine );
		}
		else if ( me ) lstrcpy( szMsg , "Voc\352 j\341 est\341 em um cl\343." );
		else if ( ClanFull( t ) ) lstrcpy( szMsg , "Esse cl\343 est\341 cheio." );
		else {
			ClanAdd( t , lpPlayInfo->smCharInfo.szName , lpPlayInfo->szID , (int)lpPlayInfo->smCharInfo.JOB_CODE , lpPlayInfo->smCharInfo.Level );
			wsprintf( szMsg , "Voc\352 entrou no cl\343 [%s]." , t->szName );
		}
		return TRUE;
	}

	if ( !lstrcmpi( szVerb , "apply" ) ) {
		CLAN_DATA *t = FindClanByName( szName );
		if ( me ) { lstrcpy( szMsg , "Voc\352 j\341 est\341 em um cl\343." ); return TRUE; }
		*lpList = TRUE;
		if ( !t || !t->Recruit ) { lstrcpy( szMsg , "Esse cl\343 n\343o est\341 recrutando agora." ); return TRUE; }
		for ( size_t i=0; i<t->Asks.size(); i++ ) if ( !lstrcmpi( t->Asks[i].szName , lpPlayInfo->smCharInfo.szName ) ) {		// again: takes it back
			t->Asks.erase( t->Asks.begin()+i );
			ClanSaveAll();
			ClanUpdateLine( t , TRUE );
			lstrcpy( szMsg , "Pedido retirado." );
			return TRUE;
		}
		if ( lpPlayInfo->smCharInfo.Level<t->RecLevel ) { wsprintf( szMsg , "Esse cl\343 aceita jogadores a partir do n\355vel %d." , t->RecLevel ); return TRUE; }
		if ( ClanFull( t ) ) { lstrcpy( szMsg , "Esse cl\343 est\341 cheio." ); return TRUE; }
		if ( (int)t->Asks.size()>=CLAN_ASK_MAX ) { lstrcpy( szMsg , "Esse cl\343 j\341 tem muitos pedidos esperando." ); return TRUE; }
		CLAN_ASK k;
		lstrcpyn( k.szName , lpPlayInfo->smCharInfo.szName , sizeof(k.szName) );
		lstrcpyn( k.szID , lpPlayInfo->szID , sizeof(k.szID) );
		k.JobCode = (int)lpPlayInfo->smCharInfo.JOB_CODE;
		k.Level = lpPlayInfo->smCharInfo.Level;
		k.dwTime = (DWORD)time( NULL );
		t->Asks.push_back( k );
		ClanSaveAll();
		wsprintf( szLine , "> %s (n\355vel %d) quer entrar no cl\343. Responda na janela do cl\343 (Alt+C)." , k.szName , k.Level );
		for ( size_t i=0; i<t->Members.size(); i++ ) if ( t->Members[i].Rank!=CLAN_RANK_MEMBER ) ClanWhisperName( t->Members[i].szName , szLine );
		ClanUpdateLine( t , TRUE );
		wsprintf( szMsg , "Pedido enviado aos l\355deres de [%s]." , t->szName );
		return TRUE;
	}

	int Mine = !lstrcmpi( szVerb , "invite" ) || !lstrcmpi( szVerb , "notice" ) || !lstrcmpi( szVerb , "note" ) || !lstrcmpi( szVerb , "recruit" ) ||
		!lstrcmpi( szVerb , "accept" ) || !lstrcmpi( szVerb , "deny" );
	if ( !Mine ) return FALSE;
	if ( !me ) { lstrcpy( szMsg , "Voc\352 n\343o est\341 em um cl\343." ); return TRUE; }
	if ( !Leader ) { lstrcpy( szMsg , "S\363 l\355deres e vice-l\355deres podem fazer isso." ); return TRUE; }

	if ( !lstrcmpi( szVerb , "invite" ) ) {
		rsPLAYINFO *t = szName[0] ? FindUserFromName( szName ) : NULL;
		if ( !t || !t->lpsmSock || t->HideMode ) { wsprintf( szMsg , "%s n\343o est\341 no jogo agora." , szName ); return TRUE; }
		if ( FindMember( t->smCharInfo.szName , NULL ) ) { wsprintf( szMsg , "%s j\341 est\341 em um cl\343." , t->smCharInfo.szName ); return TRUE; }
		if ( ClanFull( c ) ) { lstrcpy( szMsg , "O cl\343 est\341 cheio." ); return TRUE; }
		int i = ClanInviteFind( t , c->ClanID );
		if ( i>=0 ) { wsprintf( szMsg , "%s j\341 tem um convite esperando." , t->smCharInfo.szName ); return TRUE; }
		CLAN_INVITE Inv;
		Inv.dwTo = t->dwObjectSerial;
		Inv.ClanID = c->ClanID;
		lstrcpyn( Inv.szFrom , lpPlayInfo->smCharInfo.szName , sizeof(Inv.szFrom) );
		Inv.dwTime = (DWORD)time( NULL );
		Invites.push_back( Inv );
		ClanInviteLine( t , c , Inv.szFrom , CLAN_INVITE_SEC );
		wsprintf( szLine , "> %s convidou voc\352 para o cl\343 [%s]." , Inv.szFrom , c->szName );
		ClanWhisper( t , szLine );
		wsprintf( szMsg , "Convite enviado para %s." , t->smCharInfo.szName );
	}
	else if ( !lstrcmpi( szVerb , "notice" ) ) {
		ClanText( szArg1 , szText , sizeof(c->szAviso) );
		CopyField( c->szAviso , szText , sizeof(c->szAviso) );
		ClanSaveAll();
		if ( c->szAviso[0] ) { wsprintf( szLine , "> Aviso do cl\343: %s" , c->szAviso ); ClanTellAll( c , szLine ); }
		ClanUpdateLine( c , FALSE );
		lstrcpy( szMsg , "Aviso guardado." );
	}
	else if ( !lstrcmpi( szVerb , "note" ) ) {
		ClanText( szArg1 , szText , 100 );
		for ( char *p=szText; *p; p++ ) if ( *p=='&' || *p=='=' ) *p = ' ';
		CopyField( c->szNote , szText , sizeof(c->szNote) );
		ClanFixNote( c->szNote , c->szName );
		ClanSaveAll();
		lstrcpy( szMsg , "Descri\347\343o guardada." );
	}
	else if ( !lstrcmpi( szVerb , "recruit" ) ) {
		int lv = atoi( szArg2 );
		c->Recruit = atoi( szArg1 )!=0;
		c->RecLevel = lv<0 ? 0 : lv>999 ? 999 : lv;
		ClanText( szArg3 , szText , sizeof(c->szRec) );
		CopyField( c->szRec , szText , sizeof(c->szRec) );
		ClanSaveAll();
		lstrcpy( szMsg , c->Recruit ? "O cl\343 est\341 na lista de recrutamento." : "O cl\343 saiu da lista de recrutamento." );
	}
	else {
		for ( size_t i=0; i<c->Asks.size(); i++ ) {
			if ( lstrcmpi( c->Asks[i].szName , szName ) ) continue;
			CLAN_ASK k = c->Asks[i];
			int Yes = !lstrcmpi( szVerb , "accept" );
			if ( Yes && ClanFull( c ) ) { lstrcpy( szMsg , "O cl\343 est\341 cheio." ); return TRUE; }
			c->Asks.erase( c->Asks.begin()+i );
			if ( !Yes ) {
				ClanSaveAll();
				wsprintf( szLine , "> O cl\343 [%s] n\343o aceitou seu pedido desta vez." , c->szName );
				ClanWhisperName( k.szName , szLine );
				wsprintf( szMsg , "Pedido de %s recusado." , k.szName );
			}
			else if ( FindMember( k.szName , NULL ) ) { ClanSaveAll(); wsprintf( szMsg , "%s j\341 est\341 em um cl\343." , k.szName ); }
			else {
				rsPLAYINFO *t = FindUserFromName( k.szName );
				if ( t ) { k.Level = t->smCharInfo.Level; k.JobCode = (int)t->smCharInfo.JOB_CODE; }
				ClanAdd( c , k.szName , k.szID , k.JobCode , k.Level );
				wsprintf( szMsg , "%s entrou no cl\343." , k.szName );
			}
			ClanUpdateLine( c , TRUE );
			return TRUE;
		}
		lstrcpy( szMsg , "Esse pedido n\343o existe mais." );
	}
	return TRUE;
}

// "v":2 tells the page that this server has the verbs above; the clans of the server only when asked for ("clans")
static void ClanUiExtras( rsPLAYINFO *lpPlayInfo , CLAN_REPLY *r , int List )
{
	Put( r , ",\"v\":2" );
	if ( !List ) return;
	std::vector<CLAN_DATA *> v = Clans;
	for ( size_t i=0; i<v.size(); i++ ) for ( size_t k=i+1; k<v.size(); k++ )
		if ( v[k]->Exp>v[i]->Exp || ( v[k]->Exp==v[i]->Exp && v[k]->Members.size()>v[i]->Members.size() ) ) { CLAN_DATA *t = v[i]; v[i] = v[k]; v[k] = t; }
	Put( r , ",\"clans\":[" );
	int n = 0;
	for ( size_t i=0; i<v.size() && r->Len<r->Max/2; i++ ) {		// the best 20, and all that take members
		CLAN_DATA *c = v[i];
		if ( i>=20 && !c->Recruit ) continue;
		int On = 0, Asked = 0;
		for ( size_t m=0; m<c->Members.size(); m++ ) if ( FindUserFromName( c->Members[m].szName ) ) On++;
		for ( size_t m=0; m<c->Asks.size(); m++ ) if ( !lstrcmpi( c->Asks[m].szName , lpPlayInfo->smCharInfo.szName ) ) Asked = 1;
		Put( r , n++ ? ",{\"n\":" : "{\"n\":" );
		PutJsonStr( r , c->szName );
		Put( r , ",\"h\":\"" );
		PutHex( r , c->szName );
		Put( r , "\",\"founder\":" );
		PutJsonStr( r , c->szFounder );
		Put( r , ",\"place\":%d,\"level\":%d,\"exp\":%d,\"count\":%d,\"on\":%d,\"recruit\":%d,\"lv\":%d,\"asked\":%d,\"text\":" ,
			(int)i+1 , ClanLevel( c->Exp ) , c->Exp , (int)c->Members.size() , On , c->Recruit , c->RecLevel , Asked );
		PutJsonStr( r , c->szRec );
		Put( r , "}" );
	}
	Put( r , "]" );
}

static void ClanUiBuild( rsPLAYINFO *lpPlayInfo , CLAN_REPLY *r , const char *szMsg , int Open , int List )
{
	CLAN_DATA *c = NULL;
	CLAN_MEMBER *me = lpPlayInfo->smCharInfo.szName[0] ? FindMember( lpPlayInfo->smCharInfo.szName , &c ) : NULL;
	char szDay[32];

	Put( r , "{\"open\":%d,\"msg\":" , Open );
	PutJsonStr( r , szMsg );
	Put( r , ",\"rules\":{\"makeLevel\":%d,\"makeMoney\":%d,\"min\":%d,\"days\":%d,\"maxOwners\":%d,\"maxVices\":%d,\"maxMembers\":%d,\"markVice\":%d}" ,
		rsServerConfig.ClanMakeLevel , rsServerConfig.ClanMakeMoney , ClanMinRuleOn() ? rsServerConfig.ClanMinCount : 0 ,
		rsServerConfig.ClanRemoveDays , rsServerConfig.ClanMaxOwners , rsServerConfig.ClanMaxVices , rsServerConfig.ClanMaxMembers ,
		rsServerConfig.ClanMarkVice ? 1 : 0 );
	ClanUiExtras( lpPlayInfo , r , List );
	if ( !me ) { Put( r , ",\"clan\":null}" ); return; }

	DWORD dwNow = (DWORD)time( NULL );
	ClanUpdateMinState( c , dwNow );
	FormatDay( szDay , c->dwRegiTime );

	Put( r , ",\"me\":{\"name\":" );
	PutJsonStr( r , me->szName );
	Put( r , ",\"rank\":%d,\"founder\":%d}" , me->Rank , IsFounder( c , me ) ? 1 : 0 );

	Put( r , ",\"clan\":{\"name\":" );
	PutJsonStr( r , c->szName );
	Put( r , ",\"note\":" );
	PutJsonStr( r , c->szNote );
	Put( r , ",\"founder\":" );
	PutJsonStr( r , c->szFounder );
	Put( r , ",\"regi\":\"%s\",\"count\":%d,\"owners\":%d,\"vices\":%d,\"left\":%d,\"mark\":%u,\"markB64\":\"" , szDay ,
		(int)c->Members.size() , ClanCountRank( c , CLAN_RANK_OWNER ) , ClanCountRank( c , CLAN_RANK_VICE ) ,
		c->dwBelowSince ? ClanSecondsLeft( c , dwNow ) : -1 , ClanMarkNum( c ) );
	{
		BYTE Mark[CLAN_MARK_FILE_SIZE+16];
		int MarkLen = ReadMarkFile( ClanMarkNum( c ) , Mark , sizeof(Mark) );
		if ( MarkLen>0 ) PutBase64( r , Mark , MarkLen );
	}
	Put( r , "\",\"level\":%d,\"exp\":%d,\"from\":%d,\"next\":%d,\"money\":%d,\"point\":%d,\"recruit\":%d,\"recLevel\":%d,\"recText\":" ,
		ClanLevel( c->Exp ) , c->Exp , ClanLevel( c->Exp )>1 ? ClanLevels[ClanLevel( c->Exp )-2] : 0 ,
		ClanLevel( c->Exp )<CLAN_LEVEL_MAX ? ClanLevels[ClanLevel( c->Exp )-1] : 0 , c->ClanMoney , c->Point , c->Recruit , c->RecLevel );
	PutJsonStr( r , c->szRec );
	Put( r , ",\"notice\":" );
	PutJsonStr( r , c->szAviso );
	Put( r , "}" );
	if ( me->Rank!=CLAN_RANK_MEMBER ) {
		Put( r , ",\"asks\":[" );
		for ( size_t k=0; k<c->Asks.size(); k++ ) {
			Put( r , k ? ",{\"n\":" : "{\"n\":" );
			PutJsonStr( r , c->Asks[k].szName );
			Put( r , ",\"h\":\"" );
			PutHex( r , c->Asks[k].szName );
			Put( r , "\",\"lv\":%d,\"j\":%d,\"t\":%u,\"on\":%d}" , c->Asks[k].Level , c->Asks[k].JobCode , (unsigned)c->Asks[k].dwTime ,
				FindUserFromName( c->Asks[k].szName ) ? 1 : 0 );
		}
		Put( r , "]" );
	}

	// everyone: owners, vice leaders, members; online ones with their level and class now
	Put( r , ",\"members\":[" );
	int First = 1;
	for ( int Rank=CLAN_RANK_OWNER; Rank>=CLAN_RANK_MEMBER; Rank-- ) {
		for ( size_t i=0; i<c->Members.size(); i++ ) {
			CLAN_MEMBER *m = &c->Members[i];
			if ( m->Rank!=Rank ) continue;
			rsPLAYINFO *lpOn = FindUserFromName( m->szName );
			if ( lpOn ) { m->Level = lpOn->smCharInfo.Level; m->JobCode = (int)lpOn->smCharInfo.JOB_CODE; }
			Put( r , First ? "{\"n\":" : ",{\"n\":" );
			First = 0;
			PutJsonStr( r , m->szName );
			Put( r , ",\"h\":\"" );
			PutHex( r , m->szName );
			Put( r , "\",\"r\":%d,\"lv\":%d,\"j\":%d,\"on\":%d,\"f\":%d,\"c\":%d,\"jt\":%u,\"la\":%u}" , m->Rank , m->Level , m->JobCode , lpOn ? 1 : 0 , IsFounder( c , m ) ? 1 : 0 ,
				m->Contrib , (unsigned)m->dwJoinTime , (unsigned)m->dwLast );
		}
	}
	Put( r , "]}" );
}

static void ClanUiSend( rsPLAYINFO *lpPlayInfo , int ReqID , const char *szMsg , int Open , int List = 0 )
{
	static char UiBuff[65536];
	CLAN_REPLY Reply;
	Reply.Buff = UiBuff;
	Reply.Len = 0;
	Reply.Max = sizeof(UiBuff);
	UiBuff[0] = 0;
	ClanUiBuild( lpPlayInfo , &Reply , szMsg , Open , List );
	ClanSendReply( lpPlayInfo , ReqID , UiBuff , Reply.Len , smTRANSCODE_CLAN_UIREPLY );
}

// a CLAN_ARGS for calling a Page_* function the way the clan menu would
static void ClanUiArgs( CLAN_ARGS *a , const char *szCha , const char *szClan , const char *szKey3 , const char *szVal3 )
{
	a->Count = 0;
	lstrcpy( a->szKey[a->Count] , "chname" ); lstrcpyn( a->szVal[a->Count] , szCha , 64 ); a->Count++;
	lstrcpy( a->szKey[a->Count] , "clName" ); lstrcpyn( a->szVal[a->Count] , szClan , 64 ); a->Count++;
	if ( szKey3 ) { lstrcpyn( a->szKey[a->Count] , szKey3 , 16 ); lstrcpyn( a->szVal[a->Count] , szVal3 , 64 ); a->Count++; }
}

int rsClanWeb_UiRequest( rsPLAYINFO *lpPlayInfo , TRANS_CLAN_WEB *lpPacket )
{
	char szCmd[512], szVerb[16], szArg1[440], szArg2[256], szArg3[256], szName[64], szMsg[256];
	int List = 0;
	char szTmp[2048];
	CLAN_REPLY Tmp;
	CLAN_ARGS Args;
	CLAN_DATA *c;
	CLAN_MEMBER *me;
	static const char *szRankName[3] = { "membro" , "vice-l\355der" , "l\355der" };

	if ( !rsServerConfig.ClanInGame || !lpPlayInfo || !lpPlayInfo->lpsmSock || !lpPlayInfo->smCharInfo.szName[0] ) return FALSE;
	ClanLoad();

	int len = lpPacket->Len;
	if ( len<0 ) len = 0;
	if ( len>(int)sizeof(szCmd)-1 ) len = sizeof(szCmd)-1;
	if ( len>lpPacket->size-24 ) len = lpPacket->size-24;
	if ( len<0 ) len = 0;
	memcpy( szCmd , lpPacket->Data , len );
	szCmd[len] = 0;
	szVerb[0] = szArg1[0] = szArg2[0] = szArg3[0] = szName[0] = szMsg[0] = 0;
	sscanf( szCmd , "%15s %439s %255s %255s" , szVerb , szArg1 , szArg2 , szArg3 );
	HexToStr( szArg1 , szName , sizeof(szName) );

	Tmp.Buff = szTmp; Tmp.Len = 0; Tmp.Max = sizeof(szTmp); szTmp[0] = 0;

	EnterCriticalSection( &csClans );
	me = FindMember( lpPlayInfo->smCharInfo.szName , &c );

	if ( lstrcmpi( szVerb , "list" )==0 || !szVerb[0] ) {
		// just the clan as it is
	}
	else if ( ClanUiVerb( lpPlayInfo , c , me , szVerb , szArg1 , szArg2 , szArg3 , szMsg , &List ) ) {
		// done there
	}
	else if ( !me ) {
		lstrcpy( szMsg , "Voc\352 n\343o est\341 em um cl\343." );
	}
	else if ( lstrcmpi( szVerb , "rank" )==0 && szName[0] ) {
		int Rank = atoi( szArg2 );
		if ( Rank<CLAN_RANK_MEMBER || Rank>CLAN_RANK_OWNER ) Rank = CLAN_RANK_MEMBER;
		if ( ClanSetRank( lpPlayInfo , szName , Rank , szMsg )==1 && !szMsg[0] )
			wsprintf( szMsg , "%s agora \351 %s." , szName , szRankName[Rank] );
	}
	else if ( lstrcmpi( szVerb , "kick" )==0 && szName[0] ) {
		ClanUiArgs( &Args , lpPlayInfo->smCharInfo.szName , c->szName , "clwon1" , szName );
		Page_clanWonRelease( lpPlayInfo , &Args , &Tmp );
		if ( strncmp( szTmp , "Code=1" , 6 )==0 ) wsprintf( szMsg , "%s foi removido do cl\343." , szName );
		else wsprintf( szMsg , "%s n\343o foi removido: s\363 o fundador remove l\355deres, e s\363 l\355deres removem vice-l\355deres." , szName );
	}
	else if ( lstrcmpi( szVerb , "leave" )==0 ) {
		char szClan[32];
		lstrcpy( szClan , c->szName );
		ClanUiArgs( &Args , lpPlayInfo->smCharInfo.szName , szClan , NULL , NULL );
		Page_clanWonSelfLeave( lpPlayInfo , &Args , &Tmp );
		if ( strncmp( szTmp , "Code=1" , 6 )==0 ) wsprintf( szMsg , "Voc\352 saiu do cl\343 [%s]." , szClan );
		else if ( strncmp( szTmp , "Code=4" , 6 )==0 ) lstrcpy( szMsg , "O fundador n\343o pode sair do cl\343, s\363 desfazer." );
		else lstrcpy( szMsg , "N\343o foi poss\355vel sair do cl\343." );
	}
	else if ( lstrcmpi( szVerb , "disband" )==0 ) {
		char szClan[32];
		int Founder = IsFounder( c , me );
		lstrcpy( szClan , c->szName );
		ClanUiArgs( &Args , lpPlayInfo->smCharInfo.szName , szClan , NULL , NULL );
		Page_clanRemove( lpPlayInfo , &Args , &Tmp );
		if ( strncmp( szTmp , "Code=1" , 6 )==0 )
			wsprintf( szMsg , Founder ? "O cl\343 [%s] foi desfeito." : "Voc\352 saiu do cl\343 [%s] (s\363 o fundador pode desfazer)." , szClan );
		else lstrcpy( szMsg , "S\363 os l\355deres do cl\343 podem fazer isso." );
	}

	ClanLogRequest( lpPlayInfo , "clanwindow" , szCmd , szMsg , lstrlen( szMsg ) , FALSE );
	ClanUiSend( lpPlayInfo , lpPacket->ReqID , szMsg , 0 , List );
	LeaveCriticalSection( &csClans );
	return TRUE;
}

// Chat: /clan (opens the clan window), /clan owner|vice|member <name>, /clan list, /clan help
int rsClanWeb_Command( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	char szCmd[64], szName[64], szMsg[256];
	CLAN_DATA *c;
	CLAN_MEMBER *m;

	if ( _strnicmp( szChatCommand , "/clan" , 5 )!=0 || ( szChatCommand[5]!=' ' && szChatCommand[5]!=0 ) ) return FALSE;
	if ( !rsServerConfig.ClanInGame ) return FALSE;
	ClanLoad();

	szCmd[0] = 0; szName[0] = 0;
	sscanf( szChatCommand+5 , "%63s %63s" , szCmd , szName );

	EnterCriticalSection( &csClans );

	if ( lstrcmpi( szCmd , "owner" )==0 || lstrcmpi( szCmd , "vice" )==0 || lstrcmpi( szCmd , "member" )==0 ) {
		if ( !szName[0] ) ClanWhisper( lpPlayInfo , "> Use: /clan owner Nome, /clan vice Nome ou /clan member Nome" );
		else {
			int Rank = lstrcmpi( szCmd , "owner" )==0 ? CLAN_RANK_OWNER : ( lstrcmpi( szCmd , "vice" )==0 ? CLAN_RANK_VICE : CLAN_RANK_MEMBER );
			ClanSetRank( lpPlayInfo , szName , Rank , szMsg );
			if ( szMsg[0] ) ClanWhisper( lpPlayInfo , szMsg );
		}
	}
	else if ( lstrcmpi( szCmd , "list" )==0 ) {
		m = FindMember( lpPlayInfo->smCharInfo.szName , &c );
		if ( !m ) ClanWhisper( lpPlayInfo , "> Voc\352 n\343o est\341 em um cl\343." );
		else {
			static const char *szRank[3] = { "Membros" , "Vice-l\355deres" , "L\355deres" };
			wsprintf( szMsg , "> Cl\343 [%s]: %d membros, fundador %s" , c->szName , (int)c->Members.size() , c->szFounder );
			ClanWhisper( lpPlayInfo , szMsg );
			for ( int Rank=CLAN_RANK_OWNER; Rank>=CLAN_RANK_VICE; Rank-- ) {
				wsprintf( szMsg , "> %s:" , szRank[Rank] );
				for ( size_t i=0; i<c->Members.size(); i++ ) {
					if ( c->Members[i].Rank!=Rank ) continue;
					if ( lstrlen( szMsg )+lstrlen( c->Members[i].szName )>180 ) { ClanWhisper( lpPlayInfo , szMsg ); lstrcpy( szMsg , ">  " ); }
					lstrcat( szMsg , " " );
					lstrcat( szMsg , c->Members[i].szName );
				}
				ClanWhisper( lpPlayInfo , szMsg );
			}
		}
	}
	else if ( !szCmd[0] ) {
		// "/clan" on its own: open the clan window on the page (web\clan.js)
		ClanUiSend( lpPlayInfo , 0 , "" , TRUE );
	}
	else {
		wsprintf( szMsg , "> L\355deres: /clan owner Nome (at\351 %d l\355deres), /clan vice Nome (at\351 %d vice-l\355deres), /clan member Nome." ,
			rsServerConfig.ClanMaxOwners , rsServerConfig.ClanMaxVices );
		ClanWhisper( lpPlayInfo , szMsg );
		ClanWhisper( lpPlayInfo , "> Todos: /clan ou Alt+C abre a janela do cl\343. /clan list mostra os membros no chat." );
	}

	LeaveCriticalSection( &csClans );
	return TRUE;
}

//---------------------------- for SOD (SrcServer\SodScore.cpp) ----------------------------
// Clans are named by their ClanID (1 - 999999). 0 = no clan.

// Deleting a character in a clan is refused here: the client no longer waits for the clan
// server on the character screen (that wait froze the page), so the server keeps the rule.
int rsClan_BlockDelete( rsPLAYINFO *lpPlayInfo , const char *szChaName )
{
	if ( !rsClan_OfChar( szChaName , NULL ) ) return FALSE;
	ClanWhisper( lpPlayInfo , "Esse personagem est\341 em um cl\343 e n\343o foi apagado. Saia do cl\343 (/clan) e apague de novo." );
	return TRUE;
}

int rsClan_OfChar( const char *szChaName , int *lpRank )
{
	CLAN_DATA *c;
	CLAN_MEMBER *m;
	int id = 0;
	ClanLoad();
	EnterCriticalSection( &csClans );
	m = FindMember( szChaName , &c );
	if ( m ) { id = c->ClanID; if ( lpRank ) *lpRank = m->Rank; }
	else if ( lpRank ) *lpRank = -1;
	LeaveCriticalSection( &csClans );
	return id;
}

int rsClan_Info( int ClanID , char *szName , char *szNote , char *szFounder , DWORD *lpMarkNum , int *lpMoney , DWORD *lpRegiTime )
{
	ClanLoad();
	EnterCriticalSection( &csClans );
	CLAN_DATA *c = ClanID>0 ? FindClanByNum( (DWORD)ClanID ) : NULL;
	if ( c ) {
		if ( szName ) lstrcpyn( szName , c->szName , 32 );
		if ( szNote ) lstrcpyn( szNote , c->szNote , 128 );
		if ( szFounder ) lstrcpyn( szFounder , c->szFounder , 32 );
		if ( lpMarkNum ) *lpMarkNum = ClanMarkNum( c );
		if ( lpMoney ) *lpMoney = c->ClanMoney;
		if ( lpRegiTime ) *lpRegiTime = c->dwRegiTime;
	}
	LeaveCriticalSection( &csClans );
	return c ? TRUE : FALSE;
}

// how many characters of the clan were in the game since then (Chama.cpp)
int rsClan_Active( int ClanID , DWORD since )
{
	int n = 0;
	ClanLoad();
	EnterCriticalSection( &csClans );
	CLAN_DATA *c = ClanID>0 ? FindClanByNum( (DWORD)ClanID ) : NULL;
	if ( c ) for ( size_t i=0; i<c->Members.size(); i++ ) if ( c->Members[i].dwLast>=since ) n++;
	LeaveCriticalSection( &csClans );
	return n;
}

// adds (or with a negative Amount takes) clan money; returns the new balance, or -1 when there is
// no such clan or not enough money
int rsClan_AddMoney( int ClanID , int Amount )
{
	int ret = -1;
	ClanLoad();
	EnterCriticalSection( &csClans );
	CLAN_DATA *c = ClanID>0 ? FindClanByNum( (DWORD)ClanID ) : NULL;
	if ( c ) {
		__int64 n = (__int64)c->ClanMoney+Amount;
		if ( n>=0 ) {
			if ( n>2000000000 ) n = 2000000000;
			c->ClanMoney = (int)n;
			ret = c->ClanMoney;
			ClanSaveAll();
		}
	}
	LeaveCriticalSection( &csClans );
	return ret;
}

// the clan's all-time SOD points (clans.txt's Point)
int rsClan_AddPoint( int ClanID , int Points )
{
	int ret = -1;
	ClanLoad();
	EnterCriticalSection( &csClans );
	CLAN_DATA *c = ClanID>0 ? FindClanByNum( (DWORD)ClanID ) : NULL;
	if ( c ) {
		__int64 n = (__int64)c->Point+Points;
		if ( n<0 ) n = 0;
		if ( n>2000000000 ) n = 2000000000;
		c->Point = (int)n;
		ret = c->Point;
		ClanSaveAll();
	}
	LeaveCriticalSection( &csClans );
	return ret;
}

// online members read their clan again (their SOD crown changes)
void rsClan_Refresh( int ClanID )
{
	ClanLoad();
	EnterCriticalSection( &csClans );
	CLAN_DATA *c = ClanID>0 ? FindClanByNum( (DWORD)ClanID ) : NULL;
	if ( c ) ClanRefreshAll( c );
	LeaveCriticalSection( &csClans );
}

void rsClan_Tell( int ClanID , const char *szMsg )
{
	ClanLoad();
	EnterCriticalSection( &csClans );
	CLAN_DATA *c = ClanID>0 ? FindClanByNum( (DWORD)ClanID ) : NULL;
	if ( c ) ClanTellAll( c , szMsg );
	LeaveCriticalSection( &csClans );
}

//---------------------------- the clan window: gold for a new clan, hunting ----------------------------

// the gold for the clan this player is making is here (OnSever.cpp rsRecvGiveMoney, LParam CLAN_PAY_ID). TRUE: it was ours
int rsClan_IsPayID( int id ) { return id==CLAN_PAY_ID; }
void rsClan_Paid( rsPLAYINFO *lpPlayInfo , int Gold )
{
	char szTmp[256] , szMsg[128]; CLAN_REPLY Tmp; CLAN_ARGS Args; int Ok = FALSE;
	if ( !lpPlayInfo || !lpPlayInfo->lpsmSock ) return;
	if ( Gold<0 || Gold>lpPlayInfo->ServerMoney ) return;
	if ( Gold ) lpPlayInfo->SubServerMoney( Gold , WHERE_CLAN_MONEY );
	Tmp.Buff = szTmp; Tmp.Len = 0; Tmp.Max = sizeof(szTmp); szTmp[0] = 0; szMsg[0] = 0;
	EnterCriticalSection( &csClans );
	for ( size_t i=0; i<Making.size(); i++ ) {
		if ( Making[i].dwWho!=lpPlayInfo->dwObjectSerial ) continue;
		CLAN_MAKING k = Making[i];
		Making.erase( Making.begin()+i );
		if ( Gold!=rsServerConfig.ClanMakeMoney ) break;
		ClanUiArgs( &Args , lpPlayInfo->smCharInfo.szName , k.szName , "expl" , k.szNote );
		Page_clanInsert( lpPlayInfo , &Args , &Tmp );
		Ok = strncmp( szTmp , "Code=1" , 6 )==0;
		if ( Ok ) { wsprintf( szMsg , "O cl\343 [%s] foi criado!" , k.szName ); ClanRefreshPlayer( lpPlayInfo->smCharInfo.szName ); }
		break;
	}
	if ( !Ok ) { lstrcpy( szMsg , "O cl\343 n\343o foi criado e o gold voltou para voc\352." ); if ( Gold ) rsSendMoneyToUser( lpPlayInfo , Gold ); }
	ClanUiSend( lpPlayInfo , 0 , szMsg , 0 );
	LeaveCriticalSection( &csClans );
}

void Chama_Note( int clan , char kind , const char *a , const char *b );		// SrcServer\Chama.cpp: the book of the clan

// a monster fell to a clan member: points for the clan's level
void rsClan_OnKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	CLAN_DATA *c; CLAN_MEMBER *m; char szMsg[160];
	if ( !rsServerConfig.ClanInGame || !lpPlayInfo || !lpPlayInfo->dwClanCode ) return;
	int Boss = Jornada_IsBoss( lpChar );
	if ( !Boss && lpChar->smCharInfo.Level+20<lpPlayInfo->smCharInfo.Level ) return;		// far below him: nothing
	ClanLoad();
	EnterCriticalSection( &csClans );
	m = FindMember( lpPlayInfo->smCharInfo.szName , &c );
	if ( m && c->Exp<2000000000 && m->Contrib<2000000000 ) {
		int Old = ClanLevel( c->Exp ) , Add = Boss ? 50 : 1;
		c->Exp += Add;
		m->Contrib += Add;
		ClansDirty = TRUE;
		if ( ClanLevel( c->Exp )>Old ) {
			wsprintf( szMsg , "> O cl\343 [%s] chegou ao n\355vel %d!" , c->szName , ClanLevel( c->Exp ) );
			ClanTellAll( c , szMsg );
			ClanUpdateLine( c , FALSE );
			wsprintf( szMsg , "%d" , ClanLevel( c->Exp ) );
			Chama_Note( c->ClanID , 'L' , szMsg , "" );
		}
	}
	LeaveCriticalSection( &csClans );
}
