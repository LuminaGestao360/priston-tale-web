// Photo mode (modofoto.md): the site's page (foto.js) hides the interface, moves the camera round
// the player and takes the picture. Included by Winmain.cpp, browser client only.
//
//   PtWeb_Photo(on)			on: 1 enters (only in the world), 0 leaves. Returns 1 while it is on.
//							Module.ptPhotoEnded(reason) tells the page when the game itself ends it:
//							1 = the character is in danger (life under a third) or dead, 2 = left the world
//   PtWeb_PhotoCam(yaw,pitch,dist,height,side,zoom)	degrees round the player, degrees up, world units;
//							height: of the point looked at, over the feet; side: that point to the
//							right; zoom: 1 = the game's lens, 3 the closest
//   PtWeb_PhotoAim(part)	0: the camera is about the player; 1: about his companion; between: the ground between them
//   PtWeb_PhotoLook(hide,sky,cells)	hide: 1 players, 2 monsters, 4 NPCs (bits); sky: 0 the world's,
//							1 day, 2 sunset, 3 night; cells: draw distance at least this (0 = the setting's)
//   PtWeb_PhotoFreeze(on)	everybody stands still as in this instant (only in the picture)
//   PtWeb_PhotoHero(turn,pose,at)	the player's character turned by so many degrees, in the pose with
//							that number (-1: what it is doing) at that part of the movement (0..1)
//   PtWeb_PhotoPoses()		Module.ptPhotoPoses = [state, ...]: the movements the character has with the
//							weapon in hand (CHRMOTION_STATE_*); the place in the list is the pose's number
//   PtWeb_PhotoFace()		the yaw that looks the character in the face (before Turn), degrees
//
// Everything here is only drawn: the real places, angles and movements come back right after each
// picture, so the server, the fight and the other players see nothing of it. The camera stays near
// the player (PHOTO_DIST_MAX), so it shows no more of the map than walking there would.
// Module.ptPhotoFrame() runs right after a picture was put on the canvas: only there can the page
// read it (the canvas is empty again once the browser has shown it).

#define PHOTO_DIST_MIN		30.0
#define PHOTO_DIST_MAX		900.0
#define PHOTO_POSE_MAX		48

struct PtPhotoState {
	BOOL	bOn , bLens;			// bLens: the lens was changed, to be put back
	double	Yaw , Pitch , Dist , Height , Side , Zoom;
	double	Aim;					// 0: looks at the character, 1: at his companion, or anywhere between them
	int		Hide , Sky , Cells;
	BOOL	bFreeze , bSnap;		// bSnap: the frozen instant was taken
	double	Turn , PoseAt;
	int		Pose , nPose;
	int		PoseList[PHOTO_POSE_MAX];
};
static PtPhotoState s_Photo = { FALSE };

struct PtPhotoChar { smCHAR *c; DWORD serial; int x, y, z, ay; DWORD frame; smMOTIONINFO *mi; int flag; };
static PtPhotoChar s_PhotoSnap[OTHER_PLAYER_MAX+1];		// the frozen instant
static PtPhotoChar s_PhotoLive[OTHER_PLAYER_MAX+1];		// what is put back after the picture
static BOOL s_PhotoApplied = FALSE;
static int s_PhotoDark, s_PhotoR, s_PhotoG, s_PhotoB;
static POINT s_PhotoCursor;

extern WORD GetMotionItemIndexOfCode( DWORD dwCode );		// character.cpp
int PtPet_Spot( int *x , int *y , int *z );					// Pet.cpp

static void PtPhoto_Get( smCHAR *c, PtPhotoChar &s )
{
	s.c = c; s.serial = c->dwObjectSerial; s.flag = c->Flag;
	s.x = c->pX; s.y = c->pY; s.z = c->pZ; s.ay = c->Angle.y;
	s.frame = c->frame; s.mi = c->MotionInfo;
}
static void PtPhoto_Put( smCHAR *c, const PtPhotoChar &s )
{
	c->pX = s.x; c->pY = s.y; c->pZ = s.z; c->Angle.y = s.ay;
	c->frame = s.frame; c->MotionInfo = s.mi;
}

