// Jornada.cpp - "A Mare do Esquecimento": chapters of hunting maps with Bronze / Silver / Gold seals.
// See jornada.md. Server side only.
//
// The server counts, per character, the monsters killed on each map of the Jornada (every monster
// counts, at any level; bosses also count as bosses). Reaching a map's limits gives its seals; a chapter
// is concluded when every map of it has Bronze, and mastered when every map has Gold. The prizes of a
// chapter go to the account's Item Distributor (rsAddPostBoxItem), like the daily chests.
//
// Chapters, maps, limits and prizes come from "Jornada.txt" in the server folder (UTF-8), read again
// every 5 minutes, so they can be changed without compiling or restarting. Progress is kept in
// DataServer\Jornada\<nn>\<character>.txt.
//
// The game page's Jornada window (site jornada.js) gets the data through the missions request
// (/diarias_dados, Daily.cpp): after the daily line, Jornada_SendData whispers lines that start with
// "#PTDAILY|J|", which the web client hands to the page (netplay.cpp). Each line has fewer than 8
// "|" fields, so an older missions window (daily.js) ignores them.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"
#include "Chama.h"
#include "Guarda.h"
#include "Titulo.h"
#include "AsaConta.h"

#define JOR_CAP_MAX		16
#define JOR_MAP_MAX		96
#define JOR_PRIZE_MAX	160
#define JOR_KEYS		4
#define JOR_KILL_MAX	9999999
#define JOR_QTY_MAX		20
#define JOR_PASSE_DAYS	7		// free days of the Passe on mastering a chapter

struct sJORCAP {
	int num;
	char name[64];
	char levels[48];
	char story[220];
};
struct sJORMAP {
	int cap;						// index in Caps
	char key[JOR_KEYS][32];			// stage names (file name without folder and extension); key[0] names the record
	char name[64];
	int need[3];					// monsters for Bronze, Silver, Gold
	int boss[3];					// bosses for Bronze, Silver, Gold
};
struct sJORPRIZE {
	int cap;
	int gold;						// 0 = on concluding (all Bronze), 1 = on mastering (all Gold)
	char code[32];					// item name in GameServer\OpenItem, TITULO or LEMBRANCAS
	int qty;						// CODE*N in the file: how many (1 without it)
	char label[96];
};

static sJORCAP Caps[JOR_CAP_MAX];
static sJORMAP Maps[JOR_MAP_MAX];
static sJORPRIZE Prizes[JOR_PRIZE_MAX];
static int CapCount = 0, MapCount = 0, PrizeCount = 0;
static int Loaded = 0;
static DWORD dwLoaded = 0;

// one character's progress
struct sJORREC { char key[32]; int kills, bosses, seal; };
struct sJORPLAYER {
	int firstSeal;					// the "Primeiro Selo" notice was given
	int recCount;
	sJORREC rec[JOR_MAP_MAX];
	int capDone[JOR_CAP_MAX][3];	// [n] = chapter number, concluded, mastered
	int capCount;
};

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int Vip_AddFreeDays( rsPLAYINFO *p , int days , const char *szWhy );		// Vip.cpp
void Oferenda_AddLemb( const char *szID , int add );		// Oferenda.cpp

static const char *SealName[4] = { "", "Bronze", "Prata", "Ouro" };

// ---------- text helpers ----------

static char *Trim( char *s )
{
	char *e;
	while ( *s==' ' || *s=='\t' ) s++;
	e = s + lstrlen( s );
	while ( e>s && ( e[-1]==' ' || e[-1]=='\t' || e[-1]=='\r' || e[-1]=='\n' ) ) *--e = 0;
	return s;
}

// splits "a | b | c" in place; returns the number of parts
static int Split( char *s , char **part , int max , char sep )
{
	int n = 0;
	while ( n<max ) {
		char *p = strchr( s , sep );
		part[n++] = s;
		if ( !p ) break;
		*p = 0; s = p+1;
	}
	for ( int i=0; i<n; i++ ) part[i] = Trim( part[i] );
	return n;
}

// the wire uses | and ; as separators
static void Clean( char *s )
{
	for ( ; *s; s++ ) if ( *s=='|' || *s==';' ) *s = ',';
}

// chat lines: the game's chat font has no UTF-8, so accented letters become plain ones
static void Ascii( const char *src , char *dst , int size )
{
	static const char *from = "\xa0\xa1\xa2\xa3\xa4\xa7\xa8\xa9\xaa\xab\xac\xad\xae\xaf\xb2\xb3\xb4\xb5\xb6\xb9\xba\xbb\xbc\x80\x81\x82\x83\x87\x89\x8a\x8d\x93\x94\x95\x9a\x9c";
	static const char *to   = "aaaaaceeeeiiiiooooouuuuAAAACEEIOOOUU";
	int n = 0;
	while ( *src && n<size-1 ) {
		unsigned char c = (unsigned char)*src;
		if ( c==0xC3 && src[1] ) {
			const char *p = strchr( from , src[1] );
			dst[n++] = ( p && src[1] ) ? to[p-from] : '?';
			src += 2;
		}
		else if ( c>=0x80 ) {		// other UTF-8: skip the whole letter
			src++;
			while ( ( (unsigned char)*src & 0xC0 )==0x80 ) src++;
		}
		else dst[n++] = *src++;
	}
	dst[n] = 0;
}

