// Caminho.cpp - see Caminho.h
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "field.h"
#include "Caminho.h"
#include "smlib3d\\smGeosub.h"
#include <vector>
#include <unordered_map>
#include <math.h>
#ifdef PT_WEB
#include <emscripten.h>
#endif

extern int Stage_StepHeight;		// smStage3d.cpp

static double NowMs()
{
#ifdef PT_WEB
	return emscripten_get_now();
#else
	return (double)GetTickCount();
#endif
}

// ---------------------------------------------------------------------------------------------
// smSTAGE3D::CheckNextMove, faster: the faces around each place are kept, without those that never matter, each with
// its box, and a face that a step cannot touch is not tested. The tests of a near one are the game's own. It has to give the
// same answers: tools/viagem compares the two over every map.
// ---------------------------------------------------------------------------------------------
struct sCAM_FACE {
	smSTAGE_FACE *lpFace;
	int x0, x1, z0, z1;		// box, with the slack of the roundings of GetPolyHeight
	int y0, y1;
	char Solid, Floor;
};
struct sCAM_STAGE {
	smSTAGE3D *lpStage;
	smSTAGE_FACE *lpFaces;	// another map may be loaded at the same address
	int nFace;
	std::unordered_map<int, std::vector<sCAM_FACE> > Area;
};
static sCAM_STAGE CamStage[2];

static void StageSync()
{
	for ( int s=0; s<2; s++ ) {
		smSTAGE3D *p = smGameStage[s];
		if ( CamStage[s].lpStage==p && ( !p || ( CamStage[s].lpFaces==p->Face && CamStage[s].nFace==p->nFace ) ) ) continue;
		CamStage[s].lpStage = p;
		CamStage[s].lpFaces = p ? p->Face : 0;
		CamStage[s].nFace = p ? p->nFace : 0;
		CamStage[s].Area.clear();
	}
}

// The faces of the four areas that CheckNextMove looks at from there
static std::vector<sCAM_FACE> &AreaOf( int s, int x, int z )
{
	smSTAGE3D *p = CamStage[s].lpStage;
	int ax = ( ( x-fONE*64 )>>( FLOATNS+6 ) )&0xFF, az = ( ( z-fONE*64 )>>( FLOATNS+6 ) )&0xFF;
	auto it = CamStage[s].Area.find( ax*256+az );
	if ( it!=CamStage[s].Area.end() ) return it->second;
	std::vector<sCAM_FACE> &v = CamStage[s].Area[ax*256+az];
	int Sum = ++p->CalcSumCount;
	for ( int i=0; i<4; i++ ) {
		smAREA_INDEX *lpArea = p->StageArea[ ( ax+( i>>1 ) )&0xFF ][ ( az+( i&1 ) )&0xFF ];
		if ( !lpArea ) continue;
		for ( int k=1; k<=(int)lpArea[0]; k++ ) {
			smSTAGE_FACE *f = &p->Face[ lpArea[k] ];
			if ( f->CalcSum==Sum ) continue;
			f->CalcSum = Sum;
			smMATERIAL *m = &p->smMaterial[ f->Vertex[3] ];
			sCAM_FACE c;
			c.lpFace = f;
			c.Solid = m->MeshState & SMMAT_STAT_CHECK_FACE ? 1 : 0;
			if ( !c.Solid && !( m->Transparency>0.1 || ( m->MeshState & sMATS_SCRIPT_ORG_WATER ) ) ) continue;
			c.Floor = !c.Solid || !p->IsCeiling( f );
			smSTAGE_VERTEX *a = &p->Vertex[ f->Vertex[0] ], *b = &p->Vertex[ f->Vertex[1] ], *d = &p->Vertex[ f->Vertex[2] ];
			c.x0 = a->x<b->x ? a->x : b->x; if ( d->x<c.x0 ) c.x0 = d->x;
			c.x1 = a->x>b->x ? a->x : b->x; if ( d->x>c.x1 ) c.x1 = d->x;
			c.z0 = a->z<b->z ? a->z : b->z; if ( d->z<c.z0 ) c.z0 = d->z;
			c.z1 = a->z>b->z ? a->z : b->z; if ( d->z>c.z1 ) c.z1 = d->z;
			c.y0 = a->y<b->y ? a->y : b->y; if ( d->y<c.y0 ) c.y0 = d->y;
			c.y1 = a->y>b->y ? a->y : b->y; if ( d->y>c.y1 ) c.y1 = d->y;
			int slack = ( ( c.z1-c.z0 )>>FLOATNS )+8;
			c.x0 -= slack; c.x1 += slack;
			v.push_back( c );
		}
	}
	return v;
}

