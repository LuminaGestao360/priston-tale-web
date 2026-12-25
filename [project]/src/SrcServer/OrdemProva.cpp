// OrdemProva.cpp - "Provar": the challenge only one class can take, one of the five trials of a post (Ordem.cpp).
// "/ordem_provar" on the map of the character's hunt starts it, alone; it ends in a few minutes, won or lost, and can
// be tried again. Everything is measured here from what the server already knows: where the character is, its life, what
// falls and what lives around it. The page only shows the line below.
//   1 Lutador      holds the gate till dawn: stays in the circle while they come, and brings down enough of them
//   2 Mecanico     repairs the machine: so many seconds beside it, while they come (away from it the work only stops)
//   3 Arqueira     opens the way for a lost one: brings down from afar
//   4 Pikeman      gathers them in a circle, all alive at the same time
//   5 Atalanta     reaches three hills before the sun
//   6 Cavaleiro    protects a door: does not leave it
//   7 Mago         one enemy right after the other
//   8 Sacerdotisa  heals while they come: herself or another, without a long pause (the game does not tell the server a
//                  heal on herself, so her life going up counts)
//   9 Assassina    crosses the map without being touched
//  10 Xama         gathers seven spirits and keeps them, all alive
//  11 Artista Marcial  the sequence: blow after blow without a pause
// Ordem.txt: "provar CLASSE META SEGUNDOS RAIO" (what each number is, per class, is there).
//   #PTDAILY|R|D|state|class;have;need;seconds left;x;z;field;radius      state 1 on, 2 won, 3 lost
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"
#include "Ordem.h"

extern smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );	// OnSever.cpp
int Masmorras_Running( rsPLAYINFO *p );				// Masmorras.cpp

#define TRY_MAX		128
#define TRY_MOBS	48

struct sGOAL { int need, seconds, radius; };
static sGOAL Goal[ORD_CLASSES+1] = { { 0 } ,
	{ 12 , 180 , 400 } ,		// Lutador: monsters brought down, seconds to hold, circle
	{ 90 , 300 , 120 } ,		// Mecanico: seconds of work, limit, how near the machine
	{ 15 , 240 , 150 } ,		// Arqueira: monsters, limit, from at least this far
	{ 20 , 240 , 350 } ,		// Pikeman: monsters alive around him, limit, circle
	{ 3 , 0 , 280 } ,			// Atalanta: hills, limit (0 = by the distance), how near
	{ 180 , 180 , 200 } ,		// Cavaleiro: seconds, the same, circle
	{ 5 , 180 , 15 } ,			// Mago: monsters, limit, all inside this many seconds
	{ 10 , 240 , 25 } ,			// Sacerdotisa: heals, limit, longest pause
	{ 1 , 300 , 280 } ,			// Assassina: -, limit, how near the other side
	{ 7 , 300 , 350 } ,			// Xama: monsters alive around, limit, circle (20 seconds together)
	{ 10 , 240 , 10 } };		// Artista Marcial: monsters, limit, longest pause

struct sTRY {
	DWORD player;				// dwObjectSerial, 0 = free
	char name[32];
	int cls, field, x, z, have, kills, life, away, points, seconds;
	int px[3], pz[3];
	DWORD start, last, wave, kill[16];
	smCHAR *mob[TRY_MOBS]; DWORD serial[TRY_MOBS]; int mobs;
};
static sTRY Try[TRY_MAX];

void Prova_Config( const char *line )
{
	int k; sGOAL g;
	if ( sscanf( line , "provar %d %d %d %d" , &k , &g.need , &g.seconds , &g.radius )==4 && k>=1 && k<=ORD_CLASSES && g.need>0 && g.radius>0 ) Goal[k] = g;
}

static sTRY *Of( rsPLAYINFO *p )
{
	for ( int i=0; i<TRY_MAX; i++ ) if ( Try[i].player && Try[i].player==p->dwObjectSerial ) return &Try[i];
	return NULL;
}

static int Left( sTRY *t ) { int s = t->seconds-(int)( ( dwPlayServTime-t->start )/1000 ); return s>0 ? s : 0; }

static void Tell( rsPLAYINFO *p , sTRY *t , int state )
{
	char msg[160]; int x = t->x, z = t->z;
	if ( t->cls==5 && t->have<3 ) { x = t->px[t->have]; z = t->pz[t->have]; }
	if ( t->cls==9 ) { x = t->px[0]; z = t->pz[0]; }
	wsprintf( msg , "#PTDAILY|R|D|%d|%d;%d;%d;%d;%d;%d;%d;%d" , state , t->cls , t->have , Goal[t->cls].need , Left( t ) , x , z , t->field , Goal[t->cls].radius );
	SendQuickMessage2( p , msg );
}

