// Asas.cpp - wings on the characters' backs, seen by everyone on the map, and the strengthening of wings and auras.
// See asas.md. The wings give a light bonus (sinbaram\sinAsaBonus.h, added by the game), never damage; they are not an item.
//
//   1 Folha, 2 Andorinha, 3 Cristal   forms of the wing that evolves (below)
//   4 Estrela     the star of the class (Aura.cpp, renewed at midnight)
//   5 Castelo     the clan that holds the Bless Castle            6 Brasa    a clan placed 1st to 3rd in the SOD
//   7 Masmorra    placed in the week's Masmorras      8 Gloria   Torneio champion      9 Mestre   *GM_ACCOUNT
//   15 to 22: the collection (Alvorecer, Guardiao, Serafim, Geada, Tempestade, Relojoeiro, Serpe, Reliquia), a look with a
//   light bonus: bought with gems, or now and then from a boss of level 100 up. Five auras of the collection the same
//   way (10 to 14 among the auras; Aura.cpp). Both are for good, and both are bits of "owned" (the auras from bit 23)
//   10 Corvo, 11 Fada, 12 Dragao, 13 Mare, 14 Fenix: forms too; as a look alone, before their time, they are also
//      hunted (Asas_OnKill) and, some, bought with gems (Asas.txt)
// The forms, the hunted and the bought ones are for good; the others last as long as the feat (as the auras do) and come
// back by themselves if it is won again. A GM account may use every one.
//
// THE WING THAT EVOLVES. Each character has one wing, that changes form eight times: Folha, Fada, Andorinha, Corvo,
// Cristal, Mare, Fenix, Dragao (AsaConta.h). In each form it takes ten feathers, paid in Plumas, and each gives something of
// its own (AsaPena_Sum, sinAsaBonus.h). The first form is a gift: it comes by itself at its level, with the Plumas of the first
// feather (EvoBorn). With the ten, the next form asks for a level, the trophy of the boss that closes its
// chapters, a setting (engaste, bought with Lembrancas until the crafts exist) and Lembrancas. The form is what counts in the
// Forca do Mundo (Forca.cpp), whatever he wears. It is kept beside the other file, in <character>.evo.
//   Plumas: won dungeons (Masmorras.cpp), Grandes Cacadas (Cacadas.cpp), monsters of level 145 up and those where the Mare is
//   up, the seals of the Jornada, and the shop (Loja.cpp, codes PLUMA<n>). Asas_GivePlumes is the only way in.
//   After /asas_dados:  #PTDAILY|EVO|F|n;wing;level;Plumas asked;his Plumas;those he may give;trophy;setting asked;settings he has;
//                                      price of the setting;Lembrancas;force of the form;Plumas for a feather;what one gives     one for each form
//                       #PTDAILY|EVO|A|life;defense;rating;mana;absorption     what all his feathers give
//                       #PTDAILY|EVO|B|kind of each of the ten feathers (AP_)
//                       #PTDAILY|EVO|L|Plumas:gems;..                          the packs of the shop
//                       #PTDAILY|EVO|H|dungeons he may still win today;the day's limit;Plumas of the best one for his level;its name;
//                                      minutes until the boss of the next form's trophy comes (0: it is there; -1: not known)
//                       #PTDAILY|EVO|S|form;force of the wing now (tenths of a percent);most;1 GM, 2 open beta (no price is asked);feathers in this form;Plumas;those he may give
//   At any time:        #PTDAILY|EVO|N|pluma, pena, trofeu, pronta, nasceu or evoluiu;form (pena: the last one put in);text
//   /asa_pena N                    puts in up to N feathers
//   /asa_comprar_plumas N          buys the pack of N Plumas
//   /asa_plumas N                  GM: N Plumas for himself, to test
//   /asa_evoluir                   the next form. It never fails.
//   /asa_engaste                   buys the setting of the next form
//   /asa_dar_pluma N NAME          gives N of the Plumas dropped by monsters to a player on the same map
//   /asa_forma N                   GM: goes to form N (0 to 8), to test
//
// The player picks one in the page's Guarda-roupa. DataServer\Asas\<hash>\<character>.txt keeps the wings chosen, the ones
// owned (bits) and how far each has been strengthened (first the aura, then wings 1, 2...). A choice is checked against what
// the character may use every time it is shown. Nothing goes in the character's save. Older files have only the first number.
//   /asas_dados         answers  #PTDAILY|S|chosen|mask|level1|level2|level3|hidden     (bit n of mask: wings n may be used)
//                                #PTDAILY|SN|lembrancas|gems|aura now|0 to 5 for the aura and each wings, as digits|character's level
//                                #PTDAILY|SP|costs of strengthening 1,2,..|prices n:gems,..|the same in gems|the aura's costs|the aura's in gems
//                                #PTDAILY|SA|auras earned (bits)|the one shown, 0 none|n:minutes left,..   (-1: no date)|EXP percent he gets with them
//   After them, the aura that evolves:  #PTDAILY|ALMA|form;steps;Plumas for a step;his Plumas;level of the next;Lembrancas of the next
//   /asa_alma_passo     one step of the aura that evolves, paid in Plumas
//   /asa_alma_evoluir   its next form                     /asa_alma_forma N   GM: form N (1 to 8), to test
//   /asa_usar N         picks (0: none) and answers the same
//   /asa_esconder N     1: nobody sees his wings, that go on giving their bonus; 0: seen again (the form of his wing, if none was picked)
//   /asa_fortalecer N   strengthens wings N (0: the aura) by one, paid in Lembrancas (Oferenda.cpp). It never fails.
//   /asa_fortalecer_gemas N    the same, paid in gems
//   /asa_aura N         which of his auras the others see: n, 0 none, -1 the first. The bonus is the same with any
//   /asa_comprar N      buys wings N with gems, for this character
//   /asa_comprar_aura N buys the aura N of the collection (10 to 14) with gems, for this character
//                                #PTDAILY|SC|prices of the collection's wings n:gems,..|its auras' n:gems,..   (with /asas_dados)
//   After those two:    #PTDAILY|SR|OK or ERR|text
// Who wears what goes to the game in the auras' answer (Aura.cpp, /auras_mapa).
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
#include "..\\sinbaram\\sinAsaBonus.h"
#include "onserver.h"
#include "Guarda.h"
#include "AsaConta.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Aura_IsGm( rsPLAYINFO *p );			// Aura.cpp
int BetaAberto_On();						// BetaAberto.cpp: the open beta lends what can be lent, and evolving costs nothing
int Aura_Mask( rsPLAYINFO *p );
int Aura_Of( rsPLAYINFO *p );
int Aura_Shown( rsPLAYINFO *p );
int Aura_MinutesLeft( rsPLAYINFO *p , int n );
int Aura_ExpExtra( rsPLAYINFO *p , int existing );
int Casamento_ExpPercent( rsPLAYINFO *p );		// Casamento.cpp
int Torneio_ExpPercent( rsPLAYINFO *p );					// Torneio.cpp
int Masmorras_ExpPercent( rsPLAYINFO *p );				// Masmorras.cpp
void Aura_SendMap( rsPLAYINFO *p );
void Aura_Won( rsPLAYINFO *p , int n );
void Conversa_Utf8( const char *in , char *out , int size );		// Conversa.cpp
int Masmorras_ForWings( rsPLAYINFO *p , int *limit , int *plumes , char *name , int size );		// Masmorras.cpp
int Chefes_NextOf( const char *szMap );					// Chefes.cpp
int Oferenda_GetLemb( const char *szID );				// Oferenda.cpp
int Oferenda_SpendLemb( const char *szID , int price );
int Loja_GetGems( const char *szID );					// Loja.cpp
int Loja_AddGems( const char *szID , int amount );
int Loja_SpendGems( rsPLAYINFO *p , int price , const char *szWhat );
int Loja_PlumePacks( int *count , int *price , int max );
int Chefes_IsBoss( smCHAR *c );							// Chefes.cpp
int Cacadas_WasBoss( smCHAR *lpChar );					// Cacadas.cpp
int Masmorras_IsBoss( smCHAR *lpChar );					// Masmorras.cpp
int Mare_Percent( smCHAR *lpChar , int kind );			// Mare.cpp
int rsSetNoticeMessage( char *szMessage );
rsPLAYINFO *FindUserFromName( char *szName );
void Jornada_SealPlumes( const char *szName , int *chapter , int count );		// Jornada.cpp
int Jornada_BossKills( const char *szName , const char *szMap );
int Forca_WingNow( rsPLAYINFO *p , int form , int *most );						// Forca.cpp

static const char *AsaName[ASA_KINDS+1] = { "", "Asas de Folha", "Asas de Andorinha", "Asas de Cristal", "Asas da Estrela",
	"Asas do Castelo", "Asas de Brasa", "Asas da Masmorra", "Asas da Gloria", "Asas do Mestre",
	"Asas do Corvo", "Asas de Fada", "Asas de Dragao", "Asas da Mare", "Asas de Fenix",
	"Asas do Alvorecer", "Asas do Guardiao", "Asas do Serafim", "Asas de Geada", "Asas da Tempestade",
	"Asas do Relojoeiro", "Asas da Serpe", "Asas da Reliquia" };

#define COL_WING	15				// the first of the collection's wings
#define COL_AURA	10				// its auras, as they are picked (Aura.cpp)
#define COL_AURAS	5
#define COL_BIT( k )	( 1<<( 23+(k) ) )		// aura k (0 to 4) in sASA::owned
static const char *ColAuraName[COL_AURAS] = { "Mandala dos Ciclos", "Anel do Eclipse", "Selo Arcano", "Selo Carmesim", "Estrela de Prata" };

