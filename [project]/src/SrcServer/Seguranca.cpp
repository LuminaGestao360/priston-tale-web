// Seguranca.cpp - checks on what arrives from the players' connections, before the game reads it.
//
// Every browser reaches the game port from 127.0.0.1 (ptwsbridge.cpp), and what it sends may have been
// written by hand. So here: the size of each packet, who may send each kind, the names that become file
// names, the wrong passwords, and the messages and items that must be exactly what this server sent.
//
//   LogDebug\Seguranca.log      what was refused (at most one line a second for each connection)
#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\playsub.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "..\\netplay.h"
#include "onserver.h"
#include "Seguranca.h"

#define SEG_MINUTE			(60*1000)
#define SEG_PAIR_MAX		10			// wrong passwords from one address for one account, in SEG_PAIR_TIME
#define SEG_PAIR_TIME		(5*SEG_MINUTE)
#define SEG_IP_MAX			60			// from one address, for any account
#define SEG_IP_TIME			(10*SEG_MINUTE)
#define SEG_ID_MAX			200			// for one account, from anywhere: then only addresses that already got in
#define SEG_ID_TIME			(60*SEG_MINUTE)
#define SEG_NEW_MAX			30			// new accounts from one address
#define SEG_NEW_TIME		(60*SEG_MINUTE)

#define SEG_SILENT			5000		// the game talks every 4 s: an older connection that is quiet for longer has dropped

extern DWORD dwPlayServTime;
extern rsSERVER_CONFIG rsServerConfig;

#ifdef _MSC_VER
extern "C" int __cdecl rand_s( unsigned int * );		// <stdlib.h> came in without _CRT_RAND_S (compat.h)
#endif

typedef unsigned long long SEG_HASH;

static SEG_HASH SegHash( const void *lpData , int size , SEG_HASH h = 1469598103934665603ULL )
{
	const unsigned char *p = (const unsigned char *)lpData;
	while ( size-->0 ) { h ^= *p++; h *= 1099511628211ULL; }
	return h;
}

static SEG_HASH SegHashText( char Kind , const char *a , const char *b )
{
	SEG_HASH h = SegHash( &Kind , 1 );
	for ( int k=0; k<2; k++ ) {
		for ( const char *p = k ? b : a; p && *p; p++ ) {
			char c = ( *p>='A' && *p<='Z' ) ? *p+( 'a'-'A' ) : *p;		// an account is not case sensitive
			h = SegHash( &c , 1 , h );
		}
		h = SegHash( "" , 1 , h );
	}
	return h ? h : 1;
}

// ---- the address of each player ----
// The bridge knows it (the front server writes it in X-Forwarded-For); the game only sees the port.

static char SegBridgeIp[65536][40];		// written by the bridge's thread before the connection sends anything

extern "C" void Seg_BridgeOpen( unsigned short port , const char *szIp )
{
	lstrcpyn( SegBridgeIp[port] , szIp , 40 );
}

extern "C" void Seg_BridgeClose( unsigned short port )
{
	SegBridgeIp[port][0] = 0;
}

static int SegLoopback( rsPLAYINFO *p )
{
	return p->lpsmSock && ( p->lpsmSock->acc_sin.sin_addr.S_un.S_addr&0xFF )==127;
}

static void SegFindIp( rsPLAYINFO *p )
{
	if ( p->Seg.szIP[0] || !p->lpsmSock ) return;
	if ( SegLoopback( p ) )
		lstrcpyn( p->Seg.szIP , SegBridgeIp[ntohs( p->lpsmSock->acc_sin.sin_port )] , sizeof(p->Seg.szIP) );
	else
		lstrcpyn( p->Seg.szIP , p->lpsmSock->szIPAddr , sizeof(p->Seg.szIP) );
	if ( !p->Seg.szIP[0] ) lstrcpy( p->Seg.szIP , "local" );
}

const char *Seg_Ip( rsPLAYINFO *p )
{
	SegFindIp( p );
	return p->Seg.szIP;
}

int Seg_IsLocal( rsPLAYINFO *p )
{
	return lstrcmp( Seg_Ip( p ) , "local" )==0;
}

void Seg_Connect( rsPLAYINFO *p )
{
	static const char *volatile szMark = "SEGURANCA-2";		// lets the update script check that this server.exe has it
	(void)szMark;
	ZeroMemory( &p->Seg , sizeof(p->Seg) );
}

