// Pets.cpp - the companions ("Pets"): one creature that walks beside the player, grows with him and helps a little.
// See pets.md. Which ones there are, and what each gives, is in sinbaram\sinPetBonus.h; the game draws them (Pet.cpp).
//
// A player collects them: any monster of the species may leave its young, and the bosses have their own (Pets_OnKill).
// The young of one he already has strengthens it (a star), up to 5. Who hunts a species long enough and has no luck gets it
// all the same (PetRoll, "garantia" in Pets.txt). All are for good.
//   One of the four little dragons is with him from the first level: the main companion, free. At level 10 he keeps it or
//   takes another of the four in its place, once. The others are bought. A character already past that and without one:
//   the dragon comes back to him, and he chooses.
//   It grows with its owner's kills and with the food he gives it, and evolves at levels 10, 20 and 30.
//   It tires: hunting makes it hungry (then it helps by half) and wears its life; worse when its owner falls. With no
//   life left it falls too: he revives it, or waits PET_FALLEN_S. It never goes away. One that stays home recovers.
//   The minutes they fight together are its affinity (hearts).
//   It picks up what falls (Pet.cpp, in the game): what, by its phase and by its owner's choice, kept here.
//
// DataServer\Pets\<hash>\<character>.txt:  the one that walks with him, day and number of treats; then a line
// "kind level points stage star life food minutes since name" for each. Then lines that begin with a letter, which an older
// server skips: "B fetch" (PET_FETCH_), "G mask" (what it picks up, LOOT_), "D form kind" (his first dragon; form: PET_FORM_) and "C kind count" (hunted so far
// without one). Nothing goes in the character's save. Pets.txt (server folder, read again every 5 minutes) has the odds and
// the prices.
//   /pets_dados            answers (what is inside a field is parted by ;)
//      #PTDAILY|PET|S|active;character's level;lembrancas;gems;treats left today;1 when he is at the refuge;fetch;form;first dragon;level to awaken a dragon;what it picks up (LOOT_)
//      #PTDAILY|PET|C|food;food in gems;bandage;revive;revive in gems;percent of the level a treat in gems gives|kind:gems:lembrancas,..|3 evolutions lembrancas:gems,..|5 stars, the same
//      #PTDAILY|PET|P|kind;level;points;points to the next;stage;star;life;food;minutes;minutes till it gets up;name    (one for each)
//      #PTDAILY|PET|H|kind:hunted:guaranteed at,..                       (every species he still can win; in pieces)
//      #PTDAILY|PET|F      (end)
//   and #PTDAILY|PET|G|      a keeper of the Refugio was clicked: open the window
//   /pet_usar N            calls (0: sends home)
//   /pet_escolher N        the first little dragon, free; at level 10, once, another in its place (or the same: he keeps it)
//   /pet_conhecer N        the game: he has no dragon, and N is the one of the beginner's guide (0: none)
//   /pet_pega N            what it picks up, by kind: LOOT_ (sinPetBonus.h). /pet_buscar N, with PET_FETCH_, is the page's from before
//   /pet_comprar N         a dragon                 (these three, and the next four: _gemas after the word pays with gems)
//   /pet_petisco           food for the one walking with him; the first ones of the day make it grow too
//   /pet_petisco_gemas N   up to N treats at once, no more than its next level takes; these always make it grow, any day
//   /pet_evoluir N, /pet_forca N, /pet_reviver N
//   /pet_curar N           a bandage
//   /pet_nome <text>       names it (nothing: the name of its species); accents as %XX, both ways
//   /pet_caiu              the game says its player has fallen
//   /pet_dar N, /pet_nivel N, /pet_testar life food minutes            only a *GM_ACCOUNT, to test
//   After those:           #PTDAILY|PET|R|OK or ERR|text
// By themselves:           #PTDAILY|PET|N|kind  (a new one)    #PTDAILY|PET|U|kind;level  (it grew)
//                          #PTDAILY|PET|D|kind  (it fell)      #PTDAILY|PET|E|kind;stage  (it evolved)      #PTDAILY|PET|A|kind;hearts
//                          #PTDAILY|PET|M|kind  (the first level: they have just met)      #PTDAILY|PET|V|kind  (it came back: choose)
//                          #PTDAILY|PET|K|kind  (level 10: keep it, or another?)
//   /pets_mapa             answers  #PTPET|-|  ,  #PTPET|=|fetch;first dragon;what it picks up  ,  #PTPET|*|0  (when he has no dragon)  and
//                          #PTPET|player|kind|level;stage;star;hearts;hungry|name  for each on the map
//                          #PTPET|!|degrees  by itself: a secret near, and to which side
//                          #PTPET|+|part;kind;x;z  a lost animal on this map (Captura.cpp)
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "..\\sinbaram\\sinPetBonus.h"
#include "onserver.h"
#include "Guarda.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp
int Oferenda_GetLemb( const char *szID );				// Oferenda.cpp
int Oferenda_SpendLemb( const char *szID , int price );
int Loja_GetGems( const char *szID );					// Loja.cpp
int Loja_SpendGems( rsPLAYINFO *p , int price , const char *szWhat );
int Chefes_IsBoss( smCHAR *c );							// Chefes.cpp
int Cacadas_WasBoss( smCHAR *lpChar );					// Cacadas.cpp
int Masmorras_IsBoss( smCHAR *lpChar );					// Masmorras.cpp
int rsSetNoticeMessage( char *szMessage );
int Segredos_Near( rsPLAYINFO *p , int *degrees );		// Segredos.cpp
void Captura_SendMap( rsPLAYINFO *p );					// Captura.cpp
void Captura_OnRefuge( rsPLAYINFO *p );

#define PET_FADA		19			// from the bosses of the maps...
#define PET_LOBO		20			// ...of the dungeons...
#define PET_LORDHOPY	22			// ...and of the Grandes Cacadas. The others of the class and the Ultimate: from that very boss
#define PET_BOSS_LEVEL	100			// smaller copies of those bosses (the Babel of level 79) do not count
#define PET_FIRST_LEVEL	10			// the character's: until then his dragon is the one that found him, and it never falls
enum { PET_FORM_NONE, PET_FORM_MET, PET_FORM_KEPT };		// no dragon yet; one, that may still change; his for good

// The species: how the file of the monster's model begins, the same in every map and in the hard ones too ("": not hunted so)
static const struct { const char *name, *model; } Kind[PET_KINDS+1] = {
	{ "", "" },
	{ "Terry", "" },
	{ "Nepsys", "" },
	{ "Io", "" },
	{ "Mute", "" },
	{ "Hopy", "hopy\\hopy." },
	{ "Cuepy", "hopy\\mopy." },
	{ "Cogumelo", "monmushroom\\" },
	{ "Rabie", "monrebi\\" },
	{ "Caracol de Guerra", "esnail\\" },
	{ "Kakoa", "kakoa\\" },
	{ "Mimico", "mimic\\" },
	{ "Grifo", "chimera\\" },
	{ "Bonehound", "hellhound\\" },
	{ "Serpente de Gelo", "iceserpent\\" },
	{ "Escorpiao de Cristal", "korpion\\" },
	{ "Dragao de Quartzo", "quartzbat\\" },
	{ "Dente-de-Sabre", "sabertooth\\" },
	{ "Lobo Dourado", "g_wolverin\\" },
	{ "Fada do Outono", "" },
	{ "Lobo Ancestral", "" },
	{ "Dama das Chamas", "flamemaiden\\" },
	{ "Lord Hopy", "" },
	{ "Babel", "bguardian\\" },
	{ "Kelvezu", "kelvezu\\" },
	{ "Midranda", "midranda\\" },
	{ "Aragonian", "aragonian\\" },
	{ "Samsara", "samsara\\" },
	{ "Eragon", "eragon\\" },
	{ "Escaravelho", "armbeetle\\" },
	{ "Minigue", "monminig\\" },
	{ "Abelha Guerreira", "mondirebee\\" },
	{ "Doral", "doral\\" },
	{ "Tartaruga Canhao", "turtlecannon\\" },
	{ "Tarantula de Gelo", "tarantulika\\" },
	{ "Hopy Fantasma", "deadhopy\\" },
	{ "Gargula Azul", "devilbird\\" },
	{ "Mistico", "mystic\\" },
	{ "Rainha Aranha", "monkingspider\\" },
	{ "Peixe Abissal", "amonk\\" },
	{ "Quartzossauro", "quartzsaurus\\" },
	{ "Lobo Mecanico", "roblanko\\" },
	{ "Espirito de Cristal", "crystalwrath\\" },
	{ "Ametista", "amesyst\\" },
	{ "Nihil", "nihil\\" },
	{ "Furia", "monfury\\" },
	{ "Najan", "najan\\" },
	{ "Deius", "deius\\" },
	{ "Draxos", "draxos\\" },
	{ "Yagditha", "yagditha\\" },
	{ "Arraia", "stingray\\" },
	{ "Morcego Rei", "kingbat\\" },
	{ "Rei Hopy", "hopyking\\" },
	{ "Dama Sombria", "chaoscara\\" },
	{ "Sereia Guerreira", "strider\\" },
	{ "Olho de Fogo", "igniculus\\" },
	{ "Perma", "perma\\" },
};
static const char *Stage[4] = { "filhote", "jovem", "adulto", "desperto" };

