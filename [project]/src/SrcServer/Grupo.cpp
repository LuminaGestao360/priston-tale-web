// Grupo.cpp - the group (party) window of the page, site grupo.js: my group, invitations, the group finder, friends.
// See grupo.md. The group itself is the game's own (PartySever.cpp): this file only asks and answers for it, so a
// player on an older game page still plays in the same group.
//
// Commands (the page types them):
//   /grupo_dados                         turns the lines below on for this player and answers all of them
//   /grupo_convidar <name>               invite; a member who is not the leader recommends to the leader
//   /grupo_pedir <name>                  ask to enter the group of <name> (or make one with him)
//   /grupo_aceitar <name> , _recusar <name>
//   /grupo_sair , _desfazer , _expulsar <name> , _lider <name>
//   /grupo_anunciar <what>;<min>;<max>;<open>;<text>     puts my group (or just me) in the finder; open 1 = enters without asking
//   /grupo_retirar , _lista , _perto
//   /amigos_ver <name>,<name>...
// Lines, all behind "#PTDAILY|", UTF-8:
//   GP|S|state;max;leader;advertised;what;min;max;open;text    state 0 alone, 1 member, 2 leader; then
//   GP|M|name;class;level;leader;field;serial                  one per member, and GP|M| to end the list
//   GP|R|kind;name;class;level;seconds;other   kind 1 = name invites me, 2 = name asks to enter my group,
//                                              3 = other (a member) recommends name. Seconds 0: that request is over
//   GP|A|leader;class;level;members;field;what;min;max;open;text    the finder, then GP|A|
//   GP|P|name;class;level;state                players near me, then GP|P|
//   GP|N|text                                  a notice for the window (it is also in the chat)
//   AM|name;online;class;level
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

#define GRUPO_GAP		15			// levels apart, as the game's own //party
#define GRUPO_ASK_MAX	256
#define GRUPO_ASK_MS	60000
#define GRUPO_AD_MS		3600000		// an hour in the finder
#define GRUPO_AD_KINDS	8
#define GRUPO_AD_TEXT	64
#define GRUPO_NEAR		3000

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *FindUserFromName( char *szName );
extern DWORD dwPlayServTime;
int Aura_IsGm( rsPLAYINFO *p );												// Aura.cpp
void Conversa_Utf8( const char *in , char *out , int size );				// Conversa.cpp

enum { ASK_INVITE = 1 , ASK_ENTER , ASK_RECOMMEND };
struct sASK { DWORD from , to , about; int kind; DWORD time; };				// serials; about: who is recommended
static sASK Asks[GRUPO_ASK_MAX];

struct sSEAT {
	DWORD	serial;				// who the slot belongs to now
	int		page;				// this player's page has the window
	DWORD	seen;				// what was last told about the group
	int		ad , what , min , max , open;
	DWORD	adTime , askTime;
	char	text[GRUPO_AD_TEXT];
};
static sSEAT Seats[CONNECTMAX];

static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->szID[0] && p->smCharInfo.szName[0]; }
static int Hidden( rsPLAYINFO *p , rsPLAYINFO *from ) { return p->HideMode && !Aura_IsGm( from ); }

static sSEAT *Seat( rsPLAYINFO *p )
{
	sSEAT *s = &Seats[p-rsPlayInfo];
	if ( s->serial!=p->dwObjectSerial ) { ZeroMemory( s , sizeof(sSEAT) ); s->serial = p->dwObjectSerial; }
	return s;
}

static rsPLAYINFO *BySerial( DWORD serial )
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( rsPlayInfo[i].dwObjectSerial==serial && Ready( &rsPlayInfo[i] ) ) return &rsPlayInfo[i];
	return NULL;
}

static void Line( rsPLAYINFO *p , const char *raw )			// "GP|S|..." with cp1252 text; the '|' of the line stay
{
	char msg[300];
	wsprintf( msg , "#PTDAILY|%s" , raw );
	msg[250] = 0;
	if ( Ready( p ) ) SendQuickMessage2( p , msg );
}