// who was called for a challenge and still stands goes away (Missoes.cpp too)
void Prova_Dismiss( smCHAR **mob , DWORD *serial , int count )
{
	for ( int i=0; i<count; i++ ) {
		smCHAR *c = mob[i];
		if ( !c || !c->Flag || c->dwObjectSerial!=serial[i] || c->smCharInfo.Life[0]<=0 ) continue;
		c->lpExt2 = 0;
		c->smCharInfo.Life[0] = 0;
		c->SetMotionFromCode( CHRMOTION_STATE_DEAD );
	}
}

static void Clear( sTRY *t )
{
	Prova_Dismiss( t->mob , t->serial , t->mobs );
	t->player = 0;
}

static void Lose( rsPLAYINFO *p , sTRY *t , const char *why )
{
	char text[160];
	wsprintf( text , "%s Respire e tente de novo quando quiser." , why );
	Tell( p , t , 3 );
	Clear( t );
	Ordem_Notice( p , text );
}

static void Win( rsPLAYINFO *p , sTRY *t )
{
	Tell( p , t , 2 );
	Clear( t );
	Ordem_Notice( p , "Desafio da sua classe vencido!" );
	Ordem_Proved( p );
	Ordem_Send( p );
}

// monsters of the map itself, around the character (they give the EXP of always, but drop nothing). Returns how many
// there are now in mob; seconds: how long they may stay if the server forgets them.
int Prova_Around( rsPLAYINFO *p , smCHAR **mob , DWORD *serial , int mobs , int max , int count , int seconds )
{
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z );
	if ( !a || !a->lpStage || a->rsMonsterList.Counter<1 ) return mobs;
	for ( int n=0; n<count && mobs<max; n++ ) {
		int k = rand()%a->rsMonsterList.Counter;
		smCHAR_INFO *info = a->rsMonsterList.rsMonster[k].lpCharInfo;
		if ( !info || info->wPlayClass[0]==MONSTER_CLASS_BOSS ) continue;
		double angle = ( rand()%360 )*0.0174533; int far_ = 200+rand()%120;
		int x = p->Position.x+(int)( far_*cos( angle ) )*fONE, z = p->Position.z+(int)( far_*sin( angle ) )*fONE;
		int y = a->lpStage->GetHeight( x , z );
		if ( abs( y-p->Position.y )>150*fONE ) { x = p->Position.x; z = p->Position.z; y = p->Position.y; }		// a hole or a wall there
		smCHAR *c = OpenMonsterFromName( info->szName , x , y , z , NULL );
		if ( !c ) return mobs;
		c->smMonsterInfo.FallItemCount = 0;
		c->dwUpdateCharInfoTime = dwPlayServTime+seconds*1000;
		mob[mobs] = c; serial[mobs++] = c->dwObjectSerial;
	}
	return mobs;
}

static void Call( rsPLAYINFO *p , sTRY *t , int count )
{
	t->mobs = Prova_Around( p , t->mob , t->serial , t->mobs , TRY_MOBS , count , Left( t )+60 );
}

static int Around( rsPLAYINFO *p , int radius )			// living monsters near him
{
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z ); int n = 0;
	if ( !a ) return 0;
	for ( int i=0; i<STG_MONSTER_MAX; i++ ) {
		smCHAR *c = a->lpCharMonster[i];
		if ( !c || !c->Flag || c->smCharInfo.State!=smCHAR_STATE_ENEMY || c->smCharInfo.Life[0]<=0 || c->lpMasterPlayInfo ) continue;
		__int64 dx = ( c->pX-p->Position.x )>>FLOATNS, dz = ( c->pZ-p->Position.z )>>FLOATNS;
		if ( dx*dx+dz*dz<=(__int64)radius*radius ) n++;
	}
	return n;
}

static double Far( int x , int z , int x2 , int z2 ) { return sqrt( (double)( x-x2 )*( x-x2 )+(double)( z-z2 )*( z-z2 ) ); }

// The hills of the Atalanta and the far side of the Assassina are places where monsters are born: the ground is good there.
static int Hills( STG_AREA *a , sTRY *t )
{
	int x = t->x, z = t->z; double total = 0;
	int want = t->cls==9 ? 1 : 3; double near_ = t->cls==9 ? 1800 : 900, best;
	for ( int n=0; n<want; n++ ) {
		int pick = -1; best = 1e9;
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) {
			STG_START_POINT *s = &a->StartPoint[i];
			if ( !s->state ) continue;
			double d = Far( x , z , s->x , s->z ); int used = 0;
			for ( int k=0; k<n; k++ ) if ( Far( s->x , s->z , t->px[k] , t->pz[k] )<600 ) used = 1;
			if ( used || d<near_ || d>=best ) continue;
			best = d; pick = i;
		}
		if ( pick<0 && near_>400 ) { near_ -= 300; n--; continue; }		// a small map
		if ( pick<0 ) return FALSE;
		t->px[n] = x = a->StartPoint[pick].x; t->pz[n] = z = a->StartPoint[pick].z;
		total += best;
	}
	if ( t->seconds<=0 ) t->seconds = 30+(int)( total/90 );
	return TRUE;
}

