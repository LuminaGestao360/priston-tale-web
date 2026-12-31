// Divino.cpp - "Caminho dos Deuses": the only way to the divine items. See divinos.md. Nothing here is ever sold.
//
// Four gods, three oaths each. An oath is counted by the server while the character plays:
//   1 Migal, courage       bosses he helped to bring down in the last chapters of the Jornada
//   2 Midranda, the song   chapters of the Jornada with Gold on every map (what he already had counts)
//   3 Muspell, the face    vigils: days with that many monsters hunted in the last chapters, one a day
//   4 Ramiel, the name     Desafios of dungeons, worth more beside someone of a much lower level
// The path opens when the character concludes the chapter "abre" of Divino.txt. From there:
//   the three oaths of a god               his piece: gauntlets, bracelet, boots or ring
//   those of the god who guards the class, and the first oath of the other three      the armor (or robe)
//   the twelve oaths                       one weapon of the Coalizao, chosen by the player, and the shield or orb of the class
//   the four pieces and the armor received   the aura Filho dos Deuses, for good and only a look (Aura.cpp)
// Each prize once for each character, and only he can take it from the Item Distributor.
//
// Numbers: Divino.txt beside server.exe, read again every 5 minutes. DataServer\Divino\<hash>\<character>.txt keeps the counts.
// To the page (divinos.js):
//   #PTDAILY|DIV|S|open;god of the class;class;level;oaths (bits);prizes taken (bits);gm;kills of today;kills of a vigil;
//                  vigil of today done;chapter that opens;chapter the hunt counts from
//   #PTDAILY|DIV|P|count,oath 1,oath 2,oath 3;...       one for each god
//   #PTDAILY|DIV|A|weapons the class can use|what comes with it, or 0|the one he took, or 0
//   #PTDAILY|DIV|J|god;oath                             an oath was fulfilled now
//   #PTDAILY|DIV|O                                      the path opened now
//   #PTDAILY|DIV|F                                      the set is complete now: the aura Filho dos Deuses
//   #PTDAILY|DIV|OK|prize|code        #PTDAILY|DIV|ERR|text
// /divino_dados answers S, P and A. /divino_receber N [weapon]: 1 to 4 the piece of a god, 5 the armor, 6 the weapon.
// To every game near: #PTDEUS|god|character|seconds, the god appears behind him (HoNewEffectFunction.cpp).
// GM: /divino_gm_abrir, /divino_gm_jurar GOD, /divino_gm_deus GOD, /divino_gm_zerar
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
extern int rsPostBoxSpecJob;				// record.cpp: the next item is made for this class
extern char *rsPostBoxCharName;				// record.cpp: only this character may take the next item
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );
int rsSetNoticeMessage( char *szMessage );
int Aura_IsGm( rsPLAYINFO *p );				// Aura.cpp
void Titulo_Refresh( rsPLAYINFO *p );		// Titulo.cpp
int Jornada_Concluded( const char *szName , int chapter , int *gold );		// Jornada.cpp

#define DV_GODS		4
#define DV_OATHS	3
#define DV_ARMOR	5
#define DV_WEAPON	6
#define DV_ALL		0xFFF
#define DV_SET		0x3E					// prizes 1 to 5: the four pieces and the armor
#define DV_SECONDS	12						// how long a god stays

enum { DV_BOSS , DV_GOLD , DV_VIGIL , DV_HELP };

struct sDIVCFG { int open, from, need[DV_GODS][DV_OATHS], hunt, below, helpWorth; };
static const sDIVCFG Std = { 12 , 9 , { {5,15,40} , {3,6,10} , {5,12,25} , {5,20,50} } , 300 , 20 , 3 };
static sDIVCFG Cfg = Std;
static DWORD dwCfg = 0;

struct sDIV {
	char name[32];
	int open, count[DV_GODS], day, kills, vigilDay, prizes, oaths;
	char weapon[8];
	int dirty; DWORD asked;
};
static sDIV Slot[CONNECTMAX];