#define PET_FALLEN_S	7200		// lying down, it gets up by itself after so long
#define PET_HUNGRY		25			// of 100: under this it helps by half
#define PET_FOOD_KILLS	12			// kills that cost it 1 of food...
#define PET_LIFE_KILLS	25			// ...and 1 of life (twice as fast with no food at all)

int BetaAberto_On();		// BetaAberto.cpp: in the open beta every pet is lent to everybody, and caring for them costs nothing

struct sPET {
	int level, xp, stage, star;		// level 0: he does not have it
	int life, food;					// 0 to 100; life 0: it has fallen
	int minutes;					// fighting beside him
	int since;						// time(): when it went home, or fell (0: walking with him)
	char name[16];
	int lent;						// by the open beta: it goes away with it, unless he wins it before
};
struct sPETS { int lending, active, day, treats, dirty; DWORD dwSaved, dwMinute, dwFell; int foodKills, lifeKills; int refuge, refugeX, refugeZ; int fetch, mask, form, first, told, saidNear; DWORD dwNear; int hunted[PET_KINDS+1]; sPET pet[PET_KINDS+1]; };		// told: the page knows that he may choose. refuge: the tick of his last word with a keeper, and where
static sPETS Pets[CONNECTMAX];
static char PetsFor[CONNECTMAX][32];		// the character Pets[] was read for

// ---- Pets.txt ----
struct sPET_CFG { int refuge, one[6], fada, lobo, lordHopy, kill, boss, below, treatLemb, treatGems, treats, growLemb, growGems, bandage, reviveLemb, reviveGems, evoLemb[3], evoGems[3], starLemb[PET_STARS], starGems[PET_STARS]; int gems[PET_KINDS+1], lemb[PET_KINDS+1]; int sure[6], awaken; };

static int Between( int v , int low , int high ) { return v<low ? low : v>high ? high : v; }

static sPET_CFG *PetConfig()
{
	static sPET_CFG c; static DWORD dwRead = 0; static int read = 0;
	char line[160], k[32]; int a, b, d; FILE *fp;
	if ( read && GetTickCount()-dwRead<300000 ) return &c;
	read = 1; dwRead = GetTickCount();
	ZeroMemory( &c , sizeof(c) );
	c.one[1] = 600; c.one[2] = 2000; c.one[3] = 5000; c.one[4] = 100; c.one[5] = 60; c.fada = 150; c.lobo = 150; c.lordHopy = 120;
	c.kill = 1; c.boss = 25; c.below = 30;
	c.treatLemb = 40; c.treatGems = 15; c.treats = 5; c.growLemb = 3; c.growGems = 10;
	c.refuge = 1; c.bandage = 40; c.reviveLemb = 200; c.reviveGems = 50;
	static const int evo[3][2] = { { 300, 190 }, { 1200, 490 }, { 4000, 1490 } };
	static const int star[PET_STARS][2] = { { 300, 190 }, { 900, 490 }, { 2000, 990 }, { 4000, 1900 }, { 8000, 3900 } };
	for ( int i=0; i<3; i++ ) { c.evoLemb[i] = evo[i][0]; c.evoGems[i] = evo[i][1]; }
	for ( int i=0; i<PET_STARS; i++ ) { c.starLemb[i] = star[i][0]; c.starGems[i] = star[i][1]; }
	for ( int i=1; i<=PET_STARTERS; i++ ) { c.gems[i] = 1900; c.lemb[i] = 6000; }
	c.sure[1] = 1500; c.sure[2] = 5000; c.sure[3] = 12000; c.sure[4] = 0; c.sure[5] = 120; c.awaken = 163;
	fp = fopen( "Pets.txt" , "r" );
	if ( !fp ) return &c;
	while ( fgets( line , sizeof(line) , fp ) ) {
		a = b = d = 0;
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%31s %d %d %d" , k , &a , &b , &d )<2 || a<0 || b<0 || d<0 ) continue;
		if ( !lstrcmpi( k , "comum" ) ) c.one[1] = a;
		else if ( !lstrcmpi( k , "raro" ) ) c.one[2] = a;
		else if ( !lstrcmpi( k , "prime" ) ) c.one[3] = a;
		else if ( !lstrcmpi( k , "fada" ) ) c.fada = a;
		else if ( !lstrcmpi( k , "lobo" ) ) c.lobo = a;
		else if ( !lstrcmpi( k , "boss" ) ) c.one[4] = a;
		else if ( !lstrcmpi( k , "ultimate" ) ) c.one[5] = a;
		else if ( !lstrcmpi( k , "lordhopy" ) ) c.lordHopy = a;
		else if ( !lstrcmpi( k , "garantia" ) && a>=1 && a<=5 ) c.sure[a] = b;
		else if ( !lstrcmpi( k , "despertar" ) ) c.awaken = a;
		else if ( !lstrcmpi( k , "pontos" ) ) { c.kill = a; c.boss = b; c.below = d; }
		else if ( !lstrcmpi( k , "petisco" ) ) { c.treatLemb = a; c.treatGems = b; c.treats = d; }
		else if ( !lstrcmpi( k , "petisco_cresce" ) ) { c.growLemb = Between( a , 0 , 100 ); c.growGems = Between( b , 0 , 100 ); }
		else if ( !lstrcmpi( k , "refugio" ) ) c.refuge = a;
		else if ( !lstrcmpi( k , "curativo" ) ) c.bandage = a;
		else if ( !lstrcmpi( k , "reanimar" ) ) { c.reviveLemb = a; c.reviveGems = b; }
		else if ( !lstrcmpi( k , "evolucao" ) && a>=1 && a<=3 ) { c.evoLemb[a-1] = b; c.evoGems[a-1] = d; }
		else if ( !lstrcmpi( k , "forca" ) && a>=1 && a<=PET_STARS ) { c.starLemb[a-1] = b; c.starGems[a-1] = d; }
		else if ( !lstrcmpi( k , "preco" ) && a>=1 && a<=PET_KINDS ) { c.gems[a] = b; c.lemb[a] = d; }
	}
	fclose( fp );
	return &c;
}

// One in how many it comes, and after how many without it it comes for certain (0: never). The bosses' own class has one
// number for each, so its guarantee is twice that when Pets.txt gives none
static int PetOdds( int n )
{
	sPET_CFG *c = PetConfig();
	return n==PET_FADA ? c->fada : n==PET_LOBO ? c->lobo : n==PET_LORDHOPY ? c->lordHopy : n>PET_STARTERS && n<=PET_KINDS ? c->one[sinPetBonus[n].Rarity] : 0;
}

static int PetSure( int n )
{
	if ( PetOdds( n )<=0 ) return 0;
	int sure = PetConfig()->sure[sinPetBonus[n].Rarity];
	return sure>0 ? sure : sinPetBonus[n].Rarity==PET_BOSS ? PetOdds( n )*2 : 0;
}

