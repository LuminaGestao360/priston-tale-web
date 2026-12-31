// Contratos.cpp - the "Contratos" of the NPCs that used to only talk (Ian, Rucia, Owen, Fraud, Celina...).
// Clicking such an NPC opens a window on the page (site contratos.js); each NPC offers contracts: kill N monsters of a
// level band (optionally only bosses), then hand the contract back for items in the Item Distributor. See contratos.md.
// Config dist/server/Contratos.txt (UTF-8, re-read every 5 minutes), fields separated by "|":
//   npc ID | NAME | opening speech
//   contrato ID | NPC | MINLEVEL | MONSTER LEVEL A-B | BOSSES ONLY 0/1 | KILLS | REPEAT DAYS (0 = once) | TITLE | STORY | PRIZE TEXT | CODE[:QTY] CODE...
//       | AFTER (optional: only offered once this contract was delivered, 0 = always) | MAPS (optional: only kills there count, stage file names, "a,b")
//       | EXP (optional: % of the level, Aventura.cpp; a character above the band's B gets the share of level B)
//       | TIPO (optional) | FALAS (optional, one for each place or clue: "a; b; c") | ESCOLHA (optional: "text 1 / text 2 / CODES of 2")
//   AFTER may be "ID:1" or "ID:2": only for who made that choice in contract ID.
//   TIPO: empty = kill. "achar": KILLS places to reach, one after the other. "pista P": KILLS clues left by the monsters
//   (P% of them), and then the place they point to. "levar N": hand it to NPC N. "defender": hold a place for KILLS
//   seconds. "duelo *Monster = Name": who waits at a place. Missoes.cpp lives them.
//   lugar NPC | MAP | X | Z | WHERE     where an NPC stands, for "Ir" on the page and for who receives a "levar"
//   fala NPC | ID or ID:CHOICE | TEXT   the NPC's opening once that contract was delivered; the last that fits wins
// Character file DataServer\Contratos\<hash>\<name>.txt: one line per contract "ID state kills nextDay"
//   (state 1 = accepted, 2 = delivered, and then kills = the choice; a repeating contract is offered again from nextDay).
// Page protocol (answer to "/contratos_dados NPC", NPC 0 = what he carries; "/contrato_aceitar ID", "/contrato_entregar ID
// [CHOICE]", "/contrato_largar ID"):
//   #PTDAILY|K|N|npc|name|speech
//   #PTDAILY|K|C|id|state|kills|goal|minLevel|daysLeft|activeCount     state 0 offer, 1 active, 2 delivered
//   #PTDAILY|K|X|id|title|prizeText
//   #PTDAILY|K|S|id|story
//   #PTDAILY|K|T|id|kind;npc;who receives;field;choice made;from level;to level;bosses only;map to hunt in|option 1|option 2      after S
//   #PTDAILY|K|L|npc|field;x;z|name|where                              where that NPC stands
//   #PTDAILY|K|P|id|step|text                                          what the place or clue number step said
//   #PTDAILY|K|V|npc|how many|field;x;z|name|where|one of them            with NPC 0: who has something new for his level
//   #PTDAILY|K|R|npc|field;x;z|name|where|title|state                  with NPC 0: a mission that comes back and he can do now: 0 to accept, 1 carried
//   #PTDAILY|K|M|text                                                  notice
//   #PTDAILY|K|Z|npc                                                   end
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
#include "Guarda.h"
#include "Contratos.h"

int Jornada_IsBoss( smCHAR *lpChar );		// Jornada.cpp: bosses by class or by the map's boss list

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern void Plain( const char *in , char *out , int max );		// Masmorras.cpp
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
void Oferenda_AddLemb( const char *szID , int add );			// Oferenda.cpp
int Aura_IsGm( rsPLAYINFO *p );									// Aura.cpp

