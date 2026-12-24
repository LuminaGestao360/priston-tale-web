// Ordem.cpp - the Ordens de classe: every class has an Order. A character of level 20+ swears the oath
// ("/ordem_juramento"), enters the Sede das Ordens (field 47, the old Ricarten: only for who swore) and climbs the ranks
// Iniciado, Companheiro, Veterano, Mestre da Ordem. See ordem.md.
// Each rank is a trial with three tasks: monsters of one map (each class has its own), bosses, and masmorra challenges won.
// When the three are done the character goes back to its Master in the Sede and receives the rank ("/ordem_posto"): a title
// under the name (Titulo.cpp) and items in the Item Distributor.
// The 11 Orders also dispute the week (Monday to Sunday, Brasilia): Order score = its best members added up. The winner is
// announced to everyone and its members who took part receive Lembrancas. No combat power in any of it.
// Config dist/server/Ordem.txt (re-read every 5 minutes):
//   nivel 20                             minimum level to swear
//   prova N NIVEL MONSTROS CHEFES DESAFIOS     N = 1..3 (Companheiro, Veterano, Mestre)
//   lugar N CLASSE MAPA                  map of the hunt (stage file name) for rank N and class 1..11
//   premio N CODE [QTD]                  item for reaching rank N
//   pontos CACA CHEFE DESAFIO POSTO      points of the week
//   semana MELHORES MINIMO LEMB-CAMPEA LEMB-OUTRAS TETO-CACA
// Character file DataServer\Ordem\<hash>\<name>.txt: "joined kills bosses rank class hunt boss dungeon". Files of the first
// version have five numbers: the rank stays and what was already hunted is worth its share of the trial (Convert).
// Kills are kept in memory and saved every 25 kills. DataServer\Ordem\semana.txt: "week", then "class hunted points login name".
//   #PTDAILY|R|S|joined;class;rank;kills;bosses;nextKills;nextBosses;nextName     (answer to /diarias_dados and /ordem_dados)
//   #PTDAILY|R|T|hunt;need;boss;need;dungeon;need;minLevel;level;ready;inSede;map  the trial of the next rank
//   #PTDAILY|R|W|seconds left;my points;champion class;champion score;score 1;...;score 11     the week
//   #PTDAILY|R|A|class                                                             a Master was clicked: open that Order
//   #PTDAILY|R|N|text                                                              notice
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
int rsSetNoticeMessage( char *szMessage );
extern STG_AREA *FindStageField( int x, int z );						// OnSever.cpp
void Oferenda_AddLemb( const char *szID , int add );					// Oferenda.cpp
int Pvp_IsField( int field );											// Pvp.cpp
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp

#define ORD_RANKS 3
#define ORD_PRIZES 12
#define ORD_CACHE 256
#define ORD_CLASSES 11
#define ORD_SEDE 47					// field.cpp
#define ORD_SEDE_X (-130060)		// where who enters appears: the south side of the garden, facing the ring of Masters
#define ORD_SEDE_Z (-83990)
#define ORD_WEEK_MAX 4000			// characters with points in one week

static const char *RankName[ORD_RANKS+1] = { "Iniciado" , "Companheiro" , "Veterano" , "Mestre da Ordem" };

struct sORDPRIZE { int rank; char code[16]; int qty; };
static int MinLevel = 20;
static int NeedLevel[ORD_RANKS+1] = { 0 , 20 , 50 , 90 };
static int NeedKills[ORD_RANKS+1] = { 0 , 200 , 500 , 1000 };
static int NeedBoss[ORD_RANKS+1] = { 0 , 1 , 5 , 15 };
static int NeedDungeon[ORD_RANKS+1] = { 0 , 1 , 3 , 10 };
static char HuntMap[ORD_RANKS+1][ORD_CLASSES+1][32];		// "" = anywhere
static int PtHunt = 1, PtBoss = 25, PtDungeon = 100, PtRank = 500;
static int WeekBest = 10, WeekMin = 100, WeekLembWin = 40, WeekLembAll = 10, WeekHuntCap = 5000;
static sORDPRIZE Prizes[ORD_PRIZES];
static int PrizeCount = 0;
static DWORD dwLoaded = 0;
static int Loaded = 0;

