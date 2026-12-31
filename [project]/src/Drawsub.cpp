#include "smlib3d\\smd3d.h"
#include "Drawsub.h"
#include "sinbaram\\sinlinkheader.h"
#include "PaginaHud.h"

extern int WinSizeX;
extern int WinSizeY;

int	dsDrawOffsetArray = 0;
int	dsDrawOffset_X = 0;
int	dsDrawOffset_Y = 0;
int	dsHudShift_X = 0;			// widescreen.md: see dsHudCenterX (set only around sinDraw)
int	dsHudForce = 0;				// widescreen.md: dsHudForceScope (drawsub.h), info boxes

// widescreen.md - centred HUD. The bottom HUD (chat, HP/stamina/mana, the two skill orbs,
// skill bar, and the inventory/status/skill panels) is laid out on an 800-wide design whose
// middle (x 400) is the orbs. On a wider game size the whole design is moved right by this
// much, so the orbs sit in the middle of the screen. The mouse gets the SAME shift in
// dsMenuCursorPos, in exactly the region the original Y offset applies to (below screen
// y 400, outside the right-docked windows); drawing gets it for dsARRAY_BOTTOM pieces drawn
// in that same region. Never change one side without the other (see widescreen.md).
int dsHudCenterX()
{
	return WinSizeX>800 ? (WinSizeX-800)/2 : 0;
}

// the X shift for a dsARRAY_BOTTOM (not RIGHT) piece whose final screen top is screenY.
// From y 400 down: the open inventory's background starts at design y 400 exactly, which at
// UI size Largest (600 tall, no Y offset) is screen y 400 - with "> 400" it stayed behind
// while its items moved. The mouse side's "> 400" is fine as it is: the original game already
// clears clicks between y 400 and 420 (dsMenuCursorPos). Info boxes: dsHudForce.
static int dsHudShiftFor( int screenY )
{
	if ( !dsHudShift_X ) return 0;
	if ( !(dsDrawOffsetArray&dsARRAY_BOTTOM) || (dsDrawOffsetArray&dsARRAY_RIGHT) ) return 0;
	if ( dsHudForce ) return dsHudShift_X;
	return screenY>=400 ? dsHudShift_X : 0;
}

// janelas.md - see DS_MOVE_BAR in drawsub.h
int dsMoveOn = 0;
int dsMoveLeft = 0;
int dsFit_X = 0, dsFit_Y = 0;
static int MovePos[2][2] = { { 0, 0 }, { 0, 0 } };

static int MoveClamp( int v , int low , int high )
{
	if ( v>high ) v = high;
	return v<low ? low : v;
}
// the bar with the bag open is the 800x200 at the bottom of the design; a left window goes from y 36 to 310, 344 wide
int dsMoveX( int which )
{
	if ( which==DS_MOVE_BAR ) return MoveClamp( MovePos[0][0] , -dsHudCenterX() , WinSizeX-800-dsHudCenterX() );
	return MoveClamp( MovePos[1][0] , 0 , WinSizeX-344 );
}
int dsMoveY( int which )
{
	if ( which==DS_MOVE_BAR ) return MoveClamp( MovePos[0][1] , 200-WinSizeY , 0 );
	return MoveClamp( MovePos[1][1] , -36 , WinSizeY-310 );
}
int dsLeftOpen()
{
	return cShop.OpenFlag || cMyShop.OpenFlag || cCharShop.OpenFlag || cWareHouse.OpenFlag || cTrade.OpenFlag ||
		cCraftItem.OpenFlag || cAging.OpenFlag || SmeltingItem.OpenFlag || ManufactureItem.m_OpenFlag || cMixtureReset.OpenFlag;
}

#ifdef PT_WEB
#include <emscripten.h>
// The page (mover.js): which = DS_MOVE_*, x and y in the game's pixels. Answers whether a left window is open;
// which<0 only asks.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_MoveUi( int which , int x , int y )
{
	if ( which==DS_MOVE_BAR || which==DS_MOVE_LEFT ) {
		MovePos[which][0] = x;
		MovePos[which][1] = y;
	}
	return dsLeftOpen() ? 1 : 0;
}
#endif