void Seg_Log( rsPLAYINFO *p , const char *szWhat , int a , int b )
{
	p->Seg.LogSkip++;
	if ( p->Seg.dwLogTime && dwPlayServTime-p->Seg.dwLogTime<1000 ) return;
	p->Seg.dwLogTime = dwPlayServTime|1;

	FILE *fp = fopen( "LogDebug\\Seguranca.log" , "ab" );
	if ( !fp ) return;
	SYSTEMTIME t;
	GetLocalTime( &t );
	fprintf( fp , "%d/%d %02d:%02d:%02d ip %s id %s name %s : %s %08X %d (%d)\r\n" , t.wDay , t.wMonth , t.wHour , t.wMinute , t.wSecond ,
		Seg_Ip( p ) , p->szID , p->szName , szWhat , (unsigned)a , b , p->Seg.LogSkip );
	fclose( fp );
	p->Seg.LogSkip = 0;
}

// ---- names ----

int Seg_NameOk( const char *szName )
{
	static const char *szDevice[] = { "con" , "prn" , "aux" , "nul" , 0 };
	int len = lstrlen( szName );
	int cnt;

	if ( len<=0 || len>=32 ) return FALSE;
	for ( cnt=0; cnt<len; cnt++ )
		if ( (unsigned char)szName[cnt]<0x20 || strchr( "\\/:*?\"<>|" , szName[cnt] ) ) return FALSE;
	if ( szName[0]==' ' || szName[0]=='.' || szName[len-1]==' ' || szName[len-1]=='.' ) return FALSE;

	// device names of Windows, alone or before a dot
	int stem = (int)strcspn( szName , "." );
	for ( cnt=0; szDevice[cnt]; cnt++ )
		if ( stem==3 && _strnicmp( szName , szDevice[cnt] , 3 )==0 ) return FALSE;
	if ( stem==4 && ( _strnicmp( szName , "com" , 3 )==0 || _strnicmp( szName , "lpt" , 3 )==0 ) && szName[3]>='0' && szName[3]<='9' ) return FALSE;
	return TRUE;
}

// ---- messages the game brings back ----
// Written for several servers: one hands a message to the game, and the game delivers it to the other.
// With one server they come back here. Only what this server handed over is accepted, and once.

void Seg_Relay( smWINSOCK *lpsmSock , void *szData )
{
	rsPLAYINFO *p = lpsmSock ? (rsPLAYINFO *)lpsmSock->ExtData1 : 0;
	int size = ((smTRANS_COMMAND *)szData)->size;
	if ( !p || size<8 || size>4096 ) return;
	p->Seg.Relay[ p->Seg.RelayCount++ % SEG_RELAY_MAX ] = SegHash( szData , size );
}

static int SegRelayTake( rsPLAYINFO *p , const char *Buff )
{
	SEG_HASH h = SegHash( Buff , ((int *)Buff)[0] );
	for ( int cnt=0; cnt<SEG_RELAY_MAX; cnt++ )
		if ( p->Seg.Relay[cnt]==h ) { p->Seg.Relay[cnt] = 0; return TRUE; }
	return FALSE;
}

static int SegIsRelay( DWORD dwCode )
{
	switch ( dwCode ) {
	case smTRANSCODE_SOD_RESULT:
	case smTRANSCODE_PREMIUMITEM_INIT:
	case smTRANSCODE_BLESSCASTLE_TAX:
	case smTRANSCODE_OPENMONSTER:
	case smTRANSCODE_BAD_PLAYER:
	case smTRANSCODE_FUNCERROR:
	case smTRANSCODE_AGING_DATA:
	case smTRANSCODE_PRIMEITEM_DATA:
	case smTRANSCODE_PRIMEITEM_DATA2:
	case smTRANSCODE_PRIMEITEM_DATA3:
	case smTRANSCODE_FORCEORB_DATA:
	case smTRANSCODE_BOOSTER_DATA:
	case smTRANSCODE_SKILLDELAY_DATA:
	case smTRANSCODE_PCBANG_PET:
	case smTRANSCODE_PHENIX_PET:
	case smTRANSCODE_HELP_PET:
	case smTRANSCODE_UPDATE_SERVER_PARAM:
	case smTRANSCODE_USER_ID:
	case smTRANSCODE_CHECK_EXPDATA:
	case smTRANSCODE_REC_ADMIN_COMMAND:
	case smTRANSCODE_CHECK_ADMINMODE:
		return TRUE;
	}
	return FALSE;
}

