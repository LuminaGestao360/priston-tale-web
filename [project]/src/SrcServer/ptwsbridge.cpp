// ptwsbridge.cpp - WebSocket listener built into server.exe (replaces the ASP.NET ws.ashx bridge).
//
// Browsers cannot open TCP connections, so the web client talks WebSocket. IIS (URL Rewrite + ARR)
// forwards wss://<site>/ws.ashx to ws://127.0.0.1:<game port + 10>/ws.ashx, which this file serves.
// Each WebSocket gets its own TCP connection to this server's game port on 127.0.0.1, and the bytes
// are passed both ways (binary messages carry the raw TCP stream), so the game code is unchanged and
// sees the connection exactly as it did through ws.ashx.
//
// The listener binds 127.0.0.1 only: it is never reachable from outside, IIS is the only way in.
// It runs on its own threads with blocking sockets, apart from the game's WSAAsyncSelect sockets.

#if defined(_WIN32) && !defined(__EMSCRIPTEN__)

#define FD_SETSIZE			1024		// one select() for every web player (2 sockets each)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>

#pragma comment(lib, "ws2_32.lib")

#define WSB_MAX_HEADER		8192
#define WSB_MAX_FRAME		(1024*1024)			// the game's packets have 8 KB at most
#define WSB_MAX_OUT			(4*1024*1024)		// how much may wait for a browser that does not read
#define WSB_IP_MAX			40					// connections from one address (a house, a cyber cafe, a phone company)
#define WSB_BUF				65536

static int s_GamePort;
static int s_WsPort;
static volatile LONG s_Clients;

static void WsbLog( const char *fmt, ... )
{
	char line[512];
	SYSTEMTIME t;
	GetLocalTime( &t );
	int n = _snprintf( line, sizeof(line) - 2, "%04d-%02d-%02d %02d:%02d:%02d ", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond );
	va_list a;
	va_start( a, fmt );
	_vsnprintf( line + n, sizeof(line) - 2 - n, fmt, a );
	va_end( a );
	line[sizeof(line) - 3] = 0;
	strcat( line, "\r\n" );
	FILE *f = fopen( "ws_bridge.log", "ab" );
	if ( f ) { fputs( line, f ); fclose( f ); }
}

// ---- SHA-1 + base64, for Sec-WebSocket-Accept ----

static unsigned Rol( unsigned v, int n ) { return ( v << n ) | ( v >> ( 32 - n ) ); }

static void Sha1( const unsigned char *data, size_t len, unsigned char out[20] )
{
	unsigned h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
	size_t total = ( ( len + 8 ) / 64 + 1 ) * 64;
	unsigned char *m = (unsigned char *)calloc( total, 1 );
	if ( !m ) { memset( out, 0, 20 ); return; }
	memcpy( m, data, len );
	m[len] = 0x80;
	unsigned long long bits = (unsigned long long)len * 8;
	for ( int i = 0; i < 8; i++ ) m[total - 1 - i] = (unsigned char)( bits >> ( 8 * i ) );
	for ( size_t off = 0; off < total; off += 64 ) {
		unsigned w[80];
		for ( int i = 0; i < 16; i++ )
			w[i] = ( m[off + 4*i] << 24 ) | ( m[off + 4*i + 1] << 16 ) | ( m[off + 4*i + 2] << 8 ) | m[off + 4*i + 3];
		for ( int i = 16; i < 80; i++ ) w[i] = Rol( w[i-3] ^ w[i-8] ^ w[i-14] ^ w[i-16], 1 );
		unsigned a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
		for ( int i = 0; i < 80; i++ ) {
			unsigned f, k;
			if ( i < 20 )      { f = ( b & c ) | ( ~b & d );            k = 0x5A827999; }
			else if ( i < 40 ) { f = b ^ c ^ d;                         k = 0x6ED9EBA1; }
			else if ( i < 60 ) { f = ( b & c ) | ( b & d ) | ( c & d ); k = 0x8F1BBCDC; }
			else               { f = b ^ c ^ d;                         k = 0xCA62C1D6; }
			unsigned t = Rol( a, 5 ) + f + e + k + w[i];
			e = d; d = c; c = Rol( b, 30 ); b = a; a = t;
		}
		h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
	}
	free( m );
	for ( int i = 0; i < 5; i++ ) {
		out[4*i] = (unsigned char)( h[i] >> 24 ); out[4*i + 1] = (unsigned char)( h[i] >> 16 );
		out[4*i + 2] = (unsigned char)( h[i] >> 8 ); out[4*i + 3] = (unsigned char)h[i];
	}
}

