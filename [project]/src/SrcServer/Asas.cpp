// Asas.cpp - wings on the characters' backs, seen by everyone on the map, and the strengthening of wings and auras.
// See asas.md. The wings give a light bonus (sinbaram\sinAsaBonus.h, added by the game), never damage; they are not an item.
//
//   1 Folha       level 40            4 Estrela     the star of the class (Aura.cpp, renewed at midnight)
//   2 Andorinha   level 80            5 Castelo     the clan that holds the Bless Castle
//   3 Cristal     level 120           6 Brasa       a clan placed 1st to 3rd in the SOD
//   7 Masmorra    placed in the week's Masmorras      8 Gloria   Torneio champion      9 Mestre   *GM_ACCOUNT
//   10 Corvo, 11 Fada, 12 Dragao, 13 Mare, 14 Fenix: hunted (Asas_OnKill) and, some, bought with gems (Asas.txt)
// The ones by level, hunted or bought are for good; the others last as long as the feat (as the auras do) and come back
// by themselves if it is won again. A GM account may use every one.
//
// The player picks one in the page's Guarda-roupa. DataServer\Asas\<hash>\<character>.txt keeps the wings chosen, the ones
// owned (bits) and how far each has been strengthened (first the aura, then wings 1, 2...). A choice is checked against what
// the character may use every time it is shown. Nothing goes in the character's save. Older files have only the first number.
//   /asas_dados         answers  #PTDAILY|S|chosen|mask|level1|level2|level3     (bit n of mask: wings n may be used)
//                                #PTDAILY|SN|lembrancas|gems|aura now|0 to 5 for the aura and each wings, as digits|character's level
//                                #PTDAILY|SP|costs of strengthening 1,2,..|prices n:gems,..|the same in gems|the aura's costs|the aura's in gems
//                                #PTDAILY|SA|auras earned (bits)|the one shown, 0 none|n:minutes left,..   (-1: no date)|EXP percent he gets with them
//   /asa_usar N         picks (0: none) and answers the same
//   /asa_fortalecer N   strengthens wings N (0: the aura) by one, paid in Lembrancas (Oferenda.cpp). It never fails.
//   /asa_fortalecer_gemas N    the same, paid in gems
//   /asa_aura N         which of his auras the others see: n, 0 none, -1 the first. The bonus is the same with any
//   /asa_comprar N      buys wings N with gems, for this character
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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int Aura_IsGm( rsPLAYINFO *p );			// Aura.cpp
int Aura_Mask( rsPLAYINFO *p );
int Aura_Of( rsPLAYINFO *p );
int Aura_Shown( rsPLAYINFO *p );
int Aura_MinutesLeft( rsPLAYINFO *p , int n );
int Aura_ExpExtra( rsPLAYINFO *p , int existing );
int Casamento_ExpPercent( rsPLAYINFO *p );		// Casamento.cpp
int Torneio_ExpPercent( rsPLAYINFO *p );					// Torneio.cpp
int Masmorras_ExpPercent( rsPLAYINFO *p );				// Masmorras.cpp
void Aura_SendMap( rsPLAYINFO *p );
int Oferenda_GetLemb( const char *szID );				// Oferenda.cpp
int Oferenda_SpendLemb( const char *szID , int price );
int Loja_GetGems( const char *szID );					// Loja.cpp
int Loja_SpendGems( rsPLAYINFO *p , int price , const char *szWhat );
int Chefes_IsBoss( smCHAR *c );							// Chefes.cpp
int Cacadas_WasBoss( smCHAR *lpChar );					// Cacadas.cpp
int Masmorras_IsBoss( smCHAR *lpChar );					// Masmorras.cpp
int Mare_Percent( smCHAR *lpChar , int kind );			// Mare.cpp
int rsSetNoticeMessage( char *szMessage );

static const int AsaLevel[3] = { 40, 80, 120 };
static const char *AsaName[ASA_KINDS+1] = { "", "Asas de Folha", "Asas de Andorinha", "Asas de Cristal", "Asas da Estrela",
	"Asas do Castelo", "Asas de Brasa", "Asas da Masmorra", "Asas da Gloria", "Asas do Mestre",
	"Asas do Corvo", "Asas de Fada", "Asas de Dragao", "Asas da Mare", "Asas de Fenix" };

