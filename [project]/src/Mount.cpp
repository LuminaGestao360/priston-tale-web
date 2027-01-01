// Mount.cpp - montarias: see Mount.h.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "field.h"
#include "netplay.h"
#include "Mount.h"
#include "modelload.h"
#include "Aparencia.h"
#include "MontariaPintura.h"
#include "record.h"
#include "sinbaram\\sinLinkHeader.h"
#include "hobaram\\holinkheader.h"
#include "hobaram\\HoNewParticleLinkHeader.h"

#ifdef PT_WEB
#include <emscripten.h>
#endif

#include <stdio.h>

extern int smCHAR_CameraX, smCHAR_CameraY, smCHAR_CameraZ;
extern int smCHAR_CameraAngX, smCHAR_CameraAngY, smCHAR_CameraAngZ;

// What each mount does for its rider. Comfort only (the owner's rule, loja.md): nothing here raises damage or
// defence, and any attack gets the player off the mount. On every mount running costs no stamina.
enum {
	MP_GALLOP,		// speeds up while it keeps running: +60 after 6 s
	MP_NAP,			// standing still: mana 3x
	MP_PARTY,		// life and mana 1.5x
	MP_MANA,		// mana 2x
	MP_ICE,			// cold and slowing do not hold it back
	MP_POUNCE,		// +90 in the first 3 s of a run, ready again after 10 s
	MP_GLIDE,		// lands on its feet from any height
	MP_FRIENDS,		// a party member on the screen: life and mana 2x
	MP_CARGO,		// runs even over the weight limit
	MP_HOP,			// +80 for 1 s in every 3 s of running
	MP_BREATH,		// running: life 3x
	MP_TURBO,		// speeds up while it keeps running: +90 after 6 s
	MP_SHELL,		// standing still: life 4x
	MP_NIGHT,		// +60 at night
};

// One mount: its model, the rider animation, and the clips (in frames, x160 in the files).
struct MOUNT_INFO {
	const char	*szName;		// chat name (Portuguese)
	const char	*szModel;		// char\mount\<folder>\<model> (.smd mesh, .smb skeleton)
	const char	*szRider;		// char\mount\rider\<rider> (.smb)
	int			IdleStart, IdleEnd;		// mount clips
	int			RunStart, RunEnd;
	int			RiderIdleStart, RiderIdleEnd;
	int			RiderRunStart, RiderRunEnd;
	int			Scale;			// the mount's size (fONE: as in the file)
	int			SeatFront, SeatUp;		// the rider moved on the back (model units)
	const char	*szSeatBone;	// a rider borrowed from another mount follows this bone of the mount (0: its own rider)
	int			Yaw;			// the mount turned against the rider (4096 = a full turn)
	int			Stride;			// ground under one run frame, tenths of a unit, so the feet do not slide (0: no feet on the ground)
	int			Speed;			// bonus walking speed while riding (MoveSpeed 250..330 is normal)
	DWORD		ItemCode;		// the item in the inventory that gives the mount
	int			Power;			// MP_
	const char	*szEffect;		// effect\particle\script\<this>.part, left behind while running
	const char	*szPower;		// Power in words, for the chat
};

#define MNT( m )	"char\\mount\\" m
#define RDR( r )	"char\\mount\\rider\\" r "-rider"

