// Ordem.cpp - the Ordens de classe: every class has an Order and every Order a house in the world, where its Master is
// (OrdemCasas.cpp). At level 21 a character swears the oath there ("/ordem_juramento") and then climbs ten posts, each
// one a little strength in the Forca do Mundo (Forca.cpp reads Ordem_Rank) and the class's Dom at the even ones
// (Classes.cpp reads Ordem_Posto). See ordem.md.
// A post asks for three of five trials, done in any order: hunt in the class's map, win a masmorra challenge with
// someone of a lower level, find three marks, craft (aging or mix), and the class's own challenge (OrdemProva.cpp).
// The Master gives the post at the house ("/ordem_posto"). The first trip to the house is on foot; after it the travel
// is free ("/ordem_casa", "/ordem_volta"). For the two houses beyond the desert a caravan leaves from Ricarten and Pillai.
// The 11 Orders dispute the week (Monday to Sunday, Brasilia) and in each one the best of the month is its Espelho.
// Config dist/server/Ordem.txt (re-read every 5 minutes; the format is explained there).
// Character file DataServer\Ordem\<hash>\<name>.txt. Line 1 is what the version of four ranks wrote ("joined kills
// bosses rank class hunt boss dungeon"), so that version still reads it; line 2 is "V3 rank hunt help explore craft
// prove marks visited". Without line 2 the character comes from the four ranks (Convert).
// DataServer\Ordem\semana.txt: "week", then "class hunted points login name<TAB>helped explored crafted proved houses day".
//   #PTDAILY|R|P|joined;class;post;level;needLevel;done;ready;atHouse;visited;caravan;field;houseField;x;z;nextPost
//   #PTDAILY|R|K|hunt;need;help;need;explore;need;craft;need;prove;need;gap;map      the five trials of the next post
//   #PTDAILY|R|M|i;field;x;z;found;name                                             the marks to find
//   #PTDAILY|R|J|post;level;hunt;help;gap;craft                                     what each post asks (/ordem_mundo)
//   #PTDAILY|R|W|seconds left;my points;champion class;champion score;score 1;...;score 11     the week
//   #PTDAILY|R|A|class                                                              a Master was clicked: open that Order
//   #PTDAILY|R|N|text                                                               notice
//   #PTDAILY|R|D|...  OrdemProva.cpp      |H| |E| |X| |L|  OrdemCasas.cpp
//   #PTDAILY|R|S| and |T|                                                           as before, for a page of the four ranks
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
#include "Titulo.h"
#include "Ordem.h"

int Jornada_IsBoss( smCHAR *lpChar );		// Jornada.cpp: bosses by class or by the map's boss list
int Pvp_IsField( int field );				// Pvp.cpp
int Aura_IsGm( rsPLAYINFO *p );				// Aura.cpp

#define ORD_PRIZES 40
#define ORD_CACHE 512
#define ORD_WEEK_MAX 4000			// characters with points in one week
#define ORD_MARK_NEAR 350			// this near a mark finds it

const char *OrdemPost[ORD_POSTS+1] = { "" , "Iniciado" , "Companheiro" , "Veterano" , "Guardiao" , "Mestre da Ordem" , "Arauto" , "Cronista" , "Sabio" , "Lenda" , "Eterno" };
const char *OrdemName[ORD_CLASSES+1] = { "" , "do Punho Ardente" , "da Engrenagem Eterna" , "do Vento Claro" , "da Lanca Firme" , "da Aurora de Prata" ,
	"do Escudo Vigilante" , "da Chama Antiga" , "da Luz Serena" , "da Sombra Atenta" , "do Espirito Livre" , "da Palma Silenciosa" };
static const int OldRank[ORD_POSTS] = { 0 , 1 , 2 , 2 , 3 , 3 , 3 , 3 , 3 , 3 };		// in the version of four ranks
static const int NewRank[4] = { 0 , 1 , 2 , 4 };

struct sORDPOST { int level, hunt, help, gap, craft; };
struct sORDMARK { int field, x, z; char name[40]; };
struct sORDPRIZE { int post; char code[16]; int qty; };
static int MinLevel = 21;
static sORDPOST Need[ORD_POSTS+1] = { { 0 } , { 21 } , { 45,200,1,10,3 } , { 65,500,1,15,5 } , { 80,800,2,20,6 } , { 100,1000,2,20,8 } ,
	{ 120,1500,3,20,10 } , { 140,2000,3,20,12 } , { 160,2500,4,20,15 } , { 180,3000,5,20,18 } , { 200,4000,6,20,20 } };
static char HuntMap[ORD_POSTS+1][ORD_CLASSES+1][32];		// "" = anywhere
static sORDMARK Mark[ORD_POSTS+1][ORD_MARKS];
static sORDPRIZE Prizes[ORD_PRIZES];
static int PrizeCount = 0;
static int PtHunt = 1, PtBoss = 25, PtHelp = 150, PtMark = 150, PtHouse = 50, PtCraft = 20, PtProve = 150, PtPost = 500, PtDungeon = 100;
static int Cap[ORD_KINDS] = { 3000 , 2000 , 1000 , 1000 , 1050 };		// a week, of each kind: no single thing decides it
static int WeekBest = 10, WeekMin = 100, WeekLembWin = 40, WeekLembAll = 10;
static DWORD dwLoaded = 0;
static int Loaded = 0;

static sORDCHAR Cache[ORD_CACHE];
static int CacheNext = 0;