static const char *GodName[DV_GODS+1] = { "" , "Migal" , "Midranda" , "Muspell" , "Ramiel" };
static const char *Piece[DV_GODS+1] = { "" , "DG180" , "OA280" , "DB180" , "OR180" };
static const char *PieceName[DV_GODS+1] = { "" , "as Manoplas de Migal" , "o Bracelete de Midranda" , "as Botas de Muspell" , "o Anel de Ramiel" };
// by JOB_CODE: the god who guards the class, the weapons its OpenItem sheets list it in, robe or armor, what goes with the weapon
static const struct { int god; const char *weapons, *armor, *extra; } Class[12] = {
	{ 0 , "" , "" , "" } ,
	{ 1 , "WA180,WS280,WH180,WP180,WC180" , "DA317" , "DS180" } ,				// Fighter
	{ 2 , "WC180,WH180,WA180,WP180,WS280,WS180,WT180" , "DA317" , "DS180" } ,	// Mechanician
	{ 3 , "WS180,WT180" , "DA317" , "DS180" } ,									// Archer
	{ 4 , "WP180,WA180,WH180,WS280,WC180" , "DA317" , "DS180" } ,				// Pikeman
	{ 1 , "WT180,WP180,WS180,WC180" , "DA317" , "DS180" } ,						// Atalanta
	{ 2 , "WS280,WH180" , "DA317" , "DS180" } ,									// Knight
	{ 3 , "WM180" , "DA417" , "OM180" } ,										// Magician
	{ 4 , "WM180" , "DA417" , "OM180" } ,										// Priestess
	{ 1 , "WD180" , "DA317" , "" } ,											// Assassin
	{ 2 , "WN180" , "DA417" , "" } ,											// Shaman
	{ 3 , "WV180" , "DA317" , "" } };											// Martial Artist
static int JobOf( rsPLAYINFO *p ) { int j = p->smCharInfo.JOB_CODE; return j>0 && j<12 ? j : 0; }

static int Today()
{
	SYSTEMTIME st; GetLocalTime( &st );
	int y = st.wYear, m = st.wMonth, d = st.wDay;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + d;
}

static void CheckCfg()
{
	static const char *Key[DV_GODS] = { "chefes" , "ouro" , "vigilias" , "ajuda" };
	char line[160], key[32]; int a, b, c;
	if ( dwCfg && GetTickCount()-dwCfg<5*60*1000 ) return;
	dwCfg = GetTickCount()|1;
	FILE *fp = fopen( "Divino.txt" , "r" );
	if ( !fp ) return;
	sDIVCFG n = Std;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int got = sscanf( line , "%31s %d %d %d" , key , &a , &b , &c );
		if ( got<2 || key[0]=='/' || a<1 ) continue;
		if ( !lstrcmpi( key , "abre" ) ) n.open = a;
		else if ( !lstrcmpi( key , "desde" ) ) n.from = a;
		else if ( !lstrcmpi( key , "caca" ) ) n.hunt = a;
		else if ( !lstrcmpi( key , "abaixo" ) ) n.below = a;
		else if ( !lstrcmpi( key , "vale" ) ) n.helpWorth = a;
		else if ( got==4 && b>=a && c>=b )
			for ( int g=0; g<DV_GODS; g++ ) if ( !lstrcmpi( key , Key[g] ) ) { n.need[g][0] = a; n.need[g][1] = b; n.need[g][2] = c; }
	}
	fclose( fp );
	Cfg = n;
}

static void DivFile( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Divino" , NULL );
	wsprintf( szFile , "DataServer\\Divino\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Divino\\%02d\\%s.txt" , h%100 , name );
}

static int Save( sDIV *d )
{
	char szFile[128]; FILE *fp;
	if ( !d->name[0] ) return FALSE;
	DivFile( d->name , szFile );
	fp = Guarda_Abrir( szFile );
	if ( !fp ) return FALSE;
	fprintf( fp , "aberto %d\nchefes %d\nvigilias %d\najuda %d\ndia %d\nmortes %d\nvigilia_dia %d\njuramentos %d\npremios %d\n" , d->open ,
		d->count[DV_BOSS] , d->count[DV_VIGIL] , d->count[DV_HELP] , d->day , d->kills , d->vigilDay , d->oaths , d->prizes );
	if ( d->weapon[0] ) fprintf( fp , "arma %s\n" , d->weapon );
	if ( !Guarda_Fechar( fp , szFile ) ) return FALSE;
	d->dirty = 0;
	return TRUE;
}