static void Base64( const unsigned char *in, int len, char *out )
{
	static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	int o = 0;
	for ( int i = 0; i < len; i += 3 ) {
		unsigned v = in[i] << 16;
		if ( i + 1 < len ) v |= in[i + 1] << 8;
		if ( i + 2 < len ) v |= in[i + 2];
		out[o++] = t[( v >> 18 ) & 63];
		out[o++] = t[( v >> 12 ) & 63];
		out[o++] = i + 1 < len ? t[( v >> 6 ) & 63] : '=';
		out[o++] = i + 2 < len ? t[v & 63] : '=';
	}
	out[o] = 0;
}

// ---- helpers ----

enum { WSB_WS = 0, WSB_TCP = 1 };		// the two sides of a connection

struct WsbConn;
static bool ConnSend( WsbConn *c, int side, const char *p, int n );

extern "C" void Seg_BridgeOpen( unsigned short port, const char *szIp );		// Seguranca.cpp
extern "C" void Seg_BridgeClose( unsigned short port );

// value of header `name` (lower case, with ':') in the request, trimmed; false if missing
static bool GetHeader( const char *req, const char *name, char *out, int outSize )
{
	size_t nl = strlen( name );
	const char *p = req;
	while ( ( p = strstr( p, "\n" ) ) != NULL ) {
		p++;
		if ( _strnicmp( p, name, nl ) == 0 ) {
			p += nl;
			while ( *p == ' ' || *p == '\t' ) p++;
			int i = 0;
			while ( *p && *p != '\r' && *p != '\n' && i < outSize - 1 ) out[i++] = *p++;
			while ( i > 0 && ( out[i-1] == ' ' || out[i-1] == '\t' ) ) i--;
			out[i] = 0;
			return true;
		}
	}
	return false;
}

static bool ContainsNoCase( const char *hay, const char *needle )
{
	size_t n = strlen( needle );
	for ( ; *hay; hay++ ) if ( _strnicmp( hay, needle, n ) == 0 ) return true;
	return false;
}

static bool SendFrame( WsbConn *s, int opcode, const char *data, int len )
{
	unsigned char h[10];
	int hl;
	h[0] = (unsigned char)( 0x80 | opcode );
	if ( len < 126 ) { h[1] = (unsigned char)len; hl = 2; }
	else if ( len < 65536 ) { h[1] = 126; h[2] = (unsigned char)( len >> 8 ); h[3] = (unsigned char)len; hl = 4; }
	else {
		h[1] = 127;
		for ( int i = 0; i < 8; i++ ) h[2 + i] = (unsigned char)( (unsigned long long)len >> ( 8 * ( 7 - i ) ) );
		hl = 10;
	}
	if ( len < 4096 ) {			// one send for small frames (most game packets)
		char tmp[4096 + 10];
		memcpy( tmp, h, hl );
		if ( len ) memcpy( tmp + hl, data, len );
		return ConnSend( s, WSB_WS, tmp, hl + len );
	}
	return ConnSend( s, WSB_WS, (const char *)h, hl ) && ConnSend( s, WSB_WS, data, len );
}

static void SendClose( WsbConn *s, int code )
{
	char b[2] = { (char)( code >> 8 ), (char)code };
	SendFrame( s, 0x8, b, 2 );
}

static void HttpError( WsbConn *s, const char *status, const char *text )
{
	char r[512];
	_snprintf( r, sizeof(r) - 1, "HTTP/1.1 %s\r\nContent-Type: text/plain\r\nContent-Length: %d\r\nConnection: close\r\n\r\n%s",
		status, (int)strlen( text ), text );
	r[sizeof(r) - 1] = 0;
	ConnSend( s, WSB_WS, r, (int)strlen( r ) );
}