void Ordem_CheckLoad()
{
	char line[200]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	fp = fopen( "Ordem.txt" , "r" );
	if ( !fp ) return;
	PrizeCount = 0;
	ZeroMemory( Mark , sizeof(Mark) );
	Casas_ConfigStart();
	while ( fgets( line , sizeof(line) , fp ) ) {
		int n, k, a, b, c, d, e, f, g; char code[16], map[40]; sORDPOST t;
		line[strcspn( line , "\r\n" )] = 0;
		if ( sscanf( line , "nivel %d" , &n )==1 ) { MinLevel = n; Need[1].level = n; continue; }
		if ( sscanf( line , "posto %d %d %d %d %d %d" , &n , &t.level , &t.hunt , &t.help , &t.gap , &t.craft )==6 ) { if ( n>=2 && n<=ORD_POSTS ) Need[n] = t; continue; }
		if ( sscanf( line , "mapa %d %d %31s" , &n , &k , map )==3 ) { if ( n>=2 && n<=ORD_POSTS && k>=1 && k<=ORD_CLASSES ) lstrcpy( HuntMap[n][k] , map ); continue; }
		if ( sscanf( line , "marco %d %d %d %d %39[^\r\n]" , &n , &k , &a , &b , map )==5 ) {
			for ( int i=0; n>=2 && n<=ORD_POSTS && i<ORD_MARKS; i++ ) if ( !Mark[n][i].name[0] ) {
				Mark[n][i].field = k; Mark[n][i].x = a; Mark[n][i].z = b; lstrcpy( Mark[n][i].name , map );
				break;
			}
			continue;
		}
		if ( sscanf( line , "pontos_v3 %d %d %d %d %d %d %d %d %d" , &n , &k , &a , &b , &c , &d , &e , &f , &g )==9 ) {
			PtHunt = n; PtBoss = k; PtDungeon = a; PtHelp = b; PtMark = c; PtHouse = d; PtCraft = e; PtProve = f; PtPost = g;
			continue;
		}
		if ( sscanf( line , "tetos %d %d %d %d %d" , &a , &b , &c , &d , &e )==5 ) { Cap[0] = a; Cap[1] = b; Cap[2] = c; Cap[3] = d; Cap[4] = e; continue; }
		if ( sscanf( line , "semana_v3 %d %d %d %d" , &a , &b , &c , &d )==4 && a>0 ) { WeekBest = a; WeekMin = b; WeekLembWin = c; WeekLembAll = d; continue; }
		if ( !strncmp( line , "premio_posto " , 13 ) ) {
			a = 1;
			if ( PrizeCount<ORD_PRIZES && sscanf( line+13 , "%d %15s %d" , &n , code , &a )>=2 && n>=1 && n<=ORD_POSTS ) {
				Prizes[PrizeCount].post = n; lstrcpy( Prizes[PrizeCount].code , code ); Prizes[PrizeCount].qty = a<1 ? 1 : a; PrizeCount++;
			}
			continue;
		}
		Casas_Config( line );
		Prova_Config( line );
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
	CreateDirectory( "DataServer\\Ordem" , NULL );
	wsprintf( szFile , "DataServer\\Ordem\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Ordem\\%02d\\%s.txt" , h%100 , name );
}

void Ordem_Save( sORDCHAR *c )
{
	char szFile[128]; FILE *fp;
	CharFile( c->name , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return;
	fprintf( fp , "%d %d %d %d %d %d 0 0\n" , c->joined , c->kills , c->bosses , OldRank[c->rank] , c->cls , c->have[ORD_HUNT] );
	fprintf( fp , "V3 %d %d %d %d %d %d %d %d\n" , c->rank , c->have[0] , c->have[1] , c->have[2] , c->have[3] , c->have[4] , c->marks , c->visited );
	Guarda_Fechar( fp , szFile );
	c->dirty = 0;
}

// A character of the four ranks enters the post of the same name (Mestre da Ordem is now the fifth). What it had hunted
// for the next rank is worth the same share of the new hunt, and the masmorra challenges it had won count as help given.
static void Convert( sORDCHAR *c , int fields , int hunt , int dungeon )
{
	static const int need1[4] = { 1000 , 5000 , 20000 , 0 };		// the first version: kills since the oath
	static const int need2[4] = { 200 , 500 , 1000 , 0 };			// the second: the hunt of the trial
	int old = c->rank<0 || c->rank>3 ? 0 : c->rank, need = fields==5 ? need1[old] : need2[old];
	if ( fields==5 ) hunt = c->kills;
	c->rank = NewRank[old];
	if ( !c->joined ) return;
	sORDPOST *t = &Need[c->rank+2];
	if ( need ) c->have[ORD_HUNT] = hunt>=need ? t->hunt : (int)( (INT64)t->hunt*hunt/need );
	c->have[ORD_HELP] = dungeon<t->help ? dungeon : t->help;
}

sORDCHAR *Ordem_Get( rsPLAYINFO *p )
{
	sORDCHAR *c = Ordem_Named( p->smCharInfo.szName );
	if ( c->joined && ( c->cls<1 || c->cls>ORD_CLASSES ) ) c->cls = (int)p->smCharInfo.JOB_CODE;
	return c;
}

sORDCHAR *Ordem_Named( const char *szName )			// the character may be out of the game (the Espelho of the month)
{
	char szFile[128], v[8]; FILE *fp; sORDCHAR *c;
	for ( int i=0; i<ORD_CACHE; i++ ) if ( lstrcmpi( Cache[i].name , szName )==0 ) return &Cache[i];
	Ordem_CheckLoad();
	c = &Cache[CacheNext]; CacheNext = ( CacheNext+1 )%ORD_CACHE;
	if ( c->name[0] && c->dirty ) Ordem_Save( c );
	ZeroMemory( c , sizeof(sORDCHAR) );
	lstrcpyn( c->name , szName , sizeof(c->name) );
	CharFile( c->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		int hunt = 0, boss = 0, dungeon = 0, r = 0;
		int n = fscanf( fp , "%d %d %d %d %d %d %d %d" , &c->joined , &c->kills , &c->bosses , &c->rank , &c->cls , &hunt , &boss , &dungeon );
		int m = fscanf( fp , "%7s %d %d %d %d %d %d %d %d" , v , &r , &c->have[0] , &c->have[1] , &c->have[2] , &c->have[3] , &c->have[4] , &c->marks , &c->visited );
		fclose( fp );
		if ( m==9 && !strcmp( v , "V3" ) && r>=0 && r<ORD_POSTS ) c->rank = r;
		else if ( n>=5 ) {
			ZeroMemory( c->have , sizeof(c->have) ); c->marks = c->visited = 0;
			Convert( c , n , hunt , dungeon );
			Ordem_Save( c );
		}
		else c->rank = 0;
	}
	return c;
}

int Ordem_Playing( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->szID[0] && p->smCharInfo.szName[0]; }

int Ordem_Class( rsPLAYINFO *p , sORDCHAR *c )
{
	int k = c->joined ? c->cls : (int)p->smCharInfo.JOB_CODE;
	return k>=1 && k<=ORD_CLASSES ? k : 0;
}

void Ordem_Notice( rsPLAYINFO *p , const char *text )
{
	char msg[240];
	wsprintf( msg , "#PTDAILY|R|N|%.200s" , text );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> Ordem: %.200s" , text );
	SendQuickMessage2( p , msg );
}

// ---- the week ----------------------------------------------------------------------------------
// kind[]: points of each kind; houses: bits of the houses of the other Orders visited; day: of the last class challenge
struct sORDWEEK { char name[32], id[32]; int cls, pts, kind[ORD_KINDS], houses, day; };
static sORDWEEK Week[ORD_WEEK_MAX];
static int WeekCount = 0, WeekNow = 0, WeekLoaded = 0, WeekDirty = 0;
static int ChampCls = 0, ChampScore = 0;
static DWORD dwWeekSaved = 0;
static const char *WeekFile = "DataServer\\Ordem\\semana.txt";
static const char *WeekTemp = "DataServer\\Ordem\\semana.novo";
static const char *ChampFile = "DataServer\\Ordem\\campea.txt";
// Weeks since a Monday, in Brasilia time (UTC-3). 1970-01-05 was a Monday.
INT64 Ordem_LocalSecs() { return (INT64)time( NULL )-3*3600-4*86400; }
static int WeekId() { return (int)( Ordem_LocalSecs()/( 7*86400 ) ); }
static int WeekLeft() { return (int)( 7*86400-Ordem_LocalSecs()%( 7*86400 ) ); }

static void WeekSave()
{
	FILE *fp;
	CreateDirectory( "DataServer\\Ordem" , NULL );
	fp = fopen( WeekTemp , "w" );
	if ( !fp ) return;
	fprintf( fp , "%d\n" , WeekNow );
	for ( int i=0; i<WeekCount; i++ ) {
		sORDWEEK *w = &Week[i];
		fprintf( fp , "%d %d %d %s %s\t%d %d %d %d %d %d\n" , w->cls , w->kind[0] , w->pts , w->id , w->name , w->kind[1] , w->kind[2] , w->kind[3] , w->kind[4] , w->houses , w->day );
	}
	if ( fclose( fp ) || !Guarda_Trocar( WeekTemp , WeekFile ) ) return;
	WeekDirty = 0; dwWeekSaved = GetTickCount();
}

static int __cdecl ByPoints( const void *a , const void *b ) { return ( (const sORDWEEK *)b )->pts-( (const sORDWEEK *)a )->pts; }

// score[1..11]: the best WeekBest members of each Order added up, so a crowded class does not win by its size
static void Scores( int *score )
{
	int used[ORD_CLASSES+1];
	ZeroMemory( used , sizeof(used) );
	for ( int k=0; k<=ORD_CLASSES; k++ ) score[k] = 0;
	qsort( Week , WeekCount , sizeof(sORDWEEK) , ByPoints );
	for ( int i=0; i<WeekCount; i++ ) {
		int k = Week[i].cls;
		if ( used[k]<WeekBest ) { used[k]++; score[k] += Week[i].pts; }
	}
}

static void WeekClose()
{
	int score[ORD_CLASSES+1], best = 0; char t[180]; FILE *fp;
	Scores( score );
	for ( int k=1; k<=ORD_CLASSES; k++ ) if ( score[k]>score[best] ) best = k;
	ChampCls = best; ChampScore = score[best];
	fp = fopen( ChampFile , "w" );
	if ( fp ) { fprintf( fp , "%d %d %d\n" , WeekNow , ChampCls , ChampScore ); fclose( fp ); }
	int count = WeekCount, id = WeekId();
	WeekCount = 0; WeekNow = id; WeekSave();		// first the new week, then the prizes: a crash here never pays twice
	for ( int i=0; i<count; i++ )
		if ( Week[i].pts>=WeekMin ) Oferenda_AddLemb( Week[i].id , Week[i].cls==best ? WeekLembWin : WeekLembAll );
	if ( best ) {
		wsprintf( t , "A Ordem %s venceu a semana com %d pontos! Uma nova disputa comeca agora." , OrdemName[best] , ChampScore );
		rsSetNoticeMessage( t );
	}
}

static void WeekCheck()
{
	char line[160]; FILE *fp;
	Ordem_CheckLoad();
	if ( !WeekLoaded ) {
		int w = 0;
		WeekLoaded = 1; WeekNow = WeekId();
		fp = fopen( ChampFile , "r" );
		if ( fp ) { fscanf( fp , "%d %d %d" , &w , &ChampCls , &ChampScore ); fclose( fp ); }
		if ( ChampCls<0 || ChampCls>ORD_CLASSES ) ChampCls = 0;
		fp = fopen( WeekFile , "r" );
		if ( !fp ) fp = fopen( WeekTemp , "r" );			// stopped between the delete and the move of WeekSave
		if ( fp ) {
			if ( fgets( line , sizeof(line) , fp ) ) WeekNow = atoi( line );
			while ( WeekCount<ORD_WEEK_MAX && fgets( line , sizeof(line) , fp ) ) {
				sORDWEEK *w = &Week[WeekCount];
				ZeroMemory( w , sizeof(sORDWEEK) );
				if ( sscanf( line , "%d %d %d %31s %31[^\t\r\n]" , &w->cls , &w->kind[0] , &w->pts , w->id , w->name )!=5 || w->cls<1 || w->cls>ORD_CLASSES ) continue;
				char *more = strchr( line , '\t' );
				if ( more ) sscanf( more , "%d %d %d %d %d %d" , &w->kind[1] , &w->kind[2] , &w->kind[3] , &w->kind[4] , &w->houses , &w->day );
				WeekCount++;
			}
			fclose( fp );
		}
	}
	if ( WeekNow!=WeekId() ) WeekClose();
	else if ( WeekDirty && GetTickCount()-dwWeekSaved>60000 ) WeekSave();
}

// Guarda.cpp: the character was deleted
void Ordem_Forget( const char *szName )
{
	WeekCheck();
	for ( int i=0; i<ORD_CACHE; i++ ) if ( !lstrcmpi( Cache[i].name , szName ) ) ZeroMemory( &Cache[i] , sizeof(Cache[i]) );
	for ( int i=WeekCount-1; i>=0; i-- ) if ( !lstrcmpi( Week[i].name , szName ) ) { Week[i] = Week[--WeekCount]; WeekDirty = 1; }
}

static sORDWEEK *WeekOf( rsPLAYINFO *p , sORDCHAR *c , int make )
{
	if ( c->week>=0 && c->week<WeekCount && !lstrcmpi( Week[c->week].name , c->name ) ) return &Week[c->week];
	for ( int i=0; i<WeekCount; i++ ) if ( !lstrcmpi( Week[i].name , c->name ) ) { c->week = i; return &Week[i]; }
	if ( !make || WeekCount>=ORD_WEEK_MAX ) return NULL;
	sORDWEEK *w = &Week[WeekCount]; c->week = WeekCount++;
	ZeroMemory( w , sizeof(sORDWEEK) );
	lstrcpyn( w->name , c->name , sizeof(w->name) );
	return w;
}

static void AddPoints( rsPLAYINFO *p , sORDCHAR *c , int kind , int pts )
{
	sORDWEEK *w;
	if ( pts<=0 || !c->joined || c->cls<1 || c->cls>ORD_CLASSES || Aura_IsGm( p ) ) return;
	WeekCheck();
	w = WeekOf( p , c , TRUE );
	if ( !w ) return;
	lstrcpyn( w->id , p->szID , sizeof(w->id) );
	w->cls = c->cls;
	if ( kind<ORD_KINDS ) {
		if ( w->kind[kind]+pts>Cap[kind] ) pts = Cap[kind]-w->kind[kind];
		if ( pts<=0 ) return;
		w->kind[kind] += pts;
	}
	w->pts += pts;
	WeekDirty = 1;
	Mes_Add( p , c , pts );
}

// ---- the trials --------------------------------------------------------------------------------
// what the next post asks of a kind; 0 = this post does not have that trial
static int NeedOf( int post , int kind )
{
	if ( post<2 || post>ORD_POSTS ) return 0;
	switch ( kind ) {
	case ORD_HUNT: return Need[post].hunt;
	case ORD_HELP: return Need[post].help;
	case ORD_EXPLORE: { int n = 0; for ( int i=0; i<ORD_MARKS; i++ ) if ( Mark[post][i].name[0] ) n++; return n; }
	case ORD_CRAFT: return Need[post].craft;
	}
	return 1;
}

static int KindsDone( sORDCHAR *c )
{
	int n = 0, post = c->rank+2;
	if ( !c->joined ) return 0;
	for ( int k=0; k<ORD_KINDS; k++ ) if ( NeedOf( post , k )>0 && c->have[k]>=NeedOf( post , k ) ) n++;
	return n;
}

static int Ready( rsPLAYINFO *p , sORDCHAR *c )
{
	return c->joined && c->rank+2<=ORD_POSTS && KindsDone( c )>=ORD_NEED_KINDS && p->smCharInfo.Level>=Need[c->rank+2].level;
}

const char *Ordem_HuntMap( sORDCHAR *c )
{
	int post = c->rank+2>ORD_POSTS ? ORD_POSTS : c->rank+2;
	return c->cls>=1 && c->cls<=ORD_CLASSES ? HuntMap[post][c->cls] : "";
}

// one more of a trial; says so only when that trial ends
static void Step( rsPLAYINFO *p , sORDCHAR *c , int kind )
{
	static const char *task[ORD_KINDS] = { "Cacar" , "Ajudar" , "Explorar" , "Criar" , "Provar" };
	char text[200]; int post = c->rank+2, need = NeedOf( post , kind ), n;
	if ( !c->joined || need<1 || c->have[kind]>=need ) return;
	c->have[kind]++; c->dirty++;
	if ( c->have[kind]<need ) return;
	n = KindsDone( c );
	if ( n<ORD_NEED_KINDS ) wsprintf( text , "Prova \"%s\" cumprida. %s para o posto de %s." , task[kind] , n==1 ? "Faltam duas" : "Falta uma" , OrdemPost[post] );
	else if ( n>ORD_NEED_KINDS ) wsprintf( text , "Prova \"%s\" cumprida. Voce ja tinha o bastante para o posto." , task[kind] );
	else if ( p->smCharInfo.Level<Need[post].level ) wsprintf( text , "Tres provas cumpridas! O posto de %s espera por voce no nivel %d." , OrdemPost[post] , Need[post].level );
	else wsprintf( text , "Tres provas cumpridas! Volte a casa da sua Ordem e fale com o seu Mestre." );
	Ordem_Notice( p , text );
	Ordem_Save( c );
	Ordem_Send( p );
}

static void Clean( const char *from , char *out , int size )		// a map's file name without folder and ending, in small letters
{
	const char *f = from; int n = 0;
	for ( const char *q=f; *q; q++ ) if ( *q=='\\' || *q=='/' ) f = q+1;
	for ( ; *f && *f!='.' && n<size-1; f++ ) out[n++] = (char)tolower( (unsigned char)*f );
	out[n] = 0;
}

int Ordem_InMap( STG_AREA *a , const char *map )
{
	char name[64];
	if ( !map[0] ) return TRUE;
	if ( !a || !a->lpField ) return FALSE;
	Clean( a->lpField->szName , name , sizeof(name) );
	return !lstrcmpi( name , map );
}

static int FieldOfMap( const char *map )
{
	char name[64];
	for ( int i=0; map[0] && i<FIELD_MAX; i++ ) {
		Clean( sField[i].szName , name , sizeof(name) );
		if ( !lstrcmpi( name , map ) ) return sField[i].FieldCode;
	}
	return -1;
}

static int Caravan( rsPLAYINFO *p , int cls )			// may he take the first trip by caravan, from where he is?
{
	int f = (int)p->Position.Area;
	return ( cls==2 || cls==11 ) && ( f==START_FIELD_NUM || f==START_FIELD_MORYON );
}

void Ordem_Send( rsPLAYINFO *p )
{
	char msg[260]; sORDCHAR *c; sORDWEEK *w; int score[ORD_CLASSES+1], hf = -1, hx = 0, hz = 0;
	if ( !p->lpsmSock ) return;
	WeekCheck();
	c = Ordem_Get( p );
	int post = c->rank+2, on = c->joined && post<=ORD_POSTS, cls = Ordem_Class( p , c ), old = OldRank[c->rank], home = Casas_At( p , cls );
	const char *map = on ? Ordem_HuntMap( c ) : "";
	// for a page of the four ranks
	wsprintf( msg , "#PTDAILY|R|S|%d;%d;%d;%d;%d;%d;0;%s" , c->joined , cls , old , c->kills , c->bosses , on ? Need[post].hunt : 0 , on ? OrdemPost[post] : "" );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|R|T|%d;%d;0;0;0;0;%d;%d;%d;%d;%s" , on ? c->have[ORD_HUNT] : 0 , on ? Need[post].hunt : 0 , on ? Need[post].level : MinLevel ,
		p->smCharInfo.Level , Ready( p , c ) , home , map );
	SendQuickMessage2( p , msg );
	Casas_Place( cls , &hf , &hx , &hz );
	wsprintf( msg , "#PTDAILY|R|P|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%s" , c->joined , cls , c->joined ? c->rank+1 : 0 , p->smCharInfo.Level ,
		on ? Need[post].level : c->joined ? 0 : MinLevel , KindsDone( c ) , Ready( p , c ) , home , c->visited , Caravan( p , cls ) ,
		(int)p->Position.Area , hf , hx , hz , on ? OrdemPost[post] : "" );
	SendQuickMessage2( p , msg );
	if ( on ) {
		wsprintf( msg , "#PTDAILY|R|K|" );
		for ( int k=0; k<ORD_KINDS; k++ ) wsprintf( msg+lstrlen( msg ) , "%d;%d;" , c->have[k] , NeedOf( post , k ) );
		wsprintf( msg+lstrlen( msg ) , "%d;%s;%d" , Need[post].gap , map , FieldOfMap( map ) );
		SendQuickMessage2( p , msg );
		for ( int i=0; i<ORD_MARKS; i++ ) if ( Mark[post][i].name[0] ) {
			sORDMARK *m = &Mark[post][i];
			wsprintf( msg , "#PTDAILY|R|M|%d;%d;%d;%d;%d;%s" , i , m->field , m->x , m->z , ( c->marks>>i )&1 , m->name );
			SendQuickMessage2( p , msg );
		}
	}
	Scores( score );
	w = WeekOf( p , c , FALSE );
	wsprintf( msg , "#PTDAILY|R|W|%d;%d;%d;%d" , WeekLeft() , w ? w->pts : 0 , ChampCls , ChampScore );
	for ( int k=1; k<=ORD_CLASSES; k++ ) wsprintf( msg+lstrlen( msg ) , ";%d" , score[k] );
	SendQuickMessage2( p , msg );
}

static void SendWorld( rsPLAYINFO *p )
{
	char msg[120];
	for ( int n=2; n<=ORD_POSTS; n++ ) {
		wsprintf( msg , "#PTDAILY|R|J|%d;%d;%d;%d;%d;%d" , n , Need[n].level , Need[n].hunt , Need[n].help , Need[n].gap , Need[n].craft );
		SendQuickMessage2( p , msg );
	}
	Casas_Send( p );
	Mes_Send( p , Ordem_Get( p ) );
}

static void Visit( rsPLAYINFO *p , sORDCHAR *c )
{
	if ( c->visited ) return;
	c->visited = 1;
	Ordem_Save( c );
	Ordem_Notice( p , "Voce encontrou a casa da sua Ordem. De agora em diante a viagem ate aqui e gratis." );
	Ordem_Send( p );
}

// an NPC of the Orders was clicked (Svr_Damge.cpp): codes 151 to 161 are the Masters, 181 to 191 the statues
void Ordem_OnMaster( rsPLAYINFO *p , int cls )
{
	char msg[40]; int statue = cls>30;
	if ( statue ) cls -= 30;
	if ( !p || cls<1 || cls>ORD_CLASSES ) return;
	sORDCHAR *c = Ordem_Get( p );
	if ( !statue && Ordem_Class( p , c )==cls && Casas_At( p , cls ) ) Visit( p , c );
	Ordem_Send( p );
	if ( statue ) { SendWorld( p ); Casas_SendMirror( p , cls ); }
	wsprintf( msg , "#PTDAILY|R|A|%d;%d" , cls , statue );
	SendQuickMessage2( p , msg );
}

// a skill master was clicked: once a day it tells who has not been there yet where the house is
void Ordem_OnSkillMaster( rsPLAYINFO *p )
{
	char text[200]; int cls, day = (int)( Ordem_LocalSecs()/86400 );
	if ( !p || !p->smCharInfo.szName[0] || p->smCharInfo.Level<MinLevel-1 ) return;
	sORDCHAR *c = Ordem_Get( p );
	cls = Ordem_Class( p , c );
	if ( c->visited || c->hint==day || !cls ) return;
	c->hint = day;
	wsprintf( text , "Alguem como voce espera a sua visita: %s. Abra a janela da Ordem para eu marcar no mapa." , Casas_Where( cls ) );
	Ordem_Notice( p , text );
	Ordem_Send( p );
}

// the title under the name for the highest post ("" = none: not sworn or still Iniciado); used by Titulo.cpp
void Ordem_Title( rsPLAYINFO *p , char *out , int size )
{
	out[0] = 0;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	sORDCHAR *c = Ordem_Get( p );
	if ( !c->joined || c->rank<1 ) return;
	lstrcpyn( out , OrdemPost[c->rank+1] , size );
	if ( c->rank!=4 && lstrlen( out )+10<size ) lstrcat( out , " da Ordem" );
}

int Ordem_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )		// Titulo.cpp: only the next post
{
	if ( !p || !p->smCharInfo.szName[0] || max<1 ) return 0;
	sORDCHAR *c = Ordem_Get( p );
	int post = c->joined ? c->rank+2 : 2;		// the first post (Iniciado) shows no title
	if ( post>ORD_POSTS ) return 0;
	Ordem_CheckLoad();
	lstrcpyn( out->text , OrdemPost[post] , sizeof(out->text) );
	if ( post!=5 ) lstrcat( out->text , " da Ordem" );
	out->src = TIT_ORDEM; out->param = Need[post].level;
	out->tier = post>=9 ? TIT_LENDARIO : post>=7 ? TIT_EPICO : post>=5 ? TIT_RARO : TIT_COMUM;
	return 1;
}

