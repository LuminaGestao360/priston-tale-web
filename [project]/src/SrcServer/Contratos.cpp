// Contratos.cpp - the "Contratos" of the NPCs that used to only talk (Ian, Rucia, Owen, Fraud, Celina...).
// Clicking such an NPC opens a window on the page (site contratos.js); each NPC offers contracts: kill N monsters of a
// level band (optionally only bosses), then hand the contract back for items in the Item Distributor. See contratos.md.
// Config dist/server/Contratos.txt (UTF-8, re-read every 5 minutes), fields separated by "|":
//   npc ID | NAME | opening speech
//   contrato ID | NPC | MINLEVEL | MONSTER LEVEL A-B | BOSSES ONLY 0/1 | KILLS | REPEAT DAYS (0 = once) | TITLE | STORY | PRIZE TEXT | CODE[:QTY] CODE...
//       | AFTER (optional: only offered once this contract was delivered, 0 = always) | MAPS (optional: only kills there count, stage file names, "a,b")
//       | EXP (optional: % of the level, Aventura.cpp; a character above the band's B gets the share of level B)
// Character file DataServer\Contratos\<hash>\<name>.txt: one line per contract "ID state kills nextDay"
//   (state 1 = accepted, 2 = delivered; a repeating contract is offered again from nextDay).
// Page protocol (answer to "/contratos_dados NPC", "/contrato_aceitar ID", "/contrato_entregar ID"):
//   #PTDAILY|K|N|npc|name|speech
//   #PTDAILY|K|C|id|state|kills|goal|minLevel|daysLeft|activeCount     state 0 offer, 1 active, 2 delivered
//   #PTDAILY|K|X|id|title|prizeText
//   #PTDAILY|K|S|id|story
//   #PTDAILY|K|M|text                                                  notice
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

int Jornada_IsBoss( smCHAR *lpChar );		// Jornada.cpp: bosses by class or by the map's boss list

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern void Plain( const char *in , char *out , int max );		// Masmorras.cpp
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp

#define CT_MAX 128
#define CT_NPCS 48
#define CT_CACHE 256
#define CT_ACTIVE_MAX 3

struct sCTNPC { int id; char name[32]; char speech[190]; };
struct sCT { int id, npc, minLevel, lvA, lvB, boss, goal, repeat; char title[40]; char story[200]; char prizeText[80]; char codes[100]; int after; char maps[80]; int exp; };
static sCTNPC Npcs[CT_NPCS]; static int NpcCount = 0;
static sCT Cts[CT_MAX]; static int CtCount = 0;
static DWORD dwLoaded = 0; static int Loaded = 0;

struct sCTCHAR { char name[32]; int dirty; int id[CT_MAX], state[CT_MAX], kills[CT_MAX], next[CT_MAX]; int n; };
static sCTCHAR Cache[CT_CACHE];
static int CacheNext = 0;

static int Today() { return (int)(( time( NULL )-10800 )/86400); }		// Brasilia

static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static int Split( char *line , char **f , int max )
{
	int n = 0; f[n++] = line;
	for ( char *p=line; *p && n<max; p++ ) if ( *p=='|' ) { *p = 0; f[n++] = p+1; }
	for ( int i=0; i<n; i++ ) f[i] = Trim( f[i] );
	return n;
}

static void CheckLoad()
{
	char line[1200]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	NpcCount = 0; CtCount = 0;
	fp = fopen( "Contratos.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *f[14]; int n;
		if ( !strncmp( line , "npc " , 4 ) && NpcCount<CT_NPCS ) {
			n = Split( line+4 , f , 3 );
			if ( n>=3 ) { Npcs[NpcCount].id = atoi( f[0] ); lstrcpyn( Npcs[NpcCount].name , f[1] , 32 ); lstrcpyn( Npcs[NpcCount].speech , f[2] , 190 ); NpcCount++; }
		}
		else if ( !strncmp( line , "contrato " , 9 ) && CtCount<CT_MAX ) {
			n = Split( line+9 , f , 14 );
			if ( n>=11 ) {
				sCT *c = &Cts[CtCount];
				c->id = atoi( f[0] ); c->npc = atoi( f[1] ); c->minLevel = atoi( f[2] );
				c->lvA = atoi( f[3] ); c->lvB = c->lvA;
				{ char *d = strchr( f[3] , '-' ); if ( d ) c->lvB = atoi( d+1 ); }
				c->boss = atoi( f[4] ); c->goal = atoi( f[5] ); c->repeat = atoi( f[6] );
				if ( c->goal<1 ) c->goal = 1;
				lstrcpyn( c->title , f[7] , 40 ); lstrcpyn( c->story , f[8] , 200 );
				lstrcpyn( c->prizeText , f[9] , 80 ); lstrcpyn( c->codes , f[10] , 100 );
				c->after = n>11 ? atoi( f[11] ) : 0;
				lstrcpyn( c->maps , n>12 ? f[12] : "" , 80 );
				c->exp = n>13 ? atoi( f[13] ) : 0;
				CtCount++;
			}
		}
	}
	fclose( fp );
}