struct sORDCHAR { char name[32]; int joined, kills, bosses, rank, cls, hunt, boss, dungeon, dirty; };
static sORDCHAR Cache[ORD_CACHE];
static int CacheNext = 0;

static void CheckLoad()
{
	char line[160]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount();
	PrizeCount = 0;
	fp = fopen( "Ordem.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int n, k, b, q, l, d; char code[16], map[32];
		if ( !strncmp( line , "nivel " , 6 ) ) { MinLevel = atoi( line+6 ); continue; }
		if ( sscanf( line , "prova %d %d %d %d %d" , &n , &l , &k , &b , &d )==5 && n>=1 && n<=ORD_RANKS ) { NeedLevel[n] = l; NeedKills[n] = k; NeedBoss[n] = b; NeedDungeon[n] = d; continue; }
		if ( sscanf( line , "lugar %d %d %31s" , &n , &k , map )==3 && n>=1 && n<=ORD_RANKS && k>=1 && k<=ORD_CLASSES ) { lstrcpy( HuntMap[n][k] , map ); continue; }
		if ( sscanf( line , "pontos %d %d %d %d" , &n , &k , &b , &d )==4 ) { PtHunt = n; PtBoss = k; PtDungeon = b; PtRank = d; continue; }
		if ( sscanf( line , "semana %d %d %d %d %d" , &n , &k , &b , &d , &l )==5 && n>0 ) { WeekBest = n; WeekMin = k; WeekLembWin = b; WeekLembAll = d; WeekHuntCap = l; continue; }
		if ( !strncmp( line , "premio " , 7 ) && PrizeCount<ORD_PRIZES ) {
			q = 1;
			if ( sscanf( line+7 , "%d %15s %d" , &n , code , &q )>=2 && n>=1 && n<=ORD_RANKS ) {
				Prizes[PrizeCount].rank = n; lstrcpy( Prizes[PrizeCount].code , code ); Prizes[PrizeCount].qty = q<1 ? 1 : q; PrizeCount++;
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
	CreateDirectory( "DataServer\\Ordem" , NULL );
	wsprintf( szFile , "DataServer\\Ordem\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Ordem\\%02d\\%s.txt" , h%100 , name );
}

static void Save( sORDCHAR *c )
{
	char szFile[128]; FILE *fp;
	CharFile( c->name , szFile );
	fp = fopen( szFile , "w" );
	if ( !fp ) return;
	fprintf( fp , "%d %d %d %d %d %d %d %d\n" , c->joined , c->kills , c->bosses , c->rank , c->cls , c->hunt , c->boss , c->dungeon );
	fclose( fp );
	c->dirty = 0;
}

// A character of the first version (1000, 5000 + 10 bosses, 20000 + 50 bosses since the oath): what it did towards the
// next rank is worth the same share of the new trial.
static void Convert( sORDCHAR *c )
{
	static const int old[ORD_RANKS+1] = { 0 , 1000 , 5000 , 20000 };
	int r = c->rank+1;
	if ( !c->joined || r>ORD_RANKS ) return;
	c->hunt = c->kills>=old[r] ? NeedKills[r] : (int)( (INT64)NeedKills[r]*c->kills/old[r] );
	c->boss = c->bosses<NeedBoss[r] ? c->bosses : NeedBoss[r];
}

static sORDCHAR *Get( rsPLAYINFO *p )
{
	char szFile[128]; FILE *fp; sORDCHAR *c;
	for ( int i=0; i<ORD_CACHE; i++ ) if ( lstrcmpi( Cache[i].name , p->smCharInfo.szName )==0 ) return &Cache[i];
	c = &Cache[CacheNext]; CacheNext = ( CacheNext+1 )%ORD_CACHE;
	if ( c->name[0] && c->dirty ) Save( c );
	ZeroMemory( c , sizeof(sORDCHAR) );
	lstrcpyn( c->name , p->smCharInfo.szName , sizeof(c->name) );
	CharFile( c->name , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		int n = fscanf( fp , "%d %d %d %d %d %d %d %d" , &c->joined , &c->kills , &c->bosses , &c->rank , &c->cls , &c->hunt , &c->boss , &c->dungeon );
		fclose( fp );
		if ( c->rank<0 || c->rank>ORD_RANKS ) c->rank = 0;
		if ( n==5 ) { CheckLoad(); Convert( c ); Save( c ); }
	}
	return c;
}

static void Notice( rsPLAYINFO *p , const char *text )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|R|N|%s" , text );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> Ordem: %s" , text );
	SendQuickMessage2( p , msg );
}

// ---- the week ----------------------------------------------------------------------------------
struct sORDWEEK { char name[32], id[32]; int cls, hunt, pts; };
static sORDWEEK Week[ORD_WEEK_MAX];
static int WeekCount = 0, WeekNow = 0, WeekLoaded = 0, WeekDirty = 0;
static int ChampCls = 0, ChampScore = 0;
static DWORD dwWeekSaved = 0;
static const char *WeekFile = "DataServer\\Ordem\\semana.txt";
static const char *WeekTemp = "DataServer\\Ordem\\semana.novo";
static const char *ChampFile = "DataServer\\Ordem\\campea.txt";
static const char *OrderName[ORD_CLASSES+1] = { "" , "do Punho Ardente" , "da Engrenagem Eterna" , "do Vento Claro" , "da Lanca Firme" , "da Aurora de Prata" ,
	"do Escudo Vigilante" , "da Chama Antiga" , "da Luz Serena" , "da Sombra Atenta" , "do Espirito Livre" , "da Palma Silenciosa" };

// Weeks since a Monday, in Brasilia time (UTC-3). 1970-01-05 was a Monday.
static INT64 LocalSecs() { return (INT64)time( NULL )-3*3600-4*86400; }
static int WeekId() { return (int)( LocalSecs()/( 7*86400 ) ); }
static int WeekLeft() { return (int)( 7*86400-LocalSecs()%( 7*86400 ) ); }

static void WeekSave()
{
	FILE *fp;
	CreateDirectory( "DataServer\\Ordem" , NULL );
	fp = fopen( WeekTemp , "w" );
	if ( !fp ) return;
	fprintf( fp , "%d\n" , WeekNow );
	for ( int i=0; i<WeekCount; i++ ) fprintf( fp , "%d %d %d %s %s\n" , Week[i].cls , Week[i].hunt , Week[i].pts , Week[i].id , Week[i].name );
	fclose( fp );
	DeleteFile( WeekFile );
	MoveFile( WeekTemp , WeekFile );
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
		wsprintf( t , "A Ordem %s venceu a semana com %d pontos! Uma nova disputa comeca agora." , OrderName[best] , ChampScore );
		rsSetNoticeMessage( t );
	}
}

