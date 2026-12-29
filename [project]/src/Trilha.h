// The golden trail of the first walk (trilha.md): small arrowheads on the ground, from the character on to where he is
// going, a light running along them. Included by Winmain.cpp, browser client only. The page (site passos.js) knows the
// way, gives its points and takes them away; nothing here moves the character or tells the server anything.
//
//   PtWeb_TrailPoint(i,x,z)	point i of the way, in map units (0 begins a new way)
//   PtWeb_TrailLeft()			how much of the way is left from the point nearest him, in map units; -1: no trail
//   PtWeb_TrailOff()			the trail goes

#define TRAIL_MAX		256
#define TRAIL_STEP		46.0		// between two arrowheads
#define TRAIL_SHOWN		11			// arrowheads at a time
#define TRAIL_GAP		400.0		// farther than this between two points is a portal: nothing is drawn across it

static int TrailX[TRAIL_MAX], TrailZ[TRAIL_MAX], TrailN = 0;
static int TrailTurn = 0;				// the camera is on its way round to the trail
static int TrailAny = -1;				// where this file left the camera: elsewhere, the player has turned it
static DWORD dwTrailQuiet = 0;			// and until then it is his

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_TrailPoint( int i , int x , int z )
{
	if ( i==0 ) { TrailN = 0; TrailTurn = 1; dwTrailQuiet = 0; }
	if ( i!=TrailN || i>=TRAIL_MAX ) return;
	TrailX[i] = x; TrailZ[i] = z; TrailN = i+1;
}
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_TrailOff() { TrailN = 0; }

static double TrailLen( int i )			// from point i to the next
{
	double x = TrailX[i+1]-TrailX[i], z = TrailZ[i+1]-TrailZ[i];
	return sqrt( x*x+z*z );
}