void Ordem_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	sORDCHAR *c; int boss;
	if ( !p || !lpChar || !p->smCharInfo.szName[0] || lpChar->lpMasterPlayInfo ) return;
	Prova_OnKill( p , lpChar );
	c = Ordem_Get( p );
	if ( !c->joined ) return;
	Ordem_CheckLoad();
	boss = Jornada_IsBoss( lpChar );
	if ( c->kills<100000000 ) c->kills++;
	if ( boss ) c->bosses++;
	c->dirty++;
	if ( c->rank+2<=ORD_POSTS && Ordem_InMap( (STG_AREA *)lpChar->lpExt1 , Ordem_HuntMap( c ) ) ) Step( p , c , ORD_HUNT );
	if ( lpChar->smCharInfo.Level>=p->smCharInfo.Level-15 ) AddPoints( p , c , ORD_HUNT , boss ? PtBoss : PtHunt );		// what is far below the character is worth nothing in the week
	if ( c->dirty>=25 ) Ordem_Save( c );
}

// A masmorra challenge ended well (Masmorras.cpp). level: of the lowest of the group; right: at the dungeon's own level,
// not a training. Whoever takes along someone well below himself helps, even where he can no longer win anything.
void Ordem_OnDungeon( rsPLAYINFO *p , int level , int right )
{
	sORDCHAR *c;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	c = Ordem_Get( p );
	if ( !c->joined ) return;
	Ordem_CheckLoad();
	int post = c->rank+2>ORD_POSTS ? ORD_POSTS : c->rank+2;
	if ( level<=p->smCharInfo.Level-Need[post].gap ) {
		AddPoints( p , c , ORD_HELP , PtHelp );
		Step( p , c , ORD_HELP );
	}
	else if ( right ) AddPoints( p , c , ORD_HELP , PtDungeon );
	if ( c->dirty ) Ordem_Save( c );
}