static void WeekCheck()
{
	char line[160]; FILE *fp;
	CheckLoad();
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
				if ( sscanf( line , "%d %d %d %31s %31[^\r\n]" , &w->cls , &w->hunt , &w->pts , w->id , w->name )==5 && w->cls>=1 && w->cls<=ORD_CLASSES ) WeekCount++;
			}
			fclose( fp );
		}
	}
	if ( WeekNow!=WeekId() ) WeekClose();
	else if ( WeekDirty && GetTickCount()-dwWeekSaved>60000 ) WeekSave();
}

static sORDWEEK *WeekOf( rsPLAYINFO *p )
{
	for ( int i=0; i<WeekCount; i++ ) if ( !lstrcmpi( Week[i].name , p->smCharInfo.szName ) ) return &Week[i];
	return NULL;
}

static void AddPoints( rsPLAYINFO *p , sORDCHAR *c , int pts , int hunt )
{
	sORDWEEK *w;
	if ( pts<=0 || c->cls<1 || c->cls>ORD_CLASSES ) return;
	WeekCheck();
	w = WeekOf( p );
	if ( !w ) {
		if ( WeekCount>=ORD_WEEK_MAX ) return;
		w = &Week[WeekCount++];
		ZeroMemory( w , sizeof(sORDWEEK) );
		lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	}
	lstrcpyn( w->id , p->szID , sizeof(w->id) );
	w->cls = c->cls;
	if ( hunt ) {
		if ( w->hunt>=WeekHuntCap ) return;			// hunting alone, day and night, does not decide the week
		w->hunt += pts;
	}
	w->pts += pts;
	WeekDirty = 1;
}

