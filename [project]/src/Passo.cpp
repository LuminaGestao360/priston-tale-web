// Passo.cpp - see Passo.h
//
// The game knew two answers to an obstacle: 67 degrees to a side at half speed, or stop. Along a wall that is a zigzag,
// and against somebody it was a stop on every second step, or for ever if he was right ahead. And two that already
// overlapped walked freely through each other. Here the step turns only as much as it has to, and nobody is crossed.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "playsub.h"
#include "netplay.h"
#include "field.h"
#include "fileread.h"
#include "AutoHunt.h"
#include "Caminho.h"
#include "Passo.h"

#define PASSO_R			16			// map units between two bodies: the game's own (CheckOtherPlayPosi)
#define PASSO_HIGH		( 16*fONE )	// farther up or down than this it is on another floor
#define PASSO_TURN		128			// 11 degrees
#define PASSO_WALL		6			// turns along a wall: up to 67 degrees, as the game
#define PASSO_BODY		8			// round a body: up to 90. Never backwards, so it cannot go to and fro for ever
#define PASSO_DROP		( 21*fONE/2 )	// a turn never leads down a step that cannot be climbed back
#define PASSO_STUCK		500			// ms against people without getting anywhere: it goes through them, or a crowd shuts a door
#define PASSO_STUCK_MOB	1000		// the same with monsters
#define PASSO_NEAR		24			// map units: this is still "without getting anywhere"

struct sPASSO_BODY { smCHAR *lpChar; int x, z, d2; };	// d2: from where the character is now
static sPASSO_BODY Body[64];
static int BodyN = 0;

static int   Ghost = FALSE;			// going through, until out of everybody
static int   Side = 1;				// the last side it turned to
static DWORD dwJam = 0;				// against somebody since then
static DWORD dwJamLast = 0;
static int   JamX, JamZ;
static DWORD dwMoved = 0;

static int Dist2( int ax, int az, int bx, int bz )
{
	int dx = ( ax-bx )>>4, dz = ( az-bz )>>4;		// sixteenths of a unit, or a step of a slow character does not show
	return dx*dx+dz*dz;
}
#define PASSO_R2		( ( PASSO_R*16 )*( PASSO_R*16 ) )

static void Collect( int Reach )
{
	int x = lpCurPlayer->pX, y = lpCurPlayer->pY, z = lpCurPlayer->pZ;
	Reach += PASSO_R*fONE;
	BodyN = 0;
	for ( int i=0; i<OTHER_PLAYER_MAX && BodyN<64; i++ ) {
		smCHAR *o = &chrOtherPlayer[i];
		if ( !o->Flag || o->smCharInfo.Life[0]<=0 || o->dwLastTransTime+DISPLAY_TRANS_TIME_OVER<=dwPlayTime ) continue;
		if ( abs( o->pX-x )>Reach || abs( o->pZ-z )>Reach || abs( o->pY-y )>=PASSO_HIGH ) continue;
		// the player's own creature or companion walks at its heels: it is never in the way
		if ( o->smCharInfo.Brood==smCHAR_MONSTER_USER && o->smCharInfo.Next_Exp==(int)lpCurPlayer->dwObjectSerial ) continue;
		sPASSO_BODY *b = &Body[BodyN++];
		b->lpChar = o; b->x = o->pX; b->z = o->pZ; b->d2 = Dist2( x, z, b->x, b->z );
	}
}

// Who is hit there. One that it is already inside of only when it would go deeper
static smCHAR *Hit( int x, int z )
{
	for ( int i=0; i<BodyN; i++ ) {
		int d2 = Dist2( x, z, Body[i].x, Body[i].z );
		if ( d2<PASSO_R2 && d2<Body[i].d2 ) return Body[i].lpChar;
	}
	return 0;
}

static int Inside()
{
	for ( int i=0; i<BodyN; i++ ) if ( Body[i].d2<PASSO_R2 ) return TRUE;
	return FALSE;
}

static void Step( int Angle, int step )
{
	int wish = lpCurPlayer->Angle.y;
	lpCurPlayer->Angle.y = Angle & ANGCLIP;
	lpCurPlayer->MoveAngle2( step );
	lpCurPlayer->Angle.y = wish;
}