// ---- every browser connection, on ONE thread ----
//
// Under Wine on the VPS the 32-bit server cannot make threads once the maps are loaded (each costs
// megabytes of the 4 GB address space), and a pool made at start-up leaves too little for the maps.
// So one thread serves every web player with select(): it is made at start-up (PtWsBridge_Prepare)
// and starts accepting once the game port listens (PtWsBridge_Start).

#define WSB_CONN_MAX	500			// web players at once (2 sockets each, under FD_SETSIZE)

struct WsbOut {			// what one socket has not taken yet
	char	*p;
	int		at, len, cap;
};

struct WsbConn {
	SOCKET	ws;			// the browser (through Caddy/IIS)
	WsbOut	out[2];		// WSB_WS, WSB_TCP
	char	ip[40];		// the player's address, from the front server; "" when there is none (a local test)
	u_short	port;		// of tcp, on this side: how the game finds the address (Seguranca.cpp)
	SOCKET	tcp;		// the game port, once the WebSocket is open
	char	*in;		// bytes from the browser not yet handled
	int		inLen, inCap;
	DWORD	tStart;		// for the 10 s handshake limit
};

static WsbConn s_Conn[WSB_CONN_MAX];
static int s_ConnCount;
static HANDLE s_hListenReady;
static SOCKET s_Listen = INVALID_SOCKET;
static BOOL s_Prepared;
static char s_TcpBuf[WSB_BUF];

static bool OutFlush( SOCKET s, WsbOut *o )
{
	while ( o->len > 0 ) {
		int r = send( s, o->p + o->at, o->len, 0 );
		if ( r <= 0 ) return r < 0 && WSAGetLastError() == WSAEWOULDBLOCK;
		o->at += r; o->len -= r;
	}
	o->at = 0;
	return true;
}

// Never waits: one browser that stops reading must not hold the others.
static bool ConnSend( WsbConn *c, int side, const char *p, int n )
{
	WsbOut *o = &c->out[side];
	SOCKET s = side == WSB_WS ? c->ws : c->tcp;
	if ( o->len == 0 ) {
		while ( n > 0 ) {
			int r = send( s, p, n, 0 );
			if ( r <= 0 ) {
				if ( r < 0 && WSAGetLastError() == WSAEWOULDBLOCK ) break;
				return false;
			}
			p += r; n -= r;
		}
		if ( n <= 0 ) return true;
	}
	if ( o->len + n > WSB_MAX_OUT ) return false;
	if ( o->at + o->len + n > o->cap ) {
		if ( o->at ) { memmove( o->p, o->p + o->at, o->len ); o->at = 0; }
		if ( o->len + n > o->cap ) {
			int cap = ( o->len + n ) * 2;
			char *big = (char *)realloc( o->p, cap );
			if ( !big ) return false;
			o->p = big; o->cap = cap;
		}
	}
	memcpy( o->p + o->at + o->len, p, n );
	o->len += n;
	return true;
}

static void NoWait( SOCKET s )
{
	u_long on = 1;
	ioctlsocket( s, FIONBIO, &on );
}

static void ConnClose( int i, const char *who )
{
	WsbConn *c = &s_Conn[i];
	if ( c->tcp != INVALID_SOCKET ) WsbLog( "player connection closed by %s after %u s", who, (unsigned)( GetTickCount() - c->tStart ) / 1000 );
	if ( c->tcp != INVALID_SOCKET ) { shutdown( c->tcp, SD_BOTH ); closesocket( c->tcp ); }
	OutFlush( c->ws, &c->out[WSB_WS] );
	shutdown( c->ws, SD_BOTH );
	closesocket( c->ws );
	if ( c->port ) Seg_BridgeClose( c->port );
	free( c->in );
	free( c->out[0].p );
	free( c->out[1].p );
	s_Conn[i] = s_Conn[--s_ConnCount];
	InterlockedDecrement( &s_Clients );
}