// ---- the trial ---------------------------------------------------------------------------------
static int Ready( sORDCHAR *c )
{
	int r = c->rank+1;
	return c->joined && r<=ORD_RANKS && c->hunt>=NeedKills[r] && c->boss>=NeedBoss[r] && c->dungeon>=NeedDungeon[r];
}

static void SendState( rsPLAYINFO *p )
{
	char msg[240]; sORDCHAR *c; sORDWEEK *w; int score[ORD_CLASSES+1];
	if ( !p->lpsmSock ) return;
	WeekCheck();
	c = Get( p );
	int r = c->rank+1, on = c->joined && r<=ORD_RANKS, cls = c->joined ? c->cls : (int)p->smCharInfo.JOB_CODE;
	wsprintf( msg , "#PTDAILY|R|S|%d;%d;%d;%d;%d;%d;%d;%s" , c->joined , cls , c->rank , c->kills , c->bosses ,
		on ? NeedKills[r] : 0 , on ? NeedBoss[r] : 0 , on ? RankName[r] : "" );
	SendQuickMessage2( p , msg );
	if ( on ) {
		wsprintf( msg , "#PTDAILY|R|T|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%s" , c->hunt , NeedKills[r] , c->boss , NeedBoss[r] , c->dungeon , NeedDungeon[r] ,
			NeedLevel[r] , p->smCharInfo.Level , Ready( c ) , (int)p->Position.Area==ORD_SEDE , cls>=1 && cls<=ORD_CLASSES ? HuntMap[r][cls] : "" );
		SendQuickMessage2( p , msg );
	}
	else {
		wsprintf( msg , "#PTDAILY|R|T|0;0;0;0;0;0;%d;%d;0;%d;" , MinLevel , p->smCharInfo.Level , (int)p->Position.Area==ORD_SEDE );
		SendQuickMessage2( p , msg );
	}
	Scores( score );
	w = WeekOf( p );
	wsprintf( msg , "#PTDAILY|R|W|%d;%d;%d;%d" , WeekLeft() , w ? w->pts : 0 , ChampCls , ChampScore );
	for ( int k=1; k<=ORD_CLASSES; k++ ) wsprintf( msg+lstrlen( msg ) , ";%d" , score[k] );
	SendQuickMessage2( p , msg );
}

// a Master of the Sede was clicked (Svr_Damge.cpp, NPC codes 151 to 161)
void Ordem_OnMaster( rsPLAYINFO *p , int cls )
{
	char msg[40];
	if ( !p || cls<1 || cls>ORD_CLASSES ) return;
	SendState( p );
	wsprintf( msg , "#PTDAILY|R|A|%d" , cls );
	SendQuickMessage2( p , msg );
}

// the title under the name for the highest rank ("" = none: not sworn or still Iniciado); used by Titulo.cpp
void Ordem_Title( rsPLAYINFO *p , char *out , int size )
{
	out[0] = 0;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	sORDCHAR *c = Get( p );
	if ( !c->joined || c->rank<1 ) return;
	lstrcpyn( out , RankName[c->rank] , size );
	lstrcat( out , " da Ordem" );
	if ( c->rank==3 ) lstrcpyn( out , RankName[3] , size );
}

// one step of the trial; says so only when that task ends
static void Step( rsPLAYINFO *p , sORDCHAR *c , int *have , int need , const char *task )
{
	char text[160];
	if ( *have>=need ) return;
	( *have )++; c->dirty++;
	if ( *have<need ) return;
	wsprintf( text , Ready( c ) ? "Prova concluida! Volte a Sede e fale com o seu Mestre." : "%s: tarefa cumprida." , task );
	Notice( p , text );
	Save( c );
	SendState( p );
}