// ---------- Jornada.txt ----------
//   capitulo NUM | NAME | LEVELS | STORY
//   mapa KEY[,KEY...] | NAME | BRONZE SILVER GOLD | BOSS_BRONZE BOSS_SILVER BOSS_GOLD
//   premio concluir|ouro CODE[*N] | LABEL      (CODE = item in GameServer\OpenItem, TITULO or LEMBRANCAS)
// "mapa" and "premio" lines belong to the "capitulo" above them. Lines starting with // or # are ignored.
static void Load()
{
	FILE *fp; char line[512];
	dwLoaded = dwPlayServTime; Loaded = 1;
	CapCount = MapCount = PrizeCount = 0;
	fp = fopen( "Jornada.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *s = Trim( line ), *part[6]; int n;
		if ( (unsigned char)s[0]==0xEF && (unsigned char)s[1]==0xBB && (unsigned char)s[2]==0xBF ) s += 3;	// UTF-8 mark
		if ( !s[0] || s[0]=='/' || s[0]=='#' ) continue;
		if ( !_strnicmp( s , "capitulo " , 9 ) && CapCount<JOR_CAP_MAX ) {
			sJORCAP *c = &Caps[CapCount];
			n = Split( s+9 , part , 4 , '|' );
			ZeroMemory( c , sizeof(sJORCAP) );
			c->num = atoi( part[0] );
			if ( c->num<=0 ) continue;
			if ( n>1 ) lstrcpyn( c->name , part[1] , sizeof(c->name) );
			if ( n>2 ) lstrcpyn( c->levels , part[2] , sizeof(c->levels) );
			if ( n>3 ) lstrcpyn( c->story , part[3] , sizeof(c->story) );
			Clean( c->name ); Clean( c->levels ); Clean( c->story );
			CapCount++;
		}
		else if ( !_strnicmp( s , "mapa " , 5 ) && CapCount>0 && MapCount<JOR_MAP_MAX ) {
			sJORMAP *m = &Maps[MapCount]; char *keys[JOR_KEYS]; int k;
			n = Split( s+5 , part , 4 , '|' );
			if ( n<3 ) continue;
			ZeroMemory( m , sizeof(sJORMAP) );
			m->cap = CapCount-1;
			k = Split( part[0] , keys , JOR_KEYS , ',' );
			for ( int i=0; i<k; i++ ) lstrcpyn( m->key[i] , keys[i] , sizeof(m->key[i]) );
			lstrcpyn( m->name , part[1] , sizeof(m->name) );
			Clean( m->name );
			sscanf( part[2] , "%d %d %d" , &m->need[0] , &m->need[1] , &m->need[2] );
			if ( n>3 ) sscanf( part[3] , "%d %d %d" , &m->boss[0] , &m->boss[1] , &m->boss[2] );
			if ( !m->key[0][0] || m->need[0]<=0 ) continue;
			for ( int i=1; i<3; i++ ) if ( m->need[i]<m->need[i-1] ) m->need[i] = m->need[i-1];
			MapCount++;
		}
		else if ( !_strnicmp( s , "premio " , 7 ) && CapCount>0 && PrizeCount<JOR_PRIZE_MAX ) {
			sJORPRIZE *p = &Prizes[PrizeCount]; char kind[32], code[32];
			n = Split( s+7 , part , 2 , '|' );
			if ( sscanf( part[0] , "%31s %31s" , kind , code )!=2 ) continue;
			ZeroMemory( p , sizeof(sJORPRIZE) );
			p->cap = CapCount-1;
			p->gold = ( lstrcmpi( kind , "ouro" )==0 );
			char *star = strchr( code , '*' );
			p->qty = 1;
			if ( star ) { *star = 0; p->qty = atoi( star+1 ); if ( p->qty<1 ) p->qty = 1; }
			lstrcpyn( p->code , code , sizeof(p->code) );
			lstrcpyn( p->label , n>1 ? part[1] : code , sizeof(p->label) );
			Clean( p->label );
			PrizeCount++;
		}
	}
	fclose( fp );
}

static void CheckLoad()
{
	if ( !Loaded || (dwPlayServTime-dwLoaded)>300000 ) Load();
}

// ---------- the character's file ----------

static void PlayerFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0; const char *p;
	for ( p=szName; *p && n<32; p++ ) {
		unsigned char c = (unsigned char)*p;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Jornada" , NULL );
	wsprintf( szFile , "DataServer\\Jornada\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Jornada\\%02d\\%s.txt" , h%100 , name );
}

static void PlayerLoad( const char *szName , sJORPLAYER *pl )
{
	char szFile[128], line[160]; FILE *fp;
	ZeroMemory( pl , sizeof(sJORPLAYER) );
	PlayerFile( szName , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='F' ) sscanf( line+1 , "%d" , &pl->firstSeal );
		else if ( line[0]=='M' && pl->recCount<JOR_MAP_MAX ) {
			sJORREC *r = &pl->rec[pl->recCount];
			if ( sscanf( line+1 , "%31s %d %d %d" , r->key , &r->kills , &r->bosses , &r->seal )==4 ) pl->recCount++;
		}
		else if ( line[0]=='C' && pl->capCount<JOR_CAP_MAX ) {
			int *c = pl->capDone[pl->capCount];
			if ( sscanf( line+1 , "%d %d %d" , &c[0] , &c[1] , &c[2] )==3 ) pl->capCount++;
		}
	}
	fclose( fp );
}

static int PlayerSave( rsPLAYINFO *lpPlayInfo , sJORPLAYER *pl )
{
	char szFile[128]; FILE *fp;
	PlayerFile( lpPlayInfo->smCharInfo.szName , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "F %d\n" , pl->firstSeal );
	for ( int i=0; i<pl->recCount; i++ )
		fprintf( fp , "M %s %d %d %d\n" , pl->rec[i].key , pl->rec[i].kills , pl->rec[i].bosses , pl->rec[i].seal );
	for ( int i=0; i<pl->capCount; i++ )
		fprintf( fp , "C %d %d %d\n" , pl->capDone[i][0] , pl->capDone[i][1] , pl->capDone[i][2] );
	return Guarda_Fechar( fp , szFile );
}