static void Notice( rsPLAYINFO *p , const char *text )
{
	char utf[200] , msg[240];
	if ( !Ready( p ) ) return;
	if ( Seat( p )->page ) { Conversa_Utf8( text , utf , sizeof(utf) ); wsprintf( msg , "GP|N|%s" , utf ); Line( p , msg ); }
	wsprintf( msg , "> %s" , text );
	SendQuickMessage2( p , msg );
}

static int IsMaster( rsPLAYINFO *p ) { return p->dwPartyInfo==PARTY_STATE_MASTER && p->lpPartyMaster==p; }
static int Members( rsPLAYINFO *p )
{
	int n = 0;
	if ( !p->lpPartyMaster ) return 1;
	for ( int i=0; i<PARTY_PLAYER_MAX; i++ ) if ( p->lpPartyMaster->lpPartyPlayers[i] ) n++;
	return n;
}
static int LevelOf( rsPLAYINFO *p ) { return p->lpPartyMaster ? p->lpPartyMaster->PartyLevelAverage : p->smCharInfo.Level; }

//---------------------------- requests ----------------------------

static void AskLine( rsPLAYINFO *to , int kind , rsPLAYINFO *who , int seconds , rsPLAYINFO *other )
{
	char msg[240] , name[80] , name2[80];
	if ( !Ready( to ) || !who || !Seat( to )->page ) return;
	Conversa_Utf8( who->smCharInfo.szName , name , sizeof(name) );
	Conversa_Utf8( other ? other->smCharInfo.szName : "" , name2 , sizeof(name2) );
	wsprintf( msg , "GP|R|%d;%s;%d;%d;%d;%s" , kind , name , (int)who->smCharInfo.JOB_CODE , (int)who->smCharInfo.Level , seconds , name2 );
	Line( to , msg );
}

static rsPLAYINFO *AskWho( sASK *a ) { return BySerial( a->kind==ASK_RECOMMEND ? a->about : a->from ); }

static void AskEnd( sASK *a )
{
	AskLine( BySerial( a->to ) , a->kind , AskWho( a ) , 0 , NULL );
	a->from = 0;
}

static void AskAdd( rsPLAYINFO *from , rsPLAYINFO *to , int kind , rsPLAYINFO *about )
{
	int slot = 0; DWORD oldest = 0;
	for ( int i=0; i<GRUPO_ASK_MAX; i++ ) {
		sASK *a = &Asks[i];
		if ( a->from==from->dwObjectSerial && a->to==to->dwObjectSerial && a->kind==kind && a->about==( about ? about->dwObjectSerial : 0 ) ) { slot = i; break; }
		DWORD age = a->from ? dwPlayServTime-a->time : 0xFFFFFFFF;
		if ( age>oldest ) { oldest = age; slot = i; }
	}
	sASK *a = &Asks[slot];
	a->from = from->dwObjectSerial; a->to = to->dwObjectSerial; a->kind = kind;
	a->about = about ? about->dwObjectSerial : 0; a->time = dwPlayServTime;
	AskLine( to , kind , about ? about : from , GRUPO_ASK_MS/1000 , about ? from : NULL );
}

// the request to p in which name appears
static sASK *AskFind( rsPLAYINFO *p , const char *name )
{
	for ( int i=0; i<GRUPO_ASK_MAX; i++ ) {
		sASK *a = &Asks[i];
		if ( !a->from || a->to!=p->dwObjectSerial || dwPlayServTime-a->time>GRUPO_ASK_MS ) continue;
		rsPLAYINFO *w = AskWho( a );
		if ( w && !lstrcmpi( w->smCharInfo.szName , name ) ) return a;
	}
	return NULL;
}

// //party (OnSever.cpp) was typed: the same request, for the page
void Grupo_Asked( rsPLAYINFO *from , rsPLAYINFO *to , rsPLAYINFO *about )
{
	if ( !Ready( from ) || !Ready( to ) ) return;
	if ( about ) AskAdd( from , to , ASK_RECOMMEND , about );
	else AskAdd( from , to , !from->lpPartyMaster && IsMaster( to ) ? ASK_ENTER : ASK_INVITE , NULL );
}