// what a piece already in its usual place on the screen moves
static void dsMoveAdd( int *sx , int *sy )
{
	if ( !dsMoveOn || ( dsDrawOffsetArray&dsARRAY_RIGHT ) ) return;
	if ( dsDrawOffsetArray&dsARRAY_BOTTOM ) {
		if ( !dsHudForce && *sy<400 ) return;		// as dsHudShiftFor
		// a closed bag, status or skills waits below the screen: a bar moved up must not bring it in
		if ( *sy>=WinSizeY && !dsHudForce && ( dsMoveX( DS_MOVE_BAR ) || dsMoveY( DS_MOVE_BAR ) ) ) {
			*sx -= 10000;
			return;
		}
		*sx += dsMoveX( DS_MOVE_BAR );
		*sy += dsMoveY( DS_MOVE_BAR );
	}
	else if ( dsMoveLeft ) {
		// a closed window waits out of the screen, at the left: moved along it would show. A moved one does not slide
		// (ShowInterFace), so it is either all there or all at the left
		if ( *sx<0 && !dsHudForce && ( dsMoveX( DS_MOVE_LEFT ) || dsMoveY( DS_MOVE_LEFT ) ) ) {
			*sx -= 10000;
			return;
		}
		*sx += dsMoveX( DS_MOVE_LEFT );
		*sy += dsMoveY( DS_MOVE_LEFT );
	}
	if ( dsHudForce ) {
		*sx += dsFit_X;
		*sy += dsFit_Y;
	}
}

void dsHudFit( int x , int y , int w , int h )
{
	dsFit_X = dsFit_Y = 0;
	int which = ( dsDrawOffsetArray&dsARRAY_BOTTOM ) ? DS_MOVE_BAR : DS_MOVE_LEFT;
	if ( !dsMoveX( which ) && !dsMoveY( which ) ) return;		// in its place: as it always was
	dsGetDrawOffset( &x , &y );
	dsFit_X = MoveClamp( x , 0 , WinSizeX-w )-x;
	dsFit_Y = MoveClamp( y , 0 , WinSizeY-h )-y;
}

// The mouse over a window that is out of its place, turned into where it would be with the window in it.
// 1: done. 0: not over one. -1: over the empty place of one, where there is only the world now.
static int dsMoveCursor( POINT *lpPos )
{
	int mx = dsMoveX( DS_MOVE_LEFT ) , my = dsMoveY( DS_MOVE_LEFT );
	int bx = dsMoveX( DS_MOVE_BAR ) , by = dsMoveY( DS_MOVE_BAR );
	int x = lpPos->x , y = lpPos->y;
	int left = ( mx || my ) && dsLeftOpen();

	if ( left && x>=mx && x<mx+352 && y>=my+36 && y<my+330 ) {
		lpPos->x = x-mx;
		lpPos->y = y-my;
		return 1;
	}
	if ( ( bx || by ) && !PtHud_Slide() ) {
		// only what is really there: the whole block with a window open, else the bar (its orbs stand higher)
		int dx = x-dsHudCenterX()-bx , dy = y-(WinSizeY-600)-by;
		int open = cInvenTory.OpenFlag || cCharStatus.OpenFlag || cSkill.OpenFlag;
		if ( dx>=0 && dx<800 && dy<600 && dy>=( open ? 400 : 490 ) && ( open || dx>270 ) ) {
			lpPos->x = dx;
			lpPos->y = dy<420 ? 0 : dy;
			return 1;
		}
		if ( y-(WinSizeY-600)>420 ) return -1;
	}
	if ( left && x>=0 && x<352 && y>=36 && y<330 ) return -1;
	return 0;
}

int dsTextLineOut( HDC hdc , int x, int y, LPCTSTR lpszString , int nCount )
{
	if ( dsDrawOffset_X || dsDrawOffset_Y ) {
		if ( dsDrawOffsetArray&dsARRAY_RIGHT )
			x += dsDrawOffset_X;

		if ( dsDrawOffsetArray&dsARRAY_BOTTOM )
			y += dsDrawOffset_Y;
	}
	x += dsHudShiftFor( y );
	dsMoveAdd( &x , &y );

	return TextOut( hdc , x, y, lpszString , nCount );
}