static void PtPhoto_LensBack()
{
	if ( !s_Photo.bLens ) return;
	s_Photo.bLens = FALSE;
	viewdistZ = WinSizeY*800/600;		// see InitD3D
	SetDxProjection( (g_PI/4.4f), WinSizeX, WinSizeY, 20.f, 4000.f );
}

static void PtPhoto_End( int reason )
{
	if ( !s_Photo.bOn ) return;
	s_Photo.bOn = FALSE;
	EM_ASM( { if ( Module['ptPhotoEnded'] ) Module['ptPhotoEnded']($0); }, reason );
}

// Once per drawn picture, before the camera is worked out. The guard puts everything back on every
// way out of PlayD3D; it is made after PtLerpGuard, so it goes first and the smooth motion's own
// values are the ones it finds and leaves.
static void PtPhoto_Restore()
{
	if ( !s_PhotoApplied ) return;
	s_PhotoApplied = FALSE;
	for ( int i=0; i<=OTHER_PLAYER_MAX; i++ ) {
		PtPhotoChar &live = s_PhotoLive[i];
		if ( !live.c ) continue;
		PtPhoto_Put( live.c, live );
		live.c->Flag = live.flag;
		live.c = NULL;
	}
	DarkLevel = s_PhotoDark;
	BackColor_R = s_PhotoR; BackColor_G = s_PhotoG; BackColor_B = s_PhotoB;
	pCursorPos = s_PhotoCursor;
}
struct PtPhotoGuard { ~PtPhotoGuard() { PtPhoto_Restore(); } };

static void PtPhoto_Apply()
{
	if ( !s_Photo.bOn ) { PtPhoto_LensBack(); return; }
	if ( GameMode!=2 || !lpCurPlayer || DisconnectFlag || quit ) { PtPhoto_End( 2 ); PtPhoto_LensBack(); return; }
	int life = sinGetLife(), full = sinChar->Life[1];		// the character's own Life[0] is not the real one (kept scrambled)
	// (in a town nothing attacks, and a new character begins with little life)
	BOOL town = lpCurPlayer->OnStageField>=0 && StageField[lpCurPlayer->OnStageField]->State==FIELD_STATE_VILLAGE;
	if ( ( lpCurPlayer->MotionInfo && lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_DEAD ) || ( !town && full>0 && life<full/3 ) ) {
		PtPhoto_End( 1 );
		PtPhoto_LensBack();
		return;
	}

	s_PhotoApplied = TRUE;
	s_PhotoDark = DarkLevel;
	s_PhotoR = BackColor_R; s_PhotoG = BackColor_G; s_PhotoB = BackColor_B;
	s_PhotoCursor = pCursorPos;
	pCursorPos.x = pCursorPos.y = -10000;			// nobody lights up under the mouse
	lpCharSelPlayer = 0;
	lpSelItem = 0;

	// indoors the dark belongs to the place
	int state = lpCurPlayer->OnStageField>=0 ? StageField[lpCurPlayer->OnStageField]->State : FIELD_STATE_ROOM;
	if ( s_Photo.Sky && state!=FIELD_STATE_DUNGEON && state!=FIELD_STATE_ROOM ) {
		static const int look[3][4] = { { 0, 0, 0, 0 }, { 60, 60, 8, -28 }, { 190, 0, 0, 14 } };
		const int *l = look[s_Photo.Sky-1];
		DarkLevel = l[0]; BackColor_R = l[1]; BackColor_G = l[2]; BackColor_B = l[3];
	}

	BOOL snap = s_Photo.bFreeze && !s_Photo.bSnap;
	for ( int i=0; i<=OTHER_PLAYER_MAX; i++ ) {
		smCHAR *c = PtLerp_Char( i );				// (his own character has no Flag: without him here, Turn was added again at every picture)
		s_PhotoLive[i].c = NULL;
		if ( !c || ( !c->Flag && c!=lpCurPlayer ) ) { if ( snap ) s_PhotoSnap[i].c = NULL; continue; }
		PtPhoto_Get( c, s_PhotoLive[i] );
		if ( snap ) PtPhoto_Get( c, s_PhotoSnap[i] );
		if ( s_Photo.bFreeze && s_PhotoSnap[i].c==c && s_PhotoSnap[i].serial==c->dwObjectSerial ) PtPhoto_Put( c, s_PhotoSnap[i] );
		if ( c==lpCurPlayer ) continue;
		int kind = c->smCharInfo.State==smCHAR_STATE_USER ? 1 : c->smCharInfo.State==smCHAR_STATE_NPC ? 4 : 2;
		if ( s_Photo.Hide&kind ) c->Flag = 0;
	}
	if ( snap ) s_Photo.bSnap = TRUE;

	lpCurPlayer->Angle.y = ( lpCurPlayer->Angle.y + (int)( s_Photo.Turn*ANGLE_360/360 ) ) & ANGCLIP;
	if ( s_Photo.Pose>=0 && s_Photo.Pose<s_Photo.nPose && lpCurPlayer->smMotionInfo && !lpCurPlayer->MotionSelectFrame ) {
		int n = s_Photo.PoseList[s_Photo.Pose];
		if ( n<(int)lpCurPlayer->smMotionInfo->MotionCount ) {
			smMOTIONINFO *mi = &lpCurPlayer->smMotionInfo->MotionInfo[n];
			lpCurPlayer->MotionInfo = mi;
			lpCurPlayer->frame = mi->StartFrame*160 + (DWORD)( ( mi->EndFrame - mi->StartFrame )*160*s_Photo.PoseAt );
		}
	}
}