// the game's own box, on a page without the window
static void OldBox( rsPLAYINFO *from , rsPLAYINFO *to )
{
	smTRANS_CHAR_COMMAND t;
	if ( Seat( to )->page ) return;
	ZeroMemory( &t , sizeof(t) );
	t.code = smTRANSCODE_PARTY_REQUEST; t.size = sizeof(t); t.WParam = from->dwObjectSerial;
	lstrcpy( t.szName , from->smCharInfo.szName );
	to->lpsmSock->Send( (char *)&t , t.size , TRUE );
}

static int TooFar( rsPLAYINFO *a , rsPLAYINFO *b )
{
	char msg[160];
	if ( abs( LevelOf( a )-LevelOf( b ) )<GRUPO_GAP ) return FALSE;
	wsprintf( msg , "A diferen\347a de n\355vel com %s \351 grande demais: o grupo aceita at\351 %d n\355veis." , b->smCharInfo.szName , GRUPO_GAP-1 );
	Notice( a , msg );
	return TRUE;
}

// both agreed. newcomer enters host's group, or the two make one
static int Enter( rsPLAYINFO *host , rsPLAYINFO *newcomer )
{
	rsPLAYINFO *m = host->lpPartyMaster;
	char msg[160];
	if ( newcomer->lpPartyMaster ) { wsprintf( msg , "%s j\341 est\341 em um grupo." , newcomer->smCharInfo.szName ); Notice( host , msg ); return FALSE; }
	if ( m ) {
		if ( Members( host )>=PARTY_PLAYER_MAX ) { Notice( host , "O grupo est\341 cheio." ); Notice( newcomer , "O grupo est\341 cheio." ); return FALSE; }
		newcomer->JoinParty( m );
	}
	else host->CreateParty( newcomer );
	Seat( newcomer )->ad = 0;
	if ( newcomer->lpPartyMaster ) for ( int i=0; i<GRUPO_ASK_MAX; i++ ) {		// what was asked of him or by him no longer counts
		sASK *a = &Asks[i];
		if ( a->from && ( ( a->to==newcomer->dwObjectSerial && a->kind==ASK_INVITE ) || ( a->from==newcomer->dwObjectSerial && a->kind==ASK_ENTER ) ) ) AskEnd( a );
	}
	return newcomer->lpPartyMaster!=NULL;
}

static int MayAsk( rsPLAYINFO *p )		// a request every second and a half
{
	sSEAT *s = Seat( p );
	if ( s->askTime && dwPlayServTime-s->askTime<1500 ) return FALSE;
	s->askTime = dwPlayServTime ? dwPlayServTime : 1;
	return TRUE;
}

static rsPLAYINFO *Other( rsPLAYINFO *p , char *name )
{
	char msg[160]; rsPLAYINFO *o = name[0] ? FindUserFromName( name ) : NULL;
	if ( o==p ) return NULL;
	if ( !Ready( o ) || Hidden( o , p ) ) {
		if ( name[0] ) { wsprintf( msg , "%s n\343o est\341 no jogo agora." , name ); Notice( p , msg ); }
		return NULL;
	}
	return o;
}

static void Invite( rsPLAYINFO *p , char *name )
{
	char msg[160]; rsPLAYINFO *o = Other( p , name );
	if ( !o || !MayAsk( p ) ) return;
	if ( o->lpPartyMaster ) {
		wsprintf( msg , p->lpPartyMaster==o->lpPartyMaster ? "%s j\341 est\341 no seu grupo." : "%s j\341 est\341 em outro grupo." , o->smCharInfo.szName );
		Notice( p , msg );
		return;
	}
	if ( Members( p )>=PARTY_PLAYER_MAX ) { Notice( p , "O grupo est\341 cheio." ); return; }
	if ( TooFar( p , o ) ) return;
	if ( p->lpPartyMaster && !IsMaster( p ) ) {
		rsPLAYINFO *m = p->lpPartyMaster;
		if ( !Ready( m ) ) return;
		AskAdd( p , m , ASK_RECOMMEND , o );
		OldBox( o , m );
		wsprintf( msg , "Voc\352 indicou %s ao l\355der %s." , o->smCharInfo.szName , m->smCharInfo.szName );
		Notice( p , msg );
		return;
	}
	AskAdd( p , o , ASK_INVITE , NULL );
	OldBox( p , o );
	wsprintf( msg , "Convite de grupo enviado para %s." , o->smCharInfo.szName );
	Notice( p , msg );
}