static sJORREC *FindRec( sJORPLAYER *pl , const char *key , int add )
{
	for ( int i=0; i<pl->recCount; i++ ) if ( lstrcmpi( pl->rec[i].key , key )==0 ) return &pl->rec[i];
	if ( !add || pl->recCount>=JOR_MAP_MAX ) return NULL;
	sJORREC *r = &pl->rec[pl->recCount++];
	ZeroMemory( r , sizeof(sJORREC) );
	lstrcpyn( r->key , key , sizeof(r->key) );
	return r;
}

static int *FindCap( sJORPLAYER *pl , int num , int add )
{
	for ( int i=0; i<pl->capCount; i++ ) if ( pl->capDone[i][0]==num ) return pl->capDone[i];
	if ( !add || pl->capCount>=JOR_CAP_MAX ) return NULL;
	int *c = pl->capDone[pl->capCount++];
	c[0] = num; c[1] = 0; c[2] = 0;
	return c;
}

// ---------- seals ----------

static int SealOf( sJORMAP *m , int kills , int bosses )
{
	int seal = 0;
	for ( int i=0; i<3; i++ ) if ( kills>=m->need[i] && bosses>=m->boss[i] ) seal = i+1;
	return seal;
}

static int MapSeal( sJORPLAYER *pl , sJORMAP *m )
{
	sJORREC *r = FindRec( pl , m->key[0] , 0 );
	return r ? r->seal : 0;
}

static void Notice( rsPLAYINFO *lpPlayInfo , const char *kind , const char *text )
{
	char msg[256], plain[200];
	wsprintf( msg , "#PTDAILY|J|N|%s;" , kind );
	lstrcpyn( msg+lstrlen( msg ) , text , 240-lstrlen( msg ) );
	SendQuickMessage2( lpPlayInfo , msg );
	Ascii( text , plain , sizeof(plain) );
	wsprintf( msg , "> Jornada: %s" , plain );
	SendQuickMessage2( lpPlayInfo , msg );
}

// ---------- the strength of the seals ----------
// Bronze is worth 1, Silver 2 more, Gold 3 more (6 a map). Reaching the sums below raises the character's grade, and each
// grade gives 5 stat points, 15 life and, every two grades, a skill point (SELO_*, sinQuest.h; the sums the client and the
// saves are checked with are in record.cpp). A grade once given stays, even if these numbers change (rsPLAYINFO.SealGrade).
static const int SealWorth[4] = { 0, 1, 3, 6 };
static const int GradeNeed[SELO_GRAU_MAX] = { 3, 8, 15, 23, 32, 42, 53, 65, 78, 92, 107, 123, 140, 158, 177, 197, 218, 240, 265, 300 };

static int Strength( sJORPLAYER *pl )
{
	int s = 0;
	for ( int i=0; i<pl->recCount; i++ ) if ( pl->rec[i].seal>0 && pl->rec[i].seal<=3 ) s += SealWorth[pl->rec[i].seal];
	return s;
}

static int GradeOf( int strength )
{
	int g = 0;
	while ( g<SELO_GRAU_MAX && strength>=GradeNeed[g] ) g++;
	return g;
}

// the grade a character's seals are worth, when the character enters the game (record.cpp)
int Jornada_Grade( const char *szName )
{
	int g = 0; sJORPLAYER *pl = new sJORPLAYER;
	if ( !pl ) return 0;
	PlayerLoad( szName , pl );
	g = GradeOf( Strength( pl ) );
	delete pl;
	return g;
}

// how many chapters have Silver, and Gold, on every map (Forca.cpp)
void Jornada_Chapters( const char *szName , int *silver , int *gold )
{
	sJORPLAYER *pl = new sJORPLAYER;
	*silver = *gold = 0;
	if ( !pl ) return;
	CheckLoad();
	PlayerLoad( szName , pl );
	for ( int c=0; c<CapCount; c++ ) {
		int low = -1;
		for ( int i=0; i<MapCount; i++ ) {
			if ( Maps[i].cap!=c ) continue;
			int s = MapSeal( pl , &Maps[i] );
			if ( low<0 || s<low ) low = s;
		}
		if ( low>=2 ) ++*silver;
		if ( low>=3 ) ++*gold;
	}
	delete pl;
}

// whether the character concluded that chapter, and how many chapters it has mastered (Divino.cpp)
int Jornada_Concluded( const char *szName , int chapter , int *gold )
{
	int done = 0; sJORPLAYER *pl = new sJORPLAYER;
	*gold = 0;
	if ( !pl ) return 0;
	CheckLoad();
	PlayerLoad( szName , pl );
	for ( int c=0; c<CapCount; c++ ) {
		int *cap = FindCap( pl , Caps[c].num , 0 );
		if ( cap && cap[1] && Caps[c].num==chapter ) done = 1;
		if ( cap && cap[2] ) ++*gold;
	}
	delete pl;
	return done;
}
void Forca_Seals( rsPLAYINFO *p );		// Forca.cpp

// the plumes of the wing (Asas.cpp): in chapter[n], what the seals of chapter n are worth
void Jornada_SealPlumes( const char *szName , int *chapter , int count )
{
	ZeroMemory( chapter , count*sizeof(int) );
	sJORPLAYER *pl = new sJORPLAYER;
	if ( !pl ) return;
	CheckLoad();
	PlayerLoad( szName , pl );
	for ( int i=0; i<MapCount; i++ ) {
		int n = Caps[Maps[i].cap].num;
		if ( n>0 && n<count ) chapter[n] += AsaEvo_SealPlumes( MapSeal( pl , &Maps[i] ) );
	}
	delete pl;
}