int dsGetDrawOffset( int *sx , int *sy )
{

	if ( dsDrawOffset_X==0 && dsDrawOffset_Y==0 && dsHudShift_X==0 && !dsMoveOn ) return TRUE;

	if ( dsDrawOffsetArray&dsARRAY_RIGHT )
		*sx += dsDrawOffset_X;

	if ( dsDrawOffsetArray&dsARRAY_BOTTOM )
		*sy += dsDrawOffset_Y;

	*sx += dsHudShiftFor( *sy );
	dsMoveAdd( sx , sy );

	return TRUE;
}

static POINT BackCursorPos;

//메뉴커서 시물레이션
int dsMenuCursorPos( POINT *lpCursorPos , int Mode )
{
	int x,y;

	if ( Mode ) {
		BackCursorPos.x = lpCursorPos->x;
		BackCursorPos.y = lpCursorPos->y;

		// widescreen.md round 6: over a window drawn from the top left corner (dsARRAY_TOP) the
		// cursor is already right. The lines below are for the docked HUD: they cleared the clicks
		// on that window's buttons between y 400 and 420 (Karina's "OK", with no way out)
		if ( ( Mode==1 || Mode==2 ) && sinTopWindowAt( lpCursorPos->x , lpCursorPos->y ) ) return TRUE;

		if ( Mode==1 || Mode==2 ) {		// janelas.md
			int moved = dsMoveCursor( lpCursorPos );
			if ( moved<0 ) lpCursorPos->x = lpCursorPos->y = 0;
			if ( moved ) return TRUE;
		}

		x = WinSizeX-800;
		y = WinSizeY-600;

		if ( x>0 ) {
			if ( lpCursorPos->x>=600 && lpCursorPos->y<=y+420 && ( !sSinWarpGate.ShowFlag || Mode!=1 ) ) {
				//수정---------------------------------------------------------
				if(MouseItem.Flag){
					lpCursorPos->x = 0;
					return TRUE;
				}
				//-------------------------------------------------------------
				//동료퀘스트창 보정( 워프게이트메뉴 제외 )
				lpCursorPos->x -= x;
				lpCursorPos->y -= y;
				if ( lpCursorPos->x<600) lpCursorPos->x = 0;
			}
			else {
				if ( lpCursorPos->y>400) {
					if ( PtHud_Slide() && ( Mode==1 || Mode==2 ) ) { lpCursorPos->y = 0; return TRUE; }		// the bar is not there (PaginaHud.cpp)
					lpCursorPos->y -= y;
					if ( lpCursorPos->y<420 )lpCursorPos->y = 0;
					// widescreen.md: the centred HUD's X shift - the HUD logic (1) and the
					// "over the HUD?" check (2) only; 3/4 are the right-docked party menu
					if ( Mode==1 || Mode==2 ) lpCursorPos->x -= dsHudCenterX();
				}
			}

		}
	}
	else {
		lpCursorPos->x = BackCursorPos.x;
		lpCursorPos->y = BackCursorPos.y;
	}

	return TRUE;
}
//211.155.2.203



//색깔있는 상자 그린다
int dsDrawColorBoxFloat( DWORD Color ,float x, float y, float sizeX, float sizeY )
{


	D3DTLVERTEX tlVertex[16];
	int cnt;
//	int size;

	for(cnt=0;cnt<4;cnt++) {
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color = Color;
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz = 0;
	}

	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = 0;
	tlVertex[0].tv = 0;

	tlVertex[1].sx = x;
	tlVertex[1].sy = (y+sizeY);
	tlVertex[1].tu = 0;
	tlVertex[1].tv = 1;

	tlVertex[2].sx = (x+sizeX);
	tlVertex[2].sy = y;
	tlVertex[2].tu = 1;
	tlVertex[2].tv = 0;

	tlVertex[3].sx = (x+sizeX);
	tlVertex[3].sy = (y+sizeY);
	tlVertex[3].tu = 1;
	tlVertex[3].tv = 1;

	lpD3DDevice->SetTexture( 0, 0 );

	lpD3DDevice->DrawPrimitive( D3DPT_TRIANGLESTRIP ,
							D3DFVF_TLVERTEX  ,
							tlVertex,
							4,
							NULL);

	return TRUE;
}