// The lines of smMakeTLine
static void TLines( const POINT3D *P, int Angle, int dist, int Width, int Height, smLINE3D *L, POINT3D *ep )
{
	int dist2 = dist+fONE*12, w = Width>>2, y[2] = { fONE*12, Height-( Height>>2 ) };
	GetMoveLocation( 0, 0, dist, 0, Angle, 0 );
	ep->x = P->x+GeoResult_X; ep->y = P->y+GeoResult_Y; ep->z = P->z+GeoResult_Z;
	for ( int i=0; i<2; i++ ) {
		GetMoveLocation( 0, y[i], 0, 0, Angle, 0 );
		L[i].sp.x = P->x+GeoResult_X; L[i].sp.y = P->y+GeoResult_Y; L[i].sp.z = P->z+GeoResult_Z;
		GetMoveLocation( 0, y[i], dist2, 0, Angle, 0 );
		L[i].ep.x = P->x+GeoResult_X; L[i].ep.y = P->y+GeoResult_Y; L[i].ep.z = P->z+GeoResult_Z;
		GetMoveLocation( -w, y[i], dist2, 0, Angle, 0 );
		L[2+i].sp.x = P->x+GeoResult_X; L[2+i].sp.y = P->y+GeoResult_Y; L[2+i].sp.z = P->z+GeoResult_Z;
		GetMoveLocation( w, y[i], dist2, 0, Angle, 0 );
		L[2+i].ep.x = P->x+GeoResult_X; L[2+i].ep.y = P->y+GeoResult_Y; L[2+i].ep.z = P->z+GeoResult_Z;
	}
}

// 0 blocked, 1 straight on, 2 or 3 turned a little by a wall: CheckNextMove
static int StageMove( int s, const POINT3D *P, int Angle, int dist, int Width, int Height, POINT3D *lpEnd, int nTurns )
{
	smSTAGE3D *p = CamStage[s].lpStage;
	if ( !p || !p->Head ) return 0;
	std::vector<sCAM_FACE> &v = AreaOf( s, P->x, P->z );
	if ( v.empty() ) return 0;
	smLINE3D L[4];
	POINT3D ep;
	int height = CLIP_OUT, Water = CLIP_OUT, n = (int)v.size();
	sCAM_FACE *F = &v[0];
	for ( int t=0; t<nTurns; t++ ) {
		TLines( P, ( t==0 ? Angle : t==1 ? Angle-768 : Angle+768 ) & ANGCLIP, dist, Width, Height, L, &ep );
		for ( int i=0; i<n; i++ ) {
			sCAM_FACE *c = &F[i];
			if ( ep.z<c->z0 || ep.z>c->z1 || ep.x<c->x0 || ep.x>c->x1 || !c->Floor ) continue;
			int he = p->GetPolyHeight( c->lpFace, ep.x, ep.z );
			if ( !c->Solid ) { if ( Water<he ) Water = he; }
			else if ( he!=CLIP_OUT && he-ep.y<Stage_StepHeight && height<he ) height = he;
		}
		if ( height!=CLIP_OUT ) {
			int whe = ( height+( Height>>1 ) )+10*fONE, hit = Water!=CLIP_OUT && Water>whe && Water<whe+5*fONE;		// too deep
			if ( !hit ) {
				int ya = L[0].sp.y, yb = L[1].sp.y;		// the lines are level, at these two heights
				for ( int i=0; i<n; i++ ) {
					sCAM_FACE *c = &F[i];
					if ( !c->Solid ) continue;
					if ( ( ya<c->y0 || ya>c->y1 ) && ( yb<c->y0 || yb>c->y1 ) ) continue;
					int k;
					for ( k=0; k<4; k++ ) {
						int a = p->GetPlaneProduct( c->lpFace, &L[k].sp ), b = p->GetPlaneProduct( c->lpFace, &L[k].ep );
						if ( !( ( a<=0 && b<=0 ) || ( a>0 && b>0 ) ) ) break;
					}
					if ( k<4 && p->GetTriangleImact( c->lpFace, L, 4 )==TRUE ) { hit = TRUE; break; }
				}
			}
			if ( !hit ) {
				lpEnd->x = ep.x; lpEnd->y = height; lpEnd->z = ep.z;
				return t+1;
			}
		}
		if ( t==0 ) dist >>= 1;
	}
	return 0;
}