struct sASA { int chosen, owned, show, hidden; BYTE level[ASA_KINDS+1]; };		// level[0]: the aura; show: see Asa_AuraShow
static sASA Asa[CONNECTMAX];			// read from the file once per character
static char AsaFor[CONNECTMAX][32];
static DWORD AsaSerial[CONNECTMAX];	// of this visit: he may have been here before, and changed his wings from another place since

struct sEVO {
	int form;						// 0: no wing yet
	int legacy;						// bits: rare wings he had before the wing evolved. Their force stays his
	int trophies;					// bit f: the trophy of form f
	int setting[AE_SETTINGS+1];
	int purse;						// his Plumas
	int loose;						// of those, how many he may give away: dropped by monsters
	int feathers;					// put in, in this form
	int paid[AE_FORMS+1];			// Plumas of the seals of each form's chapters already in the purse
	int told;						// the form he was told is ready
	DWORD dwLemb;					// when his Lembrancas were last looked at for that
};
static sEVO Evo[CONNECTMAX];
static char EvoFor[CONNECTMAX][32];
static DWORD EvoSerial[CONNECTMAX];

struct sALMA { int form, steps; };		// the aura that evolves: form 0 while not born
static sALMA Alma[CONNECTMAX];
static char AlmaFor[CONNECTMAX][32];
static DWORD AlmaSerial[CONNECTMAX];
static const char *AlmaName[AE_FORMS+1] = { "", "Aura de Folhas", "Aura de Fada", "Aura de Vento", "Aura de Corvo",
	"Aura de Cristal", "Aura da Mare", "Aura de Fenix", "Aura de Dragao" };

// ---- Asas.txt (server folder, read again every 5 minutes) ----
enum { AD_CORVO , AD_FADA , AD_DRAGAO , AD_MARE , AD_FENIX , AD_KINDS };
static const char *AdName[AD_KINDS] = { "corvo", "fada", "dragao", "mare", "fenix" };
struct sASA_CFG { int cost[2][ASA_LEVELS] , gems[2][ASA_LEVELS] ,		// [1]: the aura, which comes and goes, for less
	 price[ASA_KINDS+1] , one[AD_KINDS] , auraPrice[COL_AURAS] , catalog; sAE_CFG evo; };

static sASA_CFG *AsaConfig()
{
	static sASA_CFG c; static DWORD dwRead = 0; static int read = 0;
	static const int cost[2][ASA_LEVELS] = { { 300, 900, 2000, 4000, 8000 }, { 100, 200, 400, 700, 1100 } };
	static const int gems[2][ASA_LEVELS] = { { 490, 990, 1900, 2900, 4900 }, { 90, 190, 290, 390, 490 } }, one[AD_KINDS] = { 250, 300, 300, 4000, 150 };
	char line[160], k[32], w[32]; int a, b[ASA_LEVELS]; FILE *fp;
	if ( read && GetTickCount()-dwRead<300000 ) return &c;
	read = 1; dwRead = GetTickCount();
	ZeroMemory( &c , sizeof(c) );
	memcpy( c.cost , cost , sizeof(cost) );
	memcpy( c.gems , gems , sizeof(gems) );
	memcpy( c.one , one , sizeof(one) );
	c.evo = AsaEvo_Default();
	c.price[11] = 4900; c.price[12] = 6900; c.price[14] = 8900;
	{
		static const int wing[ASA_KINDS-COL_WING+1] = { 6900, 6900, 9900, 8900, 8900, 9900, 10900, 10900 };
		static const int aura[COL_AURAS] = { 5900, 4900, 4900, 5900, 6900 };
		for ( int i=COL_WING; i<=ASA_KINDS; i++ ) c.price[i] = wing[i-COL_WING];
		memcpy( c.auraPrice , aura , sizeof(aura) );
	}
	c.catalog = 1500;
	fp = fopen( "Asas.txt" , "r" );
	if ( !fp ) return &c;
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%31s" , k )!=1 ) continue;
		int aura = !lstrcmpi( k , "custo_aura" ) || !lstrcmpi( k , "gemas_aura" );
		if ( ( !lstrcmpi( k , "custo" ) || !lstrcmpi( k , "custo_aura" ) ) && sscanf( line , "%*s %d %d %d %d %d" , b , b+1 , b+2 , b+3 , b+4 )==ASA_LEVELS ) {
			for ( int i=0; i<ASA_LEVELS; i++ ) if ( b[i]>=0 ) c.cost[aura][i] = b[i];
		}
		else if ( ( !lstrcmpi( k , "gemas" ) || !lstrcmpi( k , "gemas_aura" ) ) && sscanf( line , "%*s %d %d %d %d %d" , b , b+1 , b+2 , b+3 , b+4 )==ASA_LEVELS ) {
			for ( int i=0; i<ASA_LEVELS; i++ ) if ( b[i]>=0 ) c.gems[aura][i] = b[i];		// 0: not for gems
		}
		else if ( !lstrcmpi( k , "preco" ) && sscanf( line , "%*s %d %d" , &a , b )==2 ) { if ( a>=10 && a<=ASA_KINDS && b[0]>=0 ) c.price[a] = b[0]; }
		else if ( !lstrcmpi( k , "preco_aura" ) && sscanf( line , "%*s %d %d" , &a , b )==2 ) { if ( a>=COL_AURA && a<COL_AURA+COL_AURAS && b[0]>=0 ) c.auraPrice[a-COL_AURA] = b[0]; }
		else if ( !lstrcmpi( k , "cai_colecao" ) && sscanf( line , "%*s %d" , &a )==1 ) c.catalog = a<0 ? 0 : a;
		else if ( !lstrcmpi( k , "cai" ) && sscanf( line , "%*s %31s %d" , w , &a )==2 ) {
			for ( int i=0; i<AD_KINDS; i++ ) if ( !lstrcmpi( w , AdName[i] ) ) c.one[i] = a<0 ? 0 : a;
		}
		else if ( !lstrcmpi( k , "forma" ) && sscanf( line , "%*s %d %d %d %d" , &a , b , b+1 , b+2 )==4 ) {
			if ( a>=1 && a<=AE_FORMS && b[0]>=0 && b[1]>=0 && b[2]>=0 ) { c.evo.form[a].level = b[0]; c.evo.form[a].plumes = b[1]; c.evo.form[a].lemb = b[2]; }
		}
		else if ( !lstrcmpi( k , "engaste" ) && sscanf( line , "%*s %d %d %d %d" , b , b+1 , b+2 , b+3 )==AE_SETTINGS ) {
			for ( int i=0; i<AE_SETTINGS; i++ ) if ( b[i]>=0 ) c.evo.settingPrice[i+1] = b[i];
		}
		else if ( !lstrcmpi( k , "pluma_cai" ) && sscanf( line , "%*s %d" , &a )==1 ) c.evo.plumeOne = a<0 ? 0 : a;
		else if ( !lstrcmpi( k , "pluma_nivel" ) && sscanf( line , "%*s %d %d" , &a , b )==2 && a>0 ) { c.evo.highLevel = a; c.evo.highOne = b[0]<0 ? 0 : b[0]; }
		else if ( !lstrcmpi( k , "pluma_mare" ) && sscanf( line , "%*s %d" , &a )==1 ) c.evo.mareOne = a<0 ? 0 : a;
		else if ( !lstrcmpi( k , "pluma_cacada" ) && sscanf( line , "%*s %d" , &a )==1 ) c.evo.huntDiv = a<0 ? 0 : a;
		else if ( !lstrcmpi( k , "pena" ) ) {
			char *v = strtok( line , " \t\r\n" );
			for ( int i=1; i<=AE_FORMS && ( v = strtok( NULL , " \t\r\n" ) )!=NULL; i++ ) if ( atoi( v )>0 ) c.evo.feather[i] = atoi( v );
		}
	}
	fclose( fp );
	return &c;
}

static int AsaSlot( rsPLAYINFO *p )
{
	int i = (int)( p-rsPlayInfo );
	return ( i>=0 && i<CONNECTMAX ) ? i : -1;
}