static int PetDay()
{
	SYSTEMTIME st;
	GetLocalTime( &st );
	return st.wYear*10000 + st.wMonth*100 + st.wDay;
}

// ---- files ----
static void PetFile( const char *szChar , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szChar; *q && n<32; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Pets" , NULL );
	wsprintf( szFile , "DataServer\\Pets\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Pets\\%02d\\%s.txt" , h%100 , name );
}

static int PetSave( int slot )
{
	char szFile[128], szTemp[140]; FILE *fp; sPETS *w = &Pets[slot];
	if ( !PetsFor[slot][0] ) return FALSE;
	PetFile( PetsFor[slot] , szFile );
	wsprintf( szTemp , "%s.tmp" , szFile );
	fp = fopen( szTemp , "w" );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d %d\n" , w->active , w->day , w->treats );
	for ( int i=1; i<=PET_KINDS; i++ )
		if ( w->pet[i].level ) {
			sPET *q = &w->pet[i];
			fprintf( fp , "%d %d %d %d %d %d %d %d %d %s\n" , i , q->level , q->xp , q->stage , q->star , q->life , q->food , q->minutes , q->since , q->name );
		}
	fprintf( fp , "B %d\nG %d\nD %d %d\n" , w->fetch , w->mask , w->form , w->first );
	for ( int i=1; i<=PET_KINDS; i++ ) if ( w->hunted[i]>0 ) fprintf( fp , "C %d %d\n" , i , w->hunted[i] );
	for ( int i=1; i<=PET_KINDS; i++ ) if ( w->pet[i].level && w->pet[i].lent ) fprintf( fp , "L %d\n" , i );		// after the pets
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	if ( !ok ) { DeleteFile( szTemp ); return FALSE; }
	if ( !Guarda_Trocar( szTemp , szFile ) ) return FALSE;
	w->dirty = 0; w->dwSaved = GetTickCount();
	return TRUE;
}

// Guarda.cpp: the character was deleted
void Pets_Forget( const char *szName )
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( PetsFor[i] , szName ) ) { PetsFor[i][0] = 0; ZeroMemory( &Pets[i] , sizeof(Pets[i]) ); }
}

static int PetSlot( rsPLAYINFO *p )
{
	int i = (int)( p-rsPlayInfo );
	return ( i>=0 && i<CONNECTMAX ) ? i : -1;
}

// What the character has (NULL: not a player in the game)
// Every character of a GM account has them all, to test and to show (a new one at level 1)
static sPETS *PetGmAll( rsPLAYINFO *p , sPETS *w )
{
	if ( !Aura_IsGm( p ) ) return w;
	for ( int n=1; n<=PET_KINDS; n++ ) {
		sPET *q = &w->pet[n];
		if ( q->level ) continue;
		q->level = 1; q->life = q->food = 100;
		w->dirty = 1;
	}
	if ( !w->first ) { w->first = 1; w->form = PET_FORM_KEPT; }
	return w;
}

// His for good, and not lent
static int PetOwn( sPETS *w , int n )	{ return w->pet[n].level && !w->pet[n].lent; }

static int HasDragon( sPETS *w )
{
	for ( int i=1; i<=PET_STARTERS; i++ ) if ( PetOwn( w , i ) ) return TRUE;
	return FALSE;
}

// The open beta: one of each species, until it ends. The dragons only after he has met his own (PetMeet): that scene is the game's
static sPETS *PetLend( rsPLAYINFO *p , sPETS *w )
{
	int want = !BetaAberto_On() || Aura_IsGm( p ) ? 1 : HasDragon( w ) ? 3 : 2;		// 1 none, 2 all but the dragons, 3 all
	if ( w->lending==want ) return w;
	w->lending = want;
	for ( int n=1; n<=PET_KINDS; n++ ) {
		sPET *q = &w->pet[n];
		if ( want>1 && !q->level && ( want==3 || n>PET_STARTERS ) ) {
			q->level = 1; q->life = q->food = 100; q->lent = 1; q->since = (int)time( NULL );
			w->dirty = 1;
		}
		else if ( want==1 && q->lent ) {
			if ( !Aura_IsGm( p ) ) { ZeroMemory( q , sizeof(*q) ); if ( w->active==n ) w->active = 0; }
			q->lent = 0;
			w->dirty = 1;
		}
	}
	return w;
}

static int PetMask( int fetch )	{ return fetch==PET_FETCH_NONE ? 0 : fetch==PET_FETCH_RARE ? LOOT_RARE : LOOT_ALL; }

static sPETS *PetGet( rsPLAYINFO *p )
{
	int slot = p && p->smCharInfo.szName[0] ? PetSlot( p ) : -1;
	if ( slot<0 ) return NULL;
	sPETS *w = &Pets[slot];
	if ( !lstrcmpi( PetsFor[slot] , p->smCharInfo.szName ) ) return PetLend( p , w );
	if ( w->dirty ) PetSave( slot );			// whoever was here before
	for ( int i=0; i<CONNECTMAX; i++ )			// he himself, on the connection he had before
		if ( PetsFor[i][0] && !lstrcmpi( PetsFor[i] , p->smCharInfo.szName ) ) { if ( Pets[i].dirty ) PetSave( i ); PetsFor[i][0] = 0; }
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( PetsFor[slot] , p->smCharInfo.szName , sizeof(PetsFor[slot]) );
	w->dwSaved = GetTickCount(); w->fetch = PET_FETCH_ALL; w->mask = LOOT_ALL;
	char szFile[128], line[120]; FILE *fp;
	PetFile( PetsFor[slot] , szFile );
	fp = fopen( szFile , "r" );
	if ( !fp ) return PetLend( p , PetGmAll( p , w ) );
	if ( fgets( line , sizeof(line) , fp ) ) sscanf( line , "%d %d %d" , &w->active , &w->day , &w->treats );
	while ( fgets( line , sizeof(line) , fp ) ) {
		int kind, count; sPET q;
		if ( sscanf( line , "B %d" , &kind )==1 ) { w->fetch = Between( kind , PET_FETCH_NONE , PET_FETCH_ALL ); w->mask = PetMask( w->fetch ); continue; }
		if ( sscanf( line , "G %d" , &kind )==1 ) { w->mask = Between( kind , 0 , 255 ); continue; }
		if ( sscanf( line , "D %d %d" , &kind , &count )==2 ) { w->form = Between( kind , PET_FORM_NONE , PET_FORM_KEPT ); w->first = Between( count , 0 , PET_STARTERS ); continue; }
		if ( sscanf( line , "C %d %d" , &kind , &count )==2 ) { if ( kind>=1 && kind<=PET_KINDS && count>0 ) w->hunted[kind] = count; continue; }
		if ( sscanf( line , "L %d" , &kind )==1 ) { if ( kind>=1 && kind<=PET_KINDS ) w->pet[kind].lent = 1; continue; }
		ZeroMemory( &q , sizeof(q) );
		if ( sscanf( line , "%d %d %d %d %d %d %d %d %d %15[^\r\n]" , &kind , &q.level , &q.xp , &q.stage , &q.star , &q.life , &q.food , &q.minutes , &q.since , q.name )<9 ||
			kind<1 || kind>PET_KINDS || q.level<1 ) continue;
		q.level = Between( q.level , 1 , PET_LEVELS ); q.stage = Between( q.stage , 0 , 3 ); q.star = Between( q.star , 0 , PET_STARS );
		q.life = Between( q.life , 0 , 100 ); q.food = Between( q.food , 0 , 100 );
		if ( q.xp<0 ) q.xp = 0;
		w->pet[kind] = q;
	}
	fclose( fp );
	int dragon = 0;
	for ( int i=PET_STARTERS; i>=1; i-- ) if ( PetOwn( w , i ) ) dragon = i;
	if ( !dragon ) { w->form = PET_FORM_NONE; w->first = 0; }
	else if ( w->form==PET_FORM_NONE || !w->first || !PetOwn( w , w->first ) ) { w->form = PET_FORM_KEPT; w->first = dragon; }		// he had it before all this
	if ( w->active<0 || w->active>PET_KINDS || !w->pet[w->active].level || !w->pet[w->active].life ) w->active = 0;
	return PetLend( p , PetGmAll( p , w ) );
}