static int InMap( smCHAR *m , const char *map )
{
	if ( !map[0] ) return TRUE;
	STG_AREA *a = (STG_AREA *)m->lpExt1;
	if ( !a || !a->lpField ) return FALSE;
	const char *f = a->lpField->szName;
	char name[64]; int n = 0;
	for ( const char *q=f; *q; q++ ) if ( *q=='\\' || *q=='/' ) f = q+1;
	if ( ( f[0]=='o' || f[0]=='O' ) && f[1]=='_' ) f += 2;		// the old copy of a map counts as the map
	for ( ; *f && *f!='.' && n<63; f++ ) name[n++] = *f;
	name[n] = 0;
	return !lstrcmpi( name , map );
}

void Ordem_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	sORDCHAR *c; int boss, r;
	if ( !p || !lpChar || !p->smCharInfo.szName[0] || lpChar->lpMasterPlayInfo ) return;
	c = Get( p );
	if ( !c->joined ) return;
	CheckLoad();
	boss = Jornada_IsBoss( lpChar );
	if ( c->kills<100000000 ) c->kills++;
	if ( boss ) c->bosses++;
	c->dirty++;
	r = c->rank+1;
	if ( r<=ORD_RANKS && p->smCharInfo.Level>=NeedLevel[r] ) {
		if ( c->hunt<NeedKills[r] && ( c->cls<1 || c->cls>ORD_CLASSES || InMap( lpChar , HuntMap[r][c->cls] ) ) ) Step( p , c , &c->hunt , NeedKills[r] , "Cacada" );
		if ( boss ) Step( p , c , &c->boss , NeedBoss[r] , "Chefes" );
	}
	if ( lpChar->smCharInfo.Level>=p->smCharInfo.Level-15 ) {		// what is far below the character is worth nothing in the week
		if ( boss ) AddPoints( p , c , PtBoss , FALSE );
		else AddPoints( p , c , PtHunt , TRUE );
	}
	if ( c->dirty>=25 ) Save( c );
}

void Ordem_OnDungeon( rsPLAYINFO *p )			// a masmorra challenge was won at the right level (Masmorras.cpp)
{
	sORDCHAR *c; int r;
	if ( !p || !p->smCharInfo.szName[0] ) return;
	c = Get( p );
	if ( !c->joined ) return;
	CheckLoad();
	r = c->rank+1;
	if ( r<=ORD_RANKS && p->smCharInfo.Level>=NeedLevel[r] ) Step( p , c , &c->dungeon , NeedDungeon[r] , "Masmorra" );
	AddPoints( p , c , PtDungeon , FALSE );
	Save( c );
}