struct sASA { int chosen, owned, show; BYTE level[ASA_KINDS+1]; };		// level[0]: the aura; show: see Asa_AuraShow
static sASA Asa[CONNECTMAX];			// read from the file once per character
static char AsaFor[CONNECTMAX][32];

// ---- Asas.txt (server folder, read again every 5 minutes) ----
enum { AD_CORVO , AD_FADA , AD_DRAGAO , AD_MARE , AD_FENIX , AD_KINDS };
static const char *AdName[AD_KINDS] = { "corvo", "fada", "dragao", "mare", "fenix" };
struct sASA_CFG { int cost[2][ASA_LEVELS] , gems[2][ASA_LEVELS] ,		// [1]: the aura, which comes and goes, for less
	 price[ASA_KINDS+1] , one[AD_KINDS]; };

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
	c.price[11] = 4900; c.price[12] = 6900; c.price[14] = 8900;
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
		else if ( !lstrcmpi( k , "cai" ) && sscanf( line , "%*s %31s %d" , w , &a )==2 ) {
			for ( int i=0; i<AD_KINDS; i++ ) if ( !lstrcmpi( w , AdName[i] ) ) c.one[i] = a<0 ? 0 : a;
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

// What the character has (NULL: not a player in the game)
static sASA *AsaGet( rsPLAYINFO *p )
{
	int slot = AsaSlot( p );
	if ( slot<0 ) return NULL;
	sASA *w = &Asa[slot];
	if ( lstrcmpi( AsaFor[slot] , p->smCharInfo.szName ) ) {
		char szFile[128]; FILE *fp; int n;
		ZeroMemory( w , sizeof(*w) );
		AsaFile( p , szFile );
		fp = fopen( szFile , "r" );
		if ( fp ) {
			if ( fscanf( fp , "%d" , &n )==1 && n>=1 && n<=ASA_KINDS ) w->chosen = n;
			if ( fscanf( fp , "%d" , &n )==1 ) {
				w->owned = n;
				int i;
				for ( i=0; i<=ASA_KINDS && fscanf( fp , "%d" , &n )==1; i++ ) w->level[i] = (BYTE)( n<0 ? 0 : n>ASA_LEVELS ? ASA_LEVELS : n );
				if ( i>ASA_KINDS && fscanf( fp , "%d" , &n )==1 && n>=-1 && n<=7 ) w->show = n;
			}
			fclose( fp );
		}
		lstrcpyn( AsaFor[slot] , p->smCharInfo.szName , sizeof(AsaFor[slot]) );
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
	for ( int i=0; i<=ASA_KINDS; i++ ) fprintf( fp , "%d " , w->level[i] );
	fprintf( fp , "\n%d\n" , w->show );
	int ok = !ferror( fp );
	if ( fclose( fp ) ) ok = FALSE;
	if ( !ok ) { DeleteFile( szTemp ); return FALSE; }
	DeleteFile( szFile );
	return MoveFile( szTemp , szFile )!=0;
}

// bit n: the character may use wings n now
static int AsaMask( rsPLAYINFO *p )
{
	int mask = 0, a = Aura_Mask( p );
	sASA *w = AsaGet( p );
	if ( Aura_IsGm( p ) ) return ( 1<<(ASA_KINDS+1) )-2;
	for ( int i=0; i<3; i++ ) if ( p->smCharInfo.Level>=AsaLevel[i] ) mask |= 1<<(i+1);
	if ( a & (1<<2) ) mask |= 1<<4;
	if ( a & (1<<3) ) mask |= 1<<5;
	if ( a & ((1<<4)|(1<<5)) ) mask |= 1<<6;
	if ( a & (1<<6) ) mask |= 1<<7;
	if ( a & (1<<1) ) mask |= 1<<8;
	if ( w ) mask |= w->owned & ( ( ( 1<<(ASA_KINDS+1) )-1 ) & ~1023 );		// 10 and up: hunted or bought
	return mask;
}

// The wings to draw on p (0 none), and how far they and the aura have been strengthened
int Asa_Of( rsPLAYINFO *p , int *lpWingLevel , int *lpAuraLevel )
{
	sASA *w = p && p->smCharInfo.szName[0] ? AsaGet( p ) : NULL;
	int n = w ? w->chosen : 0;
	if ( n && !( AsaMask( p ) & (1<<n) ) ) n = 0;
	if ( lpWingLevel ) *lpWingLevel = n ? w->level[n] : 0;
	if ( lpAuraLevel ) *lpAuraLevel = w ? w->level[0] : 0;
	return n;
}

// All the wings he may use, and the most any of them has been strengthened (Forca.cpp)
int Asa_Owned( rsPLAYINFO *p , int *glow )
{
	sASA *w = AsaGet( p );
	int mask = w ? AsaMask( p ) : 0;
	*glow = 0;
	for ( int i=1; i<=ASA_KINDS; i++ ) if ( ( mask & (1<<i) ) && w->level[i]>*glow ) *glow = w->level[i];
	return mask;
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
	sASA *w = AsaGet( p ); sASA_CFG *c = AsaConfig();
	if ( !w ) return;
	for ( i=0; i<=ASA_KINDS; i++ ) digits[i] = (char)( '0'+w->level[i] );
	digits[i] = 0;
	wsprintf( msg , "#PTDAILY|SN|%d|%d|%d|%s|%d" , Oferenda_GetLemb( p->szID ) , Loja_GetGems( p->szID ) , Aura_Of( p ) , digits , p->smCharInfo.Level );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|SP|" );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , c->cost[0][i] );
	lstrcat( msg , "|" );
	for ( i=10; i<=ASA_KINDS; i++ ) if ( c->price[i] ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , i , c->price[i] );
	lstrcat( msg , "|" );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "%d" , c->gems[0][i] );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "|%d" , c->cost[1][i] );
	for ( i=0; i<ASA_LEVELS; i++ ) wsprintf( msg+lstrlen( msg ) , i ? ",%d" : "|%d" , c->gems[1][i] );
	SendQuickMessage2( p , msg );
	int auras = Aura_Mask( p );
	wsprintf( msg , "#PTDAILY|SA|%d|%d|" , auras , Aura_Shown( p ) );
	for ( i=1; i<=7; i++ ) if ( auras & (1<<i) ) wsprintf( msg+lstrlen( msg ) , "%d:%d," , i , Aura_MinutesLeft( p , i ) );
	int paid = Torneio_ExpPercent( p ) + Masmorras_ExpPercent( p ) + Casamento_ExpPercent( p );
	wsprintf( msg+lstrlen( msg ) , "|%d" , paid + Aura_ExpExtra( p , paid ) );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|S|%d|%d|%d|%d|%d" , w->chosen , AsaMask( p ) , AsaLevel[0] , AsaLevel[1] , AsaLevel[2] );
	SendQuickMessage2( p , msg );
}