// ---- what they give (OnSever.cpp) ----
static sPETNOW PetNow( sPETS *w , int n )
{
	sPET *q = &w->pet[n];
	sPETNOW now = { n , q->level , q->stage , q->star , sinPet_HeartOf( q->minutes ) , q->food<PET_HUNGRY };
	return now;
}

int Pets_ExpPercent( rsPLAYINFO *p )
{
	sPETS *w = PetGet( p );
	return w && w->active ? sinPet_Exp( PetNow( w , w->active ) ) : 0;
}

int Pets_GoldPercent( rsPLAYINFO *p )
{
	sPETS *w = PetGet( p );
	return w && w->active && sinPetBonus[w->active].Role==PET_SORTE ? sinPet_Gold( PetNow( w , w->active ) ) : 0;
}

// Its part in the Forca do Mundo (Forca.cpp): the power of who walks with him (0 nobody), which side its role gives
// more to (0 damage, 1 life, -1 both the same), and how many species he has
int Pets_Forca( rsPLAYINFO *p , int *side , int *species )
{
	sPETS *w = PetGet( p );
	*side = -1; *species = 0;
	if ( !w ) return 0;
	for ( int n=1; n<=PET_KINDS; n++ ) if ( PetOwn( w , n ) ) ++*species;
	if ( !w->active ) return 0;
	int role = sinPetBonus[w->active].Role;
	if ( role==PET_ATAQUE ) *side = 0;
	else if ( role==PET_DEFESA ) *side = 1;
	return sinPet_Power( PetNow( w , w->active ) );
}

// ---- answers ----
int Pets_Walking( rsPLAYINFO *p ) { sPETS *w = PetGet( p ); return w ? w->active : 0; }		// the species beside him, 0 none (OrdemCasas.cpp)

void Pets_SendMap( rsPLAYINFO *p )
{
	char msg[120]; int sent = 0; sPETS *mine = PetGet( p );
	SendQuickMessage2( p , "#PTPET|-|" );
	if ( mine ) {
		wsprintf( msg , "#PTPET|=|%d;%d;%d" , mine->fetch , mine->first , mine->mask );
		SendQuickMessage2( p , msg );
		if ( !HasDragon( mine ) ) SendQuickMessage2( p , "#PTPET|*|0" );
		else if ( mine->form==PET_FORM_MET && p->smCharInfo.Level>=PET_FIRST_LEVEL && !mine->told ) {
			mine->told = 1;
			wsprintf( msg , "#PTDAILY|PET|K|%d" , mine->first );
			SendQuickMessage2( p , msg );
		}
	}
	for ( int i=-1; i<CONNECTMAX && sent<48; i++ ) {		// -1: himself, always among the 48
		rsPLAYINFO *o = i<0 ? p : &rsPlayInfo[i];
		if ( i>=0 && o==p ) continue;
		if ( !o->lpsmSock || !o->TransInfoFlag || o->Position.Area!=p->Position.Area ) continue;
		sPETS *w = PetGet( o );
		if ( !w || !w->active ) continue;
		sPET *q = &w->pet[w->active];
		sPETNOW now = PetNow( w , w->active );
		wsprintf( msg , "#PTPET|%s|%d|%d;%d;%d;%d;%d|%s" , o->smCharInfo.szName , w->active , now.Level , now.Stage , now.Star , now.Heart , now.Hungry , q->name );
		SendQuickMessage2( p , msg );
		sent++;
	}
	Captura_SendMap( p );		// and the lost animals that are here
}

static int TreatsLeft( sPETS *w )
{
	int left = PetConfig()->treats - ( w->day==PetDay() ? w->treats : 0 );
	return left<0 ? 0 : left;
}

// One at home recovers 2 of life a minute; one that fell gets up when its time has passed
static void PetRest( sPETS *w )
{
	int now = (int)time( NULL );
	for ( int i=1; i<=PET_KINDS; i++ ) {
		sPET *q = &w->pet[i];
		if ( !q->level || i==w->active ) continue;
		if ( q->since<=0 || q->since>now ) { q->since = now; w->dirty = 1; continue; }
		if ( !q->life ) {
			if ( now-q->since<PET_FALLEN_S ) continue;
			q->life = 50; q->since = now; w->dirty = 1;
		}
		int up = ( now-q->since )/30;
		if ( up<=0 || q->life>=100 ) continue;
		q->life = up>=100-q->life ? 100 : q->life+up;
		q->since = now;
		w->dirty = 1;
	}
}

// For the page, which reads UTF-8: an accented letter (one byte here) goes as %XX. So may it come (PetName).
static char *PageName( const char *s , char *out )
{
	int n = 0;
	for ( ; *s; s++ ) {
		if ( (unsigned char)*s<128 ) out[n++] = *s;
		else n += wsprintf( out+n , "%%%02X" , (unsigned char)*s );
	}
	out[n] = 0;
	return out;
}

// The Refugio dos Companheiros: Lyra in Ricarten, Theo in Pillai (tools/pets/npc_pets.py). To choose, evolve, strengthen
// and revive he talks to one of them and stays near. "refugio 0" in Pets.txt: anywhere
static int AtRefuge( rsPLAYINFO *p , sPETS *w )
{
	if ( !PetConfig()->refuge ) return 1;
	if ( !w->refuge || GetTickCount()-(DWORD)w->refuge>30*60*1000 ) return 0;
	return abs( p->Position.x-w->refugeX )<500*fONE && abs( p->Position.z-w->refugeZ )<500*fONE;
}

static void PetSend( rsPLAYINFO *p , sPETS *w )
{
	char msg[256], name[50]; sPET_CFG *c = PetConfig(); int i;
	PetRest( w );
	wsprintf( msg , "#PTDAILY|PET|S|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d" , w->active , p->smCharInfo.Level , Oferenda_GetLemb( p->szID ) , Loja_GetGems( p->szID ) , TreatsLeft( w ) , AtRefuge( p , w ) ,
		w->fetch , w->form , w->first , c->awaken , w->mask );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|PET|C|%d;%d;%d;%d;%d;%d|" , c->treatLemb , c->treatGems , c->bandage , c->reviveLemb , c->reviveGems , c->growGems );
	for ( i=1; i<=PET_STARTERS; i++ )
		if ( c->gems[i] || c->lemb[i] ) wsprintf( msg+lstrlen( msg ) , "%d:%d:%d," , i , c->gems[i] , c->lemb[i] );
	lstrcat( msg , "|" );
	for ( i=0; i<3; i++ ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , c->evoLemb[i] , c->evoGems[i] );
	lstrcat( msg , "|" );
	for ( i=0; i<PET_STARS; i++ ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , c->starLemb[i] , c->starGems[i] );
	SendQuickMessage2( p , msg );
	for ( i=1; i<=PET_KINDS; i++ ) {
		sPET *q = &w->pet[i];
		if ( !q->level ) continue;
		int wait = q->life ? 0 : ( PET_FALLEN_S-( (int)time( NULL )-q->since )+59 )/60;
		wsprintf( msg , "#PTDAILY|PET|P|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%s" , i , q->level , q->xp , q->level<PET_LEVELS ? sinPet_Need( q->level ) : 0 ,
			q->stage , q->star , q->life , q->food , q->minutes , wait<0 ? 0 : wait , PageName( q->name , name ) );
		SendQuickMessage2( p , msg );
	}
	msg[0] = 0;
	for ( i=PET_STARTERS+1; i<=PET_KINDS+1; i++ ) {
		if ( i<=PET_KINDS && w->pet[i].star<PET_STARS && PetSure( i ) ) {
			if ( !msg[0] ) lstrcpy( msg , "#PTDAILY|PET|H|" );
			wsprintf( msg+lstrlen( msg ) , "%d:%d:%d," , i , w->hunted[i] , PetSure( i ) );
		}
		if ( msg[0] && ( i>PET_KINDS || lstrlen( msg )>180 ) ) { SendQuickMessage2( p , msg ); msg[0] = 0; }
	}
	SendQuickMessage2( p , "#PTDAILY|PET|F" );
}

