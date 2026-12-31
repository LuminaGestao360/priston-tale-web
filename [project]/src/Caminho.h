// Caminho.h - finds the way for the auto travel (AutoHunt.cpp GoTo_Frame, guia.md).
//
// A* over the ground of the two loaded maps. The ground is cut in squares, and a square has one node for each floor
// in it (a bridge and what passes under it are two). A step from one to the next is allowed when the character itself
// could take it: the same test as smCHAR::MoveAngle2, over both maps, by a fast copy of smSTAGE3D::CheckNextMove
// (Cam_Move) that gives the same answers. A path found is then walked in memory with the steps of the real character,
// and a stretch that fails is forbidden and the search goes on, before anyone moves.
#pragma once

// What the search goes for
#define CAM_POINT		0		// near x,z, on any floor
#define CAM_NEXT		1		// onto the ground of the map in the other slot (Stage), past the gate at x,z
#define CAM_PORTAL		2		// into the portal at x,y,z
struct sCAM_GOAL {
	int Kind;
	int x, y, z;		// map units
	int Near;			// CAM_POINT: how near is there; CAM_PORTAL: its radius
	int Height;			// CAM_PORTAL
	int Stage;			// CAM_NEXT: 0 or 1
};

// A place that the walk keeps out of: the other portals of the map would take the character somewhere else
struct sCAM_AVOID { int x, y, z, Size, Height; };		// map units; y 0: any height, as in sFIELD::CheckWarpGate

#define CAM_FAILED		0		// no way there
#define CAM_FOUND		1
#define CAM_NEAREST		2		// not there, but this path ends nearest to it
#define CAM_SEARCHING	3

void Cam_Reset();											// stops the search and forgets the path
void Cam_Forget();											// the character starts a new leg: also the forbidden spots
void Cam_Avoid( const sCAM_AVOID *lpList, int Count );
void Cam_Ban( int x, int z );								// around here the character jammed: the next search goes round
void Cam_Begin( const sCAM_GOAL *lpGoal );					// from lpCurPlayer
int  Cam_Step( double dMs );								// searches for so many ms. CAM_*
int  Cam_State();											// CAM_*
int  Cam_Next( int *lpX, int *lpZ );						// where to walk now. FALSE: the path is over
int  Cam_Short();											// CAM_NEAREST: map units from its end to the goal
int  Cam_Left();											// map units left along the path
int  Cam_Walks( POINT3D *lpPosi, int x, int z );			// would it get there (map units) always aiming at it? lpPosi: where it ends
int  Cam_Steer( int Angle );								// that angle, or the nearest to it in which the next step is not stuck. -1: none
int  Cam_FreeTurn( int Wish, int First );					// jammed: the turn from Wish that really leads somewhere
int  Cam_Test( const POINT3D *lpFrom, int Angle, int dist, POINT3D *lpEnd, int nTurns );	// one step of the character: 0 blocked, 1 straight, 2 or 3 the game's own slide (nTurns 3)
int  Cam_OnGround( int Stage );								// ground of that slot under the character, near its feet
extern int CamExpanded;										// nodes of the last search (PtWeb_GoDebug)