// Clips, sizes, seats and strides measured in the model files: montarias.md
static MOUNT_INFO MountList[] = {
	{ "cavalo", MNT( "horse\\horse" ), RDR( "horse" ),	0,132, 134,150, 0,132, 134,150,	256, 0,0, 0, 0, 65,	100, sinSP1|sin80,
		MP_GALLOP, "MontariaCavalo", "Galope: quanto mais voc\xEA corre sem parar, mais r\xE1pido ele fica." },
	{ "galinha", MNT( "chicken\\chicken" ), RDR( "chicken" ),	0,57, 59,77, 0,57, 59,77,	256, 0,0, 0, 2048, 65,	80, sinSP1|sin87,
		MP_NAP, "MontariaGalinha", "Soneca: parado, a sua mana volta 3 vezes mais r\xE1pido." },
	{ "festival", MNT( "festivalmonster\\festivalmonster" ), RDR( "icemonster" ),	0,109, 111,147, 0,109, 111,147,	179, -18,0, 0, 2048, 140,	100, sinSP1|sin88,
		MP_PARTY, "MontariaFestival", "Festa: vida e mana voltam 50% mais r\xE1pido." },
	{ "hopy", MNT( "hopy\\hopy" ), RDR( "hopy" ),	0,94, 97,123, 0,94, 97,123,	256, 0,0, 0, 2048, 0,	100, sinSP1|sin89,
		MP_MANA, "MontariaHopy", "Magia antiga: a mana volta 2 vezes mais r\xE1pido." },
	{ "gelo", MNT( "icemonster\\icemonster" ), RDR( "icemonster" ),	0,109, 111,147, 0,109, 111,147,	179, -18,0, 0, 2048, 140,	110, sinSP1|sin90,
		MP_ICE, "MontariaGelo", "Sangue frio: gelo e lentid\xE3o n\xE3o seguram voc\xEA." },
	{ "tigre", MNT( "icetiger\\icetiger" ), RDR( "tiger" ),	0,132, 134,150, 0,132, 134,150,	256, 0,0, 0, 0, 90,	130, sinSP1|sin91,
		MP_POUNCE, "MontariaTigre", "Bote: dispara nos 3 primeiros segundos da corrida (volta em 10 s)." },
	{ "dragao", MNT( "lanlong\\lanlong" ), RDR( "horse" ),	0,35, 0,35, 4,39, 134,150,	205, -2,24, "Bip01 14", 0, 0,	160, sinSP1|sin92,
		MP_GLIDE, "MontariaDragao", "Planar: voc\xEA pousa de p\xE9 de qualquer altura." },
	{ "mtt", MNT( "mtt\\mtt" ), RDR( "mtt" ),	37,86, 0,36, 37,86, 0,36,	256, 0,0, 0, 2048, 0,	140, sinSP1|sin93,
		MP_FRIENDS, "MontariaMtt", "Companheiro: com algu\xE9m do grupo por perto, vida e mana voltam 2 vezes mais r\xE1pido." },
	{ "porco", MNT( "piggy\\piggy" ), RDR( "horse" ),	17,58, 0,16, 0,41, 134,150,	256, 4,5, "Bip01 18_Baked", 2048, 50,	100, sinSP1|sin94,
		MP_CARGO, "MontariaPorco", "Carregador: corre mesmo com peso acima do limite." },
	{ "coelho", MNT( "rabbie\\rabbie" ), RDR( "horse" ),	16,105, 107,122, 40,129, 134,150,	256, 8,3, "Bip01 07", 2048, 0,	110, sinSP1|sin95,
		MP_HOP, "MontariaCoelho", "Salto: um impulso de velocidade a cada 3 segundos de corrida." },
	{ "rena", MNT( "snowdeer\\snowdeer" ), RDR( "horse" ),	0,132, 134,150, 0,132, 134,150,	256, 0,0, 0, 0, 60,	120, sinSP1|sin96,
		MP_BREATH, "MontariaRena", "F\xF4lego do inverno: correndo, a sua vida volta 3 vezes mais r\xE1pido." },
	{ "moto", MNT( "steam\\motobike" ), RDR( "motobike" ),	0,49, 0,49, 0,49, 0,49,	256, 0,0, 0, 2048, 0,	150, sinSP1|sin97,
		MP_TURBO, "MontariaMoto", "Turbo: acelera at\xE9 virar a montaria mais veloz de todas." },
	{ "tartaruga", MNT( "turtle\\turtle" ), RDR( "turtle" ),	0,127, 129,144, 0,127, 129,144,	205, 0,0, 0, 2048, 43,	70, sinSP1|sin98,
		MP_SHELL, "MontariaTartaruga", "Casco: parado, a sua vida volta 4 vezes mais r\xE1pido." },
	{ "lobo", MNT( "wolf\\ll_blackwolf" ), RDR( "wolf" ),	0,132, 134,150, 0,132, 134,150,	256, 0,0, 0, 2048, 90,	130, sinSP1|sin84,
		MP_NIGHT, "MontariaLobo", "Ca\xE7" "ador noturno: corre mais durante a noite." },
};
#define MOUNT_COUNT		( (int)(sizeof(MountList)/sizeof(MountList[0])) )

// Loaded models, per mount
struct MOUNT_RES {
	int			Loaded;			// 0 not tried, 1 ok, -1 failed
	int			Asked;			// somebody rides it: to be loaded
	smPAT3D		*Bone;			// mount skeleton + motion
	smPAT3D		*Mesh;			// mount mesh (physique on Bone)
	smPAT3D		*Rider;			// rider skeleton + motion (Bip01, like the characters)
	int			Lift;			// how much higher than on foot the rider sits (fONE): name and click area
};
static MOUNT_RES MountRes[ sizeof(MountList)/sizeof(MountList[0]) ];

static int	MountRiding = -1;		// MountList index, -1 none
static int	MountLast = 0;			// the last one ridden: /montar with no name
static int	MountPending = -1;		// he asked for this one and its model is on its way: he gets on when it is here
static int	PendingQuiet = FALSE;	// and nothing is written about it
static int	MountRequest = -2;		// from the page: ride this one on the next frame (-1 get off, -2 none)

// The cromas, in the order of MountList: the one chosen for each mount, kept in the character's save (record.h), and the
// ones the account bought (a bit for each), which the server tells as he comes into the world (SrcServer\Cromas.cpp).
#define MOUNT_SAVED		16				// room in the save
static BYTE	CromaOf[MOUNT_SAVED];
static BYTE	CromaHas[MOUNT_SAVED];
static DWORD MountMine = 0;				// the mounts the account has (a bit for each), told by the server too
static int	MountMineKnown = FALSE;		// a server from before the collection says nothing: the item in the bag is enough
static int	CromaRequest = 0;			// from the page: 1+croma|mount<<8 (0 none)

static int	AutoMount = 0;				// the page's choice: gets on by itself on a long run
static int	AutoHeld = FALSE;			// he got off by his own will: not again before a fight

