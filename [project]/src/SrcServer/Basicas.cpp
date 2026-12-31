// Basicas.cpp - the prizes of the game's own quests: Ran's (beginner), the ones by level (30 to 90), Derik's, Ray's and Fury's.
// See missoes-basicas.md. The quests run in the game program; what the server knows is the two logs that come with every save.
//
// MissoesBasicas.txt (beside server.exe, read again every 5 minutes):
//   premio <missao> <EXP: % of a level> <ouro>
//   <missao> <classe> CODIGO[+aging] ...        (up to 6 items a line; "todas" = every class)
//   missao: vigia marcas colina imortal ciclope martelo n30 n55 n70 n80 n85 n90 derik ray fury
//
// A bit that turns on while the character is playing = the quest was just finished: EXP, gold and items. A bit that was already
// there when he entered = finished before these prizes: the items only. Everything once per character (marks beside the ones of
// the kits, DataServer\Boas\<hash>\<name>.txt.m<mission> for the items and .mx<mission> for "just finished").
#include <windows.h>
#include <stdio.h>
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

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int rsAddPostBoxMoney( rsPLAYINFO *lpPlayInfo , int Money , char *szDoc );
int rsPostBoxFree( rsPLAYINFO *lpPlayInfo );
extern int rsPostBoxAging , rsPostBoxSpecJob , rsPostBoxKit;
extern char *rsPostBoxCharName;
int Aventura_Give( rsPLAYINFO *p , int percent , int maxLevel , const char *what );		// Aventura.cpp
void Boas_MarkerFile( const char *szName , char *szFile );			// Boas.cpp
int Boas_MarkOnce( const char *szMark );
DWORD Boas_KitJob( const char *s );

struct sBASICA { const char *key; int novice; DWORD bit; int level; const char *name; };
static const sBASICA Quests[] = {
	{ "vigia"	, 1 , QUESTBIT_ELEMENTARY_A		, 0		, "O vigia exausto" },
	{ "marcas"	, 1 , QUESTBIT_ELEMENTARY_B		, 0		, "Marcas do medo" },
	{ "colina"	, 1 , QUESTBIT_ELEMENTARY_D		, 0		, "Colina dos Duendes" },
	{ "imortal"	, 1 , QUESTBIT_ELEMENTARY_E		, 0		, "Ameaca Imortal" },
	{ "ciclope"	, 1 , QUESTBIT_ELEMENTARY_F		, 0		, "Desafio Ciclope" },
	{ "martelo"	, 1 , QUESTBIT_ELEMENTARY_G		, 0		, "O Martelo Perdido" },
	{ "n30"		, 0 , QUESTBIT_LEVEL_30			, 30	, "Bargons de Navisko" },
	{ "n55"		, 0 , QUESTBIT_LEVEL_55			, 55	, "Teste da Caverna" },
	{ "n70"		, 0 , QUESTBIT_LEVEL_70			, 70	, "Guardioes do Templo" },
	{ "n80"		, 0 , QUESTBIT_LEVEL_80			, 80	, "O selo de Pury" },
	{ "n85"		, 0 , QUESTBIT_LEVEL_85			, 85	, "Lagrima de Kalia" },
	{ "n90"		, 0 , QUESTBIT_LEVEL_90			, 90	, "A defesa de Eura" },
	{ "derik"	, 0 , QUESTBIT_LEVEL_80_2		, 80	, "Recomendacao do Reino" },
	{ "ray"		, 0 , QUESTBIT_LEVEL_90_2		, 90	, "Segundo teste: o Mago Real" },
	{ "fury"	, 1 , QUESTBIT_FURYOFPHANTOM	, 100	, "A furia de Fury" },
};
#define QUESTS ((int)( sizeof(Quests)/sizeof(Quests[0]) ))

const char *Basicas_Key( int i ) { return i>=0 && i<QUESTS ? Quests[i].key : 0; }		// Guarda.cpp

#define PRIZE_MAX 160
struct sPRIZE { int quest; DWORD job; int n; char code[6][12]; int aging[6]; };
static sPRIZE Prizes[PRIZE_MAX];
static int PrizeCount = 0 , ExpOf[QUESTS] , GoldOf[QUESTS] , Loaded = 0;
static DWORD dwLoaded = 0;

static int QuestOf( const char *s )
{
	for ( int i=0; i<QUESTS; i++ ) if ( !lstrcmpi( s , Quests[i].key ) ) return i;
	return -1;
}