// the HTTP upgrade; returns false to drop the connection, true (open or still waiting) otherwise
static bool ConnHandshake( WsbConn *c )
{
	c->in[c->inLen] = 0;
	char *end = strstr( c->in, "\r\n\r\n" );
	if ( !end ) {
		if ( c->inLen >= WSB_MAX_HEADER ) { HttpError( c, "431 Request Header Fields Too Large", "Too large." ); return false; }
		return true;
	}
	int headerLen = (int)( end + 4 - c->in );
	char saved = c->in[headerLen];
	c->in[headerLen] = 0;
	char key[128], upgrade[64];
	if ( !GetHeader( c->in, "upgrade:", upgrade, sizeof(upgrade) ) || !ContainsNoCase( upgrade, "websocket" )
		|| !GetHeader( c->in, "sec-websocket-key:", key, sizeof(key) ) || !key[0] ) {
		HttpError( c, "400 Bad Request", "Priston Tale game server bridge: WebSocket connections only." );
		return false;
	}
	// The front server adds the address of who called it at the end; anything before that came from the browser.
	char fwd[512];
	if ( GetHeader( c->in, "x-forwarded-for:", fwd, sizeof(fwd) ) ) {
		char *last = strrchr( fwd, ',' );
		last = last ? last + 1 : fwd;
		while ( *last == ' ' ) last++;
		char *colon = strchr( last, ':' );
		if ( colon && strchr( last, '.' ) && !strchr( colon + 1, ':' ) ) *colon = 0;		// IIS writes ip:port
		else if ( colon ) {				// IPv6: a house has the first four groups
			int groups = 0;
			for ( char *p = last; *p; p++ ) if ( *p == ':' && ++groups == 4 ) { *p = 0; break; }
		}
		int i = 0;
		for ( ; last[i] && i < (int)sizeof(c->ip) - 1; i++ ) c->ip[i] = ( isalnum( (unsigned char)last[i] ) || last[i] == '.' || last[i] == ':' ) ? last[i] : '_';
		c->ip[i] = 0;
		if ( !c->ip[0] ) strcpy( c->ip, "?" );
		int same = 0;
		for ( i = 0; i < s_ConnCount; i++ ) if ( strcmp( s_Conn[i].ip, c->ip ) == 0 ) same++;
		if ( same > WSB_IP_MAX ) {
			WsbLog( "too many connections from %s", c->ip );
			HttpError( c, "429 Too Many Requests", "Too many connections." );
			return false;
		}
	}
	c->in[headerLen] = saved;
	c->inLen -= headerLen;
	memmove( c->in, c->in + headerLen, c->inLen );

	char cat[256];
	_snprintf( cat, sizeof(cat) - 1, "%s258EAFA5-E914-47DA-95CA-C5AB0DC85B11", key );
	cat[sizeof(cat) - 1] = 0;
	unsigned char dig[20];
	char acc[40];
	Sha1( (const unsigned char *)cat, strlen( cat ), dig );
	Base64( dig, 20, acc );
	char resp[256];
	_snprintf( resp, sizeof(resp) - 1,
		"HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: %s\r\n\r\n", acc );
	resp[sizeof(resp) - 1] = 0;
	if ( !ConnSend( c, WSB_WS, resp, (int)strlen( resp ) ) ) return false;

	// the game server, on this computer
	SOCKET tcp = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
	sockaddr_in sa;
	memset( &sa, 0, sizeof(sa) );
	sa.sin_family = AF_INET;
	sa.sin_port = htons( (u_short)s_GamePort );
	sa.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
	if ( tcp == INVALID_SOCKET || connect( tcp, (sockaddr *)&sa, sizeof(sa) ) != 0 ) {
		if ( tcp != INVALID_SOCKET ) closesocket( tcp );
		SendClose( c, 1011 );
		return false;
	}
	BOOL one = TRUE;
	setsockopt( tcp, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one) );
	NoWait( tcp );
	c->tcp = tcp;
	int saLen = sizeof(sa);
	if ( getsockname( tcp, (sockaddr *)&sa, &saLen ) == 0 ) {
		c->port = ntohs( sa.sin_port );
		Seg_BridgeOpen( c->port, c->ip );
	}
	return true;
}