#define CT_TALKS 96
#define CT_ROUND 10			// levels over its monsters at which a round is no longer told
#define CT_FRESH 25			// levels a mission stays in the list of the new ones
#define CT_NEAR 900			// how near its NPC a "levar" is handed in

struct sCTNPC { int id; char name[32]; char speech[190]; int field, x, z; char where[60]; };
struct sCTTALK { int npc, id, pick; char text[190]; };
static sCTNPC Npcs[CT_NPCS]; static int NpcCount = 0;
static sCTTALK Talks[CT_TALKS]; static int TalkCount = 0;
sCT Cts[CT_MAX]; int CtCount = 0;
static DWORD dwLoaded = 0; static int Loaded = 0;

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

static sCTNPC *NpcOf( int id )
{
	for ( int i=0; i<NpcCount; i++ ) if ( Npcs[i].id==id ) return &Npcs[i];
	return NULL;
}

// "Forest\\Fore-1.ase" is the map "fore-1"
static int IsMap( const char *szName , const char *map , int n )
{
	const char *b = szName; int len = 0;
	for ( const char *p=b; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[len] && b[len]!='.' ) len++;
	return n==len && !_strnicmp( map , b , n );
}

static int FieldOf( const char *map , int n )
{
	for ( int i=0; n>0 && i<FIELD_MAX; i++ ) if ( IsMap( sField[i].szName , map , n ) ) return sField[i].FieldCode;
	return -1;
}

int Missoes_Field( sCT *ct )
{
	int n = 0;
	while ( ct->maps[n] && ct->maps[n]!=',' ) n++;
	return FieldOf( ct->maps , n );
}

// "achar", "pista 12", "levar 28", "defender", "duelo Zombie = Capitao Orlan"
static void Kind( sCT *c , char *s )
{
	c->kind = CT_KILL;
	if ( !strncmp( s , "achar" , 5 ) ) c->kind = CT_FIND;
	else if ( !strncmp( s , "pista" , 5 ) ) { c->kind = CT_CLUE; c->arg = atoi( s+5 ); if ( c->arg<1 ) c->arg = 10; c->goal++; }		// the place counts too
	else if ( !strncmp( s , "levar" , 5 ) ) { c->kind = CT_CARRY; c->arg = atoi( s+5 ); c->goal = 1; }
	else if ( !strncmp( s , "defender" , 8 ) ) c->kind = CT_HOLD;
	else if ( !strncmp( s , "duelo" , 5 ) ) {
		char *eq = strchr( s , '=' );
		c->kind = CT_DUEL; c->goal = 1;
		if ( eq ) { *eq = 0; lstrcpyn( c->foeName , Trim( eq+1 ) , sizeof(c->foeName) ); }
		s = Trim( s+5 );
		lstrcpyn( c->foe , s , sizeof(c->foe) );
	}
}

static void Choice( sCT *c , char *s )
{
	char *b = strchr( s , '/' ), *d = b ? strchr( b+1 , '/' ) : NULL;
	if ( !d ) return;
	*b = 0; *d = 0;
	lstrcpyn( c->opt[0] , Trim( s ) , sizeof(c->opt[0]) );
	lstrcpyn( c->opt[1] , Trim( b+1 ) , sizeof(c->opt[1]) );
	lstrcpyn( c->codesB , Trim( d+1 ) , sizeof(c->codesB) );
	c->choice = 1;
}

static void AfterOf( const char *s , int *id , int *pick )
{
	const char *d = strchr( s , ':' );
	*id = atoi( s ); *pick = d ? atoi( d+1 ) : 0;
}