static void Load()
{
	char line[200]; FILE *fp;
	if ( Loaded && GetTickCount()-dwLoaded<300000 ) return;
	Loaded = 1; dwLoaded = GetTickCount(); PrizeCount = 0;
	memset( ExpOf , 0 , sizeof(ExpOf) ); memset( GoldOf , 0 , sizeof(GoldOf) );
	fp = fopen( "MissoesBasicas.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char key[24] , cls[24] , c[6][12]; int e = 0 , g = 0 , q , n;
		if ( line[0]=='/' || line[0]=='#' || line[0]=='\r' || line[0]=='\n' ) continue;
		if ( sscanf( line , "premio %23s %d %d" , key , &e , &g )==3 ) {
			q = QuestOf( key );
			if ( q>=0 && e>=0 && e<=100 && g>=0 && g<=100000000 ) { ExpOf[q] = e; GoldOf[q] = g; }
			continue;
		}
		memset( c , 0 , sizeof(c) );
		n = sscanf( line , "%23s %23s %11s %11s %11s %11s %11s %11s" , key , cls , c[0] , c[1] , c[2] , c[3] , c[4] , c[5] );
		if ( n<3 || PrizeCount>=PRIZE_MAX ) continue;
		q = QuestOf( key );
		DWORD job = Boas_KitJob( cls );
		if ( q<0 || job==0xFFFFFFFF ) continue;
		sPRIZE *P = &Prizes[PrizeCount++];
		P->quest = q; P->job = job; P->n = n-2;
		for ( int i=0; i<6; i++ ) {
			char *pl = strchr( c[i] , '+' );
			P->aging[i] = 0;
			if ( pl ) { *pl = 0; P->aging[i] = atoi( pl+1 ); }
		}
		memcpy( P->code , c , sizeof(c) );
	}
	fclose( fp );
}

static int Exists( const char *szFile )
{
	FILE *fp = fopen( szFile , "r" );
	if ( !fp ) return FALSE;
	fclose( fp );
	return TRUE;
}

// The two logs as the character enters the world (record.cpp): what is already done is not news.
void Basicas_Enter( rsPLAYINFO *p , DWORD dwLevelLog , DWORD dwNoviceLog )
{
	p->QuestLog[0] = p->QuestLogStart[0] = dwLevelLog;
	p->QuestLog[1] = p->QuestLogStart[1] = dwNoviceLog;
}

// Gives what is still owed. Called when the page asks for its data, once a minute, and after each save.
void Basicas_Check( rsPLAYINFO *p )
{
	char szFile[128] , mk[160] , mx[160] , msg[200]; int sent = 0 , last = 0 , i , k;
	if ( !p || !p->lpsmSock || !p->szID[0] || !p->smCharInfo.szName[0] ) return;
	if ( !( p->QuestLog[0]&0xFFFF ) && !p->QuestLog[1] ) return;
	Load();
	if ( !PrizeCount ) return;
	DWORD todo[2] = { ( p->QuestLog[0]&0xFFFF )&~p->QuestGiven[0] , p->QuestLog[1]&~p->QuestGiven[1] };
	if ( !todo[0] && !todo[1] ) return;
	Boas_MarkerFile( p->smCharInfo.szName , szFile );
	for ( int q=0; q<QUESTS; q++ ) {
		const sBASICA *Q = &Quests[q]; int w = Q->novice;
		if ( !( todo[w]&Q->bit ) || (int)p->smCharInfo.Level<Q->level ) continue;
		wsprintf( mk , "%s.m%s" , szFile , Q->key );
		if ( Exists( mk ) ) { p->QuestGiven[w] |= Q->bit; continue; }
		wsprintf( mx , "%s.mx%s" , szFile , Q->key );
		if ( !( p->QuestLogStart[w]&Q->bit ) && Boas_MarkOnce( mx ) )
			Aventura_Give( p , ExpOf[q] , Q->level ? Q->level+10 : 40 , Q->name );
		int gold = Exists( mx ) ? GoldOf[q] : 0 , need = gold ? 1 : 0;
		for ( k=0; k<PrizeCount; k++ )
			if ( Prizes[k].quest==q && ( !Prizes[k].job || Prizes[k].job==(DWORD)p->smCharInfo.JOB_CODE ) ) need += Prizes[k].n;
		if ( need && rsPostBoxFree( p )<need ) continue;		// a full mailbox: it comes when there is room
		if ( !Boas_MarkOnce( mk ) ) continue;
		p->QuestGiven[w] |= Q->bit;
		wsprintf( msg , "Missao: %s" , Q->name );
		if ( gold ) rsAddPostBoxMoney( p , gold , msg );
		for ( k=0; k<PrizeCount; k++ ) {
			if ( Prizes[k].quest!=q || ( Prizes[k].job && Prizes[k].job!=(DWORD)p->smCharInfo.JOB_CODE ) ) continue;
			for ( i=0; i<Prizes[k].n; i++ ) {
				rsPostBoxSpecJob = p->smCharInfo.JOB_CODE; rsPostBoxAging = Prizes[k].aging[i];
				rsPostBoxCharName = p->smCharInfo.szName; rsPostBoxKit = 1;
				rsAddPostBoxItem( p , Prizes[k].code[i] , msg );
			}
		}
		if ( need ) { sent++; last = q; }
	}
	if ( sent==1 ) wsprintf( msg , "> Premio da missao \"%s\" no Distribuidor de Itens." , Quests[last].name );
	else if ( sent ) wsprintf( msg , "> Premios de %d missoes no Distribuidor de Itens." , sent );
	if ( sent ) SendQuickMessage2( p , msg );
}

// a whole save has arrived (OnSever.cpp)
void Basicas_Saved( rsPLAYINFO *p , DWORD dwLevelLog , DWORD dwNoviceLog )
{
	p->QuestLog[0] = dwLevelLog;
	p->QuestLog[1] = dwNoviceLog;
	Basicas_Check( p );
}