static void AskToEnter( rsPLAYINFO *p , char *name )
{
	char msg[160]; rsPLAYINFO *o = Other( p , name );
	if ( !o || !MayAsk( p ) ) return;
	if ( p->lpPartyMaster ) { Notice( p , "Saia do seu grupo antes de entrar em outro." ); return; }
	rsPLAYINFO *m = o->lpPartyMaster ? o->lpPartyMaster : o;
	if ( !Ready( m ) ) return;
	if ( Members( m )>=PARTY_PLAYER_MAX ) { Notice( p , "Esse grupo est\341 cheio." ); return; }
	if ( TooFar( p , m ) ) return;
	sSEAT *s = Seat( m );
	if ( s->ad ) {
		if ( p->smCharInfo.Level<s->min || p->smCharInfo.Level>s->max ) {
			wsprintf( msg , "Esse grupo procura jogadores do n\355vel %d ao %d." , s->min , s->max );
			Notice( p , msg );
			return;
		}
		if ( s->open ) { Enter( m , p ); return; }
	}
	AskAdd( p , m , ASK_ENTER , NULL );
	OldBox( p , m );
	wsprintf( msg , "Pedido para entrar no grupo enviado a %s." , m->smCharInfo.szName );
	Notice( p , msg );
}

static void Answer( rsPLAYINFO *p , char *name , int yes )
{
	char msg[160]; sASK *a = AskFind( p , name );
	if ( !a ) { if ( yes ) Notice( p , "Esse pedido j\341 passou do tempo." ); return; }
	rsPLAYINFO *who = AskWho( a ) , *from = BySerial( a->from );
	int kind = a->kind;
	AskEnd( a );
	if ( !who || !from ) return;
	if ( !yes ) {
		wsprintf( msg , kind==ASK_INVITE ? "%s recusou o convite para o grupo." : "%s recusou o pedido de grupo." , p->smCharInfo.szName );
		Notice( from , msg );
		return;
	}
	if ( kind==ASK_INVITE ) {
		if ( from->lpPartyMaster && !IsMaster( from ) ) { Notice( p , "Quem convidou voc\352 n\343o lidera mais o grupo." ); return; }
		if ( !TooFar( p , from ) ) Enter( from , p );
	}
	else if ( kind==ASK_ENTER ) {
		if ( p->lpPartyMaster && !IsMaster( p ) ) return;
		if ( !TooFar( p , who ) ) Enter( p , who );
	}
	else {		// the leader agrees with the recommendation: the invitation goes out in his name
		if ( IsMaster( p ) && !who->lpPartyMaster ) { AskAdd( p , who , ASK_INVITE , NULL ); OldBox( p , who ); }
	}
}

//---------------------------- the group as the page sees it ----------------------------

static DWORD Signature( rsPLAYINFO *p )
{
	sSEAT *s = Seat( p ); rsPLAYINFO *m = p->lpPartyMaster;
	DWORD h = 17 + s->ad*3 + p->dwPartyInfo;
	if ( !m ) return h;
	h = h*31 + m->dwObjectSerial;
	h = h*31 + ( Ready( m ) ? Seat( m )->ad : 0 );
	for ( int i=0; i<PARTY_PLAYER_MAX; i++ ) {
		rsPLAYINFO *o = m->lpPartyPlayers[i];
		h = h*31 + ( o ? o->dwObjectSerial*7 + o->smCharInfo.Level*1000 + (DWORD)o->Position.Area : 0 );
	}
	return h;
}