// how many bosses of that map the character has helped to bring down
int Jornada_BossKills( const char *szName , const char *szMap )
{
	sJORPLAYER *pl = new sJORPLAYER;
	if ( !pl ) return 0;
	PlayerLoad( szName , pl );
	sJORREC *r = FindRec( pl , szMap , 0 );
	int n = r ? r->bosses : 0;
	delete pl;
	return n;
}
void Asas_OnSeal( rsPLAYINFO *p );		// Asas.cpp
void Asas_OnChapterKill( rsPLAYINFO *p , int chapter );
void Asas_OnBoss( rsPLAYINFO *p , const char *szMap , smCHAR *lpChar );
void Divino_OnKill( rsPLAYINFO *p , int chapter );		// Divino.cpp
void Divino_OnBoss( rsPLAYINFO *p , int chapter );

// after a new seal: tells the game and the player
static void CheckGrade( rsPLAYINFO *p , sJORPLAYER *pl )
{
	smTRANS_COMMAND cmd; char text[200];
	int g = GradeOf( Strength( pl ) ), was = p->SealGrade;
	if ( g<=was ) return;
	p->SealGrade = g;
	ZeroMemory( &cmd , sizeof(cmd) );
	cmd.code = smTRANSCODE_SEAL_GRADE;
	cmd.size = sizeof(cmd);
	cmd.WParam = g;
	if ( p->lpsmSock ) p->lpsmSock->Send2( (char *)&cmd , cmd.size , TRUE );
	wsprintf( text , "For\xC3\xA7" "a dos Selos %d! +%d pontos de status, +%d de vida" , g , ( g-was )*SELO_STATUS , ( g-was )*SELO_VIDA );
	int skill = g/2-was/2;
	if ( skill>0 ) wsprintf( text+lstrlen( text ) , " e +%d de habilidade" , skill );
	Notice( p , "forca" , text );
}

// The lowest seal among the maps of a chapter (0: some map without Bronze, or no maps)
static int ChapterLow( sJORPLAYER *pl , int cap )
{
	int maps = 0, low = 3;
	for ( int i=0; i<MapCount; i++ ) {
		if ( Maps[i].cap!=cap ) continue;
		maps++;
		int s = MapSeal( pl , &Maps[i] );
		if ( s<low ) low = s;
	}
	return maps ? low : 0;
}

// the prizes of a chapter just concluded (all Bronze) or mastered (all Gold). Its flag is already written down.
static void ChapterPrizes( rsPLAYINFO *lpPlayInfo , int cap , int gold )
{
	char text[240], doc[128];
	Ascii( Caps[cap].name , doc , 60 );
	lstrcat( doc , gold ? " - Ouro" : " - Jornada" );
	for ( int i=0; i<PrizeCount; i++ ) {
		if ( Prizes[i].cap!=cap || Prizes[i].gold!=gold ) continue;
		if ( lstrcmpi( Prizes[i].code , "TITULO" )==0 ) continue;		// titles are shown from the chapter flags
		if ( lstrcmpi( Prizes[i].code , "LEMBRANCAS" )==0 ) { Oferenda_AddLemb( lpPlayInfo->szID , Prizes[i].qty ); continue; }
		for ( int q=0; q<Prizes[i].qty && q<JOR_QTY_MAX; q++ ) Premio_Dar( lpPlayInfo , Prizes[i].code , doc );
	}
	if ( gold ) Vip_AddFreeDays( lpPlayInfo , JOR_PASSE_DAYS , "capitulo dominado" );		// free days of the Passe, once per chapter (capped, Vip.cpp)
	wsprintf( text , gold ? "Cap\303\255tulo %d dominado, Ouro em todos os mapas: %s! Pr\303\252mios no Distribuidor de Itens." :
		"Cap\303\255tulo %d conclu\303\255do: %s! Pr\303\252mios no Distribuidor de Itens." , Caps[cap].num , Caps[cap].name );
	Notice( lpPlayInfo , gold ? "dominado" : "capitulo" , text );
}

static void StageKey( smCHAR *lpChar , char *key , int size )
{
	STG_AREA *lpArea = (STG_AREA *)lpChar->lpExt1;
	char *p, *b; int n = 0;
	key[0] = 0;
	if ( !lpArea || !lpArea->lpField ) return;
	b = p = lpArea->lpField->szName;
	for ( ; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<size-1 ) { key[n] = b[n]; n++; }
	key[n] = 0;
}

// the maps of the Jornada, for the Mural: main key and display name; 0 when i is past the last map
int Jornada_MapInfo( int i , char *key , int ksize , char *name , int nsize )
{
	CheckLoad();
	if ( i<0 || i>=MapCount ) return 0;
	lstrcpyn( key , Maps[i].key[0] , ksize );
	lstrcpyn( name , Maps[i].name , nsize );
	return 1;
}

// Is this monster a boss? The class alone is not enough: Kelvezu, Midranda, Samsara, the Novo Jogo+ bosses and
// others have no *boss line in their .inf, so the map's own boss list (.spm) counts too. Holiday guests in that
// list weaker than every monster of the map (Spooky level 8 in Mar do Abismo) are not bosses. Also used by
// Daily.cpp, Contratos.cpp and Ordem.cpp.
int Jornada_IsBoss( smCHAR *lpChar )
{
	STG_AREA *lpArea; int low = 0, boss;
	if ( !lpChar ) return FALSE;
	boss = ( lpChar->smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS );
	lpArea = (STG_AREA *)lpChar->lpExt1;
	if ( !lpArea ) return boss;
	rsSTG_MONSTER_LIST *l = &lpArea->rsMonsterList;
	for ( int i=0; i<l->BossMonsterCount && i<rsBOSS_MONSTER_MAX; i++ ) {
		smCHAR_INFO *b = l->sBossMonsters[i].MasterMonster;
		if ( !b || lstrcmp( b->szName , lpChar->smCharInfo.szName )!=0 ) continue;
		for ( int k=0; k<rsSTG_MONSTER_MAX; k++ ) {
			smCHAR_INFO *m = l->rsMonster[k].lpCharInfo;
			if ( m && ( !low || (int)m->Level<low ) ) low = (int)m->Level;
		}
		return (int)lpChar->smCharInfo.Level>=low;
	}
	return boss;
}