static void AsaFile( rsPLAYINFO *p , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( char *q=p->smCharInfo.szName; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Asas" , NULL );
	wsprintf( szFile , "DataServer\\Asas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Asas\\%02d\\%s.txt" , h%100 , name );
}

static int AsaGlow( sASA *w );

// What the character has (NULL: not a player in the game)
static sASA *AsaGet( rsPLAYINFO *p )
{
	int slot = AsaSlot( p );
	if ( slot<0 ) return NULL;
	sASA *w = &Asa[slot];
	if ( AsaSerial[slot]!=p->dwObjectSerial || lstrcmpi( AsaFor[slot] , p->smCharInfo.szName ) ) {
		char szFile[128]; FILE *fp; int n;
		ZeroMemory( w , sizeof(*w) );
		AsaFile( p , szFile );
		fp = fopen( szFile , "r" );
		if ( fp ) {
			if ( fscanf( fp , "%d" , &n )==1 && n>=1 && n<=ASA_KINDS ) w->chosen = n;
			if ( fscanf( fp , "%d" , &n )==1 ) {
				w->owned = n;
				int i;
				for ( i=0; i<=ASA_SAVED && fscanf( fp , "%d" , &n )==1; i++ ) w->level[i] = (BYTE)( n<0 ? 0 : n>ASA_LEVELS ? ASA_LEVELS : n );
				if ( i>ASA_SAVED && fscanf( fp , "%d" , &n )==1 && n>=-1 && n<COL_AURA+COL_AURAS ) {
					w->show = n;
					if ( fscanf( fp , "%d" , &n )==1 ) w->hidden = n==1;		// a file from before it ends here
				}
			}
			fclose( fp );
		}
		int glow = AsaGlow( w );		// one brilho for all the wings, the collection's too
		for ( int i=ASA_SAVED+1; i<=ASA_KINDS; i++ ) w->level[i] = (BYTE)glow;
		lstrcpyn( AsaFor[slot] , p->smCharInfo.szName , sizeof(AsaFor[slot]) );
		AsaSerial[slot] = p->dwObjectSerial;
	}
	return w;
}

static int AsaSave( rsPLAYINFO *p , sASA *w )
{
	char szFile[128], szTemp[140]; FILE *fp;
	AsaFile( p , szFile );
	wsprintf( szTemp , "%s.tmp" , szFile );
	fp = fopen( szTemp , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d\n%d\n" , w->chosen , w->owned );
	for ( int i=0; i<=ASA_SAVED; i++ ) fprintf( fp , "%d " , w->level[i] );
	fprintf( fp , "\n%d\n%d\n" , w->show , w->hidden );
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	if ( !ok ) { DeleteFile( szTemp ); return FALSE; }
	return Guarda_Trocar( szTemp , szFile );
}

// Guarda.cpp: the character was deleted
void Asas_Forget( const char *szName )
{
	for ( int i=0; i<CONNECTMAX; i++ ) {
		if ( !lstrcmpi( AsaFor[i] , szName ) ) { AsaFor[i][0] = 0; AsaSerial[i] = 0; ZeroMemory( &Asa[i] , sizeof(Asa[i]) ); }
		if ( !lstrcmpi( AlmaFor[i] , szName ) ) { AlmaFor[i][0] = 0; AlmaSerial[i] = 0; ZeroMemory( &Alma[i] , sizeof(Alma[i]) ); }
		if ( !lstrcmpi( EvoFor[i] , szName ) ) { EvoFor[i][0] = 0; EvoSerial[i] = 0; ZeroMemory( &Evo[i] , sizeof(Evo[i]) ); }
	}
}

// ---- the wing that evolves: <character>.evo ----
static void EvoFile( rsPLAYINFO *p , char *szFile )
{
	AsaFile( p , szFile );
	lstrcpy( szFile+lstrlen( szFile )-3 , "evo" );
}

static int EvoSave( rsPLAYINFO *p , sEVO *e )
{
	char szFile[128], szTemp[140]; FILE *fp; int i;
	EvoFile( p , szFile );
	wsprintf( szTemp , "%s.tmp" , szFile );
	fp = fopen( szTemp , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d %d\n" , e->form , e->legacy , e->trophies );
	for ( i=1; i<=AE_SETTINGS; i++ ) fprintf( fp , "%d " , e->setting[i] );
	fprintf( fp , "\n" );
	for ( i=1; i<=AE_FORMS; i++ ) fprintf( fp , "0 " );				// where the plumes of each form were before the purse
	fprintf( fp , "\n2 %d %d %d" , e->purse , e->loose , e->feathers );		// 2: a file with a purse
	for ( i=1; i<=AE_FORMS; i++ ) fprintf( fp , " %d" , e->paid[i] );
	fprintf( fp , "\n" );
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
#ifdef __EMSCRIPTEN__
	if ( ok ) { DeleteFile( szFile ); ok = MoveFile( szTemp , szFile )!=0; }
#else
	if ( ok ) ok = MoveFileExA( szTemp , szFile , MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH );
#endif
	if ( !ok ) DeleteFile( szTemp );
	return ok;
}

// The Plumas of the seals that are not in the purse yet. below: the forms up to this one had theirs spent already
static int EvoSeals( rsPLAYINFO *p , sEVO *e , int below )
{
	int chapter[AE_CHAPTERS+1], seals[AE_FORMS+1], f, got = 0; sAE_CFG *c = &AsaConfig()->evo;
	Jornada_SealPlumes( p->smCharInfo.szName , chapter , AE_CHAPTERS+1 );
	ZeroMemory( seals , sizeof(seals) );
	for ( int i=1; i<=AE_CHAPTERS; i++ ) if ( ( f = AsaEvo_FormOfChapter( *c , i ) )!=0 ) seals[f] += chapter[i];
	for ( f=1; f<=AE_FORMS; f++ ) if ( seals[f]>e->paid[f] ) {
		if ( f>below ) got += seals[f]-e->paid[f];
		e->paid[f] = seals[f];
	}
	e->purse += got;
	return got;
}

// NULL: not a player in the game yet
static sEVO *EvoGet( rsPLAYINFO *p )
{
	int slot = AsaSlot( p );
	if ( slot<0 || !p->smCharInfo.szName[0] ) return NULL;
	sEVO *e = &Evo[slot];
	if ( EvoSerial[slot]==p->dwObjectSerial && !lstrcmpi( EvoFor[slot] , p->smCharInfo.szName ) ) return e;
	sASA *w = AsaGet( p );
	if ( !w || !p->TransInfoFlag || p->smCharInfo.Level<1 ) return NULL;		// his level decides where he begins
	char szFile[128]; FILE *fp; int i, ok = FALSE, purse = FALSE, hunted = 0, n;
	ZeroMemory( e , sizeof(*e) );
	EvoFile( p , szFile );
	fp = fopen( szFile , "r" );
	if ( fp ) {
		ok = fscanf( fp , "%d %d %d" , &e->form , &e->legacy , &e->trophies )==3;
		for ( i=1; ok && i<=AE_SETTINGS; i++ ) if ( fscanf( fp , "%d" , &e->setting[i] )!=1 ) break;
		for ( i=1; ok && i<=AE_FORMS; i++ ) { if ( fscanf( fp , "%d" , &n )!=1 ) break; if ( n>0 ) hunted += n; }
		purse = ok && fscanf( fp , "%d %d %d %d" , &n , &e->purse , &e->loose , &e->feathers )==4 && n==2;
		for ( i=1; purse && i<=AE_FORMS; i++ ) if ( fscanf( fp , "%d" , &e->paid[i] )!=1 ) break;
		fclose( fp );
		if ( e->form<0 || e->form>AE_FORMS ) e->form = 0;
		if ( e->feathers<0 || e->feathers>AE_FEATHERS ) e->feathers = 0;
	}
	if ( !ok ) {			// the first time: nobody loses what he had before the wing evolved
		sAE_CFG *c = &AsaConfig()->evo;
		ZeroMemory( e , sizeof(*e) );
		e->form = AsaEvo_Start( p->smCharInfo.Level );
		e->legacy = w->owned & 0x7FFF;		// wings 1 to 14: the collection is a look alone
		for ( i=e->form+1; i<=AE_FORMS; i++ ) if ( Jornada_BossKills( p->smCharInfo.szName , c->form[i].map )>0 ) e->trophies |= 1<<i;
	}
	if ( !purse ) { e->purse = e->loose = hunted; e->feathers = 0; ZeroMemory( e->paid , sizeof(e->paid) ); }		// a file from before the purse
	int got = EvoSeals( p , e , purse ? 0 : e->form );
	if ( ( !purse || got ) && !EvoSave( p , e ) ) return NULL;		// not written down: his level, or the seals, could be others the next time
	lstrcpyn( EvoFor[slot] , p->smCharInfo.szName , sizeof(EvoFor[slot]) );
	EvoSerial[slot] = p->dwObjectSerial;
	return e;
}

static void EvoNotice( rsPLAYINFO *p , const char *kind , int f , const char *text )
{
	char msg[320], page[260];
	Conversa_Utf8( text , page , sizeof(page) );		// a player's name may have accents: the page reads UTF-8, the game Latin-1
	wsprintf( msg , "#PTDAILY|EVO|N|%s;%d;%s" , kind , f , page );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> %s" , text );
	SendQuickMessage2( p , msg );
}

// Plumas for him, whatever gave them. loose: he may give them to another player. why: "" says nothing
int Asas_GivePlumes( rsPLAYINFO *p , int n , int loose , const char *why )
{
	char msg[200]; sEVO *e = p && n>0 ? EvoGet( p ) : NULL; sAE_CFG *c = &AsaConfig()->evo;
	if ( !e ) return FALSE;
	sEVO was = *e;
	e->purse += n; if ( loose ) e->loose += n;
	if ( !EvoSave( p , e ) ) { *e = was; return FALSE; }
	if ( !why || !why[0] ) return TRUE;
	int f = e->form, cost = f ? c->feather[f] : c->form[1].plumes;
	int now = e->feathers<AE_FEATHERS && was.purse<cost && e->purse>=cost;
	wsprintf( msg , "+%d Pluma%s: %s. Voce tem %d.%s" , n , n>1 ? "s" : "" , why , e->purse , now && f ? " Ja da para colocar uma pena na sua asa!" : "" );
	EvoNotice( p , "pluma" , f , msg );
	return TRUE;
}

// A Grande Cacada (Cacadas.cpp): by its band's highest level, twice for the first of the day
void Asas_OnHunt( rsPLAYINFO *p , int level , int first )
{
	int d = AsaConfig()->evo.huntDiv, n = d>0 ? level/d : 0;
	if ( n<1 && d>0 ) n = 1;
	Asas_GivePlumes( p , first ? n*2 : n , FALSE , "Grande Cacada" );
}

// How far the wing has come, for its own bonus and its look: 0 to AE_FULL feathers (Aura.cpp)
int Asas_Feathers( rsPLAYINFO *p )
{
	sEVO *e = p && p->smCharInfo.szName[0] ? EvoGet( p ) : NULL;
	return e ? AsaEvo_Total( e->form , e->feathers ) : 0;
}

// The brilho goes with him from wing to wing: the most any of them has been strengthened
static int AsaGlow( sASA *w )
{
	int g = 0;
	for ( int i=1; i<=ASA_KINDS; i++ ) if ( w->level[i]>g ) g = w->level[i];
	return g;
}

static void AsaResult( rsPLAYINFO *p , int ok , const char *szText );

// ---- the aura that evolves: <character>.alma ("form steps") ----
static void AlmaFile( rsPLAYINFO *p , char *szFile )
{
	AsaFile( p , szFile );
	lstrcpy( szFile+lstrlen( szFile )-3 , "alma" );
}

// NULL: not a player in the game yet. Nothing is written until he takes a step: at the first form's level it is simply his
static sALMA *AlmaGet( rsPLAYINFO *p )
{
	int slot = AsaSlot( p );
	if ( slot<0 || !p->smCharInfo.szName[0] || !p->TransInfoFlag || p->smCharInfo.Level<1 ) return NULL;
	sALMA *a = &Alma[slot];
	if ( AlmaSerial[slot]!=p->dwObjectSerial || lstrcmpi( AlmaFor[slot] , p->smCharInfo.szName ) ) {
		char szFile[128]; FILE *fp;
		ZeroMemory( a , sizeof(*a) );
		AlmaFile( p , szFile );
		fp = fopen( szFile , "r" );
		if ( fp ) {
			if ( fscanf( fp , "%d %d" , &a->form , &a->steps )!=2 || a->form<1 || a->form>AE_FORMS || a->steps<0 || a->steps>ALMA_STEPS ) a->form = a->steps = 0;
			fclose( fp );
		}
		lstrcpyn( AlmaFor[slot] , p->smCharInfo.szName , sizeof(AlmaFor[slot]) );
		AlmaSerial[slot] = p->dwObjectSerial;
	}
	if ( !a->form && p->smCharInfo.Level>=AsaConfig()->evo.form[1].level ) a->form = 1;
	return a;
}

static int AlmaSave( rsPLAYINFO *p , sALMA *a )
{
	char szFile[128], szTemp[140]; FILE *fp;
	AlmaFile( p , szFile );
	wsprintf( szTemp , "%s.tmp" , szFile );
	fp = fopen( szTemp , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d\n" , a->form , a->steps );
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	if ( !ok ) { DeleteFile( szTemp ); return FALSE; }
	return Guarda_Trocar( szTemp , szFile );
}

// The form of p's aura that evolves (0: not born), and the steps in it (Aura.cpp)
int Alma_Of( rsPLAYINFO *p , int *lpSteps )
{
	sALMA *a = p ? AlmaGet( p ) : NULL;
	if ( lpSteps ) *lpSteps = a ? a->steps : 0;
	return a ? a->form : 0;
}

// A GM tests for free, and in the open beta so does everybody
static int AsaFree( rsPLAYINFO *p ) { return Aura_IsGm( p ) || BetaAberto_On(); }
#define ASA_ENOUGH	0x3FFFFFFF		// what he has of a price that is not asked

static void AlmaStep( rsPLAYINFO *p )
{
	char msg[200]; sALMA *a = AlmaGet( p ); sEVO *e = EvoGet( p ); sAE_CFG *c = &AsaConfig()->evo;
	if ( !a || !e ) return;
	if ( !a->form ) { wsprintf( msg , "Sua aura nasce no nivel %d." , c->form[1].level ); AsaResult( p , FALSE , msg ); return; }
	if ( a->steps>=ALMA_STEPS ) { AsaResult( p , FALSE , a->form<AE_FORMS ? "Os cinco passos estao feitos. Agora evolua a aura." : "A sua aura ja esta completa." ); return; }
	int cost = AsaFree( p ) ? 0 : c->feather[a->form];
	if ( e->purse<cost ) { wsprintf( msg , "Faltam Plumas: o passo pede %d e voce tem %d." , cost , e->purse ); AsaResult( p , FALSE , msg ); return; }
	sEVO was = *e;
	e->purse -= cost; e->loose = AsaEvo_Loose( e->loose , e->purse );
	if ( cost && !EvoSave( p , e ) ) { *e = was; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	a->steps++;
	if ( !AlmaSave( p , a ) ) { a->steps--; *e = was; EvoSave( p , e ); AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	wsprintf( msg , "Sua aura ficou mais forte: passo %d de %d." , a->steps , ALMA_STEPS );
	AsaResult( p , TRUE , msg );
	Aura_SendMap( p );
}

static void AlmaNext( rsPLAYINFO *p )
{
	char msg[200]; sALMA *a = AlmaGet( p ); sAE_CFG *c = &AsaConfig()->evo;
	if ( !a || !a->form ) return;
	int f = a->form+1, gm = Aura_IsGm( p ), lemb = AsaFree( p ) ? 0 : AsaAlma_Lemb( *c , f );
	int miss = gm && f<=AE_FORMS ? ALMA_OK : AsaAlma_Missing( *c , f , p->smCharInfo.Level , a->steps , AsaFree( p ) ? ASA_ENOUGH : Oferenda_GetLemb( p->szID ) );
	switch ( miss ) {
	case ALMA_LAST:				lstrcpy( msg , "Sua aura ja esta na ultima forma." ); break;
	case ALMA_LEVEL:			wsprintf( msg , "Essa forma pede o nivel %d." , c->form[f].level ); break;
	case ALMA_STEPS_MISSING:	wsprintf( msg , "Faltam passos: voce fez %d de %d." , a->steps , ALMA_STEPS ); break;
	case ALMA_LEMB:				lstrcpy( msg , "Faltam Lembrancas. Voce ganha cacando." ); break;
	}
	if ( miss!=ALMA_OK ) { AsaResult( p , FALSE , msg ); return; }
	sALMA was = *a;
	a->form = f; a->steps = 0;
	if ( !AlmaSave( p , a ) ) { *a = was; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	if ( lemb && !Oferenda_SpendLemb( p->szID , lemb ) ) {
		*a = was; AlmaSave( p , a );
		AsaResult( p , FALSE , "Nao consegui cobrar as Lembrancas. Nada mudou." );
		return;
	}
	wsprintf( msg , "Sua aura evoluiu: %s!" , AlmaName[f] );
	AsaResult( p , TRUE , msg );
	if ( f>=5 && !gm ) {
		wsprintf( msg , "A aura de %s evoluiu: %s!" , p->smCharInfo.szName , AlmaName[f] );
		rsSetNoticeMessage( msg );
	}
	Aura_SendMap( p );
}

static void AlmaTest( rsPLAYINFO *p , int form )
{
	sALMA *a = AlmaGet( p );
	if ( !a || !Aura_IsGm( p ) || form<1 || form>AE_FORMS ) return;
	a->form = form; a->steps = 0;
	AlmaSave( p , a );
	Aura_SendMap( p );
}

// bit n: the wings n are his now, by what he did
static int AsaEarned( rsPLAYINFO *p )
{
	int mask = 0, a = Aura_Mask( p );
	sASA *w = AsaGet( p );
	if ( Aura_IsGm( p ) ) return ( 1<<(ASA_KINDS+1) )-2;
	sEVO *e = EvoGet( p );
	if ( e ) mask |= AsaEvo_Mask( AsaConfig()->evo , e->form );
	if ( a & (1<<2) ) mask |= 1<<4;
	if ( a & (1<<3) ) mask |= 1<<5;
	if ( a & ((1<<4)|(1<<5)) ) mask |= 1<<6;
	if ( a & (1<<6) ) mask |= 1<<7;
	if ( a & (1<<1) ) mask |= 1<<8;
	if ( w ) mask |= w->owned & ( ( ( 1<<(ASA_KINDS+1) )-1 ) & ~1023 );		// 10 and up: hunted or bought
	return mask;
}

// The looks that the open beta lends: the forms of the wing that evolves and the collection. Those won by a feat (4 to 8) and
// the GM's (9) are not lent: they say who did it
#define ASA_LENT	( ( ( 1<<(ASA_KINDS+1) )-2 ) & ~0x3F0 )

// bit n: the character may use wings n now
static int AsaMask( rsPLAYINFO *p ) { return AsaEarned( p ) | ( BetaAberto_On() ? ASA_LENT : 0 ); }

// The wings to draw on p (0 none), and how far they and the aura have been strengthened
int Asa_Of( rsPLAYINFO *p , int *lpWingLevel , int *lpAuraLevel )
{
	sASA *w = p && p->smCharInfo.szName[0] ? AsaGet( p ) : NULL;
	int n = w ? w->chosen : 0;
	if ( n && !( AsaMask( p ) & (1<<n) ) ) n = 0;
	if ( lpWingLevel ) *lpWingLevel = n ? AsaGlow( w ) : 0;
	if ( lpAuraLevel ) *lpAuraLevel = w ? w->level[0] : 0;
	return n;
}

// He wears them and nobody sees them, himself included (Aura_SendMap)
int Asa_Hidden( rsPLAYINFO *p )
{
	sASA *w = p && p->smCharInfo.szName[0] ? AsaGet( p ) : NULL;
	return w ? w->hidden : 0;
}

// The wings that count in the Forca do Mundo (Forca.cpp): the forms his has had, and the rare ones he owned before the wing
// evolved. Those hunted or bought since then are a look. glow: how far they have been strengthened
int Asa_Owned( rsPLAYINFO *p , int *glow )
{
	sASA *w = AsaGet( p ); sEVO *e = EvoGet( p );
	*glow = w ? AsaGlow( w ) : 0;
	return e ? AsaEvo_Mask( AsaConfig()->evo , e->form ) | e->legacy : 0;
}

// Which aura he shows: 0 the first of his, -1 none, n that one
int Asa_AuraShow( rsPLAYINFO *p )
{
	sASA *w = AsaGet( p );
	return w ? w->show : 0;
}

static void AsaSend( rsPLAYINFO *p )
{
	char msg[240], digits[ASA_KINDS+2]; int i;
	sASA *w = AsaGet( p ); sASA_CFG *c = AsaConfig(); sEVO *e = EvoGet( p );
	if ( !w ) return;
	for ( i=0; i<=ASA_KINDS; i++ ) digits[i] = (char)( '0'+( i ? AsaGlow( w ) : w->level[0] ) );
	digits[i] = 0;
	wsprintf( msg , "#PTDAILY|SN|%d|%d|%d|%s|%d" , Oferenda_GetLemb( p->szID ) , Loja_GetGems( p->szID ) , Aura_Of( p ) , digits , p->smCharInfo.Level );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|SP|" );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , c->cost[0][i] );
	lstrcat( msg , "|" );
	for ( i=10; i<COL_WING; i++ ) if ( c->price[i] ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , i , c->price[i] );
	lstrcat( msg , "|" );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , c->gems[0][i] );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "|%d" , c->cost[1][i] );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "|%d" , c->gems[1][i] );
	SendQuickMessage2( p , msg );
	lstrcpy( msg , "#PTDAILY|SC|" );
	for ( i=COL_WING; i<=ASA_KINDS; i++ ) if ( c->price[i] ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , i , c->price[i] );
	lstrcat( msg , "|" );
	for ( i=0; i<COL_AURAS; i++ ) if ( c->auraPrice[i] ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , COL_AURA+i , c->auraPrice[i] );
	SendQuickMessage2( p , msg );
	int auras = Aura_Mask( p );
	wsprintf( msg , "#PTDAILY|SA|%d|%d|" , auras , Aura_Shown( p ) );
	for ( i=1; i<=8; i++ ) if ( auras & (1<<i) ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , i , Aura_MinutesLeft( p , i ) );
	int paid = Torneio_ExpPercent( p ) + Masmorras_ExpPercent( p ) + Casamento_ExpPercent( p );
	wsprintf( msg+lstrlen( msg ) , "|%d" , paid + Aura_ExpExtra( p , paid ) );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|S|%d|%d|%d|%d|%d|%d" , w->chosen , AsaMask( p ) , c->evo.form[1].level , c->evo.form[3].level , c->evo.form[5].level , w->hidden );
	SendQuickMessage2( p , msg );
	sALMA *a = AlmaGet( p );
	if ( e && a ) {
		int next = a->form && a->form<AE_FORMS ? a->form+1 : 0;
		wsprintf( msg , "#PTDAILY|ALMA|%d;%d;%d;%d;%d;%d" , a->form , a->steps , a->form ? c->evo.feather[a->form] : 0 , e->purse ,
			next ? c->evo.form[next].level : c->evo.form[1].level , next ? AsaAlma_Lemb( c->evo , next ) : 0 );
		SendQuickMessage2( p , msg );
	}
	if ( !e ) return;
	for ( i=1; i<=AE_FORMS; i++ ) {
		sAE_FORM *f = &c->evo.form[i];
		wsprintf( msg , "#PTDAILY|EVO|F|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , i , f->wing , f->level , i>1 ? f->plumes : 0 , e->purse , e->loose ,
			i>1 ? ( e->trophies>>i ) & 1 : 1 , f->setting , e->setting[f->setting] , c->evo.settingPrice[f->setting] , i>1 ? f->lemb : 0 , Forca_WingNow( p , f->wing , NULL ) ,
			c->evo.feather[i] , ASA_PENA_VALUE( i ) );
		SendQuickMessage2( p , msg );
	}
	int sum[AP_KINDS], count[8], price[8];
	AsaPena_Sum( AsaEvo_Total( e->form , e->feathers ) , sum );
	wsprintf( msg , "#PTDAILY|EVO|A|%d;%d;%d;%d;%d" , sum[AP_VIDA] , sum[AP_DEFESA] , sum[AP_PRECISAO] , sum[AP_MANA] , sum[AP_ABSORCAO] );
	SendQuickMessage2( p , msg );
	lstrcpy( msg , "#PTDAILY|EVO|B|" );
	for ( i=0; i<ASA_PENAS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ";%d" : "%d" , sinAsaPena[i] );
	SendQuickMessage2( p , msg );
	int packs = Loja_PlumePacks( count , price , 8 );
	lstrcpy( msg , "#PTDAILY|EVO|L|" );
	for ( i=0; i<packs; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ";%d:%d" : "%d:%d" , count[i] , price[i] );
	SendQuickMessage2( p , msg );
	char name[60]; int limit = 0, plumes = 0, left = Masmorras_ForWings( p , &limit , &plumes , name , sizeof(name) );
	wsprintf( msg , "#PTDAILY|EVO|H|%d;%d;%d;%s;%d" , left , limit , plumes , name , e->form && e->form<AE_FORMS ? Chefes_NextOf( c->evo.form[e->form+1].map ) : -1 );
	SendQuickMessage2( p , msg );
	int most = 0, now = Forca_WingNow( p , 0 , &most );
	wsprintf( msg , "#PTDAILY|EVO|S|%d;%d;%d;%d;%d;%d;%d" , e->form , now , most , Aura_IsGm( p ) ? 1 : BetaAberto_On() ? 2 : 0 , e->feathers , e->purse , e->loose );		// last: the page draws
	SendQuickMessage2( p , msg );
}

static void AsaResult( rsPLAYINFO *p , int ok , const char *szText )
{
	char msg[320], page[260];
	Conversa_Utf8( szText , page , sizeof(page) );		// as in EvoNotice
	wsprintf( msg , "#PTDAILY|SR|%s|%s" , ok ? "OK" : "ERR" , page );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> %s" , szText );
	SendQuickMessage2( p , msg );
}

static void AsaUse( rsPLAYINFO *p , sASA *w , int n )
{
	char msg[128];
	if ( n<0 || n>ASA_KINDS ) return;
	if ( n && !( AsaMask( p ) & (1<<n) ) ) {
		wsprintf( msg , "> Voce ainda nao pode usar as %s." , AsaName[n] );
		SendQuickMessage2( p , msg );
		return;
	}
	if ( n==w->chosen && !w->hidden ) return;
	w->chosen = n; w->hidden = 0;		// to pick one is to want it seen
	AsaSave( p , w );
	Aura_SendMap( p );		// at once on his own screen; the others see it at their next question
}

static void AsaHide( rsPLAYINFO *p , sASA *w , int hide )
{
	sEVO *e = EvoGet( p );
	if ( !hide && !( w->chosen && ( AsaMask( p ) & (1<<w->chosen) ) ) && e && e->form ) w->chosen = AsaConfig()->evo.form[e->form].wing;
	w->hidden = hide ? 1 : 0;
	AsaSave( p , w );
	Aura_SendMap( p );
}

static void AsaShowAura( rsPLAYINFO *p , sASA *w , int n )
{
	if ( n<-1 || n>=COL_AURA+COL_AURAS || ( n>0 && !( Aura_Mask( p ) & (1<<n) ) ) ) return;
	w->show = n==0 ? -1 : n<0 ? 0 : n;
	AsaSave( p , w );
	Aura_SendMap( p );
}

static void AsaStrengthen( rsPLAYINFO *p , sASA *w , int n , int inGems )
{
	char msg[160]; int lv, cost;
	const char *what = n ? AsaName[n<0 || n>ASA_KINDS ? 0 : n] : "aura";
	if ( n<0 || n>ASA_KINDS ) return;
	if ( n ? !( AsaMask( p ) & (1<<n) ) : !( Aura_Mask( p ) & 0x1FF ) )		// the one that evolves grows by its own steps, and the collection's do not take brilho
		{ AsaResult( p , FALSE , n ? "Voce ainda nao tem essas asas." : "Voce precisa estar com uma aura para fortalecer." ); return; }
	lv = n ? AsaGlow( w ) : w->level[0];
	if ( lv>=ASA_LEVELS ) { AsaResult( p , FALSE , "Ja esta no nivel maximo." ); return; }
	cost = inGems ? AsaConfig()->gems[!n][lv] : AsaConfig()->cost[!n][lv];
	if ( inGems && !cost ) { AsaResult( p , FALSE , "Esse brilho nao esta a venda por gemas." ); return; }
	if ( AsaFree( p ) ) cost = 0;
	if ( inGems && Loja_GetGems( p->szID )<cost ) { AsaResult( p , FALSE , "Gemas insuficientes." ); return; }
	if ( !inGems && Oferenda_GetLemb( p->szID )<cost ) { AsaResult( p , FALSE , "Faltam Lembrancas. Voce ganha cacando." ); return; }
	sASA was = *w;
	for ( int i=n ? 1 : 0; i<=( n ? ASA_KINDS : 0 ); i++ ) w->level[i] = (BYTE)( lv+1 );
	if ( !AsaSave( p , w ) ) { *w = was; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	if ( cost && inGems ) {
		wsprintf( msg , "brilho-%d-%d" , n , lv+1 );
		if ( !Loja_SpendGems( p , cost , msg ) ) { *w = was; AsaSave( p , w ); AsaResult( p , FALSE , "Nao consegui cobrar as gemas. Nada mudou." ); return; }
	}
	else if ( cost && !Oferenda_SpendLemb( p->szID , cost ) ) { *w = was; AsaSave( p , w ); AsaResult( p , FALSE , "Nao consegui cobrar as Lembrancas. Nada mudou." ); return; }
	wsprintf( msg , "%s: brilho %d de %d!" , n ? what : "Sua aura" , lv+1 , ASA_LEVELS );
	AsaResult( p , TRUE , msg );
	if ( lv+1==ASA_LEVELS && !Aura_IsGm( p ) ) {
		if ( n ) wsprintf( msg , "%s despertou por completo as %s!" , p->smCharInfo.szName , what );
		else wsprintf( msg , "%s despertou por completo a sua aura!" , p->smCharInfo.szName );
		rsSetNoticeMessage( msg );
	}
	Aura_SendMap( p );
}

static void AsaBuy( rsPLAYINFO *p , sASA *w , int n )
{
	char msg[160]; int price;
	if ( n<10 || n>ASA_KINDS || ( price = AsaConfig()->price[n] )<=0 ) { AsaResult( p , FALSE , "Essas asas nao estao a venda." ); return; }
	if ( !Aura_IsGm( p ) && ( AsaEarned( p ) & (1<<n) ) ) { AsaResult( p , FALSE , "Voce ja tem essas asas." ); return; }
	if ( w->owned & (1<<n) ) { AsaResult( p , FALSE , "Voce ja tem essas asas." ); return; }
	if ( Loja_GetGems( p->szID )<price ) { AsaResult( p , FALSE , "Gemas insuficientes." ); return; }
	w->owned |= 1<<n;
	if ( !AsaSave( p , w ) ) { w->owned &= ~(1<<n); AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	wsprintf( msg , "asas-%d" , n );
	if ( !Loja_SpendGems( p , price , msg ) ) {
		w->owned &= ~(1<<n); AsaSave( p , w );
		AsaResult( p , FALSE , "Nao consegui cobrar as gemas. Nada mudou." );
		return;
	}
	wsprintf( msg , "%s: a aparencia agora e sua, para sempre!" , AsaName[n] );
	AsaResult( p , TRUE , msg );
	AsaUse( p , w , n );
}

// bit n: the aura n of the collection is his (Aura.cpp). A GM has them all
int Asa_AurasOwned( rsPLAYINFO *p )
{
	sASA *w = p && p->smCharInfo.szName[0] ? AsaGet( p ) : NULL;
	int mask = 0, gm = Aura_IsGm( p );
	for ( int k=0; w && k<COL_AURAS; k++ ) if ( gm || ( w->owned & COL_BIT( k ) ) ) mask |= 1<<( COL_AURA+k );
	return mask;
}

// bit n: lent by the open beta. They are seen, and give no EXP (Aura.cpp)
int Asa_AurasLent( rsPLAYINFO *p )
{
	return p && p->smCharInfo.szName[0] && BetaAberto_On() ? ( ( 1<<COL_AURAS )-1 )<<COL_AURA : 0;
}

static void AsaBuyAura( rsPLAYINFO *p , sASA *w , int n )
{
	char msg[160]; int price, k = n-COL_AURA;
	if ( k<0 || k>=COL_AURAS || ( price = AsaConfig()->auraPrice[k] )<=0 ) { AsaResult( p , FALSE , "Essa aura nao esta a venda." ); return; }
	if ( w->owned & COL_BIT( k ) ) { AsaResult( p , FALSE , "Voce ja tem essa aura." ); return; }
	if ( Loja_GetGems( p->szID )<price ) { AsaResult( p , FALSE , "Gemas insuficientes." ); return; }
	int was = w->show;
	w->owned |= COL_BIT( k ); w->show = n;		// bought: it is the one seen
	if ( !AsaSave( p , w ) ) { w->owned &= ~COL_BIT( k ); w->show = was; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	wsprintf( msg , "aura-%d" , n );
	if ( !Loja_SpendGems( p , price , msg ) ) { w->owned &= ~COL_BIT( k ); w->show = was; AsaSave( p , w ); AsaResult( p , FALSE , "Nao consegui cobrar as gemas. Nada mudou." ); return; }
	wsprintf( msg , "%s: a aura agora e sua, para sempre!" , ColAuraName[k] );
	AsaResult( p , TRUE , msg );
	Aura_Won( p , n );
	Aura_SendMap( p );		// at once on his own screen
}

// Now and then a boss of level 100 up leaves one piece of the collection he does not have yet
static void ColDrop( rsPLAYINFO *p )
{
	int one = AsaConfig()->catalog, list[ASA_KINDS-COL_WING+1+COL_AURAS], count = 0, i; char msg[200];
	sASA *w = AsaGet( p );
	if ( one<=0 || !w || Aura_IsGm( p ) || ( rand()*32768u + rand() )%(unsigned)one ) return;
	for ( i=COL_WING; i<=ASA_KINDS; i++ ) if ( !( w->owned & (1<<i) ) ) list[count++] = 1<<i;
	for ( i=0; i<COL_AURAS; i++ ) if ( !( w->owned & COL_BIT( i ) ) ) list[count++] = COL_BIT( i );
	if ( !count ) return;
	int bit = list[rand()%count];
	w->owned |= bit;
	if ( !AsaSave( p , w ) ) { w->owned &= ~bit; return; }
	const char *name = ""; char full[64];
	for ( i=COL_WING; i<=ASA_KINDS; i++ ) if ( bit==(1<<i) ) name = AsaName[i];
	for ( i=0; i<COL_AURAS; i++ ) if ( bit==COL_BIT( i ) ) { wsprintf( full , "aura %s" , ColAuraName[i] ); name = full; }
	wsprintf( msg , "SORTE RARA! Voce ganhou: %s. Veja no Guarda-roupa." , name );
	AsaResult( p , TRUE , msg );
	wsprintf( msg , "%s encontrou: %s!" , p->smCharInfo.szName , name );
	rsSetNoticeMessage( msg );
}

// A kill may win him the wings hunted there. One he already has is not rolled for.
void Asas_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	int kind, n, one; char msg[200];
	if ( !p || !p->smCharInfo.szName[0] || !lpChar || !lpChar->lpExt1 || lpChar->lpMasterPlayInfo ) return;
	sFIELD *f = ((STG_AREA *)lpChar->lpExt1)->lpField;
	if ( !f || !lpChar->smMonsterInfo.FallItemCount ) return;		// called by a GM, or a Desafio past the day's prizes
	smCHAR_INFO *m = &lpChar->smCharInfo;
	if ( f->State!=FIELD_STATE_CASTLE && !rsIsSodField( f->FieldCode ) ) {			// Plumas: the high maps, and wherever the Mare is up
		sAE_CFG *e = &AsaConfig()->evo;
		if ( m->Level>=e->highLevel && e->highOne>0 && ( rand()*32768u + rand() )%(unsigned)e->highOne==0 ) Asas_GivePlumes( p , 1 , TRUE , "caiu do monstro" );
		else if ( e->mareOne>0 && Mare_Percent( lpChar , 0 )>0 && ( rand()*32768u + rand() )%(unsigned)e->mareOne==0 ) Asas_GivePlumes( p , 1 , TRUE , "a Mare trouxe" );
	}
	int boss = Chefes_IsBoss( lpChar ) || Masmorras_IsBoss( lpChar ) || ( m->wPlayClass[0]==MONSTER_CLASS_BOSS && !strstr( f->szName , "\\o_" ) );
	if ( ( boss || Cacadas_WasBoss( lpChar ) ) && m->Level>=100 ) ColDrop( p );
	if ( Cacadas_WasBoss( lpChar ) ) { if ( m->Level<100 ) return; kind = AD_FENIX; }
	else if ( boss && f->FieldCode>=90 && f->FieldCode<=93 ) kind = AD_DRAGAO;		// the four dungeons of level 145 to 200
	else if ( Mare_Percent( lpChar , 0 )>0 ) kind = AD_MARE;						// anything, where the Mare is up
	else if ( boss && m->Level>=100 ) kind = AD_CORVO;
	else if ( boss && m->Level>=50 ) kind = AD_FADA;
	else return;
	n = kind+10;
	one = AsaConfig()->one[kind];
	if ( one<=0 || ( rand()*32768u + rand() )%(unsigned)one ) return;
	sASA *w = AsaGet( p );
	if ( !w || ( w->owned & (1<<n) ) || ( !Aura_IsGm( p ) && ( AsaEarned( p ) & (1<<n) ) ) ) return;
	w->owned |= 1<<n;
	if ( !AsaSave( p , w ) ) { w->owned &= ~(1<<n); return; }
	wsprintf( msg , "SORTE RARA! Voce ganhou as %s. Veja no Guarda-roupa." , AsaName[n] );
	AsaResult( p , TRUE , msg );
	if ( !Aura_IsGm( p ) ) {
		wsprintf( msg , "%s encontrou as %s!" , p->smCharInfo.szName , AsaName[n] );
		rsSetNoticeMessage( msg );
	}
}

// ---- evolving ----
static const char *SettingName[AE_SETTINGS+1] = { "", "Engaste Simples", "Engaste Forte", "Engaste Raro", "Engaste Lendario" };

static void EvoNext( rsPLAYINFO *p , sASA *w )
{
	char msg[200]; sAE_CFG *c = &AsaConfig()->evo; sEVO *e = EvoGet( p );
	if ( !e ) return;
	int f = e->form+1, gm = Aura_IsGm( p ), free = AsaFree( p ), beta = free && !gm;		// beta: the level and the feathers are asked, the price is not
	if ( f>AE_FORMS ) { AsaResult( p , FALSE , "Sua asa ja esta na ultima forma." ); return; }
	sAE_FORM *k = &c->form[f];
	int miss = gm ? AE_OK : AsaEvo_Missing( *c , f , p->smCharInfo.Level , e->feathers ,
		beta ? ASA_ENOUGH : e->purse , beta || ( ( e->trophies>>f ) & 1 ) , beta ? 1 : e->setting[k->setting] , beta ? ASA_ENOUGH : Oferenda_GetLemb( p->szID ) );
	switch ( miss ) {
	case AE_LEVEL:		wsprintf( msg , "Essa forma pede o nivel %d." , k->level ); break;
	case AE_PLUMES:
		if ( f>1 && e->feathers<AE_FEATHERS ) wsprintf( msg , "Faltam penas: voce colocou %d de %d." , e->feathers , AE_FEATHERS );
		else wsprintf( msg , "Faltam Plumas: voce tem %d de %d." , e->purse , k->plumes );
		break;
	case AE_TROPHY:		wsprintf( msg , "Falta o trofeu de %s." , k->boss ); break;
	case AE_SETTING:	wsprintf( msg , "Falta o %s." , SettingName[k->setting] ); break;
	case AE_LEMB:		lstrcpy( msg , "Faltam Lembrancas. Voce ganha cacando." ); break;
	}
	if ( miss!=AE_OK ) { AsaResult( p , FALSE , msg ); return; }
	sEVO was = *e;
	e->form = f; e->feathers = 0;
	if ( !free ) {
		e->purse -= k->plumes; e->loose = AsaEvo_Loose( e->loose , e->purse );
		if ( k->setting ) e->setting[k->setting]--;
	}
	if ( !EvoSave( p , e ) ) { *e = was; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	if ( !free && k->lemb && !Oferenda_SpendLemb( p->szID , k->lemb ) ) {
		*e = was; EvoSave( p , e );
		AsaResult( p , FALSE , "Nao consegui cobrar as Lembrancas. Nada mudou." );
		return;
	}
	wsprintf( msg , "Sua asa evoluiu: %s!" , AsaName[k->wing] );
	AsaResult( p , TRUE , msg );
	wsprintf( msg , "#PTDAILY|EVO|N|evoluiu;%d;" , f );
	SendQuickMessage2( p , msg );
	if ( f>=3 && !gm ) {
		wsprintf( msg , "A asa de %s evoluiu: %s!" , p->smCharInfo.szName , AsaName[k->wing] );
		rsSetNoticeMessage( msg );
	}
	Cartas_On( p , "asa" , f );
	if ( w->hidden ) {			// it grows under the cloak: he sees it when he shows it again
		if ( !w->chosen || w->chosen==c->form[was.form].wing ) { w->chosen = k->wing; AsaSave( p , w ); }
	}
	else if ( !w->chosen || w->chosen==c->form[was.form].wing ) AsaUse( p , w , k->wing );		// another look, picked by him, stays
}

// The first form, for everybody who reaches its level: no trophy, no price. With it, the Plumas of the first feather, that shows the way
static void EvoBorn( rsPLAYINFO *p )
{
	char msg[160]; sAE_CFG *c = &AsaConfig()->evo; sEVO *e = EvoGet( p ); sASA *w = AsaGet( p );
	if ( !e || !w || e->form || GetTickCount()-e->dwLemb<20000 ) return;		// see Asas_Look; a disk that refuses is not asked at every tick
	sEVO was = *e;
	e->form = 1; e->feathers = 0; e->purse += c->feather[1]; e->told = 0;
	if ( !EvoSave( p , e ) ) { *e = was; e->dwLemb = GetTickCount(); return; }
	if ( !w->chosen || !( AsaMask( p ) & (1<<w->chosen) ) ) { w->chosen = c->form[1].wing; w->hidden = 0; AsaSave( p , w ); }
	Aura_SendMap( p );
	wsprintf( msg , "Voce ganhou as %s e %d Plumas. Abra o Guarda-roupa, aba Evoluir asa, e coloque a primeira pena." , AsaName[c->form[1].wing] , c->feather[1] );
	EvoNotice( p , "nasceu" , 1 , msg );
}

// Feathers: each costs the same in Plumas through the whole form, and never fails
static void EvoFeather( rsPLAYINFO *p , int n )
{
	char msg[200]; sAE_CFG *c = &AsaConfig()->evo; sEVO *e = EvoGet( p );
	if ( !e || n<1 ) return;
	if ( !e->form ) { AsaResult( p , FALSE , "Sua asa nasce no nivel 40." ); return; }
	if ( e->feathers>=AE_FEATHERS ) { AsaResult( p , FALSE , e->form<AE_FORMS ? "As dez penas ja estao no lugar. Agora evolua a asa." : "A sua asa ja esta completa." ); return; }
	int gm = Aura_IsGm( p ), free = AsaFree( p ), put = free ? ( n>AE_FEATHERS-e->feathers ? AE_FEATHERS-e->feathers : n ) : AsaEvo_CanPut( *c , e->form , e->feathers , e->purse , n );
	if ( put<1 ) { wsprintf( msg , "Faltam Plumas: uma pena pede %d e voce tem %d." , c->feather[e->form] , e->purse ); AsaResult( p , FALSE , msg ); return; }
	sEVO was = *e;
	e->feathers += put; e->told = 0;
	if ( !free ) { e->purse -= put*c->feather[e->form]; e->loose = AsaEvo_Loose( e->loose , e->purse ); }
	if ( !EvoSave( p , e ) ) { *e = was; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	if ( e->feathers<AE_FEATHERS ) wsprintf( msg , "Pena %d de %d no lugar!" , e->feathers , AE_FEATHERS );
	else if ( e->form<AE_FORMS ) lstrcpy( msg , "As dez penas estao no lugar! A sua asa pode mudar de forma." );
	else lstrcpy( msg , "A sua asa esta completa: oito formas e oitenta penas!" );
	AsaResult( p , TRUE , msg );
	wsprintf( msg , "#PTDAILY|EVO|N|pena;%d;" , e->feathers );
	SendQuickMessage2( p , msg );
	Cartas_On( p , "asa" , e->form );
	if ( e->form==AE_FORMS && e->feathers==AE_FEATHERS && !gm ) {
		wsprintf( msg , "%s completou as oitenta penas da sua asa!" , p->smCharInfo.szName );
		rsSetNoticeMessage( msg );
	}
	Aura_SendMap( p );		// the bonus and the look, at once
}

static void EvoBuyPlumes( rsPLAYINFO *p , int n )
{
	char msg[80]; int count[8], price[8], packs = Loja_PlumePacks( count , price , 8 ), i;
	for ( i=0; i<packs; i++ ) if ( count[i]==n ) break;
	if ( i>=packs ) { AsaResult( p , FALSE , "Esse pacote nao esta a venda." ); return; }
	if ( Loja_GetGems( p->szID )<price[i] ) { AsaResult( p , FALSE , "Gemas insuficientes." ); return; }
	if ( !EvoGet( p ) ) { AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	wsprintf( msg , "PLUMA%d" , n );
	if ( !Loja_SpendGems( p , price[i] , msg ) ) { AsaResult( p , FALSE , "Nao consegui cobrar as gemas. Nada mudou." ); return; }
	if ( !Asas_GivePlumes( p , n , FALSE , "" ) ) { Loja_AddGems( p->szID , price[i] ); AsaResult( p , FALSE , "Nao consegui salvar. As gemas voltaram." ); return; }
	wsprintf( msg , "%d Plumas compradas!" , n );
	AsaResult( p , TRUE , msg );
}

static void EvoSetting( rsPLAYINFO *p )
{
	char msg[160]; sAE_CFG *c = &AsaConfig()->evo; sEVO *e = EvoGet( p );
	if ( !e || e->form>=AE_FORMS ) return;
	int s = c->form[e->form+1].setting, price = AsaFree( p ) ? 0 : c->settingPrice[s];
	if ( !s ) { AsaResult( p , FALSE , "Essa forma nao pede engaste." ); return; }
	if ( e->setting[s]>0 ) { AsaResult( p , FALSE , "Voce ja tem esse engaste." ); return; }
	if ( Oferenda_GetLemb( p->szID )<price ) { AsaResult( p , FALSE , "Faltam Lembrancas. Voce ganha cacando." ); return; }
	e->setting[s]++;
	if ( !EvoSave( p , e ) ) { e->setting[s]--; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	if ( price && !Oferenda_SpendLemb( p->szID , price ) ) {
		e->setting[s]--; EvoSave( p , e );
		AsaResult( p , FALSE , "Nao consegui cobrar as Lembrancas. Nada mudou." );
		return;
	}
	wsprintf( msg , "%s pronto para a sua asa!" , SettingName[s] );
	AsaResult( p , TRUE , msg );
}

// Only the Plumas dropped by monsters change hands (else other characters' dungeons would feed one wing). Both must be on the same map
static void EvoGive( rsPLAYINFO *p , const char *s )
{
	char msg[200], name[32]; int n = 0; sEVO *e = EvoGet( p );
	name[0] = 0;
	if ( !e || sscanf( s , "%d %31[^\r\n]" , &n , name )!=2 || n<1 ) return;
	if ( e->loose<n ) { AsaResult( p , FALSE , "So as Plumas que cairam de monstros podem ser dadas, e voce nao tem tantas." ); return; }
	rsPLAYINFO *o = FindUserFromName( name );
	if ( !o || o==p || !o->lpsmSock || o->Position.Area!=p->Position.Area ) { AsaResult( p , FALSE , "Esse jogador nao esta neste mapa." ); return; }
	sEVO *t = EvoGet( o );
	if ( !t ) { AsaResult( p , FALSE , "Esse jogador nao esta neste mapa." ); return; }
	e->purse -= n; e->loose -= n;
	if ( !EvoSave( p , e ) ) { e->purse += n; e->loose += n; AsaResult( p , FALSE , "Nao consegui salvar. Nada mudou." ); return; }
	t->purse += n; t->loose += n;
	if ( !EvoSave( o , t ) ) {
		t->purse -= n; t->loose -= n; e->purse += n; e->loose += n; EvoSave( p , e );
		AsaResult( p , FALSE , "Nao consegui salvar. Nada mudou." );
		return;
	}
	wsprintf( msg , "Voce deu %d Pluma(s) a %s." , n , o->smCharInfo.szName );
	AsaResult( p , TRUE , msg );
	wsprintf( msg , "%s deu a voce %d Pluma(s)." , p->smCharInfo.szName , n );
	EvoNotice( o , "pluma" , t->form , msg );
}

// GM: to see each form, and to do the evolutions again
static void EvoTest( rsPLAYINFO *p , sASA *w , int form )
{
	sEVO *e = EvoGet( p ); char msg[80]; int was;
	if ( !e || !Aura_IsGm( p ) || form<0 || form>AE_FORMS ) return;
	was = e->form; e->form = form; e->feathers = 0; e->told = 0;
	if ( !EvoSave( p , e ) ) { e->form = was; return; }
	wsprintf( msg , "GM: asa na forma %d de %d." , form , AE_FORMS );
	AsaResult( p , TRUE , msg );
	AsaUse( p , w , form ? AsaConfig()->evo.form[form].wing : 0 );
}

// Jornada.cpp: a monster of a map of that chapter fell to him. Now and then, a plume
void Asas_OnChapterKill( rsPLAYINFO *p , int chapter )
{
	int one = AsaConfig()->evo.plumeOne;
	if ( chapter<1 || one<=0 || ( rand()*32768u + rand() )%(unsigned)one ) return;
	Asas_GivePlumes( p , 1 , TRUE , "caiu do monstro" );
}

// Jornada.cpp: he helped to bring down a boss of that map. The trophy is of the first boss in the map's own list
// (the others are its guests, as the Santa Goblin)
void Asas_OnBoss( rsPLAYINFO *p , const char *szMap , smCHAR *lpChar )
{
	char msg[160]; sAE_CFG *c = &AsaConfig()->evo; int f; STG_AREA *a = (STG_AREA *)lpChar->lpExt1;
	for ( f=1; f<=AE_FORMS; f++ ) if ( !lstrcmpi( c->form[f].map , szMap ) ) break;
	if ( f>AE_FORMS || !a || a->rsMonsterList.BossMonsterCount<1 ) return;
	smCHAR_INFO *m = a->rsMonsterList.sBossMonsters[0].MasterMonster;
	if ( !m || lstrcmp( m->szName , lpChar->smCharInfo.szName ) ) return;
	sEVO *e = EvoGet( p );
	if ( !e || f<=e->form || ( e->trophies & (1<<f) ) ) return;
	e->trophies |= 1<<f;
	if ( !EvoSave( p , e ) ) { e->trophies &= ~(1<<f); return; }
	wsprintf( msg , "Trofeu de %s! Ele faz parte das %s." , c->form[f].boss , AsaName[c->form[f].wing] );
	EvoNotice( p , "trofeu" , f , msg );
}

// Jornada.cpp: a new seal, and its Plumas
void Asas_OnSeal( rsPLAYINFO *p )
{
	char msg[100]; sEVO *e = EvoGet( p );
	if ( !e ) return;
	sEVO was = *e;
	int got = EvoSeals( p , e , 0 );
	if ( !got ) return;
	if ( !EvoSave( p , e ) ) { *e = was; return; }
	wsprintf( msg , "+%d Pluma%s: Selo da Jornada. Voce tem %d." , got , got>1 ? "s" : "" , e->purse );
	EvoNotice( p , "pluma" , e->form , msg );
}

// Forca.cpp, every second and a half for each player: gives him the first form at its level, and tells him, once, that the next only waits for him
void Asas_Look( rsPLAYINFO *p )
{
	char msg[160]; sEVO *e = EvoGet( p ); sAE_CFG *c = &AsaConfig()->evo;
	if ( !e || e->told==e->form+1 || e->form>=AE_FORMS ) return;
	int f = e->form+1;
	if ( f==1 ) {				// not as he comes in: his page would not show the notice yet
		if ( !e->dwLemb ) e->dwLemb = GetTickCount() | 1;
		else if ( p->smCharInfo.Level>=c->form[1].level ) EvoBorn( p );
		return;
	}
	int beta = BetaAberto_On();
	if ( AsaEvo_Missing( *c , f , p->smCharInfo.Level , e->feathers , beta ? ASA_ENOUGH : e->purse , beta || ( ( e->trophies>>f ) & 1 ) , 1 , c->form[f].lemb )!=AE_OK ) return;
	if ( e->dwLemb && GetTickCount()-e->dwLemb<30000 ) return;		// his Lembrancas are in a file: not at every tick
	e->dwLemb = GetTickCount();
	int k = c->form[f].setting, price = k && e->setting[k]<=0 ? c->settingPrice[k] : 0;
	if ( !beta && Oferenda_GetLemb( p->szID )<c->form[f].lemb+price ) return;
	e->told = f;
	wsprintf( msg , "Sua asa pode evoluir para %s! Abra o Guarda-roupa, aba Evoluir asa." , AsaName[c->form[f].wing] );
	EvoNotice( p , "pronta" , f , msg );
}

int Asa_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	sASA *w;
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] || strncmp( szChatCommand , "/asa" , 4 ) || !( w = AsaGet( p ) ) ) return FALSE;
	if ( !strncmp( szChatCommand , "/asa_usar " , 10 ) ) AsaUse( p , w , atoi( szChatCommand+10 ) );
	else if ( !strncmp( szChatCommand , "/asa_fortalecer " , 16 ) ) AsaStrengthen( p , w , atoi( szChatCommand+16 ) , FALSE );
	else if ( !strncmp( szChatCommand , "/asa_fortalecer_gemas " , 22 ) ) AsaStrengthen( p , w , atoi( szChatCommand+22 ) , TRUE );
	else if ( !strncmp( szChatCommand , "/asa_esconder " , 14 ) ) AsaHide( p , w , atoi( szChatCommand+14 ) );
	else if ( !strncmp( szChatCommand , "/asa_aura " , 10 ) ) AsaShowAura( p , w , atoi( szChatCommand+10 ) );
	else if ( !strncmp( szChatCommand , "/asa_comprar " , 13 ) ) AsaBuy( p , w , atoi( szChatCommand+13 ) );
	else if ( !strncmp( szChatCommand , "/asa_comprar_aura " , 18 ) ) AsaBuyAura( p , w , atoi( szChatCommand+18 ) );
	else if ( !lstrcmpi( szChatCommand , "/asa_evoluir" ) ) EvoNext( p , w );
	else if ( !lstrcmpi( szChatCommand , "/asa_engaste" ) ) EvoSetting( p );
	else if ( !strncmp( szChatCommand , "/asa_pena " , 10 ) ) EvoFeather( p , atoi( szChatCommand+10 ) );
	else if ( !strncmp( szChatCommand , "/asa_comprar_plumas " , 20 ) ) EvoBuyPlumes( p , atoi( szChatCommand+20 ) );
	else if ( !strncmp( szChatCommand , "/asa_plumas " , 12 ) ) { if ( Aura_IsGm( p ) ) Asas_GivePlumes( p , atoi( szChatCommand+12 ) , TRUE , "teste do GM" ); }
	else if ( !strncmp( szChatCommand , "/asa_dar_pluma " , 15 ) ) EvoGive( p , szChatCommand+15 );
	else if ( !lstrcmpi( szChatCommand , "/asa_alma_passo" ) ) AlmaStep( p );
	else if ( !lstrcmpi( szChatCommand , "/asa_alma_evoluir" ) ) AlmaNext( p );
	else if ( !strncmp( szChatCommand , "/asa_alma_forma " , 16 ) ) AlmaTest( p , atoi( szChatCommand+16 ) );
	else if ( !strncmp( szChatCommand , "/asa_forma " , 11 ) ) EvoTest( p , w , atoi( szChatCommand+11 ) );
	else if ( lstrcmpi( szChatCommand , "/asas_dados" ) ) return FALSE;
	AsaSend( p );
	return TRUE;
}
