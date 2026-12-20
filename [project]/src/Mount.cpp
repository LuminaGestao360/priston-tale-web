// Mount.cpp - montarias: see Mount.h.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "Mount.h"
#include "sinbaram\\sinLinkHeader.h"

#ifdef PT_WEB
#include <emscripten.h>
#endif

#include <stdio.h>

extern int smCHAR_CameraX, smCHAR_CameraY, smCHAR_CameraZ;
extern int smCHAR_CameraAngX, smCHAR_CameraAngY, smCHAR_CameraAngZ;

// One mount: its model, the rider animation, and the clips (in frames, x160 in the files).
struct MOUNT_INFO {
	const char	*szName;		// chat name (Portuguese)
	const char	*szModel;		// char\mount\<folder>\<model> (.smd mesh, .smb skeleton)
	const char	*szRider;		// char\mount\rider\<rider> (.smb)
	int			IdleStart, IdleEnd;		// mount clips (0,0: the whole animation)
	int			RunStart, RunEnd;
	int			RiderIdleStart, RiderIdleEnd;
	int			RiderRunStart, RiderRunEnd;
	int			Height;			// the rider's seat over the ground (model units)
	int			Yaw, Pitch, Roll;	// the mount turned against the rider (4096 = a full turn)
	int			Speed;			// bonus walking speed while riding (MoveSpeed 250..330 is normal)
	DWORD		ItemCode;		// the item in the inventory that gives the mount (0: none needed)
};