static void CharFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Contratos" , NULL );
	wsprintf( szFile , "DataServer\\Contratos\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Contratos\\%02d\\%s.txt" , h%100 , name );
}

static void Save( sCTCHAR *c )
{
	char szFile[128]; FILE *fp;
	CharFile( c->name , szFile );
	fp = fopen( szFile , "w" );
	if ( !fp ) return;
	for ( int i=0; i<c->n; i++ ) if ( c->state[i] ) fprintf( fp , "%d %d %d %d\n" , c->id[i] , c->state[i] , c->kills[i] , c->next[i] );
	fclose( fp );
	c->dirty = 0;
}

static sCTCHAR *Get( rsPLAYINFO *p )
{
	char szFile[128]; FILE *fp; sCTCHAR *c;
	for ( int i=0; i<CT_CACHE; i++ ) if ( lstrcmpi( Cache[i].name , p->smCharInfo.szName )==0 ) return &Cache[i];
	c = &Cache[CacheNext]; CacheNext = ( CacheNext+1 )%CT_CACHE;
	if ( c->name[0] && c->dirty ) Save( c );
	ZeroMemory( c , sizeof(sCTCHAR) );
	lstrcpyn( c->name , p->smCharInfo.szName , sizeof(c->name) );
	CharFile( c->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		while ( c->n<CT_MAX && fscanf( fp , "%d %d %d %d" , &c->id[c->n] , &c->state[c->n] , &c->kills[c->n] , &c->next[c->n] )==4 ) c->n++;
		fclose( fp );
	}
	return c;
}

static int Slot( sCTCHAR *c , int id , int create )
{
	for ( int i=0; i<c->n; i++ ) if ( c->id[i]==id ) return i;
	if ( !create || c->n>=CT_MAX ) return -1;
	c->id[c->n] = id; c->state[c->n] = 0; c->kills[c->n] = 0; c->next[c->n] = 0;
	return c->n++;
}

// state as the page sees it: a delivered repeating contract is offered again once its day has come
static int StateOf( sCTCHAR *c , sCT *ct , int *kills , int *daysLeft )
{
	int s = Slot( c , ct->id , 0 );
	*kills = 0; *daysLeft = 0;
	if ( s<0 || !c->state[s] ) return 0;
	if ( c->state[s]==2 ) {
		if ( ct->repeat>0 && Today()>=c->next[s] ) return 0;
		if ( ct->repeat>0 ) *daysLeft = c->next[s]-Today();
		return 2;
	}
	*kills = c->kills[s];
	return 1;
}

// a chapter of a story: hidden until the one before it was delivered
static int Locked( sCTCHAR *c , sCT *ct )
{
	int s = ct->after ? Slot( c , ct->after , 0 ) : -1;
	return ct->after && ( s<0 || c->state[s]!=2 );
}

// was the monster killed in one of the contract's maps ("fore-3,o_fore-3"; empty = anywhere)
static int InMaps( sCT *ct , smCHAR *lpChar )
{
	STG_AREA *lpArea = (STG_AREA *)lpChar->lpExt1;
	if ( !ct->maps[0] ) return TRUE;
	if ( !lpArea || !lpArea->lpField ) return FALSE;
	char *b = lpArea->lpField->szName; int len = 0;
	for ( char *p=b; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[len] && b[len]!='.' ) len++;
	for ( char *m=ct->maps; *m; ) {
		int n = 0;
		while ( m[n] && m[n]!=',' ) n++;
		if ( n==len && !_strnicmp( m , b , n ) ) return TRUE;
		m += n; if ( *m ) m++;
	}
	return FALSE;
}

static int ActiveCount( sCTCHAR *c )
{
	int n = 0;
	for ( int i=0; i<c->n; i++ ) if ( c->state[i]==1 ) n++;
	return n;
}

static void Notice( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|K|M|%s" , text );
	SendQuickMessage2( p , msg );
	char plain[200];
	Plain( text , plain , sizeof(plain) );		// the page reads UTF-8, the game chat does not
	wsprintf( msg , "> Contrato: %s" , plain );
	SendQuickMessage2( p , msg );
}

static void SendNpc( rsPLAYINFO *p , int npc )
{
	char msg[260]; sCTCHAR *c;
	if ( !p->lpsmSock ) return;
	CheckLoad();
	c = Get( p );
	for ( int i=0; i<NpcCount; i++ ) if ( Npcs[i].id==npc ) {
		wsprintf( msg , "#PTDAILY|K|N|%d|%s|%s" , npc , Npcs[i].name , Npcs[i].speech );
		SendQuickMessage2( p , msg );
	}
	int active = ActiveCount( c );
	for ( int i=0; i<CtCount; i++ ) if ( Cts[i].npc==npc && !Locked( c , &Cts[i] ) ) {
		int kills, left, st = StateOf( c , &Cts[i] , &kills , &left );
		wsprintf( msg , "#PTDAILY|K|C|%d|%d|%d|%d|%d|%d|%d" , Cts[i].id , st , kills , Cts[i].goal , Cts[i].minLevel , left , active );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|K|X|%d|%s|%s" , Cts[i].id , Cts[i].title , Cts[i].prizeText );
		if ( Cts[i].exp>0 ) wsprintf( msg+lstrlen( msg ) , " + %d%% do nível em EXP" , Cts[i].exp );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|K|S|%d|%s" , Cts[i].id , Cts[i].story );
		SendQuickMessage2( p , msg );
	}
}