// smPlayD3D asks for the camera: its place and the point it looks at
static BOOL PtPhoto_Camera( int *px, int *py, int *pz, int *tx, int *ty, int *tz )
{
	if ( !s_Photo.bOn || !s_PhotoApplied ) return FALSE;
	double yaw = s_Photo.Yaw*g_PI/180, up = s_Photo.Pitch*g_PI/180;
	int mx = lpCurPlayer->pX, my = lpCurPlayer->pY, mz = lpCurPlayer->pZ, ox, oy, oz;
	if ( s_Photo.Aim>0 && PtPet_Spot( &ox, &oy, &oz ) ) {
		mx += (int)( ( ox-mx )*s_Photo.Aim ); my += (int)( ( oy-my )*s_Photo.Aim ); mz += (int)( ( oz-mz )*s_Photo.Aim );
	}
	*tx = mx + (int)( cos( yaw )*s_Photo.Side*fONE );
	*tz = mz - (int)( sin( yaw )*s_Photo.Side*fONE );
	*ty = my + (int)( s_Photo.Height*fONE );
	*px = *tx - (int)( sin( yaw )*cos( up )*s_Photo.Dist*fONE );
	*pz = *tz - (int)( cos( yaw )*cos( up )*s_Photo.Dist*fONE );
	*py = *ty + (int)( sin( up )*s_Photo.Dist*fONE );
	// over the ground, but not on top of a roof over the player (as the game's own camera)
	for ( int i=0; i<2; i++ )
		if ( smGameStage[i] ) {
			int ground = smGameStage[i]->GetCameraHeight( *px, *pz, lpCurPlayer->pY + 16*fONE );
			if ( ground>CLIP_OUT && *py<ground+8*fONE ) *py = ground+8*fONE;
		}
	viewdistZ = (int)( WinSizeY*800/600*s_Photo.Zoom );
	SetDxProjection( (float)( 2*atan( tan( g_PI/8.8f )/s_Photo.Zoom ) ), WinSizeX, WinSizeY, 20.f, 4000.f );
	s_Photo.bLens = TRUE;
	return TRUE;
}

static int PtPhoto_Cells() { return s_Photo.bOn ? s_Photo.Cells : 0; }