void Ordem_OnCraft( rsPLAYINFO *p )			// an aging or a mix that worked (OnSever.cpp)
{
	if ( !p || !p->smCharInfo.szName[0] ) return;
	sORDCHAR *c = Ordem_Get( p );
	if ( !c->joined ) return;
	Ordem_CheckLoad();
	AddPoints( p , c , ORD_CRAFT , PtCraft );
	Step( p , c , ORD_CRAFT );
	if ( c->dirty ) Ordem_Save( c );
}

void Ordem_Proved( rsPLAYINFO *p )			// the class challenge was won (OrdemProva.cpp); points once a day
{
	sORDCHAR *c = Ordem_Get( p ); int day = (int)( Ordem_LocalSecs()/86400 );
	sORDWEEK *w = WeekOf( p , c , TRUE );
	if ( w && w->day!=day ) { w->cls = c->cls; w->day = day; WeekDirty = 1; AddPoints( p , c , ORD_PROVE , PtProve ); }
	Step( p , c , ORD_PROVE );
	if ( c->dirty ) Ordem_Save( c );
}

static int NearMark( rsPLAYINFO *p , sORDMARK *m )
{
	if ( !m->name[0] || (int)p->Position.Area!=m->field ) return FALSE;
	int dx = ( p->Position.x>>FLOATNS )-m->x, dz = ( p->Position.z>>FLOATNS )-m->z;
	return abs( dx )<=ORD_MARK_NEAR && abs( dz )<=ORD_MARK_NEAR && dx*dx+dz*dz<=ORD_MARK_NEAR*ORD_MARK_NEAR;
}