// One step over the two maps, as smCHAR::MoveAngle2 chooses between them. *lpStage: the one it stands on.
static int Cam_Move( const POINT3D *P, int Angle, int dist, POINT3D *lpEnd, int *lpStage, int nTurns )
{
	int w = lpCurPlayer->Pattern->SizeWidth, h = lpCurPlayer->Pattern->SizeHeight;
	POINT3D M;
	int a = StageMove( 0, P, Angle, dist, w, h, lpEnd, nTurns ), b;
	int r = 0;
	if ( a && StageField[0]->LimitLevel<=lpCurPlayer->smCharInfo.Level ) { r = a; *lpStage = 0; }
	b = StageMove( 1, P, Angle, dist, w, h, &M, nTurns );
	if ( b && StageField[1]->LimitLevel<=lpCurPlayer->smCharInfo.Level ) {
		if ( !r || ( abs( lpEnd->y-M.y )<fONE*8 ? a>1 : lpEnd->y<M.y ) ) { *lpEnd = M; r = b; *lpStage = 1; }
	}
	return r;
}

int Cam_Test( const POINT3D *lpFrom, int Angle, int dist, POINT3D *lpEnd, int nTurns )
{
	int stage;
	StageSync();
	return Cam_Move( lpFrom, Angle, dist, lpEnd, &stage, nTurns );
}

static int Floor( int s, int x, int y, int z )
{
	smSTAGE3D *p = CamStage[s].lpStage;
	if ( !p || !p->Head ) return CLIP_OUT;
	int height = CLIP_OUT;
	std::vector<sCAM_FACE> &v = AreaOf( s, x, z );
	for ( size_t i=0; i<v.size(); i++ ) {
		sCAM_FACE *c = &v[i];
		if ( !c->Solid || !c->Floor || z<c->z0 || z>c->z1 || x<c->x0 || x>c->x1 ) continue;
		int he = p->GetPolyHeight( c->lpFace, x, z );
		if ( he!=CLIP_OUT && he-y<10*fONE && height<he ) height = he;
	}
	return height;
}

int Cam_OnGround( int Stage )
{
	StageSync();
	int y = Floor( Stage, lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ );
	return y!=CLIP_OUT && lpCurPlayer->pY-y<24*fONE;
}

// ---------------------------------------------------------------------------------------------
// The search
// ---------------------------------------------------------------------------------------------
#define CAM_FLOOR		( 20*fONE )		// two heights in a square nearer than this are the same floor
#define CAM_DROP		( 32*fONE )		// higher than this it is a fall
#define CAM_EDGE		( 21*fONE/2 )	// a step down of more than this cannot be climbed back: some lead into cracks with no way out
#define CAM_EDGE_COST	400				// so they are taken only where the way round is longer than this
#define CAM_REACH		10				// map units: a corner of the path counts as reached
#define CAM_NODES		150000

struct sCAM_NODE {
	int x, y, z;			// where the character stands there (fixed point)
	int g, h;
	int Parent;
	int Next;				// next node of the same square
	int cx, cz;
	BYTE State;				// 1 open, 2 closed
	BYTE Stage;
	BYTE Shut;				// a bit for each direction that the walk of the path refused
	BYTE From;				// direction it was reached by
	BYTE Edge;				// on that way there is a step down that cannot be climbed back
};
struct sCAM_OPEN { int f, n; };

// Three tries: big squares with long steps, which is fast and finds nearly every way; the steps of the real character,
// for stairs that only pass with those; small squares, for narrow passages.
static const struct { int Cell, Step; } CamTry[3] = { { 32, 8 }, { 32, 2 }, { 14, 4 } };

static std::vector<sCAM_NODE> CamNode;
static std::vector<sCAM_OPEN> CamOpen;
static std::unordered_map<long long, int> CamSquare;
static sCAM_GOAL CamGoal;
static int CamTryN = 0;
static int CamStatus = CAM_FAILED;
static int CamBest = 0;
static int CamLastGain = 0;
static int CamRepairs = 0;
int CamExpanded = 0;

struct sCAM_CORNER { int x, y, z; int Edge; };
static std::vector<sCAM_CORNER> CamPath;
static size_t CamPathI = 0;
static int CamDrop = CAM_DROP;			// the highest step down allowed to RunStep
static int CamReach = CAM_REACH;		// of this path: smaller where the corners cannot be cut
static DWORD dwCamLook = 0;

static sCAM_AVOID CamAvoid[24];
static int CamAvoidN = 0;
static struct { int x, z; } CamBan[32];
static int CamBanN = 0;
#define CAM_BAN_NEAR	20

static const int CamDX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 };
static const int CamDZ[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };

void Cam_Reset()
{
	CamStatus = CAM_FAILED;
	CamNode.clear(); CamOpen.clear(); CamSquare.clear();
	CamPath.clear(); CamPathI = 0;
}

void Cam_Forget() { Cam_Reset(); CamBanN = 0; }

void Cam_Avoid( const sCAM_AVOID *lpList, int Count )
{
	CamAvoidN = Count>24 ? 24 : Count;
	for ( int i=0; i<CamAvoidN; i++ ) CamAvoid[i] = lpList[i];
}

void Cam_Ban( int x, int z )
{
	int i = CamBanN<32 ? CamBanN++ : rand()&31;
	CamBan[i].x = x; CamBan[i].z = z;
}

static int Forbidden( const POINT3D *P )
{
	int x = P->x>>FLOATNS, y = P->y>>FLOATNS, z = P->z>>FLOATNS;
	for ( int i=0; i<CamAvoidN; i++ ) {
		int dx = CamAvoid[i].x-x, dz = CamAvoid[i].z-z, s = CamAvoid[i].Size+8;
		if ( abs( dx )<s && abs( dz )<s && dx*dx+dz*dz<s*s && ( !CamAvoid[i].y || abs( CamAvoid[i].y-y )<CamAvoid[i].Height+4 ) ) return TRUE;
	}
	for ( int i=0; i<CamBanN; i++ )
		if ( abs( CamBan[i].x-x )<CAM_BAN_NEAR && abs( CamBan[i].z-z )<CAM_BAN_NEAR ) return TRUE;
	return FALSE;
}

static int Guess( const POINT3D *P, int Stage )
{
	if ( CamGoal.Kind==CAM_NEXT && Stage==CamGoal.Stage ) return 0;
	double dx = CamGoal.x-( P->x>>FLOATNS ), dz = CamGoal.z-( P->z>>FLOATNS );
	return (int)( sqrt( dx*dx+dz*dz )*1.2 );		// a little greedy: faster, and hardly longer
}

static int Arrived( const POINT3D *P, int Stage )
{
	int dx = CamGoal.x-( P->x>>FLOATNS ), dz = CamGoal.z-( P->z>>FLOATNS );
	switch ( CamGoal.Kind ) {
	case CAM_POINT:
		return abs( dx )<=CamGoal.Near && abs( dz )<=CamGoal.Near && dx*dx+dz*dz<=CamGoal.Near*CamGoal.Near;
	case CAM_PORTAL:
		return FALSE;		// TouchesPortal
	case CAM_NEXT:
		if ( Stage!=CamGoal.Stage ) return FALSE;
		int y = Floor( Stage^1, P->x, P->y+24*fONE, P->z );		// really in: the map left behind is no longer there
		return y==CLIP_OUT || P->y-y>( CamTryN==0 ? 150 : 24 )*fONE;		// (on the top of a kerb of the border it is not)
	}
	return FALSE;
}

static void Push( int f, int n )
{
	int i = (int)CamOpen.size();
	sCAM_OPEN o = { f, n };
	CamOpen.push_back( o );
	while ( i>0 ) {
		int p = ( i-1 )>>1;
		if ( CamOpen[p].f<=f ) break;
		CamOpen[i] = CamOpen[p]; i = p;
	}
	CamOpen[i] = o;
}

static int Pop()
{
	if ( CamOpen.empty() ) return -1;
	int n = CamOpen[0].n, i = 0;
	sCAM_OPEN o = CamOpen.back();
	CamOpen.pop_back();
	int c = (int)CamOpen.size();
	if ( !c ) return n;
	while ( 1 ) {
		int m = i*2+1;
		if ( m>=c ) break;
		if ( m+1<c && CamOpen[m+1].f<CamOpen[m].f ) m++;
		if ( CamOpen[m].f>=o.f ) break;
		CamOpen[i] = CamOpen[m]; i = m;
	}
	CamOpen[i] = o;
	return n;
}

static int NodeAt( int cx, int cz, const POINT3D *P, int Stage, int *lpNew )
{
	long long key = ( (long long)cx<<32 )^(unsigned int)cz;
	auto it = CamSquare.find( key );
	int head = it==CamSquare.end() ? -1 : it->second;
	*lpNew = FALSE;
	for ( int i=head; i>=0; i=CamNode[i].Next ) if ( abs( CamNode[i].y-P->y )<CAM_FLOOR ) return i;
	sCAM_NODE n;
	n.x = P->x; n.y = P->y; n.z = P->z; n.g = 0x3FFFFFFF; n.h = Guess( P, Stage ); n.Parent = -1; n.Next = head;
	n.cx = cx; n.cz = cz; n.State = 0; n.Stage = (BYTE)Stage; n.Shut = 0; n.From = 0; n.Edge = 0;
	CamNode.push_back( n );
	CamSquare[key] = (int)CamNode.size()-1;
	*lpNew = TRUE;
	return (int)CamNode.size()-1;
}