int dsDrawColorBox( DWORD Color ,int x, int y, int sizeX, int sizeY )
{

	dsGetDrawOffset( &x , &y );

	return dsDrawColorBoxFloat( Color , (float)x, (float)y, (float)sizeX , (float)sizeY );
}



//그림 출력
int dsDrawTexImage( int Mat , int x, int y, int w, int h , DWORD Transp , int specular)
{
	dsGetDrawOffset( &x , &y );

	return dsDrawTexImageFloat ( Mat , (float)x,(float)y,(float)w,(float)h, Transp , specular );

}


//그림 출력
//int dsDrawTexImage( int Mat , int x, int y, float w, float h , float tx, float ty, float tw, float th, int Transp )
int dsDrawTexImage( int Mat, int x, int y, int w, int h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp)
{

	return dsDrawTexImageFloat( Mat, (float)x, (float)y, (float)w, (float)h, surW, surH, tLeft, tTop, tRight, tBottom, Transp);
}

int dsDrawTexImageFloat( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp)
{
	
	D3DTLVERTEX tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= RGBA_MAKE( 255,255,255,Transp );
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz = 0;
	}
	
	
	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = 1*(tLeft/surW);
	tlVertex[0].tv = 1*(tTop/surH);

	tlVertex[1].sx = x;
	tlVertex[1].sy = (y+h);
	tlVertex[1].tu = 1*(tLeft/surW);
	

	tlVertex[1].tv = 1*((tBottom+1)/surH);

	tlVertex[2].sx = (x+w);
	tlVertex[2].sy = y;

	tlVertex[2].tu = 1*((tRight+1)/surW);
	tlVertex[2].tv = 1*(tTop/surH);

	tlVertex[3].sx = (x+w);
	tlVertex[3].sy = (y+h);
	tlVertex[3].tu = 1*((tRight+1)/surW);
	tlVertex[3].tv = 1*((tBottom+1)/surH);
	
	//뒤집힌면 그리기
	//lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
	if(lpD3DDevice != NULL)
	{
		
		// Turn on Z-buffering

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZWRITEENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZFUNC,   D3DCMP_LESSEQUAL );
		


		// null out the texture handle
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREHANDLE, 0 );

		// turn on dithering
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_DITHERENABLE, TRUE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREADDRESS, D3DTADDRESS_WRAP );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE ); 

		// D3DFILTER_LINEAR
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAG, D3DFILTER_LINEAR );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMIN, D3DFILTER_LINEAR );
 
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_SPECULARENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_COLORKEYENABLE, FALSE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ALPHABLENDENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA );
		
		smRender.AlphaTestDepth = 60;
		

		lpD3DDevice->SetTextureStageState( 0, D3DTSS_MINFILTER, D3DTFN_POINT  );
        lpD3DDevice->SetTextureStageState( 0, D3DTSS_MAGFILTER, D3DTFG_POINT  );

		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
		

		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0]->lpD3DTexture != NULL)
			{
				if(FAILED(lpD3DDevice->SetTexture( 0, smMaterial[Mat].smTexture[0]->lpD3DTexture )))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}

				
				if(FAILED(lpD3DDevice->DrawPrimitive( D3DPT_TRIANGLESTRIP ,
								D3DFVF_TLVERTEX  ,
								tlVertex,
								4,

								NULL)))
				{
					OutputDebugString("DrawPrimitive Error");
					return FALSE;
				}
			}
		}
		
		lpD3DDevice->SetTextureStageState( cnt, D3DTSS_MINFILTER, D3DTFN_LINEAR  );
        lpD3DDevice->SetTextureStageState( cnt, D3DTSS_MAGFILTER, D3DTFG_LINEAR  );
	}	
	

	return TRUE;
}