static void SendGroup( rsPLAYINFO *p )
{
	char msg[260] , name[80] , text[160]; rsPLAYINFO *m = p->lpPartyMaster;
	rsPLAYINFO *owner = m && Ready( m ) ? m : p;
	sSEAT *s = Seat( owner );
	Conversa_Utf8( owner->smCharInfo.szName , name , sizeof(name) );
	Conversa_Utf8( s->ad ? s->text : "" , text , 100 );
	wsprintf( msg , "GP|S|%d;%d;%s;%d;%d;%d;%d;%d;%s" , !m ? 0 : m==p ? 2 : 1 , PARTY_PLAYER_MAX , name , s->ad , s->what , s->min , s->max , s->open , text );
	Line( p , msg );
	if ( m ) for ( int k=0; k<2; k++ ) for ( int i=0; i<PARTY_PLAYER_MAX; i++ ) {		// the leader first
		rsPLAYINFO *o = m->lpPartyPlayers[i];
		if ( !o || !Ready( o ) || ( o==m )!=( k==0 ) ) continue;
		Conversa_Utf8( o->smCharInfo.szName , name , sizeof(name) );
		wsprintf( msg , "GP|M|%s;%d;%d;%d;%d;%d" , name , (int)o->smCharInfo.JOB_CODE , (int)o->smCharInfo.Level , o==m , (int)o->Position.Area , (int)o->dwObjectSerial );
		Line( p , msg );
	}
	Line( p , "GP|M|" );
	Seat( p )->seen = Signature( p );
}

static void SendAsks( rsPLAYINFO *p )
{
	for ( int i=0; i<GRUPO_ASK_MAX; i++ ) {
		sASK *a = &Asks[i];
		if ( !a->from || a->to!=p->dwObjectSerial || dwPlayServTime-a->time>GRUPO_ASK_MS ) continue;
		AskLine( p , a->kind , AskWho( a ) , (int)( GRUPO_ASK_MS-( dwPlayServTime-a->time ) )/1000 , a->kind==ASK_RECOMMEND ? BySerial( a->from ) : NULL );
	}
}

static int AdAlive( rsPLAYINFO *p )
{
	sSEAT *s = Seat( p );
	return s->ad && ( !p->lpPartyMaster || IsMaster( p ) ) && Members( p )<PARTY_PLAYER_MAX && dwPlayServTime-s->adTime<GRUPO_AD_MS;
}

static void SendFinder( rsPLAYINFO *p )
{
	char msg[260] , name[80] , text[160]; int n = 0;
	for ( int i=0; i<CONNECTMAX && n<40; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( !Ready( o ) || Hidden( o , p ) || !AdAlive( o ) ) continue;
		sSEAT *s = Seat( o );
		Conversa_Utf8( o->smCharInfo.szName , name , sizeof(name) );
		Conversa_Utf8( s->text , text , 100 );
		wsprintf( msg , "GP|A|%s;%d;%d;%d;%d;%d;%d;%d;%d;%s" , name , (int)o->smCharInfo.JOB_CODE , LevelOf( o ) , Members( o ) ,
			(int)o->Position.Area , s->what , s->min , s->max , s->open , text );
		Line( p , msg );
		n++;
	}
	Line( p , "GP|A|" );
}

static void SendNear( rsPLAYINFO *p )
{
	char msg[200] , name[80]; int n = 0;
	for ( int i=0; i<CONNECTMAX && n<20; i++ ) {
		rsPLAYINFO *o = &rsPlayInfo[i];
		if ( o==p || !Ready( o ) || o->HideMode || o->Position.Area!=p->Position.Area ) continue;
		__int64 x = ( o->Position.x-p->Position.x )>>FLOATNS , z = ( o->Position.z-p->Position.z )>>FLOATNS;
		if ( x*x+z*z>GRUPO_NEAR*GRUPO_NEAR ) continue;
		Conversa_Utf8( o->smCharInfo.szName , name , sizeof(name) );
		wsprintf( msg , "GP|P|%s;%d;%d;%d" , name , (int)o->smCharInfo.JOB_CODE , (int)o->smCharInfo.Level , o->lpPartyMaster ? 1 : 0 );
		Line( p , msg );
		n++;
	}
	Line( p , "GP|P|" );
}