void Prova_Start( rsPLAYINFO *p )
{
	char text[200]; sTRY *t = NULL;
	sORDCHAR *c = Ordem_Get( p );
	if ( !c->joined || c->cls<1 || c->cls>ORD_CLASSES ) { Ordem_Notice( p , "O desafio e de quem ja fez o juramento." ); return; }
	if ( Of( p ) ) return;
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z );
	if ( !a || !a->lpField || !a->lpStage || !Ordem_InMap( a , Ordem_HuntMap( c ) ) ) { Ordem_Notice( p , "O desafio comeca no mapa da sua cacada." ); return; }
	if ( p->smCharInfo.Life[0]<=0 || p->EventMode ) return;
	if ( p->dwPartyInfo && p->lpPartyMaster && p->lpPartyMaster->PartyUserCount>1 ) { Ordem_Notice( p , "Este desafio se vence sem ajuda. Saia do grupo antes." ); return; }
	if ( Masmorras_Running( p ) ) { Ordem_Notice( p , "Termine antes o desafio da masmorra." ); return; }
	for ( int i=0; i<TRY_MAX && !t; i++ ) if ( !Try[i].player ) t = &Try[i];
	if ( !t ) { Ordem_Notice( p , "Muita gente em prova agora. Tente em um minuto." ); return; }
	ZeroMemory( t , sizeof(sTRY) );
	t->cls = c->cls; t->field = a->lpField->FieldCode; t->seconds = Goal[t->cls].seconds;
	t->x = p->Position.x>>FLOATNS; t->z = p->Position.z>>FLOATNS;
	t->life = p->smCharInfo.Life[0];
	if ( ( t->cls==5 || t->cls==9 ) && !Hills( a , t ) ) { Ordem_Notice( p , "Este canto do mapa e apertado demais. Comece mais longe." ); return; }
	t->start = t->last = t->wave = dwPlayServTime;
	lstrcpyn( t->name , c->name , sizeof(t->name) );
	t->player = p->dwObjectSerial;
	static const char *say[ORD_CLASSES+1] = { "" , "Fique no circulo e derrube quem vier, ate amanhecer." , "Fique ao lado da maquina ate terminar o conserto." ,
		"Abra o caminho: derrube os monstros de longe." , "Junte os monstros em volta de voce, todos vivos." , "Chegue as tres colinas antes do sol." ,
		"Guarde a porta. Nao saia do circulo." , "Derrube um inimigo logo depois do outro." , "Aguente os monstros e cure dez vezes, sem pausa longa." ,
		"Atravesse o mapa sem levar nenhum golpe." , "Reuna os espiritos e nao perca nenhum." , "Golpe apos golpe, sem pausa." };
	wsprintf( text , "O desafio comecou! %s" , say[t->cls] );
	Ordem_Notice( p , text );
	Tell( p , t , 1 );
}

void Prova_Stop( rsPLAYINFO *p )
{
	sTRY *t = Of( p );
	if ( t ) Lose( p , t , "Voce parou o desafio." );
}

void Prova_OnKill( rsPLAYINFO *p , smCHAR *m )
{
	sTRY *t = Of( p );
	if ( !t ) return;
	t->kills++;
	int need = Goal[t->cls].need;
	if ( t->cls==1 ) { if ( t->have<need ) t->have++; }
	else if ( t->cls==3 ) {
		if ( Far( p->Position.x>>FLOATNS , p->Position.z>>FLOATNS , m->pX>>FLOATNS , m->pZ>>FLOATNS )>=Goal[3].radius ) t->have++;
	}
	else if ( t->cls==7 ) {						// how many of the last ones fell inside the time
		for ( int i=15; i>0; i-- ) t->kill[i] = t->kill[i-1];
		t->kill[0] = dwPlayServTime;
		t->have = 0;
		for ( int i=0; i<16 && t->kill[i] && dwPlayServTime-t->kill[i]<(DWORD)Goal[7].radius*1000; i++ ) t->have++;
	}
	else if ( t->cls==11 ) {
		if ( dwPlayServTime-t->last>(DWORD)Goal[11].radius*1000 ) t->have = 0;
		t->last = dwPlayServTime; t->have++;
	}
	else if ( t->cls==10 ) t->last = dwPlayServTime;			// a spirit was lost: the 20 seconds start again
	else return;
	Tell( p , t , 1 );
}