// the highest level a chapter is meant for: the last number of "Níveis 40 a 75" (0 = none written)
static int ChapterTop( int cap )
{
	int n = 0;
	for ( char *p=Caps[cap].levels; *p; p++ ) if ( *p>='0' && *p<='9' && ( p==Caps[cap].levels || p[-1]<'0' || p[-1]>'9' ) ) n = atoi( p );
	return n;
}

void Mural_OnGold( rsPLAYINFO *p , const char *key , const char *mapName );		// Mural.cpp

// what the player reads when a map gives a seal, with what the next one asks for
static void SealNotice( rsPLAYINFO *p , sJORMAP *m , int seal , int first )
{
	char text[240];
	if ( first ) wsprintf( text , "PRIMEIRO SELO! %s em %s. Abra a Jornada no Menu para ver seu caminho." , SealName[seal] , m->name );
	else if ( seal>=3 ) wsprintf( text , "Selo de Ouro em %s! Mapa dominado." , m->name );
	else {
		wsprintf( text , "Selo de %s em %s! Para %s: %d monstros" , SealName[seal] , m->name , seal==1 ? "a Prata" : "o Ouro" , m->need[seal] );
		if ( m->boss[seal] ) wsprintf( text+lstrlen( text ) , m->boss[seal]==1 ? " e %d chefe" : " e %d chefes" , m->boss[seal] );
		lstrcat( text , "." );
	}
	Notice( p , first ? "primeiro" : "selo" , text );
}

// Gives every seal of map "only" (NULL: of every map) that the counts are already worth and closes the chapters they close.
// Everything is written down before anything is given: a file that cannot be written gives nothing, instead of giving the
// same prizes again at the next monster. TRUE: something was won.
static int Settle( rsPLAYINFO *p , sJORPLAYER *pl , sJORMAP *only , int save )
{
	char text[200]; int rose = 0, closed = 0, first = 0;
	unsigned char was[JOR_MAP_MAX]; char now[JOR_CAP_MAX][2];
	ZeroMemory( now , sizeof(now) );
	for ( int i=0; i<MapCount; i++ ) {
		sJORMAP *m = &Maps[i];
		was[i] = 0xFF;
		if ( only && m!=only ) continue;
		sJORREC *r = FindRec( pl , m->key[0] , 0 );
		int seal = r ? SealOf( m , r->kills , r->bosses ) : 0;
		if ( r && seal>r->seal ) { was[i] = (unsigned char)r->seal; r->seal = seal; rose++; }
	}
	if ( rose && !pl->firstSeal ) { pl->firstSeal = 1; first = 1; }
	for ( int c=0; c<CapCount; c++ ) {
		if ( only && ( c!=only->cap || !rose ) ) continue;
		int low = ChapterLow( pl , c );
		if ( low<1 ) continue;
		int *done = FindCap( pl , Caps[c].num , 1 );
		if ( !done ) continue;
		if ( !done[1] ) { done[1] = 1; now[c][0] = 1; closed++; }
		if ( low>=3 && !done[2] ) { done[2] = 1; now[c][1] = 1; closed++; }
	}
	if ( !save && !rose && !closed ) return FALSE;
	if ( !PlayerSave( p , pl ) || ( !rose && !closed ) ) return FALSE;

	for ( int i=0; i<MapCount; i++ ) {
		if ( was[i]==0xFF ) continue;
		sJORMAP *m = &Maps[i]; int seal = MapSeal( pl , m );
		SealNotice( p , m , seal , first ); first = 0;
		if ( seal==3 ) { char pm[64]; Ascii( m->name , pm , sizeof(pm) ); Mural_OnGold( p , m->key[0] , pm ); }
		Cartas_On( p , "selo" , seal );
		Chama_Add( p , CH_SELO , seal-was[i] );
		for ( int s=was[i]+1; s<=seal && s<=3; s++ ) {
			wsprintf( text , "selo de %s" , SealName[s] );
			Aventura_Prize( p , AV_BRONZE+s-1 , ChapterTop( m->cap ) , text );
		}
	}
	for ( int c=0; c<CapCount; c++ ) for ( int gold=0; gold<2; gold++ ) if ( now[c][gold] ) ChapterPrizes( p , c , gold );
	if ( rose ) { CheckGrade( p , pl ); Forca_Seals( p ); Asas_OnSeal( p ); }
	if ( closed ) Titulo_Refresh( p );
	return TRUE;
}

// adds one kill (and/or one boss) of map m to a character, gives the seals and saves
static void Credit( rsPLAYINFO *lpPlayInfo , sJORMAP *m , int kill , int boss )
{
	sJORPLAYER *pl = new sJORPLAYER;		// ~5 KB: kept off the stack of the server loop
	if ( !pl ) return;
	PlayerLoad( lpPlayInfo->smCharInfo.szName , pl );
	sJORREC *r = FindRec( pl , m->key[0] , 1 );
	if ( r ) {
		if ( kill && r->kills<JOR_KILL_MAX ) r->kills++;
		if ( boss && r->bosses<JOR_KILL_MAX ) r->bosses++;
		Settle( lpPlayInfo , pl , m , TRUE );
	}
	delete pl;
}

// ---------- who took part in a boss ----------
// The list of who hit a boss is thrown away when it falls, before the kill is credited (OnSever.cpp), so
// Jornada_OnDeath keeps a copy of who took at least JOR_SHARE percent of its life until Jornada_OnKill.
#define JOR_SHARE		2
#define JOR_FALLEN		32
struct sJORFALL { smCHAR *boss; DWORD serial; int count; DWORD user[ATTACK_DAMAGE_LIST_MAX]; };
static sJORFALL Fallen[JOR_FALLEN];
static int FallenNext = 0;