// every complete frame received from the browser; false to drop the connection
static bool ConnFrames( WsbConn *c )
{
	for ( ;; ) {
		if ( c->inLen < 2 ) return true;
		unsigned char *p = (unsigned char *)c->in;
		int opcode = p[0] & 0x0F;
		bool masked = ( p[1] & 0x80 ) != 0;
		unsigned long long plen = p[1] & 0x7F;
		int hl = 2;
		if ( plen == 126 ) {
			if ( c->inLen < 4 ) return true;
			plen = ( p[2] << 8 ) | p[3]; hl = 4;
		} else if ( plen == 127 ) {
			if ( c->inLen < 10 ) return true;
			plen = 0;
			for ( int i = 0; i < 8; i++ ) plen = ( plen << 8 ) | p[2 + i];
			hl = 10;
		}
		if ( plen > WSB_MAX_FRAME ) { SendClose( c, 1009 ); return false; }
		int maskAt = hl;
		if ( masked ) hl += 4;
		unsigned long long need = hl + plen;
		if ( (unsigned long long)c->inLen < need ) {
			if ( need + 1 > (unsigned long long)c->inCap ) {		// a frame bigger than the buffer: grow it
				char *big = (char *)realloc( c->in, (size_t)need + 1 );
				if ( !big ) return false;
				c->in = big;
				c->inCap = (int)need + 1;
			}
			return true;
		}
		char *data = c->in + hl;
		int n = (int)plen;
		if ( masked ) {
			unsigned char *mk = p + maskAt;
			for ( int i = 0; i < n; i++ ) data[i] ^= mk[i & 3];
		}
		if ( opcode == 0x0 || opcode == 0x1 || opcode == 0x2 ) {
			if ( n && !ConnSend( c, WSB_TCP, data, n ) ) { SendClose( c, 1011 ); return false; }
		} else if ( opcode == 0x8 ) {
			SendClose( c, 1000 );
			return false;
		} else if ( opcode == 0x9 ) {
			if ( !SendFrame( c, 0xA, data, n ) ) return false;
		}
		c->inLen -= (int)need;
		memmove( c->in, c->in + need, c->inLen );
	}
}

static DWORD WINAPI BridgeThread( LPVOID param )
{
	WaitForSingleObject( s_hListenReady, INFINITE );
	SOCKET ls = s_Listen;
	for ( ;; ) {
		fd_set rd, wr;
		FD_ZERO( &rd );
		FD_ZERO( &wr );
		if ( s_ConnCount < WSB_CONN_MAX ) FD_SET( ls, &rd );
		for ( int i = 0; i < s_ConnCount; i++ ) {
			WsbConn *c = &s_Conn[i];
			if ( c->out[WSB_TCP].len < WSB_BUF ) FD_SET( c->ws, &rd );		// what the game has not taken yet waits in the browser
			if ( c->tcp != INVALID_SOCKET ) FD_SET( c->tcp, &rd );
			if ( c->out[WSB_WS].len ) FD_SET( c->ws, &wr );
			if ( c->out[WSB_TCP].len ) FD_SET( c->tcp, &wr );
		}
		timeval tv = { 1, 0 };
		int sel = select( 0, &rd, &wr, NULL, &tv );
		if ( sel < 0 ) { Sleep( 50 ); continue; }

		if ( sel > 0 && FD_ISSET( ls, &rd ) ) {
			SOCKET a = accept( ls, NULL, NULL );
			if ( a != INVALID_SOCKET ) {
				WsbConn *c = &s_Conn[s_ConnCount];
				c->in = (char *)malloc( WSB_BUF + WSB_MAX_HEADER );
				if ( !c->in ) closesocket( a );
				else {
					BOOL one = TRUE;
					setsockopt( a, IPPROTO_TCP, TCP_NODELAY, (const char *)&one, sizeof(one) );
					NoWait( a );
					memset( c->out, 0, sizeof(c->out) );
					c->ip[0] = 0;
					c->port = 0;
					c->ws = a;
					c->tcp = INVALID_SOCKET;
					c->inLen = 0;
					c->inCap = WSB_BUF + WSB_MAX_HEADER;
					c->tStart = GetTickCount();
					s_ConnCount++;
					InterlockedIncrement( &s_Clients );
				}
			}
		}

		for ( int i = s_ConnCount - 1; i >= 0; i-- ) {
			WsbConn *c = &s_Conn[i];
			bool keep = true;
			const char *who = "the browser or the network";
			if ( sel > 0 && FD_ISSET( c->ws, &wr ) ) keep = OutFlush( c->ws, &c->out[WSB_WS] );
			if ( keep && sel > 0 && c->tcp != INVALID_SOCKET && FD_ISSET( c->tcp, &wr ) ) keep = OutFlush( c->tcp, &c->out[WSB_TCP] );
			if ( keep && sel > 0 && c->tcp != INVALID_SOCKET && FD_ISSET( c->tcp, &rd ) ) {
				int r = recv( c->tcp, s_TcpBuf, WSB_BUF, 0 );
				if ( r < 0 && WSAGetLastError() == WSAEWOULDBLOCK ) { }
				else if ( r <= 0 ) { SendClose( c, 1000 ); keep = false; who = "the game server"; }
				else if ( !SendFrame( c, 0x2, s_TcpBuf, r ) ) keep = false;
			}
			if ( keep && sel > 0 && FD_ISSET( c->ws, &rd ) ) {
				int room = c->inCap - 1 - c->inLen;
				if ( room <= 0 ) keep = false;
				else {
					int r = recv( c->ws, c->in + c->inLen, room, 0 );
					if ( r < 0 && WSAGetLastError() == WSAEWOULDBLOCK ) { }
					else if ( r <= 0 ) keep = false;
					else {
						c->inLen += r;
						if ( c->tcp == INVALID_SOCKET ) keep = ConnHandshake( c );
						if ( keep && c->tcp != INVALID_SOCKET ) keep = ConnFrames( c );
					}
				}
			}
			if ( keep && c->tcp == INVALID_SOCKET && GetTickCount() - c->tStart > 10000 ) keep = false;	// no handshake in 10 s
			if ( !keep ) ConnClose( i, who );
		}
	}
	return 0;
}