static void Load( sDIV *d , const char *szName )
{
	char szFile[128], line[96], key[32], val[32];
	ZeroMemory( d , sizeof(*d) );
	lstrcpyn( d->name , szName , sizeof(d->name) );
	DivFile( szName , szFile );
	FILE *fp = fopen( szFile , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "%31s %31s" , key , val )!=2 ) continue;
		int v = atoi( val );
		if ( !lstrcmpi( key , "aberto" ) ) d->open = v!=0;
		else if ( !lstrcmpi( key , "chefes" ) ) d->count[DV_BOSS] = v;
		else if ( !lstrcmpi( key , "vigilias" ) ) d->count[DV_VIGIL] = v;
		else if ( !lstrcmpi( key , "ajuda" ) ) d->count[DV_HELP] = v;
		else if ( !lstrcmpi( key , "dia" ) ) d->day = v;
		else if ( !lstrcmpi( key , "mortes" ) ) d->kills = v;
		else if ( !lstrcmpi( key , "vigilia_dia" ) ) d->vigilDay = v;
		else if ( !lstrcmpi( key , "juramentos" ) ) d->oaths = v&DV_ALL;
		else if ( !lstrcmpi( key , "premios" ) ) d->prizes = v;
		else if ( !lstrcmpi( key , "arma" ) ) lstrcpyn( d->weapon , val , sizeof(d->weapon) );
	}
	fclose( fp );
}

static sDIV *Of( rsPLAYINFO *p )
{
	if ( !p || !p->smCharInfo.szName[0] ) return NULL;
	int i = (int)( p-rsPlayInfo );
	if ( i<0 || i>=CONNECTMAX ) return NULL;
	sDIV *d = &Slot[i];
	if ( lstrcmpi( d->name , p->smCharInfo.szName ) ) {
		if ( d->dirty ) Save( d );
		for ( int k=0; k<CONNECTMAX; k++ )			// he came back in another place before the last one was written
			if ( k!=i && Slot[k].dirty && !lstrcmpi( Slot[k].name , p->smCharInfo.szName ) ) Save( &Slot[k] );
		Load( d , p->smCharInfo.szName );
	}
	return d;
}

static void Say( rsPLAYINFO *p , const char *szText )
{
	char msg[256];
	wsprintf( msg , "#PTDAILY|DIV|%.200s" , szText );
	SendQuickMessage2( p , msg );
}

// the god (0: the four) appears behind the character, for everyone on the map
static void Appear( rsPLAYINFO *p , int god )
{
	char msg[80];
	for ( int g=1; g<=DV_GODS; g++ ) {
		if ( god && g!=god ) continue;
		wsprintf( msg , "#PTDEUS|%d|%d|%d|%d" , g , (int)p->dwObjectSerial , DV_SECONDS , god ? 0 : 1 );
		for ( int i=0; i<CONNECTMAX; i++ ) {
			rsPLAYINFO *o = &rsPlayInfo[i];
			if ( o->lpsmSock && o->dwObjectSerial && o->Position.Area==p->Position.Area ) SendQuickMessage2( o , msg );
		}
	}
}

static void Tell( rsPLAYINFO *p , const char *szText )		// to the whole server; a GM who tests is not news
{
	char msg[200];
	if ( Aura_IsGm( p ) ) return;
	wsprintf( msg , "%.31s %.150s" , p->smCharInfo.szName , szText );
	rsSetNoticeMessage( msg );
}

static void SendState( rsPLAYINFO *p , sDIV *d )
{
	char t[220]; int j = JobOf( p ), n;
	wsprintf( t , "S|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , d->open , Class[j].god , j , (int)p->smCharInfo.Level , d->oaths , d->prizes ,
		Aura_IsGm( p ) ? 1 : 0 , d->day==Today() ? d->kills : 0 , Cfg.hunt , d->vigilDay==Today() ? 1 : 0 , Cfg.open , Cfg.from );
	Say( p , t );
	n = wsprintf( t , "P|" );
	for ( int g=0; g<DV_GODS; g++ )
		n += wsprintf( t+n , "%s%d,%d,%d,%d" , g ? ";" : "" , d->count[g] , Cfg.need[g][0] , Cfg.need[g][1] , Cfg.need[g][2] );
	Say( p , t );
	wsprintf( t , "A|%s|%s|%s" , Class[j].weapons , Class[j].extra[0] ? Class[j].extra : "0" , d->weapon[0] ? d->weapon : "0" );
	Say( p , t );
}