static void Advertise( rsPLAYINFO *p , const char *args )
{
	int what = 0 , min = 1 , max = 200 , open = 0 , used = 0;
	if ( p->lpPartyMaster && !IsMaster( p ) ) { Notice( p , "S\363 o l\355der anuncia o grupo." ); return; }
	if ( Members( p )>=PARTY_PLAYER_MAX ) { Notice( p , "O grupo est\341 cheio." ); return; }
	if ( sscanf( args , "%d;%d;%d;%d;%n" , &what , &min , &max , &open , &used )<4 || !used ) return;
	sSEAT *s = Seat( p );
	s->what = what<0 || what>=GRUPO_AD_KINDS ? 0 : what;
	s->min = min<1 ? 1 : min>999 ? 999 : min;
	s->max = max<s->min ? s->min : max>999 ? 999 : max;
	s->open = open!=0;
	lstrcpyn( s->text , args+used , GRUPO_AD_TEXT );
	s->ad = 1;
	s->adTime = dwPlayServTime;
	SendGroup( p );
	SendFinder( p );
	Notice( p , "Seu grupo est\341 na busca de grupos por uma hora." );
}

static void Friends( rsPLAYINFO *p , char *list )
{
	char name[32] , utf[80] , msg[160]; int n = 0 , count = 0;
	for ( ;; list++ ) {
		if ( *list && *list!=',' ) { if ( n<31 && *list!=' ' ) name[n++] = *list; continue; }
		name[n] = 0;
		if ( n && ++count<=20 ) {
			rsPLAYINFO *o = FindUserFromName( name );
			int on = Ready( o ) && !Hidden( o , p );
			Conversa_Utf8( on ? o->smCharInfo.szName : name , utf , sizeof(utf) );
			wsprintf( msg , "AM|%s;%d;%d;%d" , utf , on , on ? (int)o->smCharInfo.JOB_CODE : 0 , on ? (int)o->smCharInfo.Level : 0 );
			Line( p , msg );
		}
		n = 0;
		if ( !*list ) return;
	}
}

static const char *Arg( const char *cmd , const char *line )
{
	int n = lstrlen( cmd );
	if ( strncmp( line , cmd , n ) || ( line[n] && line[n]!=' ' ) ) return NULL;
	line += n;
	while ( *line==' ' ) line++;
	return line;
}

// TRUE: done
int Grupo_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	const char *a; char name[32] , msg[160]; rsPLAYINFO *o;
	if ( !Ready( p ) ) return FALSE;
	if ( ( a = Arg( "/amigos_ver" , szChatCommand ) )!=NULL ) { char list[220]; lstrcpyn( list , a , sizeof(list) ); Friends( p , list ); return TRUE; }
	if ( strncmp( szChatCommand , "/grupo_" , 7 ) ) return FALSE;
	if ( rsServerConfig.DisableParty ) { Notice( p , "Este servidor n\343o permite grupos." ); return TRUE; }

	a = strchr( szChatCommand , ' ' );
	while ( a && *a==' ' ) a++;
	name[0] = 0;
	if ( a ) { lstrcpyn( name , a , sizeof(name) ); char *e = strchr( name , ' ' ); if ( e ) *e = 0; }

	if ( Arg( "/grupo_dados" , szChatCommand ) ) { Seat( p )->page = 1; SendGroup( p ); SendAsks( p ); return TRUE; }
	if ( Arg( "/grupo_convidar" , szChatCommand ) ) { Invite( p , name ); return TRUE; }
	if ( Arg( "/grupo_pedir" , szChatCommand ) ) { AskToEnter( p , name ); return TRUE; }
	if ( Arg( "/grupo_aceitar" , szChatCommand ) ) { Answer( p , name , TRUE ); return TRUE; }
	if ( Arg( "/grupo_recusar" , szChatCommand ) ) { Answer( p , name , FALSE ); return TRUE; }
	if ( Arg( "/grupo_lista" , szChatCommand ) ) { SendFinder( p ); return TRUE; }
	if ( Arg( "/grupo_perto" , szChatCommand ) ) { SendNear( p ); return TRUE; }
	if ( ( a = Arg( "/grupo_anunciar" , szChatCommand ) )!=NULL ) { Advertise( p , a ); return TRUE; }
	if ( Arg( "/grupo_retirar" , szChatCommand ) ) { Seat( p )->ad = 0; SendGroup( p ); SendFinder( p ); return TRUE; }

	if ( !p->lpPartyMaster ) { Notice( p , "Voc\352 n\343o est\341 em um grupo." ); return TRUE; }
	if ( Arg( "/grupo_sair" , szChatCommand ) ) {
		Seat( p )->ad = 0;
		if ( p->SecedeParty() ) Notice( p , "Voc\352 saiu do grupo." );
		return TRUE;
	}
	if ( !IsMaster( p ) ) { Notice( p , "S\363 o l\355der do grupo pode fazer isso." ); return TRUE; }
	if ( Arg( "/grupo_desfazer" , szChatCommand ) ) { Seat( p )->ad = 0; p->ReleaseParty(); return TRUE; }
	o = name[0] ? FindUserFromName( name ) : NULL;
	if ( !Ready( o ) || o==p || o->lpPartyMaster!=p ) return TRUE;
	if ( Arg( "/grupo_expulsar" , szChatCommand ) ) {
		if ( o->SecedeParty() ) {
			Notice( o , "O l\355der tirou voc\352 do grupo." );
			wsprintf( msg , "%s saiu do grupo." , o->smCharInfo.szName );
			Notice( p , msg );
		}
	}
	else if ( Arg( "/grupo_lider" , szChatCommand ) ) { Seat( p )->ad = 0; p->LeavePartyMaster( o ); }
	return TRUE;
}