void Contratos_CheckLoad()
{
	static char line[3000]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	NpcCount = 0; CtCount = 0; TalkCount = 0;
	fp = fopen( "Contratos.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *f[17]; int n;
		if ( !strncmp( line , "npc " , 4 ) && NpcCount<CT_NPCS ) {
			n = Split( line+4 , f , 3 );
			if ( n>=3 ) { ZeroMemory( &Npcs[NpcCount] , sizeof(sCTNPC) ); Npcs[NpcCount].field = -1; Npcs[NpcCount].id = atoi( f[0] ); lstrcpyn( Npcs[NpcCount].name , f[1] , 32 ); lstrcpyn( Npcs[NpcCount].speech , f[2] , 190 ); NpcCount++; }
		}
		else if ( !strncmp( line , "lugar " , 6 ) ) {
			n = Split( line+6 , f , 5 );
			sCTNPC *w = NpcOf( atoi( f[0] ) );
			if ( n>=5 && w ) { w->field = FieldOf( f[1] , lstrlen( f[1] ) ); w->x = atoi( f[2] ); w->z = atoi( f[3] ); lstrcpyn( w->where , f[4] , sizeof(w->where) ); }
		}
		else if ( !strncmp( line , "fala " , 5 ) && TalkCount<CT_TALKS ) {
			n = Split( line+5 , f , 3 );
			if ( n>=3 ) { Talks[TalkCount].npc = atoi( f[0] ); AfterOf( f[1] , &Talks[TalkCount].id , &Talks[TalkCount].pick ); lstrcpyn( Talks[TalkCount].text , f[2] , 190 ); TalkCount++; }
		}
		else if ( !strncmp( line , "contrato " , 9 ) && CtCount<CT_MAX ) {
			n = Split( line+9 , f , 17 );
			if ( n>=11 ) {
				sCT *c = &Cts[CtCount];
				ZeroMemory( c , sizeof(sCT) );
				c->id = atoi( f[0] ); c->npc = atoi( f[1] ); c->minLevel = atoi( f[2] );
				c->lvA = atoi( f[3] ); c->lvB = c->lvA;
				{ char *d = strchr( f[3] , '-' ); if ( d ) c->lvB = atoi( d+1 ); }
				c->boss = atoi( f[4] ); c->goal = atoi( f[5] ); c->repeat = atoi( f[6] );
				if ( c->goal<1 ) c->goal = 1;
				lstrcpyn( c->title , f[7] , 40 ); lstrcpyn( c->story , f[8] , 200 );
				lstrcpyn( c->prizeText , f[9] , 80 ); lstrcpyn( c->codes , f[10] , 100 );
				if ( n>11 ) AfterOf( f[11] , &c->after , &c->afterPick );
				lstrcpyn( c->maps , n>12 ? f[12] : "" , sizeof(c->maps) );
				c->exp = n>13 ? atoi( f[13] ) : 0;
				if ( n>14 ) Kind( c , f[14] );
				if ( n>15 ) lstrcpyn( c->steps , f[15] , sizeof(c->steps) );
				if ( n>16 ) Choice( c , f[16] );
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

void Contratos_Save( sCTCHAR *c )
{
	char szFile[128]; FILE *fp;
	CharFile( c->name , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	for ( int i=0; i<c->n; i++ ) if ( c->state[i] ) fprintf( fp , "%d %d %d %d\n" , c->id[i] , c->state[i] , c->kills[i] , c->next[i] );
	if ( c->marks[0] || c->marks[1] ) fprintf( fp , "%d 3 %d %d\n" , CT_MARKS_ID , (int)c->marks[0] , (int)c->marks[1] );
	Guarda_Fechar( fp , szFile );
	c->dirty = 0;
}

void Contratos_SaveAll()
{
	for ( int i=0; i<CT_CACHE; i++ ) if ( Cache[i].name[0] && Cache[i].dirty ) Contratos_Save( &Cache[i] );
}

// Guarda.cpp: the character was deleted
void Contratos_Forget( const char *szName )
{
	for ( int i=0; i<CT_CACHE; i++ ) if ( !lstrcmpi( Cache[i].name , szName ) ) ZeroMemory( &Cache[i] , sizeof(Cache[i]) );
}

sCTCHAR *Contratos_Get( rsPLAYINFO *p )
{
	char szFile[128]; FILE *fp; sCTCHAR *c;
	for ( int i=0; i<CT_CACHE; i++ ) if ( lstrcmpi( Cache[i].name , p->smCharInfo.szName )==0 ) return &Cache[i];
	c = &Cache[CacheNext]; CacheNext = ( CacheNext+1 )%CT_CACHE;
	if ( c->name[0] && c->dirty ) Contratos_Save( c );
	ZeroMemory( c , sizeof(sCTCHAR) );
	lstrcpyn( c->name , p->smCharInfo.szName , sizeof(c->name) );
	CharFile( c->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		int v[4];
		while ( fscanf( fp , "%d %d %d %d" , &v[0] , &v[1] , &v[2] , &v[3] )==4 ) {
			if ( v[0]==CT_MARKS_ID ) { c->marks[0] = (unsigned)v[2]; c->marks[1] = (unsigned)v[3]; continue; }
			if ( c->n>=CT_MAX ) continue;
			c->id[c->n] = v[0]; c->state[c->n] = v[1]; c->kills[c->n] = v[2]; c->next[c->n] = v[3]; c->n++;
			sCT *ct = v[1]==1 ? Contratos_Find( v[0] ) : NULL;			// accepted when it still was a hunt
			if ( ct && ct->kind==CT_CARRY ) c->kills[c->n-1] = ct->goal;
		}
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
	return ct->after && ( s<0 || c->state[s]!=2 || ( ct->afterPick && c->kills[s]!=ct->afterPick ) );
}

// is it one of the contract's maps ("fore-3,o_fore-3"; empty = anywhere)
int Contratos_InMaps( sCT *ct , STG_AREA *a )
{
	if ( !ct->maps[0] ) return TRUE;
	if ( !a || !a->lpField ) return FALSE;
	for ( char *m=ct->maps; *m; ) {
		int n = 0;
		while ( m[n] && m[n]!=',' ) n++;
		if ( IsMap( a->lpField->szName , m , n ) ) return TRUE;
		m += n; if ( *m ) m++;
	}
	return FALSE;
}

static int ActiveCount( sCTCHAR *c )
{
	int n = 0;
	for ( int i=0; i<c->n; i++ ) if ( c->state[i]==1 && Contratos_Find( c->id[i] ) ) n++;		// (one taken out of the file holds no place)
	return n;
}

void Contratos_Notice( rsPLAYINFO *p , const char *text )
{
	char msg[260];
	wsprintf( msg , "#PTDAILY|K|M|%s" , text );
	SendQuickMessage2( p , msg );
	char plain[200];
	Plain( text , plain , sizeof(plain) );		// the page reads UTF-8, the game chat does not
	wsprintf( msg , "> Contrato: %s" , plain );
	SendQuickMessage2( p , msg );
}

sCT *Contratos_Find( int id )
{
	for ( int i=0; i<CtCount; i++ ) if ( Cts[i].id==id ) return &Cts[i];
	return NULL;
}

// the text of place or clue number step (from 0)
static int StepText( sCT *ct , int step , char *out , int size )
{
	char *b = ct->steps;
	for ( ; step>0 && b; step-- ) { b = strchr( b , ';' ); if ( b ) b++; }
	if ( !b ) return FALSE;
	while ( *b==' ' ) b++;
	int n = 0;
	while ( b[n] && b[n]!=';' && n<size-1 ) { out[n] = b[n]; n++; }
	out[n] = 0;
	return n>0;
}

static const char *Speech( sCTCHAR *c , sCTNPC *w )
{
	const char *text = w->speech;
	for ( int i=0; i<TalkCount; i++ ) if ( Talks[i].npc==w->id ) {
		int s = Slot( c , Talks[i].id , 0 );
		if ( s>=0 && c->state[s]==2 && ( !Talks[i].pick || c->kills[s]==Talks[i].pick ) ) text = Talks[i].text;
	}
	return text;
}

static int Receiver( sCT *ct ) { return ct->kind==CT_CARRY ? ct->arg : ct->npc; }

static void SendOne( rsPLAYINFO *p , sCTCHAR *c , sCT *ct , int npc , int active )
{
	char msg[260], text[200];
	int kills, left, st = StateOf( c , ct , &kills , &left ), s = Slot( c , ct->id , 0 );
	wsprintf( msg , "#PTDAILY|K|C|%d|%d|%d|%d|%d|%d|%d" , ct->id , st , kills , ct->goal , ct->minLevel , left , active );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|K|X|%d|%s|%s" , ct->id , ct->title , ct->prizeText );
	int worth = Aventura_Worth( p , ct->exp , ct->lvB );		// what it is really worth to this character
	if ( worth>=100 ) wsprintf( msg+lstrlen( msg ) , u8" + %d%% do seu nível em EXP" , worth/100 );
	else if ( worth>0 ) lstrcat( msg , u8" + um pouco de EXP" );
	else if ( ct->exp>0 && st!=2 && Aventura_NeedsClass( p ) ) lstrcat( msg , u8". Sem EXP até a 3ª mudança de classe" );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|K|S|%d|%s" , ct->id , ct->story );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|K|T|%d|%d;%d;%d;%d;%d;%d;%d;%d;%d|%s|%s" , ct->id , ct->kind , ct->npc , Receiver( ct ) , Missoes_Field( ct ) , st==2 && s>=0 ? c->kills[s] : 0 ,
		ct->lvA , ct->lvB , ct->boss , st<2 && ct->minLevel<=(int)p->smCharInfo.Level ? Missoes_Where( p , ct ) : -1 , ct->opt[0] , ct->opt[1] );
	SendQuickMessage2( p , msg );
	if ( st ) for ( int i=0; i<( st==2 ? ct->goal : kills ) && StepText( ct , i , text , sizeof(text) ); i++ ) {
		wsprintf( msg , "#PTDAILY|K|P|%d|%d|%s" , ct->id , i , text );
		SendQuickMessage2( p , msg );
	}
	sCTNPC *w = st==1 ? NpcOf( Receiver( ct ) ) : NULL;
	if ( w && w->where[0] ) {
		wsprintf( msg , "#PTDAILY|K|L|%d|%d;%d;%d|%s|%s" , w->id , w->field , w->x , w->z , w->name , w->where );
		SendQuickMessage2( p , msg );
	}
}

// with NPC 0: who has something new for his level, and where
static void SendOffers( rsPLAYINFO *p , sCTCHAR *c )
{
	char msg[260]; int lv = p->smCharInfo.Level;
	for ( int k=0; k<NpcCount; k++ ) {
		sCTNPC *w = &Npcs[k]; sCT *first = NULL; int n = 0, kills, left;
		if ( w->field<0 ) continue;
		for ( int i=0; i<CtCount; i++ ) {
			sCT *ct = &Cts[i];
			if ( ct->npc!=w->id || ct->repeat || ct->minLevel>lv || ct->minLevel<lv-CT_FRESH || Locked( c , ct ) || StateOf( c , ct , &kills , &left ) ) continue;
			n++;
			if ( !first || ct->minLevel>first->minLevel ) first = ct;
		}
		if ( !n ) continue;
		wsprintf( msg , "#PTDAILY|K|V|%d|%d|%d;%d;%d|%s|%s|%s" , w->id , n , w->field , w->x , w->z , w->name , w->where , first->title );
		SendQuickMessage2( p , msg );
	}
	// the rounds: those that come back, while the band of their monsters still is of his level
	for ( int i=0; i<CtCount; i++ ) {
		sCT *ct = &Cts[i]; int kills, left, st; sCTNPC *w = NpcOf( ct->npc );
		if ( !ct->repeat || !w || w->field<0 || ct->minLevel>lv || ct->lvB+CT_ROUND<lv || Locked( c , ct ) ) continue;
		st = StateOf( c , ct , &kills , &left );
		if ( st==2 ) continue;
		wsprintf( msg , "#PTDAILY|K|R|%d|%d;%d;%d|%s|%s|%s|%d" , w->id , w->field , w->x , w->z , w->name , w->where , ct->title , st );
		SendQuickMessage2( p , msg );
	}
}

// After a delivery: the chapter that it opened, unless the prize's own words already say who comes next
static void TellNext( rsPLAYINFO *p , sCTCHAR *c , sCT *done )
{
	char t[200];
	if ( strstr( done->prizeText , "Agora" ) || strstr( done->prizeText , "fale com" ) || strstr( done->prizeText , "Fale com" ) ) return;
	for ( int i=0; i<CtCount; i++ ) {
		sCT *ct = &Cts[i]; int kills, left; sCTNPC *w = NpcOf( ct->npc );
		if ( ct->after!=done->id || ct->repeat || !w || Locked( c , ct ) || StateOf( c , ct , &kills , &left ) ) continue;
		if ( ct->minLevel>(int)p->smCharInfo.Level ) wsprintf( t , u8"A história continua no nível %d, com %s%s%s." , ct->minLevel , w->name , w->where[0] ? ", em " : "" , w->where );
		else wsprintf( t , u8"A história continua: fale com %s%s%s." , w->name , w->where[0] ? ", em " : "" , w->where );
		Contratos_Notice( p , t );
		return;
	}
}

static void SendNpc( rsPLAYINFO *p , int npc )
{
	char msg[260]; sCTCHAR *c;
	if ( !p->lpsmSock ) return;
	Contratos_CheckLoad();
	c = Contratos_Get( p );
	sCTNPC *w = NpcOf( npc );
	if ( w ) wsprintf( msg , "#PTDAILY|K|N|%d|%s|%s" , npc , w->name , Speech( c , w ) );
	else if ( !npc ) wsprintf( msg , u8"#PTDAILY|K|N|0|Minhas missões|" );
	if ( w || !npc ) SendQuickMessage2( p , msg );
	int active = ActiveCount( c );
	for ( int i=0; i<CtCount; i++ ) {
		int s = Slot( c , Cts[i].id , 0 ), on = s>=0 && c->state[s]==1;
		if ( npc ? ( Cts[i].npc==npc && !Locked( c , &Cts[i] ) ) || ( on && Receiver( &Cts[i] )==npc ) : on ) SendOne( p , c , &Cts[i] , npc , active );
	}
	if ( !npc ) SendOffers( p , c );
	wsprintf( msg , "#PTDAILY|K|Z|%d" , npc );
	SendQuickMessage2( p , msg );
}

// one more place, clue or deed of a contract that is not plain killing
void Contratos_Step( rsPLAYINFO *p , sCTCHAR *c , int slot , sCT *ct )
{
	char t[240], text[200];
	if ( c->kills[slot]>=ct->goal ) return;
	if ( ct->kind==CT_HOLD ) c->kills[slot] = ct->goal;
	else c->kills[slot]++;
	Contratos_Save( c );
	int step = ct->kind==CT_HOLD ? 0 : c->kills[slot]-1;
	if ( StepText( ct , step , text , sizeof(text) ) ) {
		wsprintf( t , "#PTDAILY|K|P|%d|%d|%s" , ct->id , step , text );
		SendQuickMessage2( p , t );
		Contratos_Notice( p , text );
	}
	if ( c->kills[slot]<ct->goal ) return;
	sCTNPC *w = NpcOf( Receiver( ct ) );
	wsprintf( t , "\"%s\" pronto! Volte e fale com %s." , ct->title , w ? w->name : "quem pediu" );
	Contratos_Notice( p , t );
}

void Contratos_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	sCTCHAR *c;
	if ( !p || !lpChar || !p->smCharInfo.szName[0] || lpChar->lpMasterPlayInfo ) return;
	c = Contratos_Get( p );
	if ( !c->n ) return;
	Contratos_CheckLoad();
	int boss = Jornada_IsBoss( lpChar );
	int lv = (int)lpChar->smCharInfo.Level;
	for ( int i=0; i<c->n; i++ ) {
		if ( c->state[i]!=1 ) continue;
		sCT *ct = Contratos_Find( c->id[i] );
		if ( !ct || lv<ct->lvA || lv>ct->lvB || ( ct->boss && !boss ) || c->kills[i]>=ct->goal || !Contratos_InMaps( ct , (STG_AREA *)lpChar->lpExt1 ) ) continue;
		if ( ct->kind==CT_CLUE ) { if ( c->kills[i]<ct->goal-1 && Missoes_Clue( p , ct , c->kills[i] ) ) Contratos_Step( p , c , i , ct ); continue; }
		if ( ct->kind ) continue;
		c->kills[i]++; c->dirty++;
		if ( c->kills[i]>=ct->goal ) {
			char t[200];
			wsprintf( t , "\"%s\" pronto! Volte ao NPC para entregar." , ct->title );
			Contratos_Notice( p , t );
			Contratos_Save( c );
		}
	}
	if ( c->dirty>=25 ) Contratos_Save( c );
}

static int AtNpc( rsPLAYINFO *p , int npc )
{
	sCTNPC *w = NpcOf( npc );
	if ( !w || w->field<0 ) return TRUE;		// not written where: his window is enough
	if ( (int)p->Position.Area!=w->field ) return FALSE;
	int dx = ( p->Position.x>>FLOATNS )-w->x, dz = ( p->Position.z>>FLOATNS )-w->z;
	return abs( dx )<CT_NEAR && abs( dz )<CT_NEAR;
}

int Contratos_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( !strncmp( szChatCommand , "/contratos_dados " , 17 ) ) { int npc = atoi( szChatCommand+17 ); SendNpc( p , npc ); if ( !npc ) Missoes_Forget( p ); return TRUE; }
	if ( !strncmp( szChatCommand , "/contrato_aceitar " , 18 ) ) {
		Contratos_CheckLoad();
		sCT *ct = Contratos_Find( atoi( szChatCommand+18 ) );
		sCTCHAR *c = Contratos_Get( p );
		int kills, left;
		if ( !ct ) return TRUE;
		if ( Locked( c , ct ) || StateOf( c , ct , &kills , &left )!=0 ) Contratos_Notice( p , u8"Este contrato não está disponível agora." );
		else if ( p->smCharInfo.Level<ct->minLevel ) { char t[100]; wsprintf( t , u8"Este contrato pede nível %d." , ct->minLevel ); Contratos_Notice( p , t ); }
		else if ( ActiveCount( c )>=CT_ACTIVE_MAX ) Contratos_Notice( p , u8"Você já carrega 3 contratos. Entregue um antes de aceitar outro." );
		else {
			int s = Slot( c , ct->id , 1 );
			static const char *say[] = { "Contrato aceito. Cace para cumprir." , "Aceito. Siga o sinal no mapa e procure o lugar." , "Aceito. Os monstros guardam as pistas." ,
				"Aceito. Leve com cuidado a quem espera." , u8"Aceito. Vá até o lugar marcado e não saia dele." , u8"Aceito. Ele espera no lugar marcado. Vá preparado." };
			if ( s>=0 ) { c->state[s] = 1; c->kills[s] = ct->kind==CT_CARRY ? ct->goal : 0; Contratos_Save( c ); Contratos_Notice( p , say[ct->kind] ); }
		}
		SendNpc( p , ct->npc );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/contrato_largar " , 17 ) ) {
		sCTCHAR *c = Contratos_Get( p );
		int s = Slot( c , atoi( szChatCommand+17 ) , 0 );
		if ( s>=0 && c->state[s]==1 ) { c->state[s] = 0; c->kills[s] = 0; Contratos_Save( c ); Contratos_Notice( p , "Contrato largado. Ele continua com quem ofereceu." ); }
		SendNpc( p , 0 );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/contrato_gm " , 13 ) ) {		// a GM's rehearsal: accepted and one step ahead, whatever its level or place in the story
		if ( !Aura_IsGm( p ) ) return FALSE;
		Contratos_CheckLoad();
		sCT *ct = Contratos_Find( atoi( szChatCommand+13 ) );
		sCTCHAR *c = Contratos_Get( p );
		int s = ct ? Slot( c , ct->id , 1 ) : -1;
		if ( s<0 ) return TRUE;
		if ( c->state[s]!=1 ) { c->state[s] = 1; c->kills[s] = ct->kind==CT_CARRY ? ct->goal : 0; Contratos_Save( c ); }
		else if ( ct->kind ) Contratos_Step( p , c , s , ct );
		else { c->kills[s] = ct->goal; Contratos_Save( c ); }
		SendNpc( p , 0 );
		return TRUE;
	}
	if ( !strncmp( szChatCommand , "/contrato_entregar " , 19 ) ) {
		Contratos_CheckLoad();
		int id = 0, pick = 0;
		sscanf( szChatCommand+19 , "%d %d" , &id , &pick );
		sCT *ct = Contratos_Find( id );
		sCTCHAR *c = Contratos_Get( p );
		if ( !ct ) return TRUE;
		int s = Slot( c , ct->id , 0 );
		if ( s<0 || c->state[s]!=1 ) Contratos_Notice( p , u8"Você não tem este contrato." );
		else if ( c->kills[s]<ct->goal ) Contratos_Notice( p , ct->kind ? u8"Este contrato ainda não está pronto." : "Ainda faltam monstros para este contrato." );
		else if ( ct->kind==CT_CARRY && !AtNpc( p , ct->arg ) ) Contratos_Notice( p , u8"Isto se entrega em mãos. Vá até quem espera." );
		else if ( ct->choice && pick!=1 && pick!=2 ) Contratos_Notice( p , "Escolha um dos dois caminhos." );
		else {
			char doc[100], codes[100], note[160], *tok; int q;
			wsprintf( doc , "Contrato - %s" , ct->title );
			lstrcpyn( codes , ct->choice && pick==2 && ct->codesB[0] ? ct->codesB : ct->codes , sizeof(codes) );
			int items = 0;
			for ( tok=strtok( codes , " " ); tok; tok=strtok( NULL , " " ) ) {
				char code[16]; int qty = 1; char *colon = strchr( tok , ':' );
				if ( colon ) { qty = atoi( colon+1 ); *colon = 0; }
				lstrcpyn( code , tok , sizeof(code) );
				if ( !lstrcmpi( code , "LEMBRANCAS" ) ) { Oferenda_AddLemb( p->szID , qty ); continue; }
				for ( q=0; q<qty && q<50; q++ ) {
					Premio_Dar( p , code , doc ); items = 1;
				}
			}
			c->state[s] = 2; c->kills[s] = ct->choice ? pick : 0; c->next[s] = Today()+ct->repeat;
			Contratos_Save( c );
			wsprintf( note , "Contrato entregue! %s.%s" , ct->prizeText , items ? " Itens no Distribuidor." : "" );
			Contratos_Notice( p , note );
			if ( ct->exp>0 ) Aventura_Give( p , ct->exp , ct->lvB , "contrato" );
			Cartas_On( p , "contrato" , ct->id );
			TellNext( p , c , ct );
		}
		SendNpc( p , Receiver( ct ) );
		return TRUE;
	}
	return FALSE;
}