// ---- items the game brings back ----

static SEG_HASH SegItemHash( DWORD dwCode , DWORD dwHead , DWORD dwChkSum , const DWORD *dwSeCode )
{
	DWORD d[7] = { dwCode , dwHead , dwChkSum , dwSeCode[0] , dwSeCode[1] , dwSeCode[2] , dwSeCode[3] };
	return SegHash( d , sizeof(d) );
}

void Seg_ItemIssued( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwChkSum , const DWORD *dwSeCode )
{
	p->Seg.Item[ p->Seg.ItemCount++ % SEG_ITEM_MAX ] = SegItemHash( dwCode , dwHead , dwChkSum , dwSeCode );
}

int Seg_ItemTake( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwChkSum , const DWORD *dwSeCode )
{
	SEG_HASH h = SegItemHash( dwCode , dwHead , dwChkSum , dwSeCode );
	for ( int cnt=0; cnt<SEG_ITEM_MAX; cnt++ )
		if ( p->Seg.Item[cnt]==h ) { p->Seg.Item[cnt] = 0; return TRUE; }
	Seg_Log( p , "item not given by this server" , (int)dwCode , 0 );
	return FALSE;
}

// ---- passwords ----

#define SEG_TRY_MAX			8192		// power of 2
#define SEG_GOOD_MAX		8192

struct sSEG_TRY {
	SEG_HASH	Key;
	DWORD		dwStart;
	DWORD		dwLength;
	int			Count;
};

static sSEG_TRY SegTry[SEG_TRY_MAX];
static SEG_HASH SegGood[SEG_GOOD_MAX];			// address + account that already got in

static sSEG_TRY *SegTryFind( SEG_HASH Key , int Add )
{
	sSEG_TRY *lpOld = 0;
	for ( int cnt=0; cnt<16; cnt++ ) {
		sSEG_TRY *t = &SegTry[ ( Key+cnt )&( SEG_TRY_MAX-1 ) ];
		if ( t->Key && dwPlayServTime-t->dwStart>=t->dwLength ) t->Key = 0;
		if ( t->Key==Key ) return t;
		if ( !t->Key ) { if ( !lpOld || lpOld->Key ) lpOld = t; }
		else if ( !lpOld || ( lpOld->Key && t->Count<lpOld->Count ) ) lpOld = t;
	}
	if ( !Add ) return 0;
	ZeroMemory( lpOld , sizeof(sSEG_TRY) );
	lpOld->Key = Key;
	lpOld->dwStart = dwPlayServTime;
	return lpOld;
}

static int SegTryCount( SEG_HASH Key )
{
	sSEG_TRY *t = SegTryFind( Key , FALSE );
	return t ? t->Count : 0;
}

static void SegTryAdd( SEG_HASH Key , DWORD dwLength )
{
	sSEG_TRY *t = SegTryFind( Key , TRUE );
	t->dwLength = dwLength;
	t->Count++;
}

int Seg_LoginStart( rsPLAYINFO *p )
{
	if ( p->Seg.Logged && p->szName[0] ) { Seg_Log( p , "login with a character in the game" , 0 , 0 ); return FALSE; }
	p->Seg.Logged = FALSE;
	p->AdminMode = 0;
	return TRUE;
}

int Seg_LoginAllowed( rsPLAYINFO *p , const char *szID )
{
	if ( Seg_IsLocal( p ) ) return TRUE;
	const char *ip = Seg_Ip( p );
	SEG_HASH Pair = SegHashText( 'P' , ip , szID );
	int Why = 0;

	if ( SegTryCount( Pair )>=SEG_PAIR_MAX ) Why = 1;
	else if ( SegTryCount( SegHashText( 'I' , ip , 0 ) )>=SEG_IP_MAX ) Why = 2;
	else if ( SegTryCount( SegHashText( 'A' , 0 , szID ) )>=SEG_ID_MAX && SegGood[ Pair&( SEG_GOOD_MAX-1 ) ]!=Pair ) Why = 3;
	if ( !Why ) return TRUE;
	Seg_Log( p , "too many wrong passwords" , 0 , Why );
	return FALSE;
}