static void PetResult( rsPLAYINFO *p , int ok , const char *szText )
{
	char msg[200];
	char page[400];
	wsprintf( msg , "#PTDAILY|PET|R|%s|%s" , ok ? "OK" : "ERR" , PageName( szText , page ) );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> %s" , szText );
	SendQuickMessage2( p , msg );
}

// ---- a new one, how it grows and how it falls ----
static const char *NameOf( sPETS *w , int n )	{ return w->pet[n].name[0] ? w->pet[n].name : Kind[n].name; }

static int PetGive( rsPLAYINFO *p , sPETS *w , int n )
{
	char msg[64]; int before = w->active;
	sPET *q = &w->pet[n], was = *q;
	if ( was.lent ) q->lent = 0;		// the one he had on loan stays, as grown as it is
	else {
		ZeroMemory( q , sizeof(*q) );
		q->level = 1; q->life = q->food = 100;
	}
	if ( !w->active ) w->active = n;
	if ( w->active!=n ) q->since = (int)time( NULL );
	if ( !PetSave( PetSlot( p ) ) ) { *q = was; w->active = before; return FALSE; }
	if ( n>PET_STARTERS || p->smCharInfo.Level>=PET_FIRST_LEVEL ) {		// the beginner's dragon has its own scene (PetMeet)
		wsprintf( msg , "#PTDAILY|PET|N|%d" , n );
		SendQuickMessage2( p , msg );
	}
	Pets_SendMap( p );
	return TRUE;
}

static void PetGrow( rsPLAYINFO *p , sPETS *w , int points )
{
	sPET *q = &w->pet[w->active]; char msg[200]; int from = q->level, top = sinPet_Top( q->stage );
	if ( !w->active || points<=0 || q->level>=PET_LEVELS ) return;
	if ( q->level>=top && q->xp>=sinPet_Need( q->level ) ) return;		// waiting to evolve
	q->xp += points;
	w->dirty = 1;
	while ( q->level<top && q->xp>=sinPet_Need( q->level ) ) { q->xp -= sinPet_Need( q->level ); q->level++; }
	if ( q->level>=PET_LEVELS ) q->xp = 0;
	else if ( q->level>=top && q->xp>sinPet_Need( q->level ) ) q->xp = sinPet_Need( q->level );
	if ( q->level==from ) return;
	PetSave( PetSlot( p ) );
	wsprintf( msg , "#PTDAILY|PET|U|%d;%d" , w->active , q->level );
	SendQuickMessage2( p , msg );
	if ( q->level>=top ) wsprintf( msg , "> %s chegou ao nivel %d e ja pode evoluir! Veja em Pets, no Menu." , NameOf( w , w->active ) , q->level );
	else wsprintf( msg , "> %s subiu para o nivel %d!" , NameOf( w , w->active ) , q->level );
	SendQuickMessage2( p , msg );
	Pets_SendMap( p );
}

static void PetHurt( rsPLAYINFO *p , sPETS *w , int life )
{
	sPET *q = &w->pet[w->active]; char msg[160]; int n = w->active;
	if ( !n || life<=0 ) return;
	if ( p->smCharInfo.Level<PET_FIRST_LEVEL && q->life-life<20 ) life = q->life-20;		// a beginner is never left alone
	if ( life<=0 ) return;
	q->life -= life;
	w->dirty = 1;
	if ( q->life>0 ) {
		if ( q->life<=20 && q->life+life>20 ) {
			wsprintf( msg , "> %s esta machucado. Cuide dele em Pets, no Menu." , NameOf( w , n ) );
			SendQuickMessage2( p , msg );
		}
		return;
	}
	q->life = 0; q->since = (int)time( NULL );
	w->active = 0;
	PetSave( PetSlot( p ) );
	wsprintf( msg , "#PTDAILY|PET|D|%d" , n );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> %s caiu em batalha. Reanime em Pets, no Menu, ou espere 2 horas." , NameOf( w , n ) );
	SendQuickMessage2( p , msg );
	Pets_SendMap( p );
}

// One more kill beside him
static void PetWork( rsPLAYINFO *p , sPETS *w , int boss )
{
	sPET *q = &w->pet[w->active]; char msg[160]; DWORD now = GetTickCount();
	if ( !w->active ) return;
	w->dirty = 1;
	if ( now-w->dwMinute>=60000 ) {			// a minute with a kill in it
		int before = sinPet_HeartOf( q->minutes++ ), hearts = sinPet_HeartOf( q->minutes );
		w->dwMinute = now;
		if ( hearts>before ) {
			PetSave( PetSlot( p ) );
			wsprintf( msg , "#PTDAILY|PET|A|%d;%d" , w->active , hearts );
			SendQuickMessage2( p , msg );
			wsprintf( msg , "> A amizade com %s cresceu: +1%% de EXP." , NameOf( w , w->active ) );
			SendQuickMessage2( p , msg );
			Pets_SendMap( p );
		}
	}
	if ( ++w->foodKills>=PET_FOOD_KILLS ) {
		w->foodKills = 0;
		if ( q->food>0 && --q->food==PET_HUNGRY-1 ) {
			wsprintf( msg , "> %s esta com fome e ajuda so pela metade. De um petisco em Pets, no Menu." , NameOf( w , w->active ) );
			SendQuickMessage2( p , msg );
			Pets_SendMap( p );
		}
	}
	w->lifeKills += q->food ? 1 : 2;
	int hurt = boss ? 4 : 0;
	if ( w->lifeKills>=PET_LIFE_KILLS ) { w->lifeKills = 0; hurt++; }
	PetHurt( p , w , hurt );
}

// The species of a dead monster, by its model's file: "char\\monster\\hopy\\hopy.ini"
static int KindOf( smCHAR *lpChar )
{
	const char *m = lpChar->smCharInfo.szModelName;
	if ( _strnicmp( m , "char\\monster\\" , 13 ) ) return 0;
	for ( int i=1; i<=PET_KINDS; i++ ) {
		int len = lstrlen( Kind[i].model );
		if ( len && !_strnicmp( m+13 , Kind[i].model , len ) ) return i;
	}
	return 0;
}

// One more of the species fell: does its young come? By luck, or because he has hunted enough of them without it
// A present (Convite.cpp), for the character in the game now. He has one already: a star
int Pets_Gift( rsPLAYINFO *p , int n )
{
	char msg[160]; sPETS *w = PetGet( p );
	if ( !w || n<=PET_STARTERS || n>PET_KINDS ) return FALSE;
	sPET *q = &w->pet[n];
	if ( !PetOwn( w , n ) ) {
		if ( !PetGive( p , w , n ) ) return FALSE;
		wsprintf( msg , "> Um filhote de %s agora e seu! Veja em Pets, no Menu." , Kind[n].name );
	}
	else {
		if ( q->star>=PET_STARS ) return FALSE;
		q->star++;
		if ( !PetSave( PetSlot( p ) ) ) { q->star--; return FALSE; }
		wsprintf( msg , "> Outro %s! O seu ficou mais forte: agora com %d de 5 estrelas." , Kind[n].name , q->star );
		Pets_SendMap( p );
	}
	SendQuickMessage2( p , msg );
	return TRUE;
}