// each second: who must hear that the group changed, and the requests and adverts whose time is over
void Grupo_Tick()
{
	static DWORD last = 0;
	if ( dwPlayServTime-last<1000 ) return;
	last = dwPlayServTime;
	for ( int i=0; i<GRUPO_ASK_MAX; i++ ) if ( Asks[i].from && dwPlayServTime-Asks[i].time>GRUPO_ASK_MS ) AskEnd( &Asks[i] );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) ) continue;
		sSEAT *s = Seat( p );
		if ( s->ad && !AdAlive( p ) ) s->ad = 0;
		if ( s->page && s->seen!=Signature( p ) ) SendGroup( p );
	}
}

// ---- a kill counts for the whole group --------------------------------------------------------
void Daily_OnKill( rsPLAYINFO *p , smCHAR *lpChar );			// Daily.cpp
void Oferenda_OnKill( rsPLAYINFO *p , smCHAR *lpChar );			// Oferenda.cpp
void Contratos_OnKill( rsPLAYINFO *p , smCHAR *lpChar );		// Contratos.cpp
void Jornada_OnGroupKill( rsPLAYINFO *p , smCHAR *lpChar );		// Jornada.cpp
void Chama_OnKill( rsPLAYINFO *p , smCHAR *lpChar );				// Chama.cpp

// p was credited with the kill (OnSever.cpp). Everyone of his group near him, by the same measure as the group's EXP
// (rsPLAYINFO::GetPartyExp), has it in the daily missions, the contracts, the Jornada and the Lembrancas too.
void Grupo_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	static const char *volatile szMark = "GRUPO-CACA-1";		// lets the update script check that this server.exe has it
	(void)szMark;
	if ( !p || !lpChar || lpChar->lpMasterPlayInfo || !p->dwPartyInfo || !p->lpPartyMaster ) return;
	rsPLAYINFO *seat[PARTY_PLAYER_MAX];
	memcpy( seat , p->lpPartyMaster->lpPartyPlayers , sizeof(seat) );
	for ( int i=0; i<PARTY_PLAYER_MAX; i++ ) {
		rsPLAYINFO *m = seat[i];
		if ( !m || m==p || !m->lpsmSock || !m->dwObjectSerial || m->lpPartyMaster!=p->lpPartyMaster ) continue;
		if ( m->Position.Area!=p->Position.Area ) continue;
		INT64 x = ( p->Position.x-m->Position.x )>>FLOATNS , z = ( p->Position.z-m->Position.z )>>FLOATNS;
		if ( x*x+z*z>=PARTY_GETTING_DIST ) continue;
		Daily_OnKill( m , lpChar );
		Oferenda_OnKill( m , lpChar );
		Contratos_OnKill( m , lpChar );
		Jornada_OnGroupKill( m , lpChar );
		Chama_OnKill( m , lpChar );
	}
}