static void Ride( int n, int Quiet=FALSE );
static void Toggle();
#ifdef PT_WEB
void Mount_TellPage();
#endif

// The item of the mount is in the inventory, on either page.
static int MountInBag( int n )
{
	DWORD code = MountList[n].ItemCode;
	for ( int i=0; i<INVENTORY_MAXITEM; i++ ) {
		if ( cInvenTory.InvenItem[i].Flag && cInvenTory.InvenItem[i].sItemInfo.CODE==code ) return TRUE;
		// the other page of the bag: the two change places when he turns it
		if ( i<80 && cInvenTory.InvenItemTemp[i].Flag && cInvenTory.InvenItemTemp[i].sItemInfo.CODE==code ) return TRUE;
	}
	return MouseItem.Flag && MouseItem.sItemInfo.CODE==code;		// being moved in the bag
}

// The mounts are a collection of the account (montarias.md): the item is used once, and where it was does not matter any more.
static int MountOwned( int n )
{
	if ( n<0 || n>=MOUNT_COUNT || !MountList[n].ItemCode ) return FALSE;
#ifdef PT_MOUNT_NOITEM
	return TRUE;		// test build only
#endif
	return MountMineKnown ? ( MountMine>>n )&1 : MountInBag( n );
}

DWORD Mount_ItemCode( int n )
{
	return n>=0 && n<MOUNT_COUNT ? MountList[n].ItemCode : 0;
}