int Seg_LoginNew( rsPLAYINFO *p , const char *szID )
{
	if ( !Seg_NameOk( szID ) ) return FALSE;
	if ( Seg_IsLocal( p ) ) return TRUE;
	SEG_HASH Key = SegHashText( 'N' , Seg_Ip( p ) , 0 );
	if ( SegTryCount( Key )>=SEG_NEW_MAX ) { Seg_Log( p , "too many new accounts" , 0 , 0 ); return FALSE; }
	SegTryAdd( Key , SEG_NEW_TIME );
	return TRUE;
}

// The proof that a connection that comes back is the same player's (Seg_MayContinue).
static void SegNewKey( rsPLAYINFO *p )
{
	for ( int cnt=0; cnt<2; cnt++ ) {
		unsigned int k = 0;
#ifdef _MSC_VER
		rand_s( &k );
#else
		k = ( rand()<<16 )^rand();
#endif
		p->Seg.dwKey[cnt] = k ? k : 1;
	}
	p->Seg.KeyKnown = FALSE;

	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t);
	t.code = smTRANSCODE_SESSION_KEY;
	t.WParam = p->Seg.dwKey[0];
	t.LParam = p->Seg.dwKey[1];
	if ( p->lpsmSock ) p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
}

void Seg_LoginResult( rsPLAYINFO *p , const char *szID , int Ok )
{
	p->Seg.Logged = Ok;
	if ( Ok ) SegNewKey( p );
	if ( Seg_IsLocal( p ) ) return;
	const char *ip = Seg_Ip( p );
	SEG_HASH Pair = SegHashText( 'P' , ip , szID );
	if ( Ok ) {
		SegGood[ Pair&( SEG_GOOD_MAX-1 ) ] = Pair;
		sSEG_TRY *t = SegTryFind( Pair , FALSE );
		if ( t ) t->Key = 0;
		return;
	}
	SegTryAdd( Pair , SEG_PAIR_TIME );
	SegTryAdd( SegHashText( 'I' , ip , 0 ) , SEG_IP_TIME );
	SegTryAdd( SegHashText( 'A' , 0 , szID ) , SEG_ID_TIME );
	Seg_Log( p , "wrong password" , 0 , SegTryCount( Pair ) );
}

// ---- a dropped connection coming back ----
// A refusal takes the player back to the login screen, so an honest game is never refused: it shows the key it
// got at the login. A game from before the key has none: its address must be the same, or the older connection quiet.

int Seg_MayContinue( rsPLAYINFO *pNew , rsPLAYINFO *pOld , DWORD dwNow , DWORD dwKey1 , DWORD dwKey2 )
{
	int Silent = (int)( dwNow-pOld->dwLastRecvTime );
	if ( pOld->Seg.Logged ) {
		if ( pOld->Seg.dwKey[0] && dwKey1==pOld->Seg.dwKey[0] && dwKey2==pOld->Seg.dwKey[1] ) return TRUE;
		if ( !pOld->Seg.KeyKnown && ( Silent>=SEG_SILENT || lstrcmp( Seg_Ip( pNew ) , Seg_Ip( pOld ) )==0 ) ) return TRUE;
	}
	Seg_Log( pNew , pOld->Seg.KeyKnown ? "came back without the key" : "the older connection is still in use" , (int)pOld->dwObjectSerial , Silent );
	return FALSE;
}

void Seg_Continued( rsPLAYINFO *pNew , const sSEG_INFO *lpOwn )
{
	if ( lstrcmp( pNew->Seg.szIP , lpOwn->szIP )!=0 ) pNew->AdminMode = 0;
	lstrcpy( pNew->Seg.szIP , lpOwn->szIP );
}

// ---- every packet ----

static int SegBeforeLogin( DWORD dwCode )
{
	switch ( dwCode ) {
	case smTRANSCODE_ID_GETUSERINFO:
	case smTRANSCODE_PROCESSINFO:
	case smTRANSCODE_CONT_OBJSERIAL:
	case smTRANSCODE_CHECK_NETSTATE:
	case smTRANSCODE_CHECK_NETSTATE2:
	case smTRANSCODE_CHECK_NETSTATE3:
	case smTRANSCODE_CHECK_NETSTATE4:
	case smTRANSCODE_CHECK_NETSTATE5:
	case smTRANSCODE_CHECKIP:
		return TRUE;
	}
	return FALSE;
}