static void Start()
{
	CamNode.clear(); CamOpen.clear(); CamSquare.clear(); CamPath.clear(); CamPathI = 0;
	CamExpanded = CamLastGain = CamRepairs = 0;
	int cell = CamTry[CamTryN].Cell, fresh;
	POINT3D P = { lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ };
	int cx = (int)floor( (double)( P.x>>FLOATNS )/cell ), cz = (int)floor( (double)( P.z>>FLOATNS )/cell );
	int n = NodeAt( cx, cz, &P, lpCurPlayer->OnStageField==1 ? 1 : 0, &fresh );
	CamNode[n].g = 0; CamNode[n].State = 1;
	CamBest = n;
	Push( CamNode[n].h, n );
	CamStatus = CAM_SEARCHING;
}

void Cam_Begin( const sCAM_GOAL *lpGoal )
{
	CamGoal = *lpGoal;
	CamTryN = 0;
	StageSync();
	if ( !lpCurPlayer || !lpCurPlayer->Pattern ) { Cam_Reset(); return; }
	Start();
}

// Straight on from P for dist (fixed point), in short steps. FALSE: not without a turn, a fall, or where it must not go.
static int Straight( POINT3D *P, int Angle, int dist, int *lpStage, int *lpEdge )
{
	int step = CamTry[CamTryN].Step*fONE;
	while ( dist>0 ) {
		POINT3D End;
		int d = dist>step ? step : dist;
		if ( Cam_Move( P, Angle, d, &End, lpStage, 1 )!=1 || P->y-End.y>CAM_DROP ) return FALSE;
		if ( P->y-End.y>CAM_EDGE ) *lpEdge = TRUE;
		*P = End;
		dist -= d;
	}
	return !Forbidden( P );
}

static int StepSize() { return ( lpCurPlayer->MoveSpeed*460 )>>8; }

// One step of the running character, sliding along walls. FALSE: a wall, or a fall
static int RunStep( POINT3D *P, int Angle, int *lpStage )
{
	POINT3D End;
	if ( !Cam_Move( P, Angle, StepSize(), &End, lpStage, 3 ) || P->y-End.y>CamDrop ) return FALSE;
	*P = End;
	return TRUE;
}

static int EdgeFor( int bEdge ) { return bEdge ? CAM_DROP : CAM_EDGE; }

// The same, aiming so that it moves: on many seams between two floors a character that stops at the wrong hair's breadth
// cannot go on straight nor sliding, and a little to a side it can. Cam_Steer does it with the real one.
static int Steer( POINT3D *P, int Angle, int *lpStage, int *lpAngle )
{
	static const int Turn[8] = { 256, -256, 512, -512, 1024, -1024, 1536, -1536 };
	*lpAngle = Angle;
	if ( RunStep( P, Angle, lpStage ) ) return TRUE;
	for ( int k=0; k<8; k++ ) {
		POINT3D End;
		int stage = *lpStage;
		*lpAngle = Angle+Turn[k];
		if ( Cam_Move( P, *lpAngle, StepSize(), &End, &stage, 1 )!=1 || P->y-End.y>CamDrop ) continue;
		*P = End; *lpStage = stage;
		return TRUE;
	}
	*lpAngle = Angle;
	return FALSE;
}

int Cam_Steer( int Angle )
{
	StageSync();
	POINT3D P = { lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ };
	int stage = lpCurPlayer->OnStageField, a;
	CamDrop = EdgeFor( CamPathI>=CamPath.size() || CamPath[CamPathI].Edge );
	int ok = Steer( &P, Angle, &stage, &a );
	CamDrop = CAM_DROP;
	return ok ? a : -1;
}