static void PetRoll( rsPLAYINFO *p , sPETS *w , int n )
{
	char msg[200]; sPET *q = &w->pet[n]; int one = PetOdds( n ), sure = PetSure( n );
	if ( n<1 || q->star>=PET_STARS || one<=0 ) return;
	int count = ++w->hunted[n];
	w->dirty = 1;
	if ( ( sure<=0 || count<sure ) && ( rand()*32768u + rand() )%(unsigned)one ) {
		if ( sure>=20 && ( count==sure/2 || count==sure*9/10 ) ) {
			wsprintf( msg , "> %s: %d de %d derrotados. Com %d, o filhote vem com certeza." , Kind[n].name , count , sure , sure );
			SendQuickMessage2( p , msg );
		}
		return;
	}
	w->hunted[n] = 0;
	if ( PetOwn( w , n ) ) {			// he has it already: the young one strengthens it
		q->star++;
		if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
		wsprintf( msg , "> Outro %s! A forca dele passou para %s: agora com %d de 5 estrelas." , Kind[n].name , NameOf( w , n ) , q->star );
		SendQuickMessage2( p , msg );
		Pets_SendMap( p );
		return;
	}
	if ( !PetGive( p , w , n ) ) { w->hunted[n] = count; return; }		// not written: the next one brings it
	wsprintf( msg , "> Um filhote de %s gostou de voce e agora e seu! Veja em Pets, no Menu." , Kind[n].name );
	SendQuickMessage2( p , msg );
	if ( sinPetBonus[n].Rarity>=PET_PRIME && !Aura_IsGm( p ) ) {
		wsprintf( msg , "%s conquistou um filhote de %s!" , p->smCharInfo.szName , Kind[n].name );
		rsSetNoticeMessage( msg );
	}
}

// The lost animals (Captura.cpp): may he win one of the species, and he has won it: 1 a new one, 2 a star for his, 0 not written
const char *Pets_KindName( int n )	{ return n>=1 && n<=PET_KINDS ? Kind[n].name : ""; }

int Pets_CanWin( rsPLAYINFO *p , int n )
{
	sPETS *w = PetGet( p );
	return w && n>PET_STARTERS && n<=PET_KINDS && w->pet[n].star<PET_STARS;
}

int Pets_Win( rsPLAYINFO *p , int n )
{
	char msg[200]; sPETS *w = PetGet( p );
	if ( !Pets_CanWin( p , n ) ) return 0;
	sPET *q = &w->pet[n];
	if ( PetOwn( w , n ) ) {
		q->star++;
		if ( !PetSave( PetSlot( p ) ) ) { q->star--; return 0; }
		wsprintf( msg , "> Outro %s! A forca dele passou para %s: agora com %d de 5 estrelas." , Kind[n].name , NameOf( w , n ) , q->star );
		SendQuickMessage2( p , msg );
		return 2;
	}
	if ( !PetGive( p , w , n ) ) return 0;
	wsprintf( msg , "> %s confia em voc\352 e agora \351 seu! Veja em Pets, no Menu." , Kind[n].name );
	SendQuickMessage2( p , msg );
	if ( sinPetBonus[n].Rarity>=PET_PRIME && !Aura_IsGm( p ) ) {
		wsprintf( msg , "%s ganhou a confian\347a de um animal perdido: %s!" , p->smCharInfo.szName , Kind[n].name );
		rsSetNoticeMessage( msg );
	}
	return 1;
}

void Pets_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	if ( !p || !lpChar || !lpChar->lpExt1 || lpChar->lpMasterPlayInfo ) return;
	if ( !lpChar->smMonsterInfo.FallItemCount ) return;		// called by a GM, or a Desafio past the day's prizes
	sPETS *w = PetGet( p ); sPET_CFG *c = PetConfig();
	if ( !w ) return;
	int hunt = Cacadas_WasBoss( lpChar ), dungeon = Masmorras_IsBoss( lpChar ), map = Chefes_IsBoss( lpChar );
	if ( lpChar->smCharInfo.Level+c->below>=p->smCharInfo.Level ) {
		PetGrow( p , w , hunt || dungeon || map ? c->boss : c->kill );
		PetWork( p , w , hunt || dungeon || map );
	}
	int n = KindOf( lpChar );
	if ( n && ( sinPetBonus[n].Rarity<PET_BOSS || ( ( hunt || dungeon || map ) && lpChar->smCharInfo.Level>=PET_BOSS_LEVEL ) ) ) PetRoll( p , w , n );
	if ( hunt ) PetRoll( p , w , PET_LORDHOPY );
	else if ( dungeon ) PetRoll( p , w , PET_LOBO );
	else if ( map ) PetRoll( p , w , PET_FADA );
}

// ---- commands ----
static void PetUse( rsPLAYINFO *p , sPETS *w , int n )
{
	if ( n<0 || n>PET_KINDS || ( n && !w->pet[n].level ) ) { PetResult( p , FALSE , "Voce ainda nao tem esse companheiro." ); return; }
	if ( n==w->active ) return;
	PetRest( w );
	if ( n && !w->pet[n].life ) { PetResult( p , FALSE , "Ele ainda esta caido. Reanime primeiro." ); return; }
	if ( w->active ) w->pet[w->active].since = (int)time( NULL );
	w->active = n;
	w->pet[n].since = 0;
	PetSave( PetSlot( p ) );
	Pets_SendMap( p );		// at once on his own screen; the others see it at their next question
}

static int PetKeeper( rsPLAYINFO *p , sPETS *w )
{
	if ( AtRefuge( p , w ) ) return TRUE;
	PetResult( p , FALSE , "Isso se faz no Refugio: fale com Lyra em Ricarten ou com Theo em Pillai." );
	return FALSE;
}

// The first dragon: the one he chooses, here and now. At level 10, once, another may take its place, as grown as it was
static void PetChoose( rsPLAYINFO *p , sPETS *w , int n )
{
	char msg[160]; int from = w->first;
	if ( n<1 || n>PET_STARTERS ) return;
	if ( !HasDragon( w ) ) {
		if ( !PetGive( p , w , n ) ) { PetResult( p , FALSE , "Nao consegui salvar. Tente de novo." ); return; }
		w->first = n; w->form = p->smCharInfo.Level<PET_FIRST_LEVEL ? PET_FORM_MET : PET_FORM_KEPT;
		if ( w->active!=n ) PetUse( p , w , n );
		if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
		wsprintf( msg , "%s agora caminha com voce!" , Kind[n].name );
		PetResult( p , TRUE , msg );
		return;
	}
	if ( w->form!=PET_FORM_MET || from<1 ) { PetResult( p , FALSE , "Voce ja escolheu o seu dragaozinho." ); return; }
	if ( p->smCharInfo.Level<PET_FIRST_LEVEL ) { PetResult( p , FALSE , "No nivel 10 voce decide se ele fica assim." ); return; }
	if ( n!=from && PetOwn( w , n ) ) { PetResult( p , FALSE , "Esse dragao ja e seu." ); return; }
	if ( n!=from ) {
		w->pet[n] = w->pet[from];
		ZeroMemory( &w->pet[from] , sizeof(w->pet[from]) );
		w->lending = 0;			// PetLend looks again
		if ( w->active==from ) w->active = n;
	}
	w->first = n; w->form = PET_FORM_KEPT;
	if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
	wsprintf( msg , "%s fica com voce, para sempre!" , NameOf( w , n ) );
	PetResult( p , TRUE , msg );
	Pets_SendMap( p );
}

// The game says that he has no dragon. A beginner's comes to him at once; to who is past that it comes back, and he chooses
static void PetMeet( rsPLAYINFO *p , sPETS *w , int n )
{
	char msg[64]; int was = w->active;
	if ( HasDragon( w ) ) return;
	if ( n<1 || n>PET_STARTERS ) { n = 0; for ( const char *q=p->smCharInfo.szName; *q; q++ ) n += (unsigned char)*q; n = 1 + n%PET_STARTERS; }
	if ( p->smCharInfo.Level<PET_FIRST_LEVEL ) {
		if ( !PetGive( p , w , n ) ) return;
		w->first = n; w->form = PET_FORM_MET;
		if ( was ) PetUse( p , w , n );
		if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
	}
	else if ( w->told ) return;
	w->told = p->smCharInfo.Level>=PET_FIRST_LEVEL;
	wsprintf( msg , "#PTDAILY|PET|%c|%d" , w->told ? 'V' : 'M' , n );
	SendQuickMessage2( p , msg );
}