static void Walked( rsPLAYINFO *p )			// once a second: did he reach a mark, his house or the house of another Order?
{
	char text[160];
	sORDCHAR *c = Ordem_Get( p );
	int cls = Ordem_Class( p , c );
	if ( !cls || p->smCharInfo.Life[0]<=0 ) return;
	if ( !c->visited && Casas_At( p , cls ) ) Visit( p , c );
	if ( !c->joined ) return;
	int post = c->rank+2;
	if ( post<=ORD_POSTS ) for ( int i=0; i<ORD_MARKS; i++ ) if ( !( ( c->marks>>i )&1 ) && NearMark( p , &Mark[post][i] ) ) {
		c->marks |= 1<<i;
		wsprintf( text , "Voce encontrou: %s." , Mark[post][i].name );
		Ordem_Notice( p , text );
		AddPoints( p , c , ORD_EXPLORE , PtMark );
		Step( p , c , ORD_EXPLORE );
		Ordem_Save( c );
		Ordem_Send( p );
		break;
	}
	for ( int k=1; k<=ORD_CLASSES; k++ ) if ( k!=c->cls && Casas_At( p , k ) ) {
		sORDWEEK *w = WeekOf( p , c , TRUE );
		if ( !w || ( w->houses>>k )&1 ) break;
		w->houses |= 1<<k; w->cls = c->cls; WeekDirty = 1;
		AddPoints( p , c , ORD_EXPLORE , PtHouse );
		wsprintf( text , "Visita a casa da Ordem %s: %d pontos para a sua Ordem." , OrdemName[k] , PtHouse );
		Ordem_Notice( p , text );
		break;
	}
}