//int Transp
//그림 출력
int dsDrawTexImageFloat( int Mat , float x, float y, float w, float h , DWORD dwColor , int specular )
{
	int clipLeft;
	int clipTop;
	int clipRight;
	int clipBottom;
	DWORD dwClr;
	
	clipLeft = 0;
	clipTop = 0;
	clipRight = WinSizeX;
	clipBottom = WinSizeY;
	
	//Clipping 영역을 완전히 벗어나면...
	if ((x >= clipRight) || (y >= clipBottom) || ((x + w) <= clipLeft) || ((y+h) <= clipTop))
		return FALSE;
	
	//원래 사각 영역의 크기는 0, 0, 127, 127 이지만 이렇게 찍을 경우. 한 픽셀이 빠져서 0, 0, 128, 128로 보정한다.
	float x1 = x;
	float y1 = y;
	float x2 = (x+w);
	float y2 = (y+h);
	

	//x1, y1, x2, y2 는 클립된 사각영역이다..
	D3DTLVERTEX tlVertex[4];
	int cnt;

	if ( dwColor<256 )
		dwClr = RGBA_MAKE( 255,255,255,dwColor );
	else
		dwClr = dwColor;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1.f;
		tlVertex[cnt].color	= dwClr;
		tlVertex[cnt].specular  =  RGBA_MAKE( specular,specular,specular,0 );
		tlVertex[cnt].sz = 0;
	}
	
	tlVertex[0].sx = x1;
	tlVertex[0].sy = y1;
	tlVertex[0].tu = 0.0f;
	tlVertex[0].tv = 0.0f;
	
	tlVertex[1].sx = x1;
	tlVertex[1].sy = y2;
	tlVertex[1].tu = 0.0f;
	tlVertex[1].tv = 1.0f;
	
	tlVertex[2].sx = x2;
	tlVertex[2].sy = y1;
	tlVertex[2].tu = 1.0f;
	tlVertex[2].tv = 0.0f;
	
	tlVertex[3].sx = x2;
	tlVertex[3].sy = y2;
	tlVertex[3].tu = 1.0f;
	tlVertex[3].tv = 1.0f;
	

	//뒤집힌면 그리기
	//lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
	if(lpD3DDevice != NULL)
	{
		  // Turn on Z-buffering
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZWRITEENABLE, TRUE );
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZFUNC,   D3DCMP_LESSEQUAL );
		//	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE, D3DZB_USEW );//TRUE );


		// null out the texture handle
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREHANDLE, 0 );

		// turn on dithering
		//D3DDevice->SetRenderState( D3DRENDERSTATE_DITHERENABLE, TRUE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREADDRESS, D3DTADDRESS_WRAP);
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE ); 

		// D3DFILTER_LINEAR
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAG, D3DFILTER_LINEAR );
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMIN, D3DFILTER_LINEAR );
 
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_SPECULARENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_COLORKEYENABLE, FALSE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ALPHABLENDENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA );

		smRender.AlphaTestDepth = 60;

		lpD3DDevice->SetTextureStageState( 0, D3DTSS_MINFILTER, D3DTFN_POINT  );
        lpD3DDevice->SetTextureStageState( 0, D3DTSS_MAGFILTER, D3DTFG_POINT  );

		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMIN, D3DTFN_POINT );
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAG, D3DTFN_POINT );
		

		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0]->lpD3DTexture != NULL)
			{
				if(FAILED(lpD3DDevice->SetTexture( 0, smMaterial[Mat].smTexture[0]->lpD3DTexture )))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}

				
				if(FAILED(lpD3DDevice->DrawPrimitive( D3DPT_TRIANGLESTRIP ,
								D3DFVF_TLVERTEX  ,
								tlVertex,
								4,
								NULL)))
				{
					OutputDebugString("DrawPrimitive Error");
					return FALSE;
				}
			}
		}
		
		lpD3DDevice->SetTextureStageState( cnt, D3DTSS_MINFILTER, D3DTFN_LINEAR  );
        lpD3DDevice->SetTextureStageState( cnt, D3DTSS_MAGFILTER, D3DTFG_LINEAR  );
		//D3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREADDRESS, D3DTADDRESS_WRAP);
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMIN, D3DFILTER_LINEAR );
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAG, D3DFILTER_LINEAR );
	}	
	//lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_CW );

	return TRUE;
}