// what the counts are worth now. Fulfilled oaths stay, also when Divino.txt asks for more later.
static void Check( rsPLAYINFO *p , sDIV *d )
{
	char t[80]; int was = d->oaths, god = 0;
	for ( int g=0; g<DV_GODS; g++ )
		for ( int o=0; o<DV_OATHS; o++ )
			if ( d->count[g]>=Cfg.need[g][o] ) d->oaths |= 1<<( g*DV_OATHS+o );
	if ( d->oaths==was ) return;
	if ( !Save( d ) ) { d->oaths = was; return; }		// not written down: it is seen again at the next count
	for ( int i=0; i<DV_GODS*DV_OATHS; i++ ) {
		if ( ( was>>i&1 ) || !( d->oaths>>i&1 ) ) continue;
		god = i/DV_OATHS+1;
		wsprintf( t , "J|%d;%d" , god , i%DV_OATHS+1 );
		Say( p , t );
		if ( i%DV_OATHS==DV_OATHS-1 ) { wsprintf( t , "cumpriu os tres juramentos de %s!" , GodName[god] ); Tell( p , t ); }
	}
	Appear( p , god );
	if ( d->oaths==DV_ALL ) { Tell( p , "cumpriu os doze juramentos. A Coalizao dos deuses o escolheu!" ); Titulo_Refresh( p ); }
	SendState( p , d );
}

// the Jornada is read from its file: when the page asks, and now and then while he hunts
static void Look( rsPLAYINFO *p , sDIV *d )
{
	int gold = 0, done;
	d->asked = GetTickCount()|1;
	done = Jornada_Concluded( d->name , Cfg.open , &gold );
	d->count[DV_GOLD] = gold;
	if ( !d->open && done ) {
		d->open = 1;
		if ( !Save( d ) ) { d->open = 0; return; }
		Say( p , "O" );
		Tell( p , "concluiu a Jornada, e o Caminho dos Deuses se abriu!" );
		Appear( p , 0 );
	}
	if ( d->open ) Check( p , d );
}

// ---- what happens in the world (Jornada.cpp, Masmorras.cpp) ----
void Divino_OnKill( rsPLAYINFO *p , int chapter )
{
	sDIV *d = Of( p );
	if ( !d ) return;
	CheckCfg();
	if ( chapter<Cfg.from && d->open ) return;
	if ( !d->asked || GetTickCount()-d->asked>3*60*1000 ) Look( p , d );
	if ( !d->open || chapter<Cfg.from ) return;
	int today = Today();
	if ( d->day!=today ) { d->day = today; d->kills = 0; }
	if ( d->vigilDay==today ) return;
	d->kills++; d->dirty = 1;
	if ( d->kills>=Cfg.hunt ) {
		d->vigilDay = today; d->count[DV_VIGIL]++;
		if ( !Save( d ) ) { d->vigilDay = 0; d->count[DV_VIGIL]--; return; }
		SendQuickMessage2( p , (char *)"> Vigilia de Muspell cumprida. A proxima comeca amanha." );
		Check( p , d );
		SendState( p , d );
	}
}

void Divino_OnBoss( rsPLAYINFO *p , int chapter )
{
	sDIV *d = Of( p );
	if ( !d || !d->open || chapter<Cfg.from ) return;
	d->count[DV_BOSS]++; d->dirty = 1;
	Save( d );
	Check( p , d );
}

void Divino_OnDungeon( rsPLAYINFO *p , int low , int right )		// low: the lowest level of the group; right: not a training
{
	sDIV *d = Of( p );
	int helped = low+Cfg.below<=(int)( p ? p->smCharInfo.Level : 0 );
	if ( !d || !d->open || ( !right && !helped ) ) return;
	d->count[DV_HELP] += helped ? Cfg.helpWorth : 1; d->dirty = 1;
	Save( d );
	Check( p , d );
}