// Call once at start-up, before the big loads: makes the bridge thread while there is room for it.
void PtWsBridge_Prepare()
{
	if ( s_Prepared ) return;
	s_hListenReady = CreateEvent( NULL, TRUE, FALSE, NULL );
	HANDLE h = CreateThread( NULL, 256 * 1024, BridgeThread, NULL, STACK_SIZE_PARAM_IS_A_RESERVATION, NULL );
	if ( !h ) { WsbLog( "CreateThread failed (bridge thread)" ); return; }
	CloseHandle( h );
	s_Prepared = TRUE;
	WsbLog( "start-up: bridge thread ready (one thread for every web player)" );
}

// Starts the listener on 127.0.0.1:(gamePort + 10). Call once, after the game port listens.
void PtWsBridge_Start( int gamePort )
{
	if ( s_WsPort ) return;
	PtWsBridge_Prepare();		// no-op when start-up already did it
	if ( !s_Prepared ) return;
	WSADATA wd;
	WSAStartup( MAKEWORD( 2, 2 ), &wd );
	s_GamePort = gamePort;
	int wsPort = gamePort + 10;

	SOCKET ls = socket( AF_INET, SOCK_STREAM, IPPROTO_TCP );
	if ( ls == INVALID_SOCKET ) { WsbLog( "socket() failed: %d", WSAGetLastError() ); return; }
	BOOL excl = TRUE;		// no other program may share the port
	setsockopt( ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&excl, sizeof(excl) );
	sockaddr_in sa;
	memset( &sa, 0, sizeof(sa) );
	sa.sin_family = AF_INET;
	sa.sin_port = htons( (u_short)wsPort );
	sa.sin_addr.s_addr = htonl( INADDR_LOOPBACK );
	if ( bind( ls, (sockaddr *)&sa, sizeof(sa) ) != 0 || listen( ls, 64 ) != 0 ) {
		WsbLog( "cannot listen on 127.0.0.1:%d (error %d) - web players cannot connect", wsPort, WSAGetLastError() );
		closesocket( ls );
		return;
	}
	s_Listen = ls;
	SetEvent( s_hListenReady );
	s_WsPort = wsPort;
	WsbLog( "WebSocket listener on 127.0.0.1:%d -> game port %d", wsPort, gamePort );
}

#endif