// Call when a monster falls, once per frame while it lies there: the list is gone after the first.
void Jornada_OnDeath( smCHAR *lpChar )
{
	if ( !lpChar || !lpChar->lpAttackDamageList || lpChar->lpMasterPlayInfo || !Jornada_IsBoss( lpChar ) ) return;
	sJORFALL *f = &Fallen[FallenNext];
	FallenNext = ( FallenNext+1 )%JOR_FALLEN;
	f->boss = lpChar; f->serial = lpChar->dwObjectSerial; f->count = 0;
	int need = lpChar->smCharInfo.Life[1]*JOR_SHARE/100;
	for ( int i=0; i<ATTACK_DAMAGE_LIST_MAX; i++ ) {
		ATTACK_DAMAGE_LIST *d = &lpChar->lpAttackDamageList[i];
		if ( d->dwUserCode && d->DamageCount>=need ) f->user[f->count++] = d->dwUserCode;
	}
	// the five bosses that always kept the list also show the ten best to everyone near; the others don't
	DWORD snd = lpChar->smCharInfo.dwCharSoundCode;
	if ( snd==snCHAR_SOUND_BABEL || snd==snCHAR_SOUND_DEATHKNIGHT || snd==snCHAR_SOUND_KELVEZU ||
		snd==snCHAR_SOUND_MOKOVA || snd==snCHAR_SOUND_FURY ) return;
	delete lpChar->lpAttackDamageList;
	lpChar->lpAttackDamageList = 0;
}

static int SameParty( rsPLAYINFO *a , rsPLAYINFO *b )
{
	return a->dwPartyInfo && b->dwPartyInfo && a->lpPartyMaster && a->lpPartyMaster==b->lpPartyMaster;
}

// the boss for everyone on the map who took part, and for their parties (the priestess who healed).
// The killer has already been credited.
static void CreditOthers( rsPLAYINFO *lpKiller , smCHAR *lpChar , sJORMAP *m )
{
	static char took[CONNECTMAX];
	sJORFALL *f = NULL;
	int field = ((STG_AREA *)lpChar->lpExt1)->lpField->FieldCode;
	for ( int i=0; i<JOR_FALLEN; i++ )
		if ( Fallen[i].boss==lpChar && Fallen[i].serial==lpChar->dwObjectSerial ) f = &Fallen[i];
	ZeroMemory( took , sizeof(took) );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( p==lpKiller ) { took[i] = 1; continue; }
		if ( !f || !p->lpsmSock || !p->dwObjectSerial || p->Position.Area!=field ) continue;
		for ( int k=0; k<f->count; k++ ) if ( f->user[k]==p->dwObjectSerial ) { took[i] = 1; break; }
	}
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( took[i] || !p->lpsmSock || !p->dwObjectSerial || p->Position.Area!=field ) continue;
		for ( int k=0; k<CONNECTMAX; k++ ) if ( took[k]==1 && SameParty( &rsPlayInfo[k] , p ) ) { took[i] = 2; break; }
	}
	for ( int i=0; i<CONNECTMAX; i++ )
		if ( took[i] && &rsPlayInfo[i]!=lpKiller && rsPlayInfo[i].smCharInfo.szName[0] ) {
			Credit( &rsPlayInfo[i] , m , 0 , 1 );
			Asas_OnBoss( &rsPlayInfo[i] , m->key[0] , lpChar );
			Divino_OnBoss( &rsPlayInfo[i] , Caps[m->cap].num );
		}
	if ( f ) f->boss = NULL;
}

// the map of the Jornada where lpChar fell (NULL: none)
static sJORMAP *MapOfKill( smCHAR *lpChar )
{
	char key[48];
	if ( lpChar->lpMasterPlayInfo || !lpChar->lpExt1 ) return NULL;		// summons, monsters without a map
	CheckLoad();
	if ( !MapCount ) return NULL;
	StageKey( lpChar , key , sizeof(key) );
	if ( !key[0] ) return NULL;
	for ( int i=0; i<MapCount; i++ )
		for ( int k=0; k<JOR_KEYS && Maps[i].key[k][0]; k++ )
			if ( lstrcmpi( Maps[i].key[k] , key )==0 ) return &Maps[i];
	return NULL;
}

// A monster that someone of the group killed (Grupo.cpp). The bosses have their own way: CreditOthers.
void Jornada_OnGroupKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	if ( !lpPlayInfo || !lpChar || !lpPlayInfo->smCharInfo.szName[0] ) return;
	sJORMAP *m = MapOfKill( lpChar );
	if ( !m || Jornada_IsBoss( lpChar ) ) return;
	Credit( lpPlayInfo , m , 1 , 0 );
	Divino_OnKill( lpPlayInfo , Caps[m->cap].num );
}

// Call when lpPlayInfo's character killed lpChar (OnSever.cpp, where the kill is credited).
void Jornada_OnKill( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar )
{
	if ( !lpPlayInfo || !lpChar || !lpPlayInfo->smCharInfo.szName[0] ) return;
	sJORMAP *m = MapOfKill( lpChar );
	if ( !m ) return;
	int boss = Jornada_IsBoss( lpChar );
	Credit( lpPlayInfo , m , 1 , boss );
	Asas_OnChapterKill( lpPlayInfo , Caps[m->cap].num );
	Divino_OnKill( lpPlayInfo , Caps[m->cap].num );
	if ( boss ) Asas_OnBoss( lpPlayInfo , m->key[0] , lpChar );
	if ( boss ) Divino_OnBoss( lpPlayInfo , Caps[m->cap].num );
	if ( boss ) CreditOthers( lpPlayInfo , lpChar , m );
}