void Divino_Tick()					// the hunt of today is written every half minute
{
	static DWORD dwNext = 0; DWORD now = GetTickCount();
	if ( dwNext && (int)( now-dwNext )<0 ) return;
	dwNext = ( now+30*1000 )|1;
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Slot[i].dirty ) Save( &Slot[i] );
}

void Divino_Forget( const char *szName )		// a character that was deleted (Guarda.cpp)
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Slot[i].name , szName ) ) ZeroMemory( &Slot[i] , sizeof(Slot[i]) );
}

int Divino_SetDone( rsPLAYINFO *p )			// Aura.cpp: he received the whole divine set
{
	sDIV *d = Of( p );
	return d && ( d->prizes&DV_SET )==DV_SET;
}

int Divino_Titles( rsPLAYINFO *p , char out[][48] , int max )		// Titulo.cpp, the greatest last
{
	sDIV *d = Of( p ); int n = 0;
	if ( !d ) return 0;
	if ( ( d->prizes>>DV_ARMOR&1 ) && n<max ) wsprintf( out[n++] , "Protegido de %s" , GodName[ Class[JobOf( p )].god ] );
	if ( d->oaths==DV_ALL && n<max ) lstrcpy( out[n++] , "Escolhido dos Deuses" );
	return n;
}

int Divino_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max )		// Titulo.cpp
{
	sDIV *d = Of( p ); int n = 0, done = 0;
	if ( !d || !JobOf( p ) || max<2 ) return 0;
	if ( !( d->prizes>>DV_ARMOR&1 ) ) {
		wsprintf( out[n].text , "Protegido de %s" , GodName[ Class[JobOf( p )].god ] );
		out[n].src = TIT_DIVINO; out[n].tier = TIT_EPICO; out[n++].param = 1;
	}
	if ( d->oaths!=DV_ALL ) {
		for ( int i=0; i<DV_GODS*DV_OATHS; i++ ) done += d->oaths>>i&1;
		lstrcpy( out[n].text , "Escolhido dos Deuses" );
		out[n].src = TIT_DIVINO; out[n].tier = TIT_LENDARIO; out[n].have = done; out[n].need = DV_GODS*DV_OATHS; out[n++].param = 2;
	}
	return n;
}

// ---- the prizes ----
static int OathsOf( sDIV *d , int god ) { return d->oaths>>( ( god-1 )*DV_OATHS )&7; }

static int Earned( rsPLAYINFO *p , sDIV *d , int prize )
{
	if ( prize>=1 && prize<=DV_GODS ) return OathsOf( d , prize )==7;
	if ( prize==DV_WEAPON ) return d->oaths==DV_ALL;
	if ( prize!=DV_ARMOR || !JobOf( p ) ) return FALSE;
	for ( int g=1; g<=DV_GODS; g++ ) if ( g==Class[JobOf( p )].god ? OathsOf( d , g )!=7 : !( OathsOf( d , g )&1 ) ) return FALSE;
	return TRUE;
}

static int Give( rsPLAYINFO *p , const char *szCode )
{
	rsPostBoxSpecJob = JobOf( p );
	rsPostBoxCharName = p->smCharInfo.szName;
	return rsAddPostBoxItem( p , (char *)szCode , (char *)"Caminho dos Deuses" );
}