static void AsaResult( rsPLAYINFO *p , int ok , const char *szText )
{
	char msg[200];
	wsprintf( msg , "#PTDAILY|SR|%s|%s" , ok ? "OK" : "ERR" , szText );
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
	if ( n==w->chosen ) return;
	w->chosen = n;
	AsaSave( p , w );
	if ( n ) Cartas_On( p , "asa" , n );
	Aura_SendMap( p );		// at once on his own screen; the others see it at their next question
}

static void AsaShowAura( rsPLAYINFO *p , sASA *w , int n )
{
	if ( n<-1 || n>7 || ( n>0 && !( Aura_Mask( p ) & (1<<n) ) ) ) return;
	w->show = n==0 ? -1 : n<0 ? 0 : n;
	AsaSave( p , w );
	Aura_SendMap( p );
}

static void AsaStrengthen( rsPLAYINFO *p , sASA *w , int n , int inGems )
{
	char msg[160]; int lv, cost;
	const char *what = n ? AsaName[n<0 || n>ASA_KINDS ? 0 : n] : "aura";
	if ( n<0 || n>ASA_KINDS ) return;
	if ( n ? !( AsaMask( p ) & (1<<n) ) : !Aura_Of( p ) ) { AsaResult( p , FALSE , n ? "Voce ainda nao tem essas asas." : "Voce precisa estar com uma aura para fortalecer." ); return; }
	lv = w->level[n];
	if ( lv>=ASA_LEVELS ) { AsaResult( p , FALSE , "Ja esta no nivel maximo." ); return; }
	cost = inGems ? AsaConfig()->gems[!n][lv] : AsaConfig()->cost[!n][lv];
	if ( inGems && !cost ) { AsaResult( p , FALSE , "Esse brilho nao esta a venda por gemas." ); return; }
	if ( Aura_IsGm( p ) ) cost = 0;		// a GM tests for free
	if ( inGems && Loja_GetGems( p->szID )<cost ) { AsaResult( p , FALSE , "Gemas insuficientes." ); return; }
	if ( !inGems && Oferenda_GetLemb( p->szID )<cost ) { AsaResult( p , FALSE , "Faltam Lembrancas. Voce ganha cacando." ); return; }
	w->level[n]++;
	if ( !AsaSave( p , w ) ) { w->level[n]--; AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	if ( cost && inGems ) {
		wsprintf( msg , "brilho-%d-%d" , n , lv+1 );
		if ( !Loja_SpendGems( p , cost , msg ) ) { w->level[n]--; AsaSave( p , w ); AsaResult( p , FALSE , "Nao consegui cobrar as gemas. Nada mudou." ); return; }
	}
	else if ( cost ) Oferenda_SpendLemb( p->szID , cost );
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
	if ( w->owned & (1<<n) ) { AsaResult( p , FALSE , "Voce ja tem essas asas." ); return; }
	if ( Loja_GetGems( p->szID )<price ) { AsaResult( p , FALSE , "Gemas insuficientes." ); return; }
	w->owned |= 1<<n;
	if ( !AsaSave( p , w ) ) { w->owned &= ~(1<<n); AsaResult( p , FALSE , "Nao consegui salvar. Nada foi cobrado." ); return; }
	wsprintf( msg , "asas-%d" , n );
	Loja_SpendGems( p , price , msg );
	wsprintf( msg , "%s: agora sao suas, para sempre!" , AsaName[n] );
	AsaResult( p , TRUE , msg );
	AsaUse( p , w , n );
}

// A kill may win him the wings hunted there. One he already has is not rolled for.
void Asas_OnKill( rsPLAYINFO *p , smCHAR *lpChar )
{
	int kind, n, one; char msg[200];
	if ( !p || !p->smCharInfo.szName[0] || !lpChar || !lpChar->lpExt1 || lpChar->lpMasterPlayInfo ) return;
	sFIELD *f = ((STG_AREA *)lpChar->lpExt1)->lpField;
	if ( !f || !lpChar->smMonsterInfo.FallItemCount ) return;		// called by a GM, or a Desafio past the day's prizes
	smCHAR_INFO *m = &lpChar->smCharInfo;
	int boss = Chefes_IsBoss( lpChar ) || Masmorras_IsBoss( lpChar ) || ( m->wPlayClass[0]==MONSTER_CLASS_BOSS && !strstr( f->szName , "\\o_" ) );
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
	if ( !w || ( w->owned & (1<<n) ) ) return;
	w->owned |= 1<<n;
	if ( !AsaSave( p , w ) ) { w->owned &= ~(1<<n); return; }
	wsprintf( msg , "SORTE RARA! Voce ganhou as %s. Veja no Guarda-roupa." , AsaName[n] );
	AsaResult( p , TRUE , msg );
	if ( !Aura_IsGm( p ) ) {
		wsprintf( msg , "%s encontrou as %s!" , p->smCharInfo.szName , AsaName[n] );
		rsSetNoticeMessage( msg );
	}
}

int Asa_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	sASA *w;
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] || strncmp( szChatCommand , "/asa" , 4 ) || !( w = AsaGet( p ) ) ) return FALSE;
	if ( !strncmp( szChatCommand , "/asa_usar " , 10 ) ) AsaUse( p , w , atoi( szChatCommand+10 ) );
	else if ( !strncmp( szChatCommand , "/asa_fortalecer " , 16 ) ) AsaStrengthen( p , w , atoi( szChatCommand+16 ) , FALSE );
	else if ( !strncmp( szChatCommand , "/asa_fortalecer_gemas " , 22 ) ) AsaStrengthen( p , w , atoi( szChatCommand+22 ) , TRUE );
	else if ( !strncmp( szChatCommand , "/asa_aura " , 10 ) ) AsaShowAura( p , w , atoi( szChatCommand+10 ) );
	else if ( !strncmp( szChatCommand , "/asa_comprar " , 13 ) ) AsaBuy( p , w , atoi( szChatCommand+13 ) );
	else if ( lstrcmpi( szChatCommand , "/asas_dados" ) ) return FALSE;
	AsaSend( p );
	return TRUE;
}