// Always aiming at x,z until it is as near as Reach (map units). nPatience: steps allowed, 0 those of a straight line, 1 of
// a walk along walls, 2 also of a slow slide over a lip
static int Run( POINT3D *P, int x, int z, int Reach, int *lpStage, int nPatience, int bSteer )
{
	int step = StepSize();
	if ( step<fONE/2 ) step = fONE/2;
	double dx = x-( P->x>>FLOATNS ), dz = z-( P->z>>FLOATNS );
	int left = (int)( sqrt( dx*dx+dz*dz )*fONE*( nPatience==0 ? 1.1 : nPatience==1 ? 1.6 : 5 )/step )+12;
	for ( ; left>0; left-- ) {
		int px = P->x>>FLOATNS, pz = P->z>>FLOATNS;
		if ( ( x-px )*( x-px )+( z-pz )*( z-pz )<=Reach*Reach ) return TRUE;
		int a;
		a = GetRadian2D( px, pz, x, z );
		if ( bSteer ? !Steer( P, a, lpStage, &a ) : !RunStep( P, a, lpStage ) ) return FALSE;
		if ( ( left&7 )==0 && Forbidden( P ) ) return FALSE;
	}
	return FALSE;
}

// From there straight at the middle of the portal: does it take the character on the way? Some are over a slope, and only
// their edge is at its height, so standing near is not enough. The caller of Cam_Next walks this last stretch.
static int TouchesPortal( POINT3D P, int Stage )
{
	int size = CamGoal.Near-4, a;
	for ( int k=0; k<200; k++ ) {
		int px = P.x>>FLOATNS, pz = P.z>>FLOATNS, dx = CamGoal.x-px, dz = CamGoal.z-pz;
		if ( abs( dx )>size+80 || abs( dz )>size+80 ) return FALSE;
		if ( dx*dx+dz*dz<size*size && ( !CamGoal.y || abs( CamGoal.y-( P.y>>FLOATNS ) )<CamGoal.Height-1 ) ) return TRUE;
		if ( dx*dx+dz*dz<100 || !Steer( &P, GetRadian2D( px, pz, CamGoal.x, CamGoal.z ), &Stage, &a ) ) return FALSE;
	}
	return FALSE;
}

// How near the corner i has to be reached: the last one of a border closely, or the character stops with a foot outside
static int ReachOf( size_t i )
{
	int tight = StepSize()*3/2/fONE+2;
	return CamGoal.Kind==CAM_NEXT && i+1>=CamPath.size() && tight<CamReach ? tight : CamReach;
}

// The way back from node n, walked in memory from where the character is. FALSE: a stretch failed, and is shut now.
static int TakePath( int n, int bTight )
{
	std::vector<int> way;
	CamReach = bTight ? StepSize()*3/2/fONE+2 : CAM_REACH;
	for ( int k=n; k>=0; k=CamNode[k].Parent ) way.push_back( k );
	POINT3D P = { lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ };
	int stage = lpCurPlayer->OnStageField;
	CamPath.clear(); CamPathI = 0;
	for ( int i=(int)way.size()-2; i>=0; i-- ) {
		sCAM_NODE *c = &CamNode[ way[i] ];
		sCAM_CORNER q = { c->x>>FLOATNS, c->y, c->z>>FLOATNS, c->Edge };
		CamPath.push_back( q );
		CamDrop = EdgeFor( c->Edge );
		int ok = Run( &P, q.x, q.z, i ? CamReach : ReachOf( CamPath.size()-1 ), &stage, 2, TRUE );
		CamDrop = CAM_DROP;
		if ( !ok || abs( P.y-c->y )>CAM_DROP+CAM_FLOOR ) {
			if ( !bTight ) return TakePath( n, TRUE );			// cutting less at each corner it may pass
			CamNode[ c->Parent ].Shut |= 1<<c->From;
			return FALSE;
		}
	}
	if ( ( CamGoal.Kind==CAM_NEXT && stage!=CamGoal.Stage ) || ( CamGoal.Kind==CAM_PORTAL && !TouchesPortal( P, stage ) ) ) {
		if ( !bTight ) return TakePath( n, TRUE );
		if ( CamNode[n].Parent>=0 ) CamNode[ CamNode[n].Parent ].Shut |= 1<<CamNode[n].From;
		return FALSE;
	}
	return TRUE;
}

// A stretch was shut: the same search again without it. What was already measured is not kept: with the fast test the
// whole of it takes less than sorting out what still holds.
static void Again()
{
	std::vector<sCAM_NODE> old;
	std::unordered_map<long long, int> sq;
	old.swap( CamNode ); sq.swap( CamSquare );
	int rep = CamRepairs;
	Start();
	CamRepairs = rep+1;
	// the shut directions stay with their squares
	for ( size_t i=0; i<old.size(); i++ ) {
		if ( !old[i].Shut ) continue;
		POINT3D P = { old[i].x, old[i].y, old[i].z };
		int fresh, k = NodeAt( old[i].cx, old[i].cz, &P, old[i].Stage, &fresh );
		CamNode[k].Shut |= old[i].Shut;
	}
}