// Takes the price, in Lembrancas or in gems, or says why not
static int PetPay( rsPLAYINFO *p , int inGems , int lemb , int gems , const char *szWhat )
{
	int price = inGems ? gems : lemb;
	if ( price<=0 ) { PetResult( p , FALSE , "Isso nao esta a venda." ); return FALSE; }
	if ( BetaAberto_On() ) return TRUE;
	if ( inGems && Loja_GetGems( p->szID )<price ) { PetResult( p , FALSE , "Gemas insuficientes." ); return FALSE; }
	if ( !inGems && Oferenda_GetLemb( p->szID )<price ) { PetResult( p , FALSE , "Faltam Lembrancas. Voce ganha cacando." ); return FALSE; }
	if ( inGems ? !Loja_SpendGems( p , price , szWhat ) : !Oferenda_SpendLemb( p->szID , price ) ) { PetResult( p , FALSE , "Nao consegui cobrar. Nada mudou." ); return FALSE; }
	return TRUE;
}

// What was paid for: if it cannot be written now, Pets_Tick goes on trying
static void PetPaid( rsPLAYINFO *p , sPETS *w )
{
	if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
	Pets_SendMap( p );
}

static void PetBuy( rsPLAYINFO *p , sPETS *w , int n , int inGems )
{
	char msg[160];
	if ( n<1 || n>PET_STARTERS ) { PetResult( p , FALSE , "Esse companheiro nao esta a venda." ); return; }
	if ( PetOwn( w , n ) ) { PetResult( p , FALSE , "Voce ja tem esse companheiro." ); return; }
	if ( !HasDragon( w ) ) { PetChoose( p , w , n ); return; }		// the first is free
	if ( !PetKeeper( p , w ) ) return;
	wsprintf( msg , "pet-%d" , n );
	if ( !PetPay( p , inGems , PetConfig()->lemb[n] , PetConfig()->gems[n] , msg ) ) return;
	if ( !PetGive( p , w , n ) ) {			// not written: he has it all the same
		w->pet[n].level = w->pet[n].lent ? w->pet[n].level : 1; w->pet[n].lent = 0; w->dirty = 1;
	}
	wsprintf( msg , "%s: agora e seu companheiro, para sempre!" , Kind[n].name );
	PetResult( p , TRUE , msg );
}

// Paid with gems it always grows, and he may give at once all that the next level takes; with Lembrancas, so many a day
static void PetTreat( rsPLAYINFO *p , sPETS *w , int many , int inGems )
{
	char msg[160]; sPET_CFG *c = PetConfig(); int points = 0, percent = inGems ? c->growGems : c->growLemb;
	sPET *q = &w->pet[w->active];
	if ( !w->active ) { PetResult( p , FALSE , "Chame um companheiro primeiro." ); return; }
	int grows = percent>0 && ( inGems || TreatsLeft( w )>0 ) && q->level<PET_LEVELS && !( q->level>=sinPet_Top( q->stage ) && q->xp>=sinPet_Need( q->level ) );
	if ( !grows && q->food>=95 ) { PetResult( p , FALSE , "Ele esta satisfeito agora." ); return; }
	int most = inGems && grows ? sinPet_Treats( q->level , q->xp , percent ) : 1;
	many = Between( many , 1 , most<1 ? 1 : most );
	if ( !PetPay( p , inGems , c->treatLemb , c->treatGems*many , "pet-petisco" ) ) return;
	q->food = Between( q->food+40*many , 0 , 100 );
	if ( grows ) {
		if ( !inGems ) {
			if ( w->day!=PetDay() ) { w->day = PetDay(); w->treats = 0; }
			w->treats++;
		}
		points = sinPet_Treat( q->level , percent )*many;
		wsprintf( msg , "%s adorou o petisco! +%d pontos." , NameOf( w , w->active ) , points );
	}
	else wsprintf( msg , "%s comeu bem e esta pronto para outra." , NameOf( w , w->active ) );
	PetGrow( p , w , points );
	PetPaid( p , w );
	PetResult( p , TRUE , msg );
}

// The pet a command names: his, and not lying down. 0 when it is not
static int PetNamed( rsPLAYINFO *p , sPETS *w , int n )
{
	if ( n<1 || n>PET_KINDS || !w->pet[n].level ) { PetResult( p , FALSE , "Voce ainda nao tem esse companheiro." ); return 0; }
	PetRest( w );
	if ( !w->pet[n].life ) { PetResult( p , FALSE , "Ele ainda esta caido. Reanime primeiro." ); return 0; }
	return n;
}

static void PetEvolve( rsPLAYINFO *p , sPETS *w , int n , int inGems )
{
	char msg[200]; sPET *q = &w->pet[n]; sPET_CFG *c = PetConfig();
	if ( !PetNamed( p , w , n ) ) return;
	if ( q->stage>=3 ) { PetResult( p , FALSE , "Ele ja chegou a ultima forma." ); return; }
	if ( q->level<( q->stage+1 )*10 ) { wsprintf( msg , "Ele evolui no nivel %d." , ( q->stage+1 )*10 ); PetResult( p , FALSE , msg ); return; }
	if ( n<=PET_STARTERS && q->stage==2 && p->smCharInfo.Level<c->awaken && !Aura_IsGm( p ) ) {		// the last form of a dragon belongs to the story
		wsprintf( msg , "O dragao so desperta quando voce chegar ao nivel %d. Ele espera por voce." , c->awaken );
		PetResult( p , FALSE , msg );
		return;
	}
	if ( !PetKeeper( p , w ) || !PetPay( p , inGems , c->evoLemb[q->stage] , c->evoGems[q->stage] , "pet-evolucao" ) ) return;
	q->stage++;
	q->life = q->food = 100;
	if ( q->level<PET_LEVELS && q->xp>=sinPet_Need( q->level ) ) { q->xp = 0; q->level++; }		// it was waiting with the level full
	PetPaid( p , w );
	wsprintf( msg , "#PTDAILY|PET|E|%d;%d" , n , q->stage );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "%s evoluiu e agora e %s!" , NameOf( w , n ) , Stage[q->stage] );
	PetResult( p , TRUE , msg );
	if ( q->stage>=3 && !Aura_IsGm( p ) ) {
		wsprintf( msg , "%s despertou o seu companheiro %s!" , p->smCharInfo.szName , Kind[n].name );
		rsSetNoticeMessage( msg );
	}
}

static void PetStrengthen( rsPLAYINFO *p , sPETS *w , int n , int inGems )
{
	char msg[160]; sPET *q = &w->pet[n]; sPET_CFG *c = PetConfig();
	if ( !PetNamed( p , w , n ) ) return;
	if ( q->star>=PET_STARS ) { PetResult( p , FALSE , "Ele ja tem as 5 estrelas." ); return; }
	if ( !PetKeeper( p , w ) || !PetPay( p , inGems , c->starLemb[q->star] , c->starGems[q->star] , "pet-forca" ) ) return;
	q->star++;
	PetPaid( p , w );
	wsprintf( msg , "%s esta mais forte: %d de 5 estrelas!" , NameOf( w , n ) , q->star );
	PetResult( p , TRUE , msg );
}

static void PetCure( rsPLAYINFO *p , sPETS *w , int n )
{
	char msg[160]; sPET *q = &w->pet[n];
	if ( !PetNamed( p , w , n ) ) return;
	if ( q->life>=100 ) { PetResult( p , FALSE , "Ele esta com a vida cheia." ); return; }
	if ( !PetPay( p , FALSE , PetConfig()->bandage , 0 , "" ) ) return;
	q->life = Between( q->life+50 , 0 , 100 );
	PetPaid( p , w );
	wsprintf( msg , "%s esta melhor!" , NameOf( w , n ) );
	PetResult( p , TRUE , msg );
}