// The place of the way nearest the character: the piece it is on, and how far along that piece
static int TrailNear( double *lpAt )
{
	double px = lpCurPlayer->pX>>FLOATNS, pz = lpCurPlayer->pZ>>FLOATNS, best = 1e18;
	int piece = -1;
	for ( int i=0; i+1<TrailN; i++ ) {
		double len = TrailLen( i );
		if ( len<1 || len>TRAIL_GAP ) continue;
		double dx = ( TrailX[i+1]-TrailX[i] )/len, dz = ( TrailZ[i+1]-TrailZ[i] )/len;
		double at = ( px-TrailX[i] )*dx+( pz-TrailZ[i] )*dz;
		if ( at<0 ) at = 0;
		if ( at>len ) at = len;
		double ex = TrailX[i]+dx*at-px, ez = TrailZ[i]+dz*at-pz, d = ex*ex+ez*ez;
		if ( d<best ) { best = d; piece = i; *lpAt = at; }
	}
	return piece;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_TrailLeft()
{
	double at = 0, left = 0;
	if ( TrailN<2 || GameMode!=2 || !lpCurPlayer ) return -1;
	int i = TrailNear( &at );
	if ( i<0 ) return -1;
	for ( int k=i; k+1<TrailN; k++ ) if ( TrailLen( k )<=TRAIL_GAP ) left += TrailLen( k );
	return (int)( left-at );
}

// How much the camera turns in this tick (Winmain.cpp PlayMain) so that the way goes up the picture: a new trail is always
// seen, and in the bends the camera comes round behind him. Only the fixed camera, the one of every new character: who
// takes it with a finger frees it, and who turns it by the keys has it for himself for a while.
static int PtTrail_Turn( int any )
{
	if ( TrailN<2 || GameMode!=2 || !lpCurPlayer ) return 0;
	double at = 0, go = 340;		// looks well ahead: at a corner a nearer point fell behind him
	int i = TrailNear( &at );
	if ( i<0 ) return 0;
	int px = lpCurPlayer->pX>>FLOATNS, pz = lpCurPlayer->pZ>>FLOATNS;
	{	// far from it he has gone his own way, and the camera is behind him, not behind the trail
		double t = TrailLen( i ), ex = TrailX[i]+( TrailX[i+1]-TrailX[i] )*at/t-px, ez = TrailZ[i]+( TrailZ[i+1]-TrailZ[i] )*at/t-pz;
		if ( ex*ex+ez*ez>300.0*300.0 ) return 0;
	}
	for ( ; i+2<TrailN && TrailLen( i )-at<go && TrailLen( i+1 )<=TRAIL_GAP; i++ ) { go -= TrailLen( i )-at; at = 0; }
	double len = TrailLen( i ), k = ( at+go )/len;
	if ( k>1 ) k = 1;
	int x = (int)( TrailX[i]+( TrailX[i+1]-TrailX[i] )*k ), z = (int)( TrailZ[i]+( TrailZ[i+1]-TrailZ[i] )*k );
	if ( abs( x-px )+abs( z-pz )<40 ) return 0;
	int left = ( GetRadian2D( px , pz , x , z )-any )&ANGCLIP;
	if ( left>=ANGLE_180 ) left -= ANGLE_360;
	if ( TrailAny>=0 && any!=TrailAny && !TrailTurn ) dwTrailQuiet = dwPlayTime+8000;
	TrailAny = any;
	if ( !TrailTurn && abs( left )>110 && dwPlayTime>=dwTrailQuiet ) TrailTurn = 1;
	if ( abs( left )<64 ) TrailTurn = 0;
	if ( !TrailTurn ) return 0;
	int step = left/16;
	if ( step>26 ) step = 26;
	if ( step<-26 ) step = -26;
	if ( abs( step )<3 ) step = left<0 ? -3 : 3;
	TrailAny = ( any+step )&ANGCLIP;
	return step;
}

// One point of an arrowhead on the picture; 0: behind the camera or not on the ground of this map
static int TrailSpot( smSTAGE3D *lpStage , double x , double z , D3DTLVERTEX *v )
{
	RECT rect; POINT pos;
	int px = (int)( x*fONE ), pz = (int)( z*fONE ), py = lpStage->GetHeight( px , pz );
	if ( py==CLIP_OUT || abs( py-lpCurPlayer->pY )>160*fONE ) return 0;
	if ( smRender.GetRect2D( px , py+3*fONE , pz , 8*fONE , 8*fONE , &rect , &pos )<40*fONE ) return 0;
	v->sx = (float)pos.x; v->sy = (float)pos.y;
	return 1;
}

static void PtTrail_Draw( int x , int y , int z , int ax , int ay , int az )		// after the 3D of the frame
{
	if ( TrailN<2 || GameMode!=2 || !lpCurPlayer || lpCurPlayer->OnStageField<0 ) return;
	smSTAGE3D *lpStage = smGameStage[ lpCurPlayer->OnStageField ];
	double at = 0;
	int i = lpStage ? TrailNear( &at ) : -1;
	if ( i<0 ) return;
	smRender.SetCameraPosi( x , y , z , ax , ay , az );
	lpD3DDevice->BeginScene();
	lpD3DDevice->SetTexture( 0 , 0 );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE , FALSE );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ALPHABLENDENABLE , TRUE );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND , D3DBLEND_SRCALPHA );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND , D3DBLEND_INVSRCALPHA );
	// the arrowheads stand still on the ground: counted from the beginning of each piece, not from him
	double run = ( dwPlayTime%1400 )/1400.0*TRAIL_SHOWN;
	double next = ( floor( ( at+30 )/TRAIL_STEP )+1 )*TRAIL_STEP;
	for ( int n=0; n<TRAIL_SHOWN && i+1<TrailN; ) {
		double len = TrailLen( i );
		if ( next>=len || len>TRAIL_GAP || len<1 ) { next = len>TRAIL_GAP ? 0 : next-len; if ( next<0 ) next = 0; i++; continue; }
		double dx = ( TrailX[i+1]-TrailX[i] )/len, dz = ( TrailZ[i+1]-TrailZ[i] )/len;
		double cx = TrailX[i]+dx*next, cz = TrailZ[i]+dz*next;
		double lit = 1-fabs( n-run )/2.2;			// the light that runs ahead
		if ( lit<0 ) lit = 0;
		double fade = n>TRAIL_SHOWN-4 ? ( TRAIL_SHOWN-n )/4.0 : 1;
		// a dark edge first: on yellow leaves the gold alone was not seen
		for ( int edge=1; edge>=0; edge-- ) {
			D3DTLVERTEX v[4];
			ZeroMemory( v , sizeof(v) );
			double g = edge ? 1.0 : 0;
			DWORD color = edge ? ( (DWORD)( 150*fade )<<24 ) | 0x2A1605 :
				( (DWORD)( ( 190+65*lit )*fade )<<24 ) | ( 255<<16 ) | ( (DWORD)( 200+48*lit )<<8 ) | (DWORD)( 60+140*lit );
			for ( int k=0; k<4; k++ ) { v[k].rhw = 1; v[k].color = color; }
			// wing, tip, notch, other wing
			double w = 13+3*g, back = 11+2*g, tip = 14+5*g, in = 3+3.5*g;
			if ( TrailSpot( lpStage , cx-dx*back-dz*w , cz-dz*back+dx*w , &v[0] ) && TrailSpot( lpStage , cx+dx*tip , cz+dz*tip , &v[1] ) &&
				TrailSpot( lpStage , cx-dx*in , cz-dz*in , &v[2] ) && TrailSpot( lpStage , cx-dx*back+dz*w , cz-dz*back-dx*w , &v[3] ) )
				lpD3DDevice->DrawPrimitive( D3DPT_TRIANGLESTRIP , D3DFVF_TLVERTEX , v , 4 , NULL );
		}
		next += TRAIL_STEP; n++;
	}
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE , TRUE );
	lpD3DDevice->EndScene();
}