// ---- the post, the trips -----------------------------------------------------------------------
static void Prize( rsPLAYINFO *p , int post )
{
	char doc[100];
	wsprintf( doc , "Ordem - %s" , OrdemPost[post] );
	for ( int i=0; i<PrizeCount; i++ ) if ( Prizes[i].post==post ) {
		if ( !lstrcmpi( Prizes[i].code , "LEMBRANCAS" ) ) Oferenda_AddLemb( p->szID , Prizes[i].qty );
		else for ( int q=0; q<Prizes[i].qty && q<50; q++ ) Premio_Dar( p , Prizes[i].code , doc );
	}
}

static void Promote( rsPLAYINFO *p , sORDCHAR *c )
{
	char text[200];
	if ( c->joined && c->rank+2<=ORD_POSTS && p->smCharInfo.Level<Need[c->rank+2].level ) {
		wsprintf( text , "O posto de %s e de quem chegou ao nivel %d." , OrdemPost[c->rank+2] , Need[c->rank+2].level );
		Ordem_Notice( p , text );
		return;
	}
	if ( !Ready( p , c ) ) { Ordem_Notice( p , "Ainda faltam provas. Tres das cinco bastam." ); return; }
	if ( !Casas_At( p , c->cls ) ) { Ordem_Notice( p , "O posto e entregue pelo seu Mestre, na casa da sua Ordem." ); return; }
	c->rank++; ZeroMemory( c->have , sizeof(c->have) ); c->marks = 0;
	Ordem_Save( c );					// before the prizes: never twice
	Prize( p , c->rank+1 );
	AddPoints( p , c , ORD_PROMOTE , PtPost );
	wsprintf( text , "Voce agora e %s! O premio esta no Distribuidor de Itens." , OrdemPost[c->rank+1] );
	Ordem_Notice( p , text );
	if ( c->rank+1==ORD_POSTS ) wsprintf( text , "O nome de %s foi gravado para sempre na casa da Ordem %s!" , c->name , OrdemName[c->cls] );
	else if ( c->rank+1>=5 ) wsprintf( text , "%s agora e %s, na Ordem %s!" , c->name , OrdemPost[c->rank+1] , OrdemName[c->cls] );
	else return;
	rsSetNoticeMessage( text );
	if ( c->rank+1==ORD_POSTS ) {
		FILE *fp = fopen( "DataServer\\Ordem\\eternos.txt" , "a" );
		if ( fp ) { fprintf( fp , "%d %s\n" , c->cls , c->name ); fclose( fp ); }
	}
}

