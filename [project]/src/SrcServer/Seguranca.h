// Seguranca.h - checks on what arrives from the players' connections. See Seguranca.cpp.
#ifndef _SEGURANCA_HEADER
#define _SEGURANCA_HEADER

int  Seg_Packet( rsPLAYINFO *p , char *Buff , int BuffSize , int RecvLen );	// FALSE: the packet is not read
void Seg_Connect( rsPLAYINFO *p );				// a new connection
int  Seg_IsLocal( rsPLAYINFO *p );				// this computer itself, not a player who came through the site
const char *Seg_Ip( rsPLAYINFO *p );				// the player's address
void Seg_Log( rsPLAYINFO *p , const char *szWhat , int a , int b );
int  Seg_NameOk( const char *szName );				// may be part of a file name

void Seg_Relay( smWINSOCK *lpsmSock , void *szData );		// a message that the game is asked to bring back

void Seg_ItemIssued( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwChkSum , const DWORD *dwSeCode );
int  Seg_ItemTake( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwChkSum , const DWORD *dwSeCode );

void Seg_LimitDamage( rsPLAYINFO *p );			// after the game says how hard it hits

int  Seg_LoginStart( rsPLAYINFO *p );				// FALSE: this connection is in the game already
int  Seg_LoginAllowed( rsPLAYINFO *p , const char *szID );	// FALSE: too many wrong passwords
int  Seg_LoginNew( rsPLAYINFO *p , const char *szID );		// FALSE: too many new accounts
void Seg_LoginResult( rsPLAYINFO *p , const char *szID , int Ok );

int  Seg_MayContinue( rsPLAYINFO *pNew , rsPLAYINFO *pOld , DWORD dwNow , DWORD dwKey1 , DWORD dwKey2 );
void Seg_Continued( rsPLAYINFO *pNew , const sSEG_INFO *lpOwn );

extern "C" void Seg_BridgeOpen( unsigned short port , const char *szIp );	// ptwsbridge.cpp
extern "C" void Seg_BridgeClose( unsigned short port );

#endif