// ---- level and damage ----
int Aura_IsGm( rsPLAYINFO *p );		// Aura.cpp

// The highest level this character can have by now: what it came with plus the EXP this server gave.
static int SegLevelMax( rsPLAYINFO *p )
{
	int level = GetLevelFromExp( p->spExp_Start+p->spEXP_Sent );
	if ( level<p->spLevel_Start ) level = p->spLevel_Start;
	return level<CHAR_LEVEL_MAX ? level+1 : CHAR_LEVEL_MAX;		// one more: the last kill may still be on its way
}

static int SegLevel( rsPLAYINFO *p , int level )
{
	if ( level>=0 && ( level<=SegLevelMax( p ) || p->AdminMode || Aura_IsGm( p ) ) ) return level;
	Seg_Log( p , "level above the EXP given" , SegLevelMax( p ) , level );
	return level<0 ? 1 : SegLevelMax( p );
}

// The game says how hard its character hits and the server only holds each blow to that. This holds what it says
// to about twice what the best weapon of the level gives with everything else counted in.
void Seg_LimitDamage( rsPLAYINFO *p )
{
	int cap = 150+SegLevelMax( p )*30 , said = p->sLimitDamage[1];
	if ( p->AdminMode || Aura_IsGm( p ) ) return;
	if ( p->sLimitDamage[0]<0 || p->sLimitDamage[0]>cap ) p->sLimitDamage[0] = (short)cap;
	if ( p->sLimitDamage[1]<0 || p->sLimitDamage[1]>cap ) p->sLimitDamage[1] = (short)cap;
	if ( said<0 || said>cap ) Seg_Log( p , "damage above the level" , cap , said );
}