static void Swear( rsPLAYINFO *p , sORDCHAR *c )
{
	char text[200]; int cls = Ordem_Class( p , c );
	if ( c->joined ) { Ordem_Notice( p , "Voce ja fez o juramento." ); return; }
	if ( !cls ) return;
	if ( p->smCharInfo.Level<MinLevel ) { wsprintf( text , "A Ordem aceita quem chegou ao nivel %d." , MinLevel ); Ordem_Notice( p , text ); return; }
	if ( !Casas_At( p , cls ) ) { wsprintf( text , "O juramento se faz diante do Mestre: %s." , Casas_Where( cls ) ); Ordem_Notice( p , text ); return; }
	c->joined = 1; c->cls = cls; c->kills = c->bosses = c->rank = c->marks = 0; c->visited = 1;
	ZeroMemory( c->have , sizeof(c->have) );
	Ordem_Save( c );
	Prize( p , 1 );
	Ordem_Notice( p , "Juramento feito. Voce agora e Iniciado da sua Ordem." );
	Cartas_On( p , "ordem" , 0 );
}

static void Warp( rsPLAYINFO *p , int field , int x , int z )
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.code = smTRANSCODE_WARPFIELD; t.size = sizeof( smTRANS_COMMAND );
	t.WParam = field; t.SParam = x*fONE; t.LParam = z*fONE;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	p->Position.x = x*fONE; p->Position.z = z*fONE;
}

static int Open( int field )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==field ) return TRUE;
	return FALSE;
}