// The Jornada window's data, after the missions line (Daily.cpp /diarias_dados).
//   #PTDAILY|J|A|chapters;maps                                        start
//   #PTDAILY|J|C|num;name;levels;concluded;mastered                   a chapter
//   #PTDAILY|J|H|num;story                                            its story
//   #PTDAILY|J|P|num;0=conclude 1=master;label;title(1/0)             a prize
//   #PTDAILY|J|M|num;key;name;kills;bosses;seal;b;s;g;cb;cs;cg        a map of chapter num
//   #PTDAILY|J|G|grade;strength;strength of this grade;of the next (0 = last);stat points;skill points;life
//   #PTDAILY|J|K|stat points a grade;life a grade;need1,need2,...     what each grade asks for
//   #PTDAILY|J|Z|firstSeal                                            end: the window draws
//   #PTDAILY|J|N|kind;text                                            a notice (seal, chapter), any time
void Jornada_SendData( rsPLAYINFO *lpPlayInfo )
{
	char msg[256]; sJORPLAYER *pl;
	if ( !lpPlayInfo || !lpPlayInfo->lpsmSock ) return;
	CheckLoad();
	if ( !CapCount ) return;		// no Jornada.txt: the window says it is not ready
	pl = new sJORPLAYER;
	if ( !pl ) return;
	PlayerLoad( lpPlayInfo->smCharInfo.szName , pl );
	Settle( lpPlayInfo , pl , NULL , FALSE );		// limits lowered in Jornada.txt, or a map taken out of a chapter: what is owed comes now
	wsprintf( msg , "#PTDAILY|J|A|%d;%d" , CapCount , MapCount );
	SendQuickMessage2( lpPlayInfo , msg );
	for ( int c=0; c<CapCount; c++ ) {
		int *done = FindCap( pl , Caps[c].num , 0 );
		wsprintf( msg , "#PTDAILY|J|C|%d;%s;%s;%d;%d" , Caps[c].num , Caps[c].name , Caps[c].levels ,
			done ? done[1] : 0 , done ? done[2] : 0 );
		SendQuickMessage2( lpPlayInfo , msg );
		if ( Caps[c].story[0] ) {
			wsprintf( msg , "#PTDAILY|J|H|%d;" , Caps[c].num );
			lstrcpyn( msg+lstrlen( msg ) , Caps[c].story , 250-lstrlen( msg ) );
			SendQuickMessage2( lpPlayInfo , msg );
		}
		for ( int i=0; i<PrizeCount; i++ ) {
			if ( Prizes[i].cap!=c || lstrcmp( Prizes[i].label , "-" )==0 ) continue;		// "-": an item counted in the line above
			wsprintf( msg , "#PTDAILY|J|P|%d;%d;%s;%d" , Caps[c].num , Prizes[i].gold , Prizes[i].label ,
				lstrcmpi( Prizes[i].code , "TITULO" )==0 ? 1 : 0 );
			SendQuickMessage2( lpPlayInfo , msg );
		}
		wsprintf( msg , "#PTDAILY|J|P|%d;1;%d dias de VIP Bronze;0" , Caps[c].num , JOR_PASSE_DAYS );
		SendQuickMessage2( lpPlayInfo , msg );
		for ( int i=0; i<MapCount; i++ ) {
			sJORMAP *m = &Maps[i];
			if ( m->cap!=c ) continue;
			sJORREC *r = FindRec( pl , m->key[0] , 0 );
			wsprintf( msg , "#PTDAILY|J|M|%d;%s;%s;%d;%d;%d;%d;%d;%d;%d;%d;%d" , Caps[c].num , m->key[0] , m->name ,
				r ? r->kills : 0 , r ? r->bosses : 0 , r ? r->seal : 0 ,
				m->need[0] , m->need[1] , m->need[2] , m->boss[0] , m->boss[1] , m->boss[2] );
			SendQuickMessage2( lpPlayInfo , msg );
		}
	}
	{
		int g = lpPlayInfo->SealGrade;
		wsprintf( msg , "#PTDAILY|J|G|%d;%d;%d;%d;%d;%d;%d" , g , Strength( pl ) , g ? GradeNeed[g-1] : 0 , g<SELO_GRAU_MAX ? GradeNeed[g] : 0 ,
			g*SELO_STATUS , g/2 , g*SELO_VIDA );
		SendQuickMessage2( lpPlayInfo , msg );
		wsprintf( msg , "#PTDAILY|J|K|%d;%d;" , SELO_STATUS , SELO_VIDA );
		for ( int i=0; i<SELO_GRAU_MAX; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , GradeNeed[i] );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	wsprintf( msg , "#PTDAILY|J|Z|%d" , pl->firstSeal );
	SendQuickMessage2( lpPlayInfo , msg );
	delete pl;
}

// The title of prize i as plain text, without the "Titulo:" lead
static void TitleText( int i , char *out , int size )
{
	const char *t = Prizes[i].label, *colon = strchr( t , ':' );
	if ( colon ) t = colon+1;
	while ( *t==' ' ) t++;
	Ascii( t , out , size<48 ? size : 48 );
}

// the rarity of a chapter's title: the later the chapter the rarer, and mastering is one step over concluding
static int TitleTier( int chapter , int gold )
{
	int t = ( chapter<=4 ? TIT_COMUM : chapter<=8 ? TIT_RARO : TIT_EPICO )+( gold ? 1 : 0 );
	return t>TIT_LENDARIO ? TIT_LENDARIO : t;
}

// which chapter gives this title (0: none); gold: for mastering it (Titulo.cpp)
int Jornada_TitleChapter( const char *szTitle , int *gold , int *tier )
{
	char plain[96];
	CheckLoad();
	for ( int i=0; i<PrizeCount; i++ ) {
		if ( lstrcmpi( Prizes[i].code , "TITULO" )!=0 ) continue;
		TitleText( i , plain , sizeof(plain) );
		if ( !lstrcmpi( plain , szTitle ) ) {
			int num = Caps[Prizes[i].cap].num;
			*gold = Prizes[i].gold; *tier = TitleTier( num , *gold );
			return num;
		}
	}
	return 0;
}

int Jornada_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )
{
	int n = 0; sJORPLAYER *pl = new sJORPLAYER;
	if ( !pl ) return 0;
	CheckLoad();
	PlayerLoad( p->smCharInfo.szName , pl );
	for ( int i=0; i<PrizeCount && n<max; i++ ) {
		if ( lstrcmpi( Prizes[i].code , "TITULO" )!=0 ) continue;
		int cap = Prizes[i].cap, gold = Prizes[i].gold, *c = FindCap( pl , Caps[cap].num , 0 );
		if ( c && c[1+gold] ) continue;
		sTITLE_LEFT *t = &out[n++];
		TitleText( i , t->text , sizeof(t->text) );
		lstrcpyn( t->what , Caps[cap].name , sizeof(t->what) );
		t->src = TIT_JORNADA; t->tier = TitleTier( Caps[cap].num , gold ); t->param = Caps[cap].num*2+gold;
		for ( int k=0; k<MapCount; k++ ) if ( Maps[k].cap==cap ) { t->need++; if ( MapSeal( pl , &Maps[k] )>=( gold ? 3 : 1 ) ) t->have++; }
	}
	delete pl;
	return n;
}