int dsDrawTexImageFloatColor( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, DWORD dwColor )
{
	
	D3DTLVERTEX tlVertex[4];
	int cnt;

	for(cnt=0;cnt<4;cnt++)
	{
		tlVertex[cnt].rhw = 1;
		tlVertex[cnt].color	= dwColor;
		tlVertex[cnt].specular  =  RGBA_MAKE( 0,0,0,0 );
		tlVertex[cnt].sz = 0;
	}
	
	
	tlVertex[0].sx = x;
	tlVertex[0].sy = y;
	tlVertex[0].tu = 1*(tLeft/surW);
	tlVertex[0].tv = 1*(tTop/surH);

	tlVertex[1].sx = x;
	tlVertex[1].sy = (y+h);
	tlVertex[1].tu = 1*(tLeft/surW);
	

	tlVertex[1].tv = 1*((tBottom+1)/surH);

	tlVertex[2].sx = (x+w);
	tlVertex[2].sy = y;

	tlVertex[2].tu = 1*((tRight+1)/surW);
	tlVertex[2].tv = 1*(tTop/surH);

	tlVertex[3].sx = (x+w);
	tlVertex[3].sy = (y+h);
	tlVertex[3].tu = 1*((tRight+1)/surW);
	tlVertex[3].tv = 1*((tBottom+1)/surH);
	
	//뒤집힌면 그리기
	//lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
	if(lpD3DDevice != NULL)
	{
		
		// Turn on Z-buffering

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZWRITEENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZFUNC,   D3DCMP_LESSEQUAL );
		


		// null out the texture handle
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREHANDLE, 0 );

		// turn on dithering
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_DITHERENABLE, TRUE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREADDRESS, D3DTADDRESS_WRAP );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREPERSPECTIVE, TRUE ); 

		// D3DFILTER_LINEAR
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAG, D3DFILTER_LINEAR );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMIN, D3DFILTER_LINEAR );
 
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_SPECULARENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_COLORKEYENABLE, FALSE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_TEXTUREMAPBLEND, D3DTBLEND_MODULATE );

		lpD3DDevice->SetRenderState( D3DRENDERSTATE_ALPHABLENDENABLE, TRUE );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_INVSRCALPHA );
		lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND, D3DBLEND_SRCALPHA );
		
		smRender.AlphaTestDepth = 60;
		

		lpD3DDevice->SetTextureStageState( 0, D3DTSS_MINFILTER, D3DTFN_POINT  );
        lpD3DDevice->SetTextureStageState( 0, D3DTSS_MAGFILTER, D3DTFG_POINT  );

		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND, D3DBLEND_ONE);
		//lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND, D3DBLEND_ONE);
		

		if(smMaterial[Mat].smTexture[0] != NULL)
		{
			if(smMaterial[Mat].smTexture[0]->lpD3DTexture != NULL)
			{
				if(FAILED(lpD3DDevice->SetTexture( 0, smMaterial[Mat].smTexture[0]->lpD3DTexture )))
				{
					OutputDebugString("SetTexture Error");
					return FALSE;
				}

				
				if(FAILED(lpD3DDevice->DrawPrimitive( D3DPT_TRIANGLESTRIP ,
								D3DFVF_TLVERTEX  ,
								tlVertex,
								4,

								NULL)))
				{
					OutputDebugString("DrawPrimitive Error");
					return FALSE;
				}
			}
		}
		
		lpD3DDevice->SetTextureStageState( cnt, D3DTSS_MINFILTER, D3DTFN_LINEAR  );
        lpD3DDevice->SetTextureStageState( cnt, D3DTSS_MAGFILTER, D3DTFG_LINEAR  );
	}	
	

	return TRUE;
}