// Right-click on a mount item in the inventory (sinInvenTory.cpp): ride it, or get off if it is the one ridden.
// One that is not in the collection yet: the page asks if it is to be kept.
int Mount_ItemUse( DWORD dwCode )
{
	for ( int i=0; i<MOUNT_COUNT; i++ ) {
		if ( MountList[i].ItemCode!=dwCode ) continue;
#ifdef PT_WEB
		if ( MountMineKnown && !MountOwned( i ) ) {
			EM_ASM( { var f = Module['ptMountItem']; if ( f ) try { f( $0 ); } catch ( e ) {} }, i );
			return TRUE;
		}
#endif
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

int Mount_KeepItem( DWORD dwCode )
{
	if ( !Mount_IsItem( dwCode ) ) return FALSE;
	cMessageBox.ShowMessageEvent( (char *)"Montaria n\343o se vende nem se joga fora" );
	return TRUE;
}

static int CromaOpen( int n, int Croma )
{
	return n>=0 && n<MOUNT_SAVED && Croma>=0 && Croma<=CROMA_MAX && ( !Croma || ( CromaHas[n]>>Croma )&1 );
}

int Mount_Croma()
{
	return MountRiding>=0 && MountRiding<MOUNT_SAVED && CromaOpen( MountRiding, CromaOf[MountRiding] ) ? CromaOf[MountRiding] : 0;
}

// #PTDAILY|MC|S|gems|prices|bits of each mount, by comma
// #PTDAILY|MC|M|bits of the mounts the account has
void Mount_CromasLine( const char *szLine )
{
	if ( !strncmp( szLine, "#PTDAILY|MC|M|", 14 ) ) {
		DWORD mine = (DWORD)strtoul( szLine+14, 0, 10 );
		int more = MountMineKnown && ( mine & ~MountMine );		// one was just kept: its item has left the bag
		MountMine = mine;
		MountMineKnown = TRUE;
		if ( more ) SaveGameData();
		return;
	}
	if ( strncmp( szLine, "#PTDAILY|MC|S|", 14 ) ) return;
	const char *p = strchr( szLine+14, '|' );
	if ( p ) p = strchr( p+1, '|' );
	memset( CromaHas, 0, sizeof(CromaHas) );
	for ( int i=0; p && i<MOUNT_SAVED; i++, p = strchr( p, ',' ) ) CromaHas[i] = (BYTE)atoi( ++p );
}

void Mount_Record( sGAME_SAVE_INFO *lpSave )
{
	memset( lpSave->dwMount_Croma, 0, sizeof(lpSave->dwMount_Croma) );
	for ( int i=0; i<MOUNT_SAVED; i++ ) lpSave->dwMount_Croma[i>>3] |= (DWORD)( CromaOf[i]&15 )<<( ( i&7 )*4 );
}

void Mount_Restore( sGAME_SAVE_INFO *lpSave )
{
	for ( int i=0; i<MOUNT_SAVED; i++ ) {
		int c = ( lpSave->dwMount_Croma[i>>3]>>( ( i&7 )*4 ) )&15;
		CromaOf[i] = (BYTE)( c<=CROMA_MAX ? c : 0 );
	}
}

static void Say( const char *szMsg )
{
	char szBuff[256];
	lstrcpyn( szBuff, szMsg, sizeof(szBuff) );
	AddChatBuff( szBuff, 0 );
}

// Where a frame of clip s..e falls inside clip ts..te (all x160)
static int SamePhase( int f, int s, int e, int ts, int te )
{
	return e>s ? ts + (int)( (float)(f-s)*(te-ts)/(e-s) ) : ts;
}

// Puts the rider on this mount, once, in the rider's own keys: body, head, weapons and effects all follow.
// (The files are Z up and face -Y.)
static void SeatRider( MOUNT_INFO *mi, MOUNT_RES *r )
{
	smOBJ3D *root = r->Rider->GetObjectFromName( "Bip01" );
	if ( !root || root->TmPosCnt<=0 ) return;
	smOBJ3D *bone = mi->szSeatBone ? r->Bone->GetObjectFromName( (char *)mi->szSeatBone ) : 0;
	float scale = (float)mi->Scale/fONE;
	float x0 = 0, y0 = 0, z0 = 0;
	if ( bone ) {
		r->Bone->TmLastFrame = -1;
		r->Bone->TmAnimation( mi->IdleStart*160, 0, 0, 0 );
		x0 = bone->TmResult._41; y0 = bone->TmResult._42; z0 = bone->TmResult._43;
	}
	for ( int i=0; i<root->TmPosCnt; i++ ) {
		smTM_POS *p = &root->TmPos[i];
		p->x *= scale; p->y *= scale; p->z *= scale;
		p->y -= mi->SeatFront;
		p->z += mi->SeatUp;
		if ( !bone ) continue;
		int f = p->frame, m;
		if ( f>=mi->RiderRunStart*160 && f<=mi->RiderRunEnd*160 )
			m = SamePhase( f, mi->RiderRunStart*160, mi->RiderRunEnd*160, mi->RunStart*160, mi->RunEnd*160 );
		else if ( f>=mi->RiderIdleStart*160 && f<=mi->RiderIdleEnd*160 )
			m = SamePhase( f, mi->RiderIdleStart*160, mi->RiderIdleEnd*160, mi->IdleStart*160, mi->IdleEnd*160 );
		else continue;
		r->Bone->TmLastFrame = -1;
		r->Bone->TmAnimation( m, 0, 0, 0 );
		float side = mi->Yaw ? -scale : scale;		// a mount turned around: its left and front are the rider's right and back
		p->x += ( bone->TmResult._41-x0 )*side;
		p->y += ( bone->TmResult._42-y0 )*side;
		p->z += ( bone->TmResult._43-z0 )*scale;
	}
	r->Bone->TmLastFrame = -1;
	r->Lift = (int)( ( root->TmPos[0].z-24 )*fONE );		// on foot the hips are 24 over the ground
	if ( r->Lift<0 ) r->Lift = 0;
}

// 1 ready, 0 on its way, -1 its files are missing
static int LoadMount( int n )
{
	MountRes[n].Asked = TRUE;
	return MountRes[n].Loaded;
}

// Once a drawn picture (PtPat_Tick in character.cpp), and only a piece: see modelload.h
void Mount_LoadTick()
{
#ifdef PT_WEB
	Mount_TellPage();
	static PTMODELLOAD Load;
	static int Kind = -1;
	if ( Kind<0 ) {
		for ( int i=0; i<MOUNT_COUNT && Kind<0; i++ ) if ( MountRes[i].Asked && !MountRes[i].Loaded ) Kind = i;
		if ( Kind<0 ) return;
		// straight to the .smb/.smd files: the ASE lookup falls back to text .ASE files we do not ship
		memset( &Load, 0, sizeof(Load) );
		wsprintf( Load.szBone, "%s.smb", MountList[Kind].szModel );
		wsprintf( Load.szMesh, "%s.smd", MountList[Kind].szModel );
		wsprintf( Load.szOther, "%s.smb", MountList[Kind].szRider );
	}
	int done = PtModel_Step( &Load );
	if ( !done ) return;
	MOUNT_RES *r = &MountRes[Kind];
	if ( done<0 ) printf( "[mount] could not read %s\n", MountList[Kind].szModel );
	else {
		r->Bone = Load.Bone; r->Mesh = Load.Mesh; r->Rider = Load.Other;
		SeatRider( &MountList[Kind], r );
	}
	r->Loaded = done;
	Kind = -1;
#endif
}

int Mount_Riding()
{
	return MountRiding;
}

static MOUNT_INFO *Ridden()
{
	return ( MountRiding>=0 && MountRiding<MOUNT_COUNT ) ? &MountList[MountRiding] : 0;
}

static int Has( int power )
{
	return Ridden() && Ridden()->Power==power;
}

// Asked on every game tick the player moves (character.cpp): the times of the current run are kept here.
int Mount_SpeedBonus()
{
	static DWORD Start = 0, Last = 0, Pounce = 0;
	MOUNT_INFO *mi = Ridden();
	if ( !mi ) return 0;
	DWORD now = dwPlayTime;
	if ( now-Last>400 ) {
		Start = now;		// it had stopped
		if ( now-Pounce>10000 ) Pounce = now;
	}
	Last = now;
	int run = (int)( now-Start );
	int ramp = run<6000 ? run : 6000;
	switch ( mi->Power ) {
	case MP_GALLOP:	return mi->Speed + ramp*60/6000;
	case MP_TURBO:	return mi->Speed + ramp*90/6000;
	case MP_POUNCE:	return mi->Speed + ( now-Pounce<3000 ? 90 : 0 );
	case MP_HOP:	return mi->Speed + ( run%3000>=2000 ? 80 : 0 );
	case MP_NIGHT:	return mi->Speed + ( DarkLevel>0 ? 60 : 0 );
	}
	return mi->Speed;
}

int Mount_NoSlow()		{ return Has( MP_ICE ); }
int Mount_SoftFall()	{ return Has( MP_GLIDE ); }
int Mount_Cargo()		{ return Has( MP_CARGO ); }

// The player's recovery per second (sinRegen), changed by the mount
void Mount_Regen( float *lpLife, float *lpMana )
{
	MOUNT_INFO *mi = Ridden();
	if ( !mi || !lpCurPlayer || !lpCurPlayer->MotionInfo ) return;
	int state = lpCurPlayer->MotionInfo->State;
	int stand = state==CHRMOTION_STATE_STAND;
	switch ( mi->Power ) {
	case MP_NAP:	if ( stand ) *lpMana *= 3; break;
	case MP_PARTY:	*lpLife *= 1.5f; *lpMana *= 1.5f; break;
	case MP_MANA:	*lpMana *= 2; break;
	case MP_BREATH:	if ( state==CHRMOTION_STATE_RUN ) *lpLife *= 3; break;
	case MP_SHELL:	if ( stand ) *lpLife *= 4; break;
	case MP_FRIENDS:
		for ( int i=0; i<OTHER_PLAYER_MAX; i++ )
			if ( chrOtherPlayer[i].Flag && chrOtherPlayer[i].PartyFlag ) { *lpLife *= 2; *lpMana *= 2; break; }
		break;
	}
}

// The trails of the running mounts, and of the grown pets (Pet.cpp). One that is not renewed (stopped, got off, out of sight) fades by itself.
#define TRAIL_MAX	16
static struct { const void *lpChar; int Part; DWORD Last; } Trail[TRAIL_MAX];

static void FadeTrails()
{
	for ( int i=0; i<TRAIL_MAX; i++ ) {
		if ( !Trail[i].lpChar || GetCurrentTime()-Trail[i].Last<250 ) continue;
		g_NewParticleMgr.SetStop( Trail[i].Part );
		Trail[i].lpChar = 0;
	}
}

void Mount_DrawTrail( const void *lpChar, const char *szEffect, POINT3D pos )
{
	int slot = -1;
	pos.y += 4*fONE;
	for ( int i=0; i<TRAIL_MAX; i++ ) {
		if ( Trail[i].lpChar==lpChar ) { slot = i; break; }
		if ( !Trail[i].lpChar && slot<0 ) slot = i;
	}
	if ( slot<0 ) return;
	if ( Trail[slot].lpChar!=lpChar || !g_NewParticleMgr.GetRunning( Trail[slot].Part ) ) {
		Trail[slot].Part = g_NewParticleMgr.Start( (char *)szEffect, pos );
		if ( Trail[slot].Part<0 ) { Trail[slot].lpChar = 0; return; }
		Trail[slot].lpChar = lpChar;
	}
	Trail[slot].Last = GetCurrentTime();
	D3DVECTOR v;
	v.x = (float)pos.x; v.y = (float)pos.y; v.z = (float)pos.z;
	g_NewParticleMgr.SetPos( Trail[slot].Part, v );		// what was already left behind stays where it is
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

// The Martial Artist's skeleton (m8.smb) keeps each bone's resting place in the world, not from its parent as the
// others do, and its left thigh hangs from the pelvis, not from the spine. On foot nobody sees it, as every bone has
// keys; the rider's animation has keys only for the bones that move, so the body was torn apart. While riding, its
// bones rest and hang like the rider's (montarias.md).
#define REST_WRONG	(10*fONE)		// the other classes differ by less than 5, and only in the places of the sheathed weapons
struct REST { smOBJ3D *Bone, *Parent; smMATRIX Rotate; int x, y, z; };
static REST		PairRest[128];
static int		RestCnt = 0;

static int SortPlace( smPAT3D *pat, smOBJ3D *bone )
{
	for ( int i=0; i<pat->nObj3d; i++ ) if ( pat->obj3d[pat->TmSort[i]]==bone ) return i;
	return -1;
}

static void FindRests( smPAT3D *body )
{
	int wrong = FALSE;
	RestCnt = 0;
	for ( int i=0; i<PairCnt; i++ ) {
		smOBJ3D *a = PairA[i];
		REST *t = &PairRest[i];
		t->Bone = a;
		t->Parent = a->pParent;
		if ( !a->pParent ) { t->Rotate = a->TmRotate; t->x = a->px; t->y = a->py; t->z = a->pz; continue; }
		smOBJ3D *up = PairB[i]->pParent ? body->GetObjectFromName( PairB[i]->pParent->NodeName ) : 0;
		if ( up && SortPlace( body, up )<SortPlace( body, a ) ) t->Parent = up;		// moved before its child
		smMatrixMult( t->Rotate, a->Tm, t->Parent->TmInvert );
		t->x = t->Rotate._41; t->y = t->Rotate._42; t->z = t->Rotate._43;
		t->Rotate._41 = t->Rotate._42 = t->Rotate._43 = 0;
		if ( abs( t->x-a->px )>REST_WRONG || abs( t->y-a->py )>REST_WRONG || abs( t->z-a->pz )>REST_WRONG ) wrong = TRUE;
	}
	if ( wrong ) RestCnt = PairCnt;
}

// Called twice, like SwapKeys: the second time puts back what was there
static void SwapRests()
{
	for ( int i=0; i<RestCnt; i++ ) {
		REST *t = &PairRest[i];
		smOBJ3D *a = t->Bone;
		smOBJ3D *p = a->pParent; a->pParent = t->Parent; t->Parent = p;
		smMATRIX m = a->TmRotate; a->TmRotate = t->Rotate; t->Rotate = m;
		int v;
		v = a->px; a->px = t->x; t->x = v;
		v = a->py; a->py = t->y; t->y = v;
		v = a->pz; a->pz = t->z; t->z = v;
	}
}

static void SwapSkeleton( smPAT3D *body, smPAT3D *rider )
{
	if ( PairBody!=body || PairRider!=rider ) {
		PairBody = body; PairRider = rider; PairCnt = 0;
		for ( int i=0; i<body->nObj3d; i++ ) {
			smOBJ3D *b = rider->GetObjectFromName( body->obj3d[i]->NodeName );
			if ( b && PairCnt<128 ) { PairA[PairCnt] = body->obj3d[i]; PairB[PairCnt] = b; PairCnt++; }
		}
		FindRests( body );
	}
	for ( int i=0; i<PairCnt; i++ ) SwapKeys( PairA[i], PairB[i] );
	SwapRests();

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
	int					RiderFrame;
} Saved;

// Any attack or skill gets the player off: nobody fights from the saddle.
static int Fighting( int state )
{
	return state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_HAMMER;
}

// Run frames per second x160, from the speed over the ground, so the feet do not slide
static int RunRate( smCHAR *lpChar, MOUNT_INFO *mi, int state )
{
	// others' packets do not carry the mount's bonus
	int move = lpChar==lpCurPlayer ? lpChar->MoveSpeed : 270+mi->Speed;
	// character.cpp: MoveAngle2 of (MoveSpeed*460)>>8 running, MoveSpeed walking in town, (MoveSpeed*180)>>8 in the field;
	// 70 ticks a second, positions in 1/256
	int k = state==CHRMOTION_STATE_RUN ? 460 : lpChar->OnStageFieldState==FIELD_STATE_VILLAGE ? 256 : 180;
	float ground = move*k/256.f*70/256;			// units per second
	float fps = mi->Stride ? ground*10*fONE/( (float)mi->Stride*mi->Scale ) : 35*ground/172;		// 172: an ordinary run
	if ( fps<10 ) fps = 10;
	if ( fps>70 ) fps = 70;
	return (int)( fps*160 );
}

// "Montar sozinho": after 3 seconds of running, 8 after the last blow
static void AutoRide( int state )
{
	static DWORD Fought = 0, Stopped = 0;
	DWORD now = GetCurrentTime();
	if ( Fighting( state ) ) { Fought = now; AutoHeld = FALSE; }
	if ( state!=CHRMOTION_STATE_RUN ) Stopped = now;
	if ( !AutoMount || AutoHeld || MountRiding>=0 || MountPending>=0 || now-Stopped<3000 || now-Fought<8000 ) return;
	int m = MountLast;
	for ( int i=0; i<MOUNT_COUNT && !MountOwned( m ); i++ ) m = i;
	Stopped = now;			// at most one try in 3 seconds
	if ( MountOwned( m ) && MountRes[m].Loaded>=0 ) Ride( m, TRUE );
}

void Mount_BeginDraw( smCHAR *lpChar )
{
	Saved.Active = FALSE;
	int state = lpChar->MotionInfo ? lpChar->MotionInfo->State : 0;
	if ( lpChar==lpCurPlayer ) {
		FadeTrails();
		// the page's request, done here in the game loop: loading a file may wait for its download,
		// which the game can only do inside its own loop, not inside a call from the page
		if ( MountRequest!=-2 ) { int n = MountRequest; MountRequest = -2; if ( n==-3 ) Toggle(); else Ride( n ); AutoHeld = MountRiding<0 && MountPending<0; }
		if ( CromaRequest ) {
			int n = CromaRequest>>8, c = ( CromaRequest&255 )-1;
			CromaRequest = 0;
			if ( n<MOUNT_COUNT && CromaOpen( n, c ) && CromaOf[n]!=c ) { CromaOf[n] = (BYTE)c; SaveGameData(); }
		}
		AutoRide( state );
		if ( MountPending>=0 && MountRes[MountPending].Loaded ) Ride( MountPending, PendingQuiet );
		if ( MountRiding>=0 && ( !MountOwned( MountRiding ) || Fighting( state ) || state==CHRMOTION_STATE_DEAD ) ) Ride( -1, AutoMount );
	}
	// mine: from /montar. Other players: the index that came with their movement packets
	int n = ( lpChar==lpCurPlayer ) ? MountRiding : lpChar->MountIdx-1;
	if ( n<0 || n>=MOUNT_COUNT || !lpChar->Pattern || !lpChar->Pattern->TmParent ||
		!lpChar->MotionInfo || Fighting( state ) || state==CHRMOTION_STATE_DEAD ) { lpChar->MountRunning = -1; return; }
	int here = LoadMount( n );
	if ( here<=0 ) {				// on foot until it is here
		lpChar->MountRunning = -1;
		if ( here<0 ) { if ( lpChar==lpCurPlayer ) MountRiding = -1; else lpChar->MountIdx = 0; }
		return;
	}
	MOUNT_INFO *mi = &MountList[n];
	MOUNT_RES *r = &MountRes[n];

	int running = ( state==CHRMOTION_STATE_WALK || state==CHRMOTION_STATE_RUN );
	int ms = ( running ? mi->RunStart : mi->IdleStart )*160;
	int me = ( running ? mi->RunEnd : mi->IdleEnd )*160;
	int rs = ( running ? mi->RiderRunStart : mi->RiderIdleStart )*160;
	int re = ( running ? mi->RiderRunEnd : mi->RiderIdleEnd )*160;

	POINT3D CameraPosi, CameraAngle, Posi, Angle;
	CameraPosi.x = smCHAR_CameraX; CameraPosi.y = smCHAR_CameraY; CameraPosi.z = smCHAR_CameraZ;
	CameraAngle.x = smCHAR_CameraAngX; CameraAngle.y = smCHAR_CameraAngY; CameraAngle.z = smCHAR_CameraAngZ;
	Posi = lpChar->Pattern->Posi;
	Angle = lpChar->Pattern->Angle;

	// the mount's clock (kept in smCHAR); the rider is always at the same point of its own clip
	DWORD now = GetCurrentTime();
	int dt = (int)( now-lpChar->MountLastTick );
	if ( dt<0 || dt>100 ) dt = 100;
	lpChar->MountLastTick = now;
	if ( running!=lpChar->MountRunning ) {
		if ( lpChar->MountRunning==-1 ) g_NewParticleMgr.Start( "MontariaMontar", Posi );		// just got on
		lpChar->MountRunning = running;
		lpChar->MountFrame = ms;
	}
	else lpChar->MountFrame += dt*( running ? RunRate( lpChar, mi, state ) : 35*160 )/1000;
	if ( lpChar->MountFrame<ms || lpChar->MountFrame>=me ) lpChar->MountFrame = ms + abs( lpChar->MountFrame-ms )%( me-ms );
	lpChar->RiderFrame = SamePhase( lpChar->MountFrame, ms, me, rs, re );
	int RiderFrame = lpChar->RiderFrame;
	if ( running ) Mount_DrawTrail( lpChar, mi->szEffect, Posi );

	// the mount, where the player stands, turned the same way
	r->Mesh->Frame = lpChar->MountFrame;
	r->Bone->TmLastFrame = -1;
	POINT3D MountAngle = Angle;
	MountAngle.y = ( MountAngle.y + mi->Yaw ) & ANGCLIP;
	r->Mesh->SetPosi( &Posi, &MountAngle );
	int OldScale = smRender.ObjectVertexScale;
	smRender.ObjectVertexScale = mi->Scale;
	PtCroma_Begin( r->Mesh->smMaterialGroup, n, lpChar==lpCurPlayer ? Mount_Croma() : lpChar->MountCroma );
	r->Mesh->RenderD3D( &CameraPosi, &CameraAngle );
	PtLook_End();
	smRender.ObjectVertexScale = OldScale;

	// the body plays the rider animation while it is drawn (also when hit, drinking a potion...)
	Saved.Active = TRUE;
	Saved.lpChar = lpChar;
	Saved.Body = lpChar->Pattern->TmParent;
	Saved.Rider = r->Rider;
	Saved.PatFrame = lpChar->Pattern->Frame;
	Saved.FrameInfo = lpChar->FrameInfo;
	Saved.RiderFrame = RiderFrame;
	SwapSkeleton( Saved.Body, r->Rider );
	lpChar->Pattern->Frame = RiderFrame;
	if ( lpChar->Pattern2 ) lpChar->Pattern2->Frame = RiderFrame;
	lpChar->FrameInfo.StartFrame = rs;
	lpChar->FrameInfo.EndFrame = re;
}

// How much higher the name and the click area go (fONE)
int Mount_Lift( smCHAR *lpChar )
{
	int n = ( lpChar==lpCurPlayer ) ? MountRiding : lpChar->MountIdx-1;
	return ( n>=0 && n<MOUNT_COUNT && lpChar->MountRunning>=0 && MountRes[n].Loaded>0 ) ? MountRes[n].Lift : 0;
}

// The head (Pattern2) is drawn later: it has to play the same frame. -1: not riding
int Mount_HeadFrame( smCHAR *lpChar )
{
	return ( Saved.Active && Saved.lpChar==lpChar ) ? Saved.RiderFrame : -1;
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

static void Ride( int n, int Quiet )
{
	MountPending = -1;
	if ( n<0 ) {
		if ( MountRiding<0 ) return;
		MountRiding = -1;
		if ( !Quiet ) Say( "> Montaria: voc\xEA desmontou." );
		return;
	}
	if ( !MountOwned( n ) ) {
		Say( MountMineKnown && MountInBag( n ) ? "> Montaria: o item est\xE1 na sua bolsa. Abra a janela Montaria e guarde na cole\xE7\xE3o para montar."
			: "> Montaria: voc\xEA ainda n\xE3o tem esta montaria." );
		return;
	}
	MountLast = n;
	int here = LoadMount( n );
	if ( here<0 ) {
		MountRes[n].Loaded = MountRes[n].Asked = 0;		// tried again the next time (a download may have failed)
		Say( "> Montaria: os arquivos desta montaria n\xE3o foram encontrados." );
		return;
	}
	if ( !here ) { MountPending = n; PendingQuiet = Quiet; return; }
	MountRiding = n;
	if ( lpCurPlayer ) { lpCurPlayer->MountLastTick = 0; lpCurPlayer->MountRunning = -1; }
	if ( Quiet ) return;
	char szBuff[256];
	wsprintf( szBuff, "> %s", MountList[n].szPower );
	Say( szBuff );
	Say( "> Montado voc\xEA corre sem gastar vigor. Atacar ou usar skill faz descer." );
}

// Gets on the chosen one (the last ridden, or picked in the page's window), or off
static void Toggle()
{
	if ( MountRiding>=0 || MountPending>=0 ) { Ride( -1 ); return; }
	int m = MountLast;
	for ( int i=0; i<MOUNT_COUNT && !MountOwned( m ); i++ ) m = i;		// the first one he has
	Ride( m );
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

	if ( lstrcmpi( szCmd, "desmontar" )==0 ) { Ride( -1 ); AutoHeld = TRUE; return TRUE; }
	if ( lstrcmpi( szCmd, "montar" )!=0 ) return FALSE;

	if ( !*p ) {
		Toggle();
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
// The page: ride mount n (0..), -1 to get off, -3 the shortcut: on the chosen one, or off
#define MOUNT_TOGGLE	-3
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Mount( int n )
{
	if ( n>=MOUNT_COUNT ) return;
	MountRequest = n==MOUNT_TOGGLE ? n : n<0 ? -1 : n;
}
// The page: this is the one the shortcut rides, without getting on it now
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_MountPick( int n )
{
	if ( n>=0 && n<MOUNT_COUNT ) MountLast = n;
}

// The page: this mount in this croma (0 the original colours). One that he has not bought changes nothing
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_MountCroma( int n, int croma )
{
	if ( n>=0 && n<MOUNT_COUNT && croma>=0 && croma<=CROMA_MAX ) CromaRequest = ( n<<8 )|( croma+1 );
}
// The page: gets on by itself on a long run, or not
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_MountAuto( int on )
{
	AutoMount = on!=0;
	AutoHeld = FALSE;
}

// Tells the page, when it changes: Module.ptMount = { riding, chosen, owned (one bit each), bag: the ones
// whose item is in the bag and he does not have (one bit each), kept: the server has the collection, cromas: the one each mount wears,
// bought: the ones he has of each (one bit each) }, and Module.ptMountChanged()
void Mount_TellPage()
{
	static int told[5] = { -9, -9, -9, -9, -9 };
	static BYTE toldCroma[MOUNT_SAVED], toldHas[MOUNT_SAVED];
	static DWORD last = 0;
	if ( GetCurrentTime()-last<200 ) return;
	last = GetCurrentTime();
	int owned = 0, bag = 0;
	for ( int i=0; i<MOUNT_COUNT; i++ ) {
		if ( MountOwned( i ) ) owned |= 1<<i;
		else if ( MountInBag( i ) ) bag |= 1<<i;
	}
	if ( told[0]==MountRiding && told[1]==MountLast && told[2]==owned && told[3]==bag && told[4]==MountMineKnown &&
		!memcmp( toldCroma, CromaOf, sizeof(CromaOf) ) && !memcmp( toldHas, CromaHas, sizeof(CromaHas) ) ) return;
	told[0] = MountRiding; told[1] = MountLast; told[2] = owned; told[3] = bag; told[4] = MountMineKnown;
	memcpy( toldCroma, CromaOf, sizeof(CromaOf) ); memcpy( toldHas, CromaHas, sizeof(CromaHas) );
	EM_ASM( {
		var o = {}; var i;
		o.riding = $0; o.chosen = $1; o.owned = $2; o.bag = $6; o.kept = $7;
		o.cromas = Array(); o.bought = Array();
		for ( i = 0; i<$3; i++ ) { var b = HEAPU8[$5+i]; o.bought.push( b ); o.cromas.push( ( b>>HEAPU8[$4+i] )&1 ? HEAPU8[$4+i] : 0 ); }
		Module['ptMount'] = o; var f = Module['ptMountChanged']; if ( f ) try { f( o ); } catch ( e ) {} },
		MountRiding, MountLast, owned, MOUNT_COUNT, CromaOf, CromaHas, bag, MountMineKnown );
}
#endif