// The titles this character has earned (chapter concluded / mastered, prizes with code TITULO), as plain
// text without the "Titulo:" lead, for Titulo.cpp. Returns how many were written to out[i] (size 48).
int Jornada_EarnedTitles( rsPLAYINFO *lpPlayInfo , char out[][48] , int max )
{
	int n = 0; sJORPLAYER *pl;
	if ( !lpPlayInfo ) return 0;
	CheckLoad();
	if ( !CapCount ) return 0;
	pl = new sJORPLAYER;
	if ( !pl ) return 0;
	PlayerLoad( lpPlayInfo->smCharInfo.szName , pl );
	for ( int i=0; i<PrizeCount && n<max; i++ ) {
		if ( lstrcmpi( Prizes[i].code , "TITULO" )!=0 ) continue;
		int *c = FindCap( pl , Caps[Prizes[i].cap].num , 0 );
		if ( !c || !c[1+( Prizes[i].gold ? 1 : 0 )] ) continue;
		char plain[96];
		TitleText( i , plain , sizeof(plain) );
		lstrcpyn( out[n] , plain , 48 );
		if ( out[n][0] ) n++;
	}
	delete pl;
	return n;
}

// /jornada : a short summary in the chat. Returns TRUE when the message was this command.
// "/onde_cacar": the nearest place of the map where monsters are born, "#PTDAILY|ONDE|field|x|z". Nothing when it is
// already in reach. Why: most gates are far from the first monsters, so "Ir e cacar" (site guia.js) left the
// character at the gate with the hunt on and nothing to hit.
#define HUNT_REACH	600
int Pontos_Cap( STG_AREA *a , int point );		// Chefes.cpp
static void SendHuntPlace( rsPLAYINFO *p )
{
	char msg[80]; double best = -1; int bx = 0, bz = 0, field = 0;
	int px = p->Position.x>>FLOATNS, pz = p->Position.z>>FLOATNS;
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) {
		STG_AREA *a = &StageArea[i];
		if ( !a->lpStage || !a->lpField || a->lpField->FieldCode!=p->Position.Area ) continue;
		field = (int)( a->lpField-sField );
		for ( int k=0; k<STG_START_POINT_MAX; k++ ) {
			if ( !a->StartPoint[k].state || !Pontos_Cap( a , k ) ) continue;		// only where there are monsters
			double dx = a->StartPoint[k].x-px, dz = a->StartPoint[k].z-pz, d = dx*dx+dz*dz;
			if ( best<0 || d<best ) { best = d; bx = a->StartPoint[k].x; bz = a->StartPoint[k].z; }
		}
	}
	if ( best<(double)HUNT_REACH*HUNT_REACH ) return;
	wsprintf( msg , "#PTDAILY|ONDE|%d|%d|%d" , field , bx , bz );
	SendQuickMessage2( p , msg );
}

int Jornada_ChatCommand( rsPLAYINFO *lpPlayInfo , char *szChatCommand )
{
	char msg[256], plain[120]; sJORPLAYER *pl;
	if ( !lstrcmpi( szChatCommand , "/onde_cacar" ) ) { SendHuntPlace( lpPlayInfo ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/jornada" )!=0 ) return FALSE;
	CheckLoad();
	if ( !CapCount ) {
		SendQuickMessage2( lpPlayInfo , "> Jornada: em breve." );
		return TRUE;
	}
	pl = new sJORPLAYER;
	if ( !pl ) return TRUE;
	PlayerLoad( lpPlayInfo->smCharInfo.szName , pl );
	for ( int c=0; c<CapCount; c++ ) {
		int n[4] = { 0, 0, 0, 0 }, maps = 0;
		for ( int i=0; i<MapCount; i++ ) {
			if ( Maps[i].cap!=c ) continue;
			maps++; n[ MapSeal( pl , &Maps[i] ) ]++;
		}
		Ascii( Caps[c].name , plain , sizeof(plain) );
		wsprintf( msg , "> Jornada cap. %d - %s: %d mapas | Bronze %d, Prata %d, Ouro %d" , Caps[c].num , plain , maps ,
			n[1]+n[2]+n[3] , n[2]+n[3] , n[3] );
		SendQuickMessage2( lpPlayInfo , msg );
	}
	SendQuickMessage2( lpPlayInfo , "> Abra a Jornada pela gema do Hub para ver cada mapa." );
	delete pl;
	return TRUE;
}