static void PetRevive( rsPLAYINFO *p , sPETS *w , int n , int inGems )
{
	char msg[160]; sPET *q = &w->pet[n]; sPET_CFG *c = PetConfig();
	if ( n<1 || n>PET_KINDS || !q->level ) return;
	PetRest( w );
	if ( q->life ) { PetResult( p , FALSE , "Ele ja esta de pe." ); return; }
	if ( !PetKeeper( p , w ) || !PetPay( p , inGems , c->reviveLemb , c->reviveGems , "pet-reanimar" ) ) return;
	q->life = 100; q->since = (int)time( NULL );
	if ( q->food<50 ) q->food = 50;
	if ( !w->active ) { w->active = n; q->since = 0; }
	PetPaid( p , w );
	wsprintf( msg , "%s voltou para o seu lado!" , NameOf( w , n ) );
	PetResult( p , TRUE , msg );
}

// The player has fallen: it stood by him
static void PetOwnerFell( rsPLAYINFO *p , sPETS *w )
{
	DWORD now = GetTickCount();
	if ( !w->active || ( w->dwFell && now-w->dwFell<20000 ) ) return;
	w->dwFell = now;
	PetHurt( p , w , 25 );
}

static void PetName( rsPLAYINFO *p , sPETS *w , const char *s )
{
	char name[16], msg[100]; int n = 0;
	if ( !w->active ) { PetResult( p , FALSE , "Chame um companheiro primeiro." ); return; }
	while ( *s==' ' ) s++;
	for ( ; *s && n<14; s++ ) {
		unsigned char c = (unsigned char)*s; unsigned h;
		if ( c=='%' && isxdigit( (unsigned char)s[1] ) && isxdigit( (unsigned char)s[2] ) ) { sscanf( s+1 , "%2x" , &h ); c = (unsigned char)h; s += 2; }
		if ( ( c<128 && isalnum( c ) ) || c==' ' || c>=0xC0 ) name[n++] = (char)c;		// letters (accents too) and numbers
	}
	while ( n && name[n-1]==' ' ) n--;
	name[n] = 0;
	lstrcpy( w->pet[w->active].name , name );
	PetSave( PetSlot( p ) );
	wsprintf( msg , "Seu companheiro agora se chama %s." , n ? name : Kind[w->active].name );
	PetResult( p , TRUE , msg );
	Pets_SendMap( p );
}

static void PetGm( rsPLAYINFO *p , sPETS *w , int n )
{
	if ( !w->active || n<1 || n>PET_LEVELS ) return;
	sPET *q = &w->pet[w->active];
	q->level = n; q->xp = 0; q->stage = ( n-1 )/10;		// at 10, 20 and 30: ready to evolve
	PetSave( PetSlot( p ) );
	Pets_SendMap( p );
}

// "/pet_forca_gemas 3" with word "/pet_forca": its number, and whether it is to be paid in gems
static int Word( const char *s , const char *word , int *lpN , int *lpGems )
{
	int len = lstrlen( word );
	if ( strncmp( s , word , len ) ) return FALSE;
	s += len;
	*lpGems = !strncmp( s , "_gemas" , 6 );
	if ( *lpGems ) s += 6;
	if ( *s && *s!=' ' ) return FALSE;
	*lpN = *s ? atoi( s+1 ) : 0;
	return TRUE;
}

// A keeper of the Refugio, or one of the animals there, was clicked (Svr_Damge.cpp)
void Pets_OnRefuge( rsPLAYINFO *p )
{
	sPETS *w = PetGet( p );
	if ( !w ) return;
	w->refuge = (int)( GetTickCount()|1 ); w->refugeX = p->Position.x; w->refugeZ = p->Position.z;
	Captura_OnRefuge( p );
	PetSend( p , w );
	SendQuickMessage2( p , "#PTDAILY|PET|G|" );
}

int Pets_ChatCommand( rsPLAYINFO *p , char *s )
{
	sPETS *w; int n, gems, life, food, minutes;
	if ( !p || !p->szID[0] || strncmp( s , "/pet" , 4 ) || !( w = PetGet( p ) ) ) return FALSE;
	if ( !lstrcmpi( s , "/pets_mapa" ) ) { Pets_SendMap( p ); return TRUE; }
	if ( Word( s , "/pet_usar" , &n , &gems ) ) PetUse( p , w , n );
	else if ( Word( s , "/pet_escolher" , &n , &gems ) ) PetChoose( p , w , n );
	else if ( Word( s , "/pet_conhecer" , &n , &gems ) ) { PetMeet( p , w , n ); return TRUE; }
	else if ( Word( s , "/pet_buscar" , &n , &gems ) ) {
		w->fetch = Between( n , PET_FETCH_NONE , PET_FETCH_ALL ); w->mask = PetMask( w->fetch );
		if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
		Pets_SendMap( p );
	}
	else if ( Word( s , "/pet_pega" , &n , &gems ) ) {
		w->mask = Between( n , 0 , 255 );
		w->fetch = !w->mask ? PET_FETCH_NONE : w->mask & LOOT_GOOD ? PET_FETCH_RARE : PET_FETCH_ALL;		// for a game from before the mask
		if ( !PetSave( PetSlot( p ) ) ) w->dirty = 1;
		Pets_SendMap( p );
	}
	else if ( Word( s , "/pet_comprar" , &n , &gems ) ) PetBuy( p , w , n , gems );
	else if ( Word( s , "/pet_petisco" , &n , &gems ) ) PetTreat( p , w , n , gems );
	else if ( Word( s , "/pet_evoluir" , &n , &gems ) ) PetEvolve( p , w , n , gems );
	else if ( Word( s , "/pet_forca" , &n , &gems ) ) PetStrengthen( p , w , n , gems );
	else if ( Word( s , "/pet_curar" , &n , &gems ) ) PetCure( p , w , n );
	else if ( Word( s , "/pet_reviver" , &n , &gems ) ) PetRevive( p , w , n , gems );
	else if ( Word( s , "/pet_caiu" , &n , &gems ) ) { PetOwnerFell( p , w ); return TRUE; }
	else if ( !strncmp( s , "/pet_nome" , 9 ) && ( !s[9] || s[9]==' ' ) ) PetName( p , w , s+9 );
	else if ( Word( s , "/pet_dar" , &n , &gems ) && Aura_IsGm( p ) ) { if ( n>=1 && n<=PET_KINDS && !PetOwn( w , n ) ) PetGive( p , w , n ); }
	else if ( Word( s , "/pet_nivel" , &n , &gems ) && Aura_IsGm( p ) ) PetGm( p , w , n );
	else if ( Aura_IsGm( p ) && w->active && sscanf( s , "/pet_testar %d %d %d" , &life , &food , &minutes )==3 ) {
		sPET *q = &w->pet[w->active];
		q->life = Between( life , 1 , 100 ); q->food = Between( food , 0 , 100 ); q->minutes = minutes<0 ? 0 : minutes;
		PetPaid( p , w );
	}
	else if ( lstrcmpi( s , "/pets_dados" ) ) return FALSE;
	PetSend( p , w );
	return TRUE;
}

// A secret near that he has not found: the one beside him smells it. Only the side it is on; the rest is his to find
static void PetSniff( rsPLAYINFO *p , sPETS *w , DWORD now )
{
	char msg[40]; int degrees, id;
	if ( !w->active || ( w->dwNear && now-w->dwNear<5000 ) ) return;
	w->dwNear = now|1;
	id = Segredos_Near( p , &degrees );
	if ( !id ) { w->saidNear = 0; return; }		// he went away: it may smell the same one again when he comes back
	if ( id==w->saidNear ) return;
	w->saidNear = id;
	wsprintf( msg , "#PTPET|!|%d" , degrees );
	SendQuickMessage2( p , msg );
}

// What was won by hunting is written once a minute, and when the player leaves
void Pets_Tick()
{
	static DWORD last = 0; DWORD now = GetTickCount();
	if ( now-last<3000 ) return;
	last = now;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		if ( !PetsFor[i][0] ) continue;
		int here = rsPlayInfo[i].lpsmSock && !lstrcmpi( rsPlayInfo[i].smCharInfo.szName , PetsFor[i] );
		if ( here ) PetSniff( &rsPlayInfo[i] , &Pets[i] , now );
		if ( !Pets[i].dirty ) continue;
		if ( !here || now-Pets[i].dwSaved>60000 ) PetSave( i );
	}
}