static void Receive( rsPLAYINFO *p , sDIV *d , int prize , const char *szWeapon )
{
	char t[160]; const char *code, *extra = ""; int j = JobOf( p );
	if ( prize<1 || prize>DV_WEAPON || !j ) return;
	if ( d->prizes>>prize&1 ) { Say( p , "ERR|Voce ja recebeu este presente." ); return; }
	if ( !d->open || !Earned( p , d , prize ) ) { Say( p , "ERR|Ainda faltam juramentos." ); return; }
	if ( prize<=DV_GODS ) code = Piece[prize];
	else if ( prize==DV_ARMOR ) code = Class[j].armor;
	else {
		code = szWeapon; extra = Class[j].extra;
		if ( lstrlen( code )!=5 || strchr( code , ',' ) || !strstr( Class[j].weapons , code ) ) { Say( p , "ERR|Escolha uma arma da sua classe." ); return; }
	}
	if ( rsPostBoxFree( p )<( extra[0] ? 2 : 1 ) ) { Say( p , "ERR|O Distribuidor de Itens esta cheio. Retire alguns itens e volte." ); return; }
	d->prizes |= 1<<prize;
	if ( prize==DV_WEAPON ) lstrcpyn( d->weapon , code , sizeof(d->weapon) );
	int ok = Save( d );								// before the item: never twice
	if ( ok && !Give( p , code ) ) ok = -1;
	if ( ok!=1 ) {
		d->prizes &= ~( 1<<prize );
		if ( prize==DV_WEAPON ) d->weapon[0] = 0;
		if ( ok<0 ) Save( d );
		Say( p , "ERR|Nao consegui entregar agora. Tente de novo." );
		return;
	}
	if ( extra[0] ) Give( p , extra );
	wsprintf( t , "OK|%d|%s" , prize , code );
	Say( p , t );
	if ( prize<=DV_GODS ) wsprintf( t , "recebeu %s!" , PieceName[prize] );
	else if ( prize==DV_ARMOR ) wsprintf( t , "vestiu a Armadura Divina, sob a guarda de %s!" , GodName[Class[j].god] );
	else lstrcpy( t , "empunha uma arma da Coalizao. Os quatro deuses responderam!" );
	if ( prize==DV_ARMOR && !lstrcmpi( code , "DA417" ) ) wsprintf( t , "vestiu o Roupao Divino, sob a guarda de %s!" , GodName[Class[j].god] );
	Tell( p , t );
	Appear( p , prize<=DV_GODS ? prize : prize==DV_ARMOR ? Class[j].god : 0 );
	if ( prize==DV_ARMOR ) Titulo_Refresh( p );
	if ( prize!=DV_WEAPON && ( d->prizes&DV_SET )==DV_SET ) {		// the last of the five
		Say( p , "F" );
		Tell( p , "completou o Set Divino e agora brilha com a aura Filho dos Deuses!" );
		Appear( p , 0 );
	}
	SendState( p , d );
}

int Divino_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	int all = !lstrcmpi( szChatCommand , "/diarias_dados" ), n = 0; char weapon[16] = "";
	if ( !p || !p->smCharInfo.szName[0] || ( !all && strncmp( szChatCommand , "/divino_" , 8 ) ) ) return FALSE;
	sDIV *d = Of( p );
	if ( !d ) return FALSE;
	CheckCfg();
	if ( all || !lstrcmpi( szChatCommand , "/divino_dados" ) ) {
		if ( !d->asked || GetTickCount()-d->asked>5000 ) Look( p , d );
		SendState( p , d );
		return !all;
	}
	if ( sscanf( szChatCommand , "/divino_receber %d %15s" , &n , weapon )>=1 ) { Receive( p , d , n , weapon ); return TRUE; }
	if ( !Aura_IsGm( p ) ) return FALSE;
	if ( !lstrcmpi( szChatCommand , "/divino_gm_abrir" ) ) { d->open = 1; Save( d ); Say( p , "O" ); Appear( p , 0 ); Check( p , d ); }
	else if ( sscanf( szChatCommand , "/divino_gm_deus %d" , &n )==1 ) { Appear( p , n>0 && n<=DV_GODS ? n : 0 ); return TRUE; }
	else if ( !lstrcmpi( szChatCommand , "/divino_gm_zerar" ) ) { char name[32]; lstrcpy( name , d->name ); ZeroMemory( d , sizeof(*d) ); lstrcpy( d->name , name ); Save( d ); }
	else if ( sscanf( szChatCommand , "/divino_gm_jurar %d" , &n )==1 && n>=1 && n<=DV_GODS ) {		// the next oath of that god
		d->open = 1;
		for ( int o=0; o<DV_OATHS; o++ ) if ( !( OathsOf( d , n )>>o&1 ) ) { d->count[n-1] = Cfg.need[n-1][o]; break; }
		Check( p , d );
	}
	else return FALSE;
	SendState( p , d );
	return TRUE;
}