void Ordem_OnHeal( rsPLAYINFO *p )				// a heal of the Sacerdotisa (Svr_Damge.cpp)
{
	sTRY *t = Of( p );
	if ( !t || t->cls!=8 ) return;
	if ( t->have && dwPlayServTime-t->last>(DWORD)Goal[8].radius*1000 ) t->have = 0;
	t->last = dwPlayServTime; t->have++;
	Tell( p , t , 1 );
}

static void Watch( rsPLAYINFO *p , sTRY *t )			// once a second
{
	sGOAL *g = &Goal[t->cls]; int k = t->cls, left = Left( t ), life = p->smCharInfo.Life[0];
	int x = p->Position.x>>FLOATNS, z = p->Position.z>>FLOATNS;
	double d = Far( x , z , t->x , t->z );
	if ( life<=0 ) { Lose( p , t , "Voce caiu." ); return; }
	if ( (int)p->Position.Area!=t->field ) { Lose( p , t , "Voce saiu do mapa." ); return; }
	if ( p->dwPartyInfo && p->lpPartyMaster && p->lpPartyMaster->PartyUserCount>1 ) { Lose( p , t , "Este desafio se vence sem ajuda." ); return; }
	int every = k==4 || k==10 ? 6000 : k==1 || k==2 || k==6 ? 12000 : k==3 || k==7 || k==8 || k==11 ? 9000 : 0, many = k==4 ? 4 : k==11 || k==7 ? 3 : 2;
	if ( every && (int)( dwPlayServTime-t->wave )>=0 ) {
		t->wave = dwPlayServTime+every;
		if ( ( k!=4 && k!=10 ) || Around( p , g->radius )<g->need+4 ) Call( p , t , many );
	}
	switch ( k ) {
	case 1:
	case 6:
		if ( d>g->radius ) { if ( ++t->away>5 ) { Lose( p , t , k==1 ? "O portao ficou sem ninguem." : "A porta ficou sem ninguem." ); return; } }
		else t->away = 0;
		if ( k==6 ) t->have = g->need-( left*g->need/( g->seconds>0 ? g->seconds : 1 ) );
		if ( left<=0 ) {
			if ( k==1 && t->have<g->need ) Lose( p , t , "Amanheceu, mas passaram pelo portao." );
			else Win( p , t );
			return;
		}
		break;
	case 2: if ( d<=g->radius && ++t->have>=g->need ) { Win( p , t ); return; } break;
	case 4:
	case 10:
		t->have = Around( p , g->radius );
		if ( t->have<g->need ) t->last = dwPlayServTime;
		else if ( dwPlayServTime-t->last>=(DWORD)( k==4 ? 3000 : 20000 ) ) { t->have = g->need; Win( p , t ); return; }
		break;
	case 5:
		if ( Far( x , z , t->px[t->have] , t->pz[t->have] )<=g->radius && ++t->have>=3 ) { Win( p , t ); return; }
		break;
	case 9:
		if ( life<t->life-t->life/100 ) { Lose( p , t , "Viram voce." ); return; }
		t->life = life;
		if ( Far( x , z , t->px[0] , t->pz[0] )<=g->radius ) { t->have = 1; Win( p , t ); return; }
		break;
	case 7:
		if ( t->have<g->need && t->kill[0] && dwPlayServTime-t->kill[0]>(DWORD)g->radius*1000 ) t->have = 0;
		break;
	case 8:
		if ( life-t->life>=p->smCharInfo.Life[1]/33 && ( !t->have || dwPlayServTime-t->last>=2000 ) ) Ordem_OnHeal( p );
		t->life = life;
	case 11:
		if ( t->have<g->need && t->have && dwPlayServTime-t->last>(DWORD)g->radius*1000 ) t->have = 0;
		break;
	}
	if ( ( k==3 || k==7 || k==8 || k==11 ) && t->have>=g->need ) { t->have = g->need; Win( p , t ); return; }
	if ( left<=0 ) { Lose( p , t , "O tempo acabou." ); return; }
	Tell( p , t , 1 );
}

void Prova_Tick()
{
	int any = 0;
	for ( int i=0; i<TRY_MAX; i++ ) if ( Try[i].player ) any = 1;
	if ( !any ) return;
	for ( int i=0; i<TRY_MAX; i++ ) {
		sTRY *t = &Try[i]; rsPLAYINFO *p = NULL;
		if ( !t->player ) continue;
		for ( int k=0; k<CONNECTMAX && !p; k++ ) if ( rsPlayInfo[k].dwObjectSerial==t->player && Ordem_Playing( &rsPlayInfo[k] ) ) p = &rsPlayInfo[k];
		if ( p ) Watch( p , t );
		else Clear( t );			// left the game
	}
}