int Cam_Step( double dMs )
{
	if ( CamStatus!=CAM_SEARCHING ) return CamStatus;
	StageSync();
	double t0 = NowMs();
	int cell = CamTry[CamTryN].Cell, half = cell/2;
	for ( int done=1; ; done++ ) {
		if ( ( done&7 )==0 && NowMs()-t0>dMs ) return CAM_SEARCHING;
		int c = Pop(), over = c<0 || (int)CamNode.size()>CAM_NODES;
		// a point that cannot be stood on (an NPC behind a counter, a monster on a rock): near is good enough, instead of
		// looking at the whole map
		if ( !over && CamGoal.Kind==CAM_POINT && CamNode[CamBest].h<300 && CamExpanded-CamLastGain>2500 ) over = TRUE;
		if ( over ) {
			int near_ = CamGoal.Kind==CAM_POINT && CamNode[CamBest].h<300;
			if ( !near_ && CamTryN<2 ) { CamTryN++; Start(); return CAM_SEARCHING; }
			if ( CamBest>0 && CamNode[CamBest].Parent>=0 && TakePath( CamBest, FALSE ) ) return CamStatus = CAM_NEAREST;
			return CamStatus = CAM_FAILED;
		}
		if ( CamNode[c].State==2 ) continue;
		CamNode[c].State = 2;
		CamExpanded++;
		POINT3D P = { CamNode[c].x, CamNode[c].y, CamNode[c].z };
		int stage = CamNode[c].Stage;
		if ( CamNode[c].h<CamNode[CamBest].h ) { CamBest = c; CamLastGain = CamExpanded; }
		if ( CamGoal.Kind==CAM_PORTAL ? TouchesPortal( P, stage ) : Arrived( &P, stage ) ) {
			if ( TakePath( c, FALSE ) ) return CamStatus = CAM_FOUND;
			if ( CamRepairs<60 ) { Again(); cell = CamTry[CamTryN].Cell; half = cell/2; continue; }
			if ( CamTryN<2 ) { CamTryN++; Start(); return CAM_SEARCHING; }
			return CamStatus = CAM_FAILED;
		}
		int to[8], cost[8], edge[8], open = 0;
		int gate = ( CamGoal.Kind==CAM_NEXT && abs( CamGoal.x-( P.x>>FLOATNS ) )<300 && abs( CamGoal.z-( P.z>>FLOATNS ) )<300 ), slide = gate || CamTryN==1;
		for ( int d=0; d<8; d++ ) {
			to[d] = -1;
			if ( CamNode[c].Shut & ( 1<<d ) ) continue;
			int cx = CamNode[c].cx+CamDX[d], cz = CamNode[c].cz+CamDZ[d];
			int tx = cx*cell+half, tz = cz*cell+half;
			int ddx = tx-( P.x>>FLOATNS ), ddz = tz-( P.z>>FLOATNS );
			int len = (int)sqrt( (double)ddx*ddx+(double)ddz*ddz );
			POINT3D Q = P;
			int s = stage, fresh;
			edge[d] = FALSE;
			if ( len>0 && !Straight( &Q, GetRadian2D( P.x>>FLOATNS, P.z>>FLOATNS, tx, tz ), len*fONE, &s, &edge[d] ) ) {
				// where two maps meet there is often a lip that is only passed sliding along it, as the character does
				// (and out of the place where it is now, any way will do)
				int first = CamNode[c].Parent<0;
				if ( !slide && !first ) continue;
				// on the far side the ground goes on at about this height: a seam to get over, with some patience, not a wall
				int seam = gate || first;
				for ( int i=0; i<2 && !seam; i++ ) {
					int y = Floor( i, tx*fONE, P.y+CAM_FLOOR, tz*fONE );
					seam = y!=CLIP_OUT && abs( y-P.y )<CAM_FLOOR;
				}
				Q = P; s = stage;
				edge[d] = first;
				CamDrop = EdgeFor( first );
				int ok = Run( &Q, tx, tz, CAM_REACH, &s, gate ? 2 : seam, seam );
				CamDrop = CAM_DROP;
				if ( !ok || Forbidden( &Q ) ) continue;
			}
			open++;
			to[d] = NodeAt( cx, cz, &Q, s, &fresh );
			cost[d] = len+( edge[d] && !( CamNode[c].Parent<0 ) ? CAM_EDGE_COST : 0 );
		}
		int tight = ( 8-open )*4;			// a square beside a wall or an edge costs more: down the middle of a bridge
		for ( int d=0; d<8; d++ ) {
			if ( to[d]<0 ) continue;
			sCAM_NODE *n = &CamNode[ to[d] ];
			int g = CamNode[c].g+cost[d]+tight;
			if ( n->State==2 || g>=n->g ) continue;
			n->g = g; n->Parent = c; n->From = (BYTE)d; n->Edge = (BYTE)edge[d]; n->State = 1;
			Push( g+n->h, to[d] );
		}
	}
}