static MOUNT_INFO MountList[] = {
	{ "cavalo",	"char\\mount\\horse\\horse",	"char\\mount\\rider\\horse-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 100, sinSP1|sin80 },
	{ "galinha",	"char\\mount\\chicken\\chicken",	"char\\mount\\rider\\chicken-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 80, sinSP1|sin87 },
	{ "festival",	"char\\mount\\festivalmonster\\festivalmonster",	"char\\mount\\rider\\horse-rider",	0,0, 0,0, 0,0, 0,0, 40, 0,0,0, 100, sinSP1|sin88 },
	{ "hopy",	"char\\mount\\hopy\\hopy",	"char\\mount\\rider\\hopy-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 100, sinSP1|sin89 },
	{ "gelo",	"char\\mount\\icemonster\\icemonster",	"char\\mount\\rider\\icemonster-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 110, sinSP1|sin90 },
	{ "tigre",	"char\\mount\\icetiger\\icetiger",	"char\\mount\\rider\\tiger-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 130, sinSP1|sin91 },
	{ "dragao",	"char\\mount\\lanlong\\lanlong",	"char\\mount\\rider\\horse-rider",	0,0, 0,0, 0,0, 0,0, 60, 0,0,0, 160, sinSP1|sin92 },
	{ "mtt",	"char\\mount\\mtt\\mtt",	"char\\mount\\rider\\mtt-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 140, sinSP1|sin93 },
	{ "porco",	"char\\mount\\piggy\\piggy",	"char\\mount\\rider\\horse-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 100, sinSP1|sin94 },
	{ "coelho",	"char\\mount\\rabbie\\rabbie",	"char\\mount\\rider\\horse-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 110, sinSP1|sin95 },
	{ "rena",	"char\\mount\\snowdeer\\snowdeer",	"char\\mount\\rider\\horse-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 120, sinSP1|sin96 },
	{ "moto",	"char\\mount\\steam\\motobike",	"char\\mount\\rider\\motobike-rider",	0,0, 0,0, 0,0, 0,0, 0, 2048,0,0, 150, sinSP1|sin97 },
	{ "tartaruga",	"char\\mount\\turtle\\turtle",	"char\\mount\\rider\\turtle-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 70, sinSP1|sin98 },
	{ "lobo",	"char\\mount\\wolf\\ll_blackwolf",	"char\\mount\\rider\\wolf-rider",	0,0, 0,0, 0,0, 0,0, 0, 0,0,0, 130, sinSP1|sin84 },
};
#define MOUNT_COUNT		( (int)(sizeof(MountList)/sizeof(MountList[0])) )

// Loaded models, per mount
struct MOUNT_RES {
	int			Loaded;			// 0 not tried, 1 ok, -1 failed
	smPAT3D		*Bone;			// mount skeleton + motion
	smPAT3D		*Mesh;			// mount mesh (physique on Bone)
	smPAT3D		*Rider;			// rider skeleton + motion (Bip01, like the characters)
};
static MOUNT_RES MountRes[ sizeof(MountList)/sizeof(MountList[0]) ];

static int	MountRiding = -1;		// MountList index, -1 none
static int	MountRequest = -2;		// from the page: ride this one on the next frame (-1 get off, -2 none)

static void Ride( int n );

// The mount comes with its item: the player rides only the mounts whose item is in the inventory.
static int MountOwned( int n )
{
	if ( n<0 || n>=MOUNT_COUNT || !MountList[n].ItemCode ) return FALSE;
#ifdef PT_MOUNT_NOITEM
	return TRUE;		// test build only
#endif
	for ( int i=0; i<INVENTORY_MAXITEM; i++ )
		if ( cInvenTory.InvenItem[i].Flag && cInvenTory.InvenItem[i].sItemInfo.CODE==MountList[n].ItemCode ) return TRUE;
	return FALSE;
}

// Right-click on a mount item in the inventory (sinInvenTory.cpp): ride it, or get off if it is the one ridden.
int Mount_ItemUse( DWORD dwCode )
{
	for ( int i=0; i<MOUNT_COUNT; i++ ) {
		if ( MountList[i].ItemCode!=dwCode ) continue;
		MountRequest = ( MountRiding==i ) ? -1 : i;
		return TRUE;
	}
	return FALSE;
}

int Mount_IsItem( DWORD dwCode )
{
	for ( int i=0; i<MOUNT_COUNT; i++ ) if ( MountList[i].ItemCode==dwCode ) return TRUE;
	return FALSE;
}

static void Say( const char *szMsg )
{
	char szBuff[256];
	lstrcpyn( szBuff, szMsg, sizeof(szBuff) );
	AddChatBuff( szBuff, 0 );
}

static void DumpPattern( const char *szWhat, smPAT3D *pat )
{
	if ( !pat ) { printf( "[mount] %s: not loaded\n", szWhat ); return; }
	printf( "[mount] %s: objects %d, MaxFrame %d (%d), clips %d\n", szWhat, pat->nObj3d, pat->MaxFrame, pat->MaxFrame/160, pat->TmFrameCnt );
	for ( int i=0; i<pat->TmFrameCnt && i<OBJ_FRAME_SEARCH_MAX; i++ )
		printf( "[mount]   clip %d: %d..%d\n", i, pat->TmFrame[i].StartFrame, pat->TmFrame[i].EndFrame );
	for ( int i=0; i<pat->nObj3d; i++ ) {
		smOBJ3D *o = pat->obj3d[i];
		if ( i<3 || lstrcmpi( o->NodeName, "Bip01" )==0 )
			printf( "[mount]   %s: rot %d (%d..%d) pos %d frames %d\n", o->NodeName, o->TmRotCnt,
				o->TmRotCnt ? o->TmRot[0].frame/160 : -1, o->TmRotCnt ? o->TmRot[o->TmRotCnt-1].frame/160 : -1,
				o->TmPosCnt, o->TmFrameCnt );
	}
}

smPAT3D *smReadModel( char *file, char *szModelName );
smPAT3D *smReadModel_Bip( char *file );

static int LoadMount( int n )
{
	MOUNT_RES *r = &MountRes[n];
	if ( r->Loaded ) return r->Loaded>0;
	r->Loaded = -1;

	char szFile[MAX_PATH];
	// straight to the .smb/.smd files: the ASE lookup falls back to text .ASE files we do not ship
	wsprintf( szFile, "%s.smb", MountList[n].szModel );
	r->Bone = smReadModel_Bip( szFile );
	if ( !r->Bone ) { printf( "[mount] no skeleton %s\n", szFile ); return FALSE; }
	wsprintf( szFile, "%s.smd", MountList[n].szModel );
	smPAT3D *lpOldPhysique = smASE_GetPhysique();
	smASE_SetPhysique( r->Bone );
	r->Mesh = smReadModel( szFile, 0 );
	smASE_SetPhysique( lpOldPhysique );
	if ( !r->Mesh ) { printf( "[mount] no mesh %s\n", szFile ); return FALSE; }
	wsprintf( szFile, "%s.smb", MountList[n].szRider );
	r->Rider = smReadModel_Bip( szFile );
	if ( !r->Rider ) { printf( "[mount] no rider %s\n", szFile ); return FALSE; }

	// the mesh's textures go to the video card with the others
	ReadTextures();

	DumpPattern( "mount", r->Bone );
	DumpPattern( "rider", r->Rider );
	r->Loaded = 1;
	return TRUE;
}

int Mount_Riding()
{
	return MountRiding;
}

int Mount_SpeedBonus()
{
	return ( MountRiding>=0 && MountRiding<MOUNT_COUNT ) ? MountList[MountRiding].Speed : 0;
}

static void Clip( smPAT3D *pat, int s, int e, int *ps, int *pe )
{
	if ( s<e ) { *ps = s*160; *pe = e*160; return; }
	*ps = 0;
	*pe = pat->MaxFrame-160;		// the last key closes the animation
	if ( *pe<=0 ) *pe = 160;
}

// Swap the motion keys of two skeleton objects (same bone name).
static void SwapKeys( smOBJ3D *a, smOBJ3D *b )
{
	smTM_ROT *r = a->TmRot; a->TmRot = b->TmRot; b->TmRot = r;
	smTM_POS *p = a->TmPos; a->TmPos = b->TmPos; b->TmPos = p;
	smTM_SCALE *s = a->TmScale; a->TmScale = b->TmScale; b->TmScale = s;
	smFMATRIX *m = a->TmPrevRot; a->TmPrevRot = b->TmPrevRot; b->TmPrevRot = m;
	int t;
	t = a->TmRotCnt; a->TmRotCnt = b->TmRotCnt; b->TmRotCnt = t;
	t = a->TmPosCnt; a->TmPosCnt = b->TmPosCnt; b->TmPosCnt = t;
	t = a->TmScaleCnt; a->TmScaleCnt = b->TmScaleCnt; b->TmScaleCnt = t;
	t = a->TmFrameCnt; a->TmFrameCnt = b->TmFrameCnt; b->TmFrameCnt = t;
	t = a->lFrame; a->lFrame = b->lFrame; b->lFrame = t;
	smFRAME_POS f[OBJ_FRAME_SEARCH_MAX];
	memcpy( f, a->TmRotFrame, sizeof(f) ); memcpy( a->TmRotFrame, b->TmRotFrame, sizeof(f) ); memcpy( b->TmRotFrame, f, sizeof(f) );
	memcpy( f, a->TmPosFrame, sizeof(f) ); memcpy( a->TmPosFrame, b->TmPosFrame, sizeof(f) ); memcpy( b->TmPosFrame, f, sizeof(f) );
	memcpy( f, a->TmScaleFrame, sizeof(f) ); memcpy( a->TmScaleFrame, b->TmScaleFrame, sizeof(f) ); memcpy( b->TmScaleFrame, f, sizeof(f) );
}

// Bone pairs between the character's skeleton and the rider animation
static smPAT3D *PairBody = 0, *PairRider = 0;
static smOBJ3D *PairA[128], *PairB[128];
static int		PairCnt = 0;

static void SwapSkeleton( smPAT3D *body, smPAT3D *rider )
{
	if ( PairBody!=body || PairRider!=rider ) {
		PairBody = body; PairRider = rider; PairCnt = 0;
		for ( int i=0; i<body->nObj3d; i++ ) {
			smOBJ3D *b = rider->GetObjectFromName( body->obj3d[i]->NodeName );
			if ( b && PairCnt<128 ) { PairA[PairCnt] = body->obj3d[i]; PairB[PairCnt] = b; PairCnt++; }
		}
		printf( "[mount] body %d bones, rider %d bones, %d matched\n", body->nObj3d, rider->nObj3d, PairCnt );
	}
	for ( int i=0; i<PairCnt; i++ ) SwapKeys( PairA[i], PairB[i] );

	int t = body->MaxFrame; body->MaxFrame = rider->MaxFrame; rider->MaxFrame = t;
	t = body->TmFrameCnt; body->TmFrameCnt = rider->TmFrameCnt; rider->TmFrameCnt = t;
	smFRAME_POS f[OBJ_FRAME_SEARCH_MAX];
	memcpy( f, body->TmFrame, sizeof(f) ); memcpy( body->TmFrame, rider->TmFrame, sizeof(f) ); memcpy( rider->TmFrame, f, sizeof(f) );
	body->TmLastFrame = -1;
	rider->TmLastFrame = -1;
}

// What smCHAR::Draw had before the rider took over, restored at the end
static struct {
	int					Active;
	smCHAR				*lpChar;
	smPAT3D				*Body;
	smPAT3D				*Rider;
	int					PatFrame;
	SMotionStEndInfo	FrameInfo;
	int					PosiY;
	int					Lift;		// the seat height added to the body (the head has to follow)
	int					RiderFrame;
} Saved;

void Mount_BeginDraw( smCHAR *lpChar )
{
	Saved.Active = FALSE;
	// the page's request, done here in the game loop: loading a file may wait for its download,
	// which the game can only do inside its own loop, not inside a call from the page
	if ( lpChar==lpCurPlayer && MountRequest!=-2 ) { int n = MountRequest; MountRequest = -2; Ride( n ); }
	if ( lpChar==lpCurPlayer && MountRiding>=0 && !MountOwned( MountRiding ) ) Ride( -1 );	// the item left the inventory
	// mine: from /montar. Other players: the index that came with their movement packets
	int n = ( lpChar==lpCurPlayer ) ? MountRiding : lpChar->MountIdx-1;
	if ( n<0 || n>=MOUNT_COUNT || !lpChar->Pattern || !lpChar->Pattern->TmParent ) return;
	if ( !lpChar->MotionInfo || lpChar->MotionInfo->State==CHRMOTION_STATE_DEAD ) return;
	if ( !LoadMount( n ) ) { if ( lpChar==lpCurPlayer ) MountRiding = -1; else lpChar->MountIdx = 0; return; }
	MOUNT_INFO *mi = &MountList[n];
	MOUNT_RES *r = &MountRes[n];

	// moving or standing still
	int state = lpChar->MotionInfo->State;
	int running = ( state==CHRMOTION_STATE_WALK || state==CHRMOTION_STATE_RUN );

	int ms, me, rs, re;
	if ( running ) Clip( r->Bone, mi->RunStart, mi->RunEnd, &ms, &me );
	else Clip( r->Bone, mi->IdleStart, mi->IdleEnd, &ms, &me );
	int rs2, re2;
	if ( running ) Clip( r->Rider, mi->RiderRunStart, mi->RiderRunEnd, &rs2, &re2 );
	else Clip( r->Rider, mi->RiderIdleStart, mi->RiderIdleEnd, &rs2, &re2 );
	rs = rs2; re = re2;

	// animation time: one frame (160) per 1/70 s, like the characters' motions
	// (per character: the mount and rider clocks live in smCHAR)
	DWORD now = GetCurrentTime();
	int step = lpChar->MountLastTick ? (int)(now-lpChar->MountLastTick)*160*70/1000 : 0;
	if ( step>160*10 ) step = 160*10;
	lpChar->MountLastTick = now;
	if ( running!=lpChar->MountRunning ) { lpChar->MountRunning = running; lpChar->MountFrame = ms; lpChar->RiderFrame = rs; }
	// standing still the mount and the rider hold one pose (no sliding legs, no riding sway);
	// the clocks only run while the player walks or runs
	if ( !running ) step = 0;
	else step = step*( 250 + mi->Speed )/250;		// the legs keep up with the faster walk
	int MountFrame = lpChar->MountFrame + step;
	int RiderFrame = lpChar->RiderFrame + step;
	if ( MountFrame<ms || MountFrame>=me ) MountFrame = ms + ( me>ms ? (MountFrame-ms)%(me-ms) : 0 );
	if ( RiderFrame<rs || RiderFrame>=re ) RiderFrame = rs + ( re>rs ? (RiderFrame-rs)%(re-rs) : 0 );
	if ( MountFrame<ms ) MountFrame = ms;
	if ( RiderFrame<rs ) RiderFrame = rs;
	lpChar->MountFrame = MountFrame;
	lpChar->RiderFrame = RiderFrame;

	// the mount, where the player stands, turned the same way
	POINT3D CameraPosi, CameraAngle, Posi, Angle;
	CameraPosi.x = smCHAR_CameraX; CameraPosi.y = smCHAR_CameraY; CameraPosi.z = smCHAR_CameraZ;
	CameraAngle.x = smCHAR_CameraAngX; CameraAngle.y = smCHAR_CameraAngY; CameraAngle.z = smCHAR_CameraAngZ;
	Posi = lpChar->Pattern->Posi;
	Angle = lpChar->Pattern->Angle;
	r->Mesh->Frame = MountFrame;
	r->Bone->TmLastFrame = -1;
	POINT3D MountAngle = Angle;
	MountAngle.x = ( MountAngle.x + mi->Pitch ) & ANGCLIP;
	MountAngle.y = ( MountAngle.y + mi->Yaw ) & ANGCLIP;
	MountAngle.z = ( MountAngle.z + mi->Roll ) & ANGCLIP;
	r->Mesh->SetPosi( &Posi, &MountAngle );
	r->Mesh->RenderD3D( &CameraPosi, &CameraAngle );

	// attacking, casting, getting hit...: the body keeps its own motion (the rider pose would
	// replace the arms and the weapon); the mount stays under it
	if ( state!=CHRMOTION_STATE_STAND && !running ) return;

	// the body plays the rider animation while it is drawn
	Saved.Active = TRUE;
	Saved.lpChar = lpChar;
	Saved.Body = lpChar->Pattern->TmParent;
	Saved.Rider = r->Rider;
	Saved.PatFrame = lpChar->Pattern->Frame;
	Saved.FrameInfo = lpChar->FrameInfo;
	SwapSkeleton( Saved.Body, r->Rider );
	lpChar->Pattern->Frame = RiderFrame;
	if ( lpChar->Pattern2 ) lpChar->Pattern2->Frame = RiderFrame;
	lpChar->FrameInfo.StartFrame = rs;
	lpChar->FrameInfo.EndFrame = re;
	Saved.Lift = mi->Height<<FLOATNS;
	Saved.RiderFrame = RiderFrame;
	if ( mi->Height ) {
		Posi.y += mi->Height<<FLOATNS;
		lpChar->Pattern->SetPosi( &Posi, &Angle );
	}
}

// The head (Pattern2) is drawn later, from the body's own position: it has to sit on the raised body and play the same frame
int Mount_HeadAdjust( smCHAR *lpChar, int *lpLift, int *lpFrame )
{
	if ( !Saved.Active || Saved.lpChar!=lpChar ) return FALSE;
	*lpLift = Saved.Lift;
	*lpFrame = Saved.RiderFrame;
	return TRUE;
}

void Mount_EndDraw( smCHAR *lpChar )
{
	if ( !Saved.Active || Saved.lpChar!=lpChar ) return;
	Saved.Active = FALSE;
	SwapSkeleton( Saved.Body, Saved.Rider );
	lpChar->Pattern->Frame = Saved.PatFrame;
	lpChar->FrameInfo = Saved.FrameInfo;
}

static int FindMount( const char *szName )
{
	for ( int i=0; i<MOUNT_COUNT; i++ )
		if ( lstrcmpi( szName, MountList[i].szName )==0 ) return i;
	return -1;
}

static void Ride( int n )
{
	if ( n<0 ) {
		MountRiding = -1;
		Say( "> Montaria: voc\xEA desmontou." );
		return;
	}
	if ( !MountOwned( n ) ) {
		Say( "> Montaria: voc\xEA precisa ter o item desta montaria no invent\xE1rio." );
		return;
	}
	if ( MountRes[n].Loaded<0 ) MountRes[n].Loaded = 0;	// try again (a download may have failed)
	if ( !LoadMount( n ) ) {
		Say( "> Montaria: os arquivos desta montaria n\xE3o foram encontrados." );
		return;
	}
	MountRiding = n;
	if ( lpCurPlayer ) { lpCurPlayer->MountLastTick = 0; lpCurPlayer->MountRunning = -1; }
	char szBuff[128];
	wsprintf( szBuff, "> Montaria: voc\xEA montou no %s. /desmontar para descer.", MountList[n].szName );
	Say( szBuff );
}

int Mount_ChatCommand( char *szMessage )
{
	if ( szMessage[0]!='/' ) return FALSE;
	char szCmd[64];
	int n = 0;
	char *p = szMessage+1;
	while ( *p && *p!=' ' && n<(int)sizeof(szCmd)-1 ) szCmd[n++] = *p++;
	szCmd[n] = 0;
	while ( *p==' ' ) p++;

	if ( lstrcmpi( szCmd, "desmontar" )==0 ) { Ride( -1 ); return TRUE; }
	if ( lstrcmpi( szCmd, "montajuste" )==0 ) {		// tuning: /montajuste yaw pitch roll altura (4096 = a full turn)
		int a=0, b=0, c=0, d=0;
		if ( MountRiding>=0 && sscanf( p, "%d %d %d %d", &a, &b, &c, &d )==4 ) {
			MountList[MountRiding].Yaw = a; MountList[MountRiding].Pitch = b;
			MountList[MountRiding].Roll = c; MountList[MountRiding].Height = d;
			printf( "[mount] adjust %s: yaw %d pitch %d roll %d height %d\n", MountList[MountRiding].szName, a, b, c, d );
		}
		return TRUE;
	}
	if ( lstrcmpi( szCmd, "montar" )!=0 ) return FALSE;

	if ( !*p ) {
		if ( MountRiding>=0 ) Ride( -1 );
		else Ride( 0 );
		return TRUE;
	}
	int m = FindMount( p );
	if ( m<0 ) {
		char szBuff[256];
		lstrcpy( szBuff, "> Montarias:" );
		for ( int i=0; i<MOUNT_COUNT; i++ ) { lstrcat( szBuff, " " ); lstrcat( szBuff, MountList[i].szName ); }
		Say( szBuff );
		return TRUE;
	}
	Ride( m );
	return TRUE;
}

#ifdef PT_WEB
// The page: ride mount n (0..), -1 to get off.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Mount( int n )
{
	if ( n>=MOUNT_COUNT ) return;
	MountRequest = n<0 ? -1 : n;
}
#endif