// Against somebody: has it been without getting anywhere for too long?
static int Jammed( smCHAR *lpHit )
{
	int x = lpCurPlayer->pX>>FLOATNS, z = lpCurPlayer->pZ>>FLOATNS;
	if ( !dwJam || dwPlayTime-dwJamLast>300 || abs( x-JamX )>PASSO_NEAR || abs( z-JamZ )>PASSO_NEAR ) {
		dwJam = dwPlayTime|1; JamX = x; JamZ = z;
	}
	dwJamLast = dwPlayTime;
	return dwPlayTime-dwJam>(DWORD)( lpHit->smCharInfo.State==smCHAR_STATE_ENEMY ? PASSO_STUCK_MOB : PASSO_STUCK ) && dwPlayTime>dwJam;
}

smCHAR *Passo_Move( int step )
{
	smCHAR *me = lpCurPlayer;
	dwMoved = dwPlayTime;
	if ( me->lpStage || me->DontMoveFlag || me->PHeight<me->pY || step<=0 || ( smConfig.DebugMode && VRKeyBuff['N'] ) ) {
		me->MoveAngle2( step );
		return 0;
	}

	Collect( step );
	if ( Ghost ) {
		if ( Inside() ) { me->MoveAngle2( step ); return 0; }
		Ghost = FALSE; dwJam = 0;
	}

	POINT3D P = { me->pX, me->pY, me->pZ }, End;
	int wish = me->Angle.y & ANGCLIP, trip = PtGo_Walking();
	smCHAR *lpFirst = 0;		// who is in the way, if somebody is

	for ( int k=0; k<=( lpFirst ? PASSO_BODY : PASSO_WALL ); k++ ) for ( int s=0; s<( k ? 2 : 1 ); s++ ) {
		int turn = ( s ? -Side : Side )*k*PASSO_TURN, d = step;
		if ( k ) {
			int c = GetCos[ ( k*PASSO_TURN )&ANGCLIP ]>>8, low = lpFirst ? 205 : 128;		// of 256
			d = ( step*( c<low ? low : c ) )>>8;
		}
		// on a trip the path was made with the game's own slide (Caminho.cpp), and it is that one that follows it
		if ( !Cam_Test( &P, wish+turn, d, &End, trip && !k ? 3 : 1 ) ) continue;
		if ( k && P.y-End.y>PASSO_DROP ) continue;
		smCHAR *h = Hit( End.x, End.z );
		if ( h ) { if ( !lpFirst ) lpFirst = h; continue; }
		if ( k ) Side = turn>0 ? 1 : -1;
		if ( lpFirst && Jammed( lpFirst ) ) Ghost = TRUE;
		Step( wish+turn, d );
		return lpFirst;
	}

	if ( lpFirst ) {
		if ( Jammed( lpFirst ) || Inside() ) { Ghost = TRUE; me->MoveAngle2( step ); }
		return lpFirst;
	}
	// only ground in the way: the game's own last word
	me->MoveAngle2( step );
	lpFirst = Hit( me->pX, me->pZ );
	if ( lpFirst ) { me->pX = P.x; me->pZ = P.z; }
	return lpFirst;
}

void Passo_Stand()
{
	smCHAR *me = lpCurPlayer;
	Ghost = FALSE; dwJam = 0;
	if ( dwPlayTime-dwMoved>1500 || me->lpStage || me->DontMoveFlag || me->PHeight<me->pY ) return;
	Collect( 0 );
	for ( int i=0; i<BodyN; i++ ) {
		smCHAR *o = Body[i].lpChar;
		if ( Body[i].d2>=PASSO_R2 || o->smCharInfo.State==smCHAR_STATE_ENEMY ) continue;
		POINT3D P = { me->pX, me->pY, me->pZ }, End;
		int out;
		if ( Body[i].d2<16*16 ) out = me->dwObjectSerial<o->dwObjectSerial ? ANGLE_90 : ANGLE_270;	// the same place: each to a side
		else out = GetRadian2D( Body[i].x, Body[i].z, me->pX, me->pZ );
		for ( int k=0; k<=4; k++ ) for ( int s=0; s<( k ? 2 : 1 ); s++ ) {
			int a = out+( s ? -k : k )*PASSO_TURN*2;
			if ( !Cam_Test( &P, a, fONE, &End, 1 ) || P.y-End.y>PASSO_DROP || Hit( End.x, End.z ) ) continue;
			Step( a, fONE );
			return;
		}
		return;
	}
}