int Cam_State() { return CamStatus; }

int Cam_Next( int *lpX, int *lpZ )
{
	if ( CamStatus!=CAM_FOUND && CamStatus!=CAM_NEAREST ) return FALSE;
	int px = lpCurPlayer->pX>>FLOATNS, pz = lpCurPlayer->pZ>>FLOATNS;
	while ( CamPathI<CamPath.size() ) {
		int dx = CamPath[CamPathI].x-px, dz = CamPath[CamPathI].z-pz;
		int reach = ReachOf( CamPathI );
		if ( dx*dx+dz*dz>reach*reach ) break;
		CamPathI++;
	}
	if ( CamPathI>=CamPath.size() ) return FALSE;
	// corners in plain view are skipped: straight to the farthest one it can reach
	if ( dwCamLook<dwPlayTime || dwCamLook>dwPlayTime+1000 ) {
		dwCamLook = dwPlayTime+250;
		StageSync();
		size_t last = CamPathI+10<CamPath.size() ? CamPathI+10 : CamPath.size()-1;
		for ( size_t k=last; k>CamPathI; k-=( k-CamPathI>4 ? 3 : 1 ) ) {
			POINT3D P = { lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ };
			int stage = lpCurPlayer->OnStageField, edge = FALSE;
			for ( size_t i=CamPathI; i<=k; i++ ) edge |= CamPath[i].Edge;
			if ( edge ) continue;				// at an edge the corners are followed one by one
			CamDrop = CAM_EDGE;
			int ok = Run( &P, CamPath[k].x, CamPath[k].z, ReachOf( k ), &stage, 0, FALSE );
			CamDrop = CAM_DROP;
			if ( ok && abs( P.y-CamPath[k].y )<CAM_FLOOR ) { CamPathI = k; break; }
		}
	}
	*lpX = CamPath[CamPathI].x; *lpZ = CamPath[CamPathI].z;
	return TRUE;
}

int Cam_Short()
{
	if ( CamPath.empty() ) return 0x7FFFFFFF;
	double dx = CamGoal.x-CamPath.back().x, dz = CamGoal.z-CamPath.back().z;
	return (int)sqrt( dx*dx+dz*dz );
}

int Cam_Left()
{
	if ( CamPathI>=CamPath.size() ) return 0;
	double x = lpCurPlayer->pX>>FLOATNS, z = lpCurPlayer->pZ>>FLOATNS, sum = 0;
	for ( size_t i=CamPathI; i<CamPath.size(); i++ ) {
		sum += sqrt( ( CamPath[i].x-x )*( CamPath[i].x-x )+( CamPath[i].z-z )*( CamPath[i].z-z ) );
		x = CamPath[i].x; z = CamPath[i].z;
	}
	return (int)sum;
}

int Cam_Walks( POINT3D *lpPosi, int x, int z )
{
	if ( !lpCurPlayer->Pattern ) return FALSE;
	StageSync();
	int stage = lpCurPlayer->OnStageField;
	return Run( lpPosi, x, z, 24, &stage, 1, TRUE );
}

#define FREE_STEPS	60
#define FREE_ENOUGH	90
int Cam_FreeTurn( int Wish, int First )
{
	int best = 0, bestLen = -1;
	if ( !lpCurPlayer->Pattern ) return 0;
	StageSync();
	for ( int k=1; k<16; k++ ) {
		int turn = ( ( k+1 )>>1 )*( ANGLE_45>>1 );
		if ( ( k&1 )==First ) turn = -turn;
		POINT3D P = { lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ };
		int stage = lpCurPlayer->OnStageField;
		for ( int i=0; i<FREE_STEPS && RunStep( &P, Wish+turn, &stage ); i++ );
		int dx = ( P.x-lpCurPlayer->pX )>>FLOATNS, dz = ( P.z-lpCurPlayer->pZ )>>FLOATNS;
		int len = (int)sqrt( (double)dx*dx+(double)dz*dz );
		if ( len>bestLen ) { bestLen = len; best = turn; }
		if ( len>=FREE_ENOUGH ) break;
	}
	return best;
}