static double PtPhoto_Range( double v, double lo, double hi ) { return v>=lo ? ( v>hi ? hi : v ) : lo; }	// (a NaN is lo)

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Photo( int on )
{
	if ( !on ) { s_Photo.bOn = FALSE; return 0; }
	if ( GameMode!=2 || !lpCurPlayer || !lpCurPlayer->MotionInfo || lpCurPlayer->MotionInfo->State==CHRMOTION_STATE_DEAD || DisconnectFlag || quit ) return 0;
	if ( s_Photo.bOn ) return 1;
	s_Photo.Yaw = (double)( any&ANGCLIP )*360/ANGLE_360;
	s_Photo.Pitch = 12; s_Photo.Dist = 150; s_Photo.Height = 34; s_Photo.Side = 0; s_Photo.Zoom = 1;
	s_Photo.Aim = 0;
	s_Photo.Hide = s_Photo.Sky = s_Photo.Cells = 0;
	s_Photo.bFreeze = s_Photo.bSnap = FALSE;
	s_Photo.Turn = 0; s_Photo.Pose = -1; s_Photo.PoseAt = 0; s_Photo.nPose = 0;
	s_Photo.bOn = TRUE;
	return 1;
}
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PhotoCam( double yaw, double pitch, double dist, double height, double side, double zoom )
{
	s_Photo.Yaw = PtPhoto_Range( yaw, -36000, 36000 );
	s_Photo.Pitch = PtPhoto_Range( pitch, -40, 85 );
	s_Photo.Dist = PtPhoto_Range( dist, PHOTO_DIST_MIN, PHOTO_DIST_MAX );
	s_Photo.Height = PtPhoto_Range( height, 0, 160 );
	s_Photo.Side = PtPhoto_Range( side, -160, 160 );
	s_Photo.Zoom = PtPhoto_Range( zoom, 1, 3 );		// under 1 the game's clipping leaves a black border
}
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PhotoAim( double part ) { s_Photo.Aim = PtPhoto_Range( part, 0, 1 ); }
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PhotoLook( int hide, int sky, int cells )
{
	s_Photo.Hide = hide & 7;
	s_Photo.Sky = sky>=0 && sky<=3 ? sky : 0;
	s_Photo.Cells = cells<0 ? 0 : cells>110 ? 110 : cells;
}
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PhotoFreeze( int on )
{
	s_Photo.bFreeze = on!=0;
	s_Photo.bSnap = FALSE;
}
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PhotoHero( double turn, int pose, double at )
{
	s_Photo.Turn = PtPhoto_Range( turn, -360, 360 );
	s_Photo.Pose = pose;
	s_Photo.PoseAt = PtPhoto_Range( at, 0, 0.99 );
}
extern "C" EMSCRIPTEN_KEEPALIVE double PtWeb_PhotoFace() { return lpCurPlayer ? (double)( ( lpCurPlayer->Angle.y + ANGLE_180 )&ANGCLIP )*360/ANGLE_360 : 0; }

// the same choice smCHAR::SetMotionFromCode makes, without starting the movement
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_PhotoPoses()
{
	static const DWORD states[] = { CHRMOTION_STATE_STAND, CHRMOTION_STATE_WALK, CHRMOTION_STATE_RUN, CHRMOTION_STATE_ATTACK,
		CHRMOTION_STATE_SKILL, CHRMOTION_STATE_YAHOO, CHRMOTION_STATE_EAT, CHRMOTION_STATE_RESTART };
	s_Photo.nPose = 0;
	EM_ASM( { Module['ptPhotoPoses'] = []; } );
	if ( GameMode!=2 || !lpCurPlayer || !lpCurPlayer->smMotionInfo || lpCurPlayer->MotionSelectFrame ) return 0;
	smMODELINFO *m = lpCurPlayer->smMotionInfo;
	int job = lpCurPlayer->smCharInfo.JOB_CODE;
	DWORD jobBit = job>0 && job<16 ? BitMaskJobNames[job-1].dwBitMask : 0;
	WORD weapon = GetMotionItemIndexOfCode( lpCurPlayer->dwActionItemCode );
	for ( int s=0; s<(int)( sizeof(states)/sizeof(states[0]) ); s++ ) {
		int found = 0;
		for ( int i=0; i<(int)m->MotionCount && s_Photo.nPose<PHOTO_POSE_MAX && found<8; i++ ) {
			smMOTIONINFO &mi = m->MotionInfo[i];
			if ( mi.State!=states[s] || mi.EndFrame<=mi.StartFrame ) continue;
			if ( mi.dwJobCodeBit && jobBit && !( mi.dwJobCodeBit&jobBit ) ) continue;
			int items = mi.ItemCodeCount>MOTION_TOOL_MAX/2 ? MOTION_TOOL_MAX/2 : mi.ItemCodeCount;
			BOOL ok = items<=0;
			for ( int k=0; k<items && !ok; k++ ) ok = mi.ItemCodeList[k]==weapon;
			if ( !ok ) continue;
			s_Photo.PoseList[s_Photo.nPose++] = i;
			found++;
			EM_ASM( { Module['ptPhotoPoses'].push( $0 ); }, (int)mi.State );
		}
	}
	return s_Photo.nPose;
}