static void Promote( rsPLAYINFO *p , sORDCHAR *c )
{
	char text[160], doc[100];
	if ( !Ready( c ) ) { Notice( p , "A prova ainda nao terminou." ); return; }
	if ( (int)p->Position.Area!=ORD_SEDE ) { Notice( p , "O posto e entregue pelo seu Mestre, na Sede das Ordens." ); return; }
	c->rank++; c->hunt = c->boss = c->dungeon = 0;
	Save( c );					// before the prizes: never twice
	wsprintf( text , "Voce agora e %s da Ordem! Premio no Distribuidor de Itens." , c->rank==ORD_RANKS ? "Mestre" : RankName[c->rank] );
	wsprintf( doc , "Ordem - %s" , RankName[c->rank] );
	for ( int i=0; i<PrizeCount; i++ ) if ( Prizes[i].rank==c->rank )
		for ( int q=0; q<Prizes[i].qty && q<50; q++ ) rsAddPostBoxItem( p , Prizes[i].code , doc );
	AddPoints( p , c , PtRank , FALSE );
	Notice( p , text );
	if ( c->rank==ORD_RANKS && c->cls>=1 && c->cls<=ORD_CLASSES ) {
		wsprintf( text , "%s agora e Mestre da Ordem %s!" , p->smCharInfo.szName , OrderName[c->cls] );
		rsSetNoticeMessage( text );
	}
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

static void GoSede( rsPLAYINFO *p )
{
	STG_AREA *a; int open = 0;
	if ( !p->lpsmSock ) return;
	if ( !Get( p )->joined ) { Notice( p , "A Sede so se abre para quem fez o juramento." ); return; }
	if ( (int)p->Position.Area==ORD_SEDE ) { Notice( p , "Voce ja esta na Sede." ); return; }
	for ( int i=0; i<STAGE_AREA_MAX; i++ ) if ( StageArea[i].lpStage && StageArea[i].lpField && StageArea[i].lpField->FieldCode==ORD_SEDE ) open = 1;
	if ( !open ) { Notice( p , "A Sede esta fechada agora." ); return; }
	if ( p->smCharInfo.Life[0]<=0 ) { Notice( p , "Levante-se antes." ); return; }
	a = FindStageField( p->Position.x , p->Position.z );
	if ( p->EventMode || Pvp_IsField( (int)p->Position.Area ) || ( a && a->lpField && ( a->lpField->State==FIELD_STATE_CASTLE ||
		a->lpField->FieldCode==QUEST_ARENA_FIELD || rsIsSodField( a->lpField->FieldCode ) ) ) ) { Notice( p , "Volte a uma cidade antes." ); return; }
	Warp( p , ORD_SEDE , ORD_SEDE_X , ORD_SEDE_Z );
}

static void LeaveSede( rsPLAYINFO *p )
{
	sFIELD *f = &sField[ JOB_IS_TEMPSKRON( p->smCharInfo.JOB_CODE ) ? START_FIELD_NUM : START_FIELD_MORYON ];
	if ( !p->lpsmSock || (int)p->Position.Area!=ORD_SEDE ) return;
	if ( f->StartPointCnt>0 ) Warp( p , f->FieldCode , f->StartPoint[0].x , f->StartPoint[0].y );
	else Warp( p , f->FieldCode , f->cX , f->cZ );
}

void Ordem_Tick()			// closes the week on Monday and saves the points, every 10 seconds
{
	static DWORD last = 0;
	if ( last && GetTickCount()-last<10000 ) return;
	last = GetTickCount();
	WeekCheck();
}

// 0 Iniciado, up to the last rank; -1 before the oath (Forca.cpp)
int Ordem_Rank( rsPLAYINFO *p )
{
	CheckLoad();
	sORDCHAR *c = Get( p );
	return c->joined ? c->rank : -1;
}

int Ordem_Joined( rsPLAYINFO *p )		// for the letters (Cartas.cpp)
{
	CheckLoad();
	return Get( p )->joined;
}

int Ordem_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { SendState( p ); return FALSE; }
	if ( lstrcmpi( szChatCommand , "/ordem_dados" )==0 ) { SendState( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/ordem_sede" )==0 ) { GoSede( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/ordem_sair" )==0 ) { LeaveSede( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/ordem_posto" )==0 ) { CheckLoad(); Promote( p , Get( p ) ); SendState( p ); return TRUE; }
	if ( lstrcmpi( szChatCommand , "/ordem_juramento" )==0 ) {
		sORDCHAR *c; CheckLoad(); c = Get( p );
		if ( c->joined ) Notice( p , "Voce ja fez o juramento." );
		else if ( p->smCharInfo.Level<MinLevel ) { char t[100]; wsprintf( t , "A Ordem aceita quem chegou ao nivel %d." , MinLevel ); Notice( p , t ); }
		else {
			c->joined = 1; c->cls = (int)p->smCharInfo.JOB_CODE; c->kills = c->bosses = c->rank = c->hunt = c->boss = c->dungeon = 0;
			Save( c );
			Notice( p , "Juramento feito. A Sede das Ordens esta aberta para voce." );
			Cartas_On( p , "ordem" , 0 );
		}
		SendState( p );
		return TRUE;
	}
	return FALSE;
}