static sCT *Find( int id )
{
	for ( int i=0; i<CtCount; i++ ) if ( Cts[i].id==id ) return &Cts[i];
	return NULL;
}

void Contratos_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	sCTCHAR *c;
	if ( !p || !lpChar || !p->smCharInfo.szName[0] || lpChar->lpMasterPlayInfo ) return;
	c = Get( p );
	if ( !c->n ) return;
	CheckLoad();
	int boss = Jornada_IsBoss( lpChar );
	int lv = (int)lpChar->smCharInfo.Level;
	for ( int i=0; i<c->n; i++ ) {
		if ( c->state[i]!=1 ) continue;
		sCT *ct = Find( c->id[i] );
		if ( !ct || lv<ct->lvA || lv>ct->lvB || ( ct->boss && !boss ) || c->kills[i]>=ct->goal || !InMaps( ct , lpChar ) ) continue;
		c->kills[i]++; c->dirty++;
		if ( c->kills[i]>=ct->goal ) {
			char t[200];
			wsprintf( t , "\"%s\" pronto! Volte ao NPC para entregar." , ct->title );
			Notice( p , t );
			Save( c );
		}
	}
	if ( c->dirty>=25 ) Save( c );
}

int Contratos_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !strncmp( szChatCommand , "/contratos_dados " , 17 ) ) { SendNpc( p , atoi( szChatCommand+17 ) ); return TRUE; }
	if ( !strncmp( szChatCommand , "/contrato_aceitar " , 18 ) ) {
		CheckLoad();
		sCT *ct = Find( atoi( szChatCommand+18 ) );
		sCTCHAR *c = Get( p );
		int kills, left;
		if ( !ct ) return TRUE;
		if ( Locked( c , ct ) || StateOf( c , ct , &kills , &left )!=0 ) Notice( p , "Este contrato nao esta disponivel agora." );
		else if ( p->smCharInfo.Level<ct->minLevel ) { char t[100]; wsprintf( t , "Este contrato pede nivel %d." , ct->minLevel ); Notice( p , t ); }
		else if ( ActiveCount( c )>=CT_ACTIVE_MAX ) Notice( p , "Voce ja carrega 3 contratos. Entregue um antes de aceitar outro." );
		else {
			int s = Slot( c , ct->id , 1 );
			if ( s>=0 ) { c->state[s] = 1; c->kills[s] = 0; Save( c ); Notice( p , "Contrato aceito. Cace para cumprir." ); }
		}
		SendNpc( p , ct->npc );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/contrato_entregar " , 19 ) ) {
		CheckLoad();
		sCT *ct = Find( atoi( szChatCommand+19 ) );
		sCTCHAR *c = Get( p );
		if ( !ct ) return TRUE;
		int s = Slot( c , ct->id , 0 );
		if ( s<0 || c->state[s]!=1 ) Notice( p , "Voce nao tem este contrato." );
		else if ( c->kills[s]<ct->goal ) Notice( p , "Ainda faltam monstros para este contrato." );
		else {
			char doc[100], codes[100], note[160], *tok; int q, given = 0;
			wsprintf( doc , "Contrato - %s" , ct->title );
			lstrcpyn( codes , ct->codes , sizeof(codes) );
			for ( tok=strtok( codes , " " ); tok; tok=strtok( NULL , " " ) ) {
				char code[16]; int qty = 1; char *colon = strchr( tok , ':' );
				if ( colon ) { qty = atoi( colon+1 ); *colon = 0; }
				lstrcpyn( code , tok , sizeof(code) );
				for ( q=0; q<qty && q<50; q++ ) {
					if ( rsAddPostBoxItem( p , code , doc ) ) given++;
					else if ( !given ) {		// nothing given yet: the contract stays, to be delivered again
						Notice( p , "O Distribuidor de Itens esta cheio. Retire os itens e entregue de novo." );
						SendNpc( p , ct->npc );
						return TRUE;
					}
				}
			}
			c->state[s] = 2; c->kills[s] = 0; c->next[s] = Today()+ct->repeat;
			Save( c );
			wsprintf( note , "Contrato entregue! %s. Itens no Distribuidor." , ct->prizeText );
			Notice( p , note );
			if ( ct->exp>0 ) Aventura_Give( p , ct->exp , ct->lvB , "contrato" );
			Cartas_On( p , "contrato" , ct->id );
		}
		if ( ct ) SendNpc( p , ct->npc );
		return TRUE;
	}
	return FALSE;
}