int Seg_Packet( rsPLAYINFO *p , char *Buff , int BuffSize , int RecvLen )
{
	int size = ((int *)Buff)[0];
	DWORD dwCode = ((DWORD *)Buff)[1];

	if ( size<8 || size>RecvLen || size>BuffSize ) {
		Seg_Log( p , "wrong size" , (int)dwCode , size );
		return FALSE;
	}
	ZeroMemory( Buff+size , BuffSize-size );		// a short packet is read as zeros, and every text ends

#ifndef __EMSCRIPTEN__
	if ( p->AdminMode && !Seg_IsLocal( p ) ) {		// *GM_ACCOUNT: nobody else, however it was turned on
		int cnt;
		for ( cnt=0; cnt<rsServerConfig.GmAccountCount; cnt++ )
			if ( lstrcmpi( p->szID , rsServerConfig.szGmAccount[cnt] )==0 ) break;
		if ( cnt>=rsServerConfig.GmAccountCount ) {
			Seg_Log( p , "GM without *GM_ACCOUNT" , 0 , p->AdminMode );
			p->AdminMode = 0;
			p->HideMode = 0;
		}
	}
#endif

	if ( !p->Seg.Logged && !SegBeforeLogin( dwCode ) ) {
		Seg_Log( p , "before the login" , (int)dwCode , size );
		return FALSE;
	}
	if ( SegIsRelay( dwCode ) && !SegRelayTake( p , Buff ) ) {
		Seg_Log( p , "not a message of this server" , (int)dwCode , size );
		return FALSE;
	}

	smTRANS_CHAR_COMMAND	*c1 = (smTRANS_CHAR_COMMAND *)Buff;
	smTRANS_CHAR_COMMAND2	*c2 = (smTRANS_CHAR_COMMAND2 *)Buff;

	switch ( dwCode ) {
	case smTRANSCODE_SESSION_KEY:				// the game has the key: from now on nobody comes back without it
		if ( ((smTRANS_COMMAND *)Buff)->WParam==(int)p->Seg.dwKey[0] && ((smTRANS_COMMAND *)Buff)->LParam==(int)p->Seg.dwKey[1] )
			p->Seg.KeyKnown = TRUE;
		return FALSE;

	case smTRANSCODE_SYSTEM:					// between servers: there is only one here
	case smTRANSCODE_SET_OBJSERIAL:
	case smTRANSCODE_OPENLIVE:
		Seg_Log( p , "only for servers" , (int)dwCode , size );
		return FALSE;

	case smTRANSCODE_ID_GETUSERINFO:
		c2->szId[31] = c2->szName[31] = 0;
		if ( c2->szId[0] && !Seg_NameOk( c2->szId ) ) { Seg_Log( p , "bad account name" , 0 , 0 ); return FALSE; }
		break;

	case smTRANSCODE_INSRECORDDATA:
	case smTRANSCODE_DELRECORDDATA:
	case smTRANSCODE_ISRECORDDATA:
		c2->szId[31] = c2->szName[31] = 0;
		if ( c2->size>(int)sizeof(smTRANS_CHAR_COMMAND2) ) c2->size = sizeof(smTRANS_CHAR_COMMAND2);
		if ( !Seg_NameOk( c2->szName ) || ( dwCode==smTRANSCODE_INSRECORDDATA && strchr( c2->szName , '%' ) ) ) {
			Seg_Log( p , "bad character name" , (int)dwCode , 0 );
			if ( dwCode!=smTRANSCODE_INSRECORDDATA ) return FALSE;
			c2->WParam = FALSE;					// "could not create"
			if ( p->lpsmSock ) p->lpsmSock->Send2( Buff , c2->size , TRUE );
			return FALSE;
		}
		break;

	case smTRANSCODE_GETRECORDDATA:
	case smTRANSCODE_CHECKIP:
		c1->szName[31] = 0;
		if ( dwCode==smTRANSCODE_GETRECORDDATA && !p->AdminMode && !Seg_NameOk( c1->szName ) ) {
			Seg_Log( p , "bad character name" , (int)dwCode , 0 );
			return FALSE;
		}
		break;

	case smTRANSCODE_CHATMESSAGE:
	case smTRANSCODE_PARTY_CHATMSG:
		if ( size>8+255 ) { Buff[8+255] = 0; ZeroMemory( Buff+8+255 , size-( 8+255 ) ); c1->size = 8+256; }
		break;

	case smTRANSCODE_MODULE_WARNIG:
		if ( ((TRANS_CHATMESSAGE *)Buff)->dwIP>255 ) return FALSE;
		((TRANS_CHATMESSAGE *)Buff)->szMessage[255] = 0;
		break;

	case smTRANSCODE_TRANSPLAYDATA:
		{
			smTRANS_PLAYDATA *t = (smTRANS_PLAYDATA *)Buff;
			if ( size<(int)sizeof(smTRANS_PLAYDATA) || size>TRANS_BUFF_SIZE || t->PlayBuffCnt<0 ||
				(int)sizeof(smTRANS_PLAYDATA)+t->PlayBuffCnt*(int)sizeof(smTRANS_PLAYBUFF)>size ) {
				Seg_Log( p , "wrong play data" , t->PlayBuffCnt , size );
				return FALSE;
			}
		}
		break;

	case smTRANSCODE_UPDATE_CINFO:
		if ( size<(int)sizeof(smTRANS_COMMAND) ) return FALSE;
		((smTRANS_COMMAND *)Buff)->LParam = SegLevel( p , (int)((smTRANS_COMMAND *)Buff)->LParam );
		break;

	case smTRANSCODE_SAVETHROWITEMS:
		if ( (unsigned)((TRANS_THROW_ITEMS *)Buff)->ThrowItemCount>THROW_ITEMS_MAX ) return FALSE;
		break;

	case smTRANSCODE_PLAYERINFO:
	case smTRANSCODE_PLAYERINFO2:
		{
			// the name is the one of the character that was opened, never another player's
			smCHAR_INFO *lpInfo = &((smTRNAS_PLAYERINFO *)Buff)->smCharInfo;
			if ( !p->szName[0] || size<(int)sizeof(smTRNAS_PLAYERINFO) ) {
				Seg_Log( p , "character not opened" , (int)dwCode , size );
				return FALSE;
			}
			if ( lstrcmp( lpInfo->szName , p->szName )!=0 ) {
				Seg_Log( p , "another character's name" , (int)dwCode , 0 );
				lstrcpyn( lpInfo->szName , p->szName , sizeof(lpInfo->szName) );
			}
			lpInfo->Level = SegLevel( p , (int)lpInfo->Level );
			lpInfo->szModelName[sizeof(lpInfo->szModelName)-1] = 0;
			lpInfo->szModelName2[sizeof(lpInfo->szModelName2)-1] = 0;
		}
		break;
	}
	return TRUE;
}