static int MayLeave( rsPLAYINFO *p )		// not dead, not from a duel, an event, the castle or the Sod
{
	STG_AREA *a;
	if ( !p->lpsmSock ) return FALSE;
	if ( p->smCharInfo.Life[0]<=0 ) { Ordem_Notice( p , "Levante-se antes." ); return FALSE; }
	a = FindStageField( p->Position.x , p->Position.z );
	if ( p->EventMode || Pvp_IsField( (int)p->Position.Area ) || ( a && a->lpField && ( a->lpField->State==FIELD_STATE_CASTLE ||
		a->lpField->FieldCode==QUEST_ARENA_FIELD || rsIsSodField( a->lpField->FieldCode ) ) ) ) { Ordem_Notice( p , "Volte a uma cidade antes." ); return FALSE; }
	return TRUE;
}

static void GoHouse( rsPLAYINFO *p )
{
	char text[200]; int field, x, z;
	sORDCHAR *c = Ordem_Get( p );
	int cls = Ordem_Class( p , c );
	if ( !cls || !Casas_Place( cls , &field , &x , &z ) || !Open( field ) ) { Ordem_Notice( p , "A casa da sua Ordem esta fechada agora." ); return; }
	if ( Casas_At( p , cls ) ) { Ordem_Notice( p , "Voce ja esta na casa da sua Ordem." ); return; }
	if ( !c->visited && !Caravan( p , cls ) ) {
		if ( cls==2 || cls==11 ) wsprintf( text , "A caravana gratis para %s sai de Ricarten ou de Pillai." , Casas_Where( cls ) );
		else wsprintf( text , "A primeira viagem e a pe: %s. Depois dela o caminho e livre." , Casas_Where( cls ) );
		Ordem_Notice( p , text );
		return;
	}
	if ( MayLeave( p ) ) Warp( p , field , x , z );
}

static void GoSede( rsPLAYINFO *p )
{
	if ( !Ordem_Get( p )->joined ) { Ordem_Notice( p , "O Salao das Onze so se abre para quem fez o juramento." ); return; }
	if ( (int)p->Position.Area==ORD_SEDE ) { Ordem_Notice( p , "Voce ja esta no Salao." ); return; }
	if ( !Open( ORD_SEDE ) ) { Ordem_Notice( p , "O Salao esta fechado agora." ); return; }
	if ( MayLeave( p ) ) Warp( p , ORD_SEDE , -130060 , -83990 );		// the south side of the garden, facing the ring of statues
}

static void GoCity( rsPLAYINFO *p )			// back from the Salao or from a house, for free
{
	sFIELD *f = &sField[ JOB_IS_TEMPSKRON( p->smCharInfo.JOB_CODE ) ? START_FIELD_NUM : START_FIELD_MORYON ];
	int at = (int)p->Position.Area==ORD_SEDE;
	for ( int k=1; k<=ORD_CLASSES; k++ ) if ( Casas_At( p , k ) ) at = 1;
	if ( !at ) { Ordem_Notice( p , "A volta gratis sai da casa de uma Ordem ou do Salao das Onze." ); return; }
	if ( !MayLeave( p ) ) return;
	if ( f->StartPointCnt>0 ) Warp( p , f->FieldCode , f->StartPoint[0].x , f->StartPoint[0].y );
	else Warp( p , f->FieldCode , f->cX , f->cZ );
}

void Ordem_Tick()			// the houses, the marks and the challenges every second; the week every 10
{
	static DWORD last = 0; static int count = 0;
	if ( last && GetTickCount()-last<1000 ) return;
	last = GetTickCount();
	Ordem_CheckLoad();
	Casas_Tick( count );
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Ordem_Playing( &rsPlayInfo[i] ) ) Walked( &rsPlayInfo[i] );
	Prova_Tick();
	if ( count++%10==0 ) WeekCheck();
}

// 0 Iniciado, up to 9 Eterno; -1 before the oath (Forca.cpp)
int Ordem_Rank( rsPLAYINFO *p )
{
	sORDCHAR *c = Ordem_Get( p );
	return c->joined ? c->rank : -1;
}

int Ordem_Posto( rsPLAYINFO *p ) { return Ordem_Rank( p )+1; }		// 0 without an Order, 1 Iniciado, up to 10 Eterno (Classes.cpp)

int Ordem_Joined( rsPLAYINFO *p ) { return Ordem_Get( p )->joined; }		// for the letters (Cartas.cpp)

int Ordem_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { Ordem_Send( p ); return FALSE; }
	if ( _strnicmp( szChatCommand , "/ordem_" , 7 ) ) return FALSE;
	char *s = szChatCommand+7;
	if ( !lstrcmpi( s , "dados" ) ) { Ordem_Send( p ); return TRUE; }
	if ( !lstrcmpi( s , "mundo" ) ) { Ordem_Send( p ); SendWorld( p ); return TRUE; }
	if ( !lstrcmpi( s , "casa" ) ) { GoHouse( p ); return TRUE; }
	if ( !lstrcmpi( s , "volta" ) || !lstrcmpi( s , "sair" ) ) { GoCity( p ); return TRUE; }
	if ( !lstrcmpi( s , "sede" ) ) { GoSede( p ); return TRUE; }
	if ( !lstrcmpi( s , "posto" ) ) { Ordem_CheckLoad(); Promote( p , Ordem_Get( p ) ); Ordem_Send( p ); return TRUE; }
	if ( !lstrcmpi( s , "juramento" ) ) { Ordem_CheckLoad(); Swear( p , Ordem_Get( p ) ); Ordem_Send( p ); return TRUE; }
	if ( !lstrcmpi( s , "provar" ) ) { Prova_Start( p ); return TRUE; }
	if ( !lstrcmpi( s , "desistir" ) ) { Prova_Stop( p ); return TRUE; }
	return Mes_ChatCommand( p , s );
}
