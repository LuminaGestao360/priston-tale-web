#ifndef	_DRAWSUB_HEADER

#define _DRAWSUB_HEADER

#define	dsARRAY_LEFT	0
#define	dsARRAY_TOP		0
#define	dsARRAY_RIGHT	1
#define	dsARRAY_BOTTOM	2


extern int	dsDrawOffsetArray;

extern int	dsDrawOffset_X;
extern int	dsDrawOffset_Y;

// widescreen.md - an info box (item / skill tooltip) is drawn as many tiles and text lines at
// different heights; while one of these is alive, every dsARRAY_BOTTOM piece gets the centred
// HUD's X shift whatever its height, so the box moves as one piece with the HUD it belongs to.
extern int	dsHudForce;
extern int	dsFit_X, dsFit_Y;		// janelas.md: see dsHudFit
struct dsHudForceScope {
	int Prev;
	dsHudForceScope() { Prev = dsHudForce; dsHudForce = 1; dsFit_X = dsFit_Y = 0; }
	~dsHudForceScope() { dsHudForce = Prev; dsFit_X = dsFit_Y = 0; }
};

// janelas.md - the player puts the game's own windows where he wants. Two pieces move:
//   DS_MOVE_BAR   the bottom bar with the bag, the status and the skills, which are drawn around it
//   DS_MOVE_LEFT  the windows of the left side: shop, warehouse, trade, aging, mix, smelting, personal shop
// Drawing gets the move in dsGetDrawOffset / dsTextLineOut, the mouse the same one in dsMenuCursorPos.
// Never change one side without the other.
#define DS_MOVE_BAR		0
#define DS_MOVE_LEFT	1
extern int	dsMoveOn;				// set only around sinDraw, like dsHudShift_X
extern int	dsMoveLeft;				// what is drawn from the top left corner now belongs to the left windows
struct dsMoveLeftScope {
	int Prev;
	dsMoveLeftScope( int On = 1 ) { Prev = dsMoveLeft; dsMoveLeft = On; }
	~dsMoveLeftScope() { dsMoveLeft = Prev; }
};
int dsMoveX( int which );			// how far each one is from its place, never out of the screen
int dsMoveY( int which );
int dsLeftOpen();					// is one of the left windows open?
// An info box hangs over its item: with the window moved it could leave the screen. Call inside a dsHudForceScope, with
// dsDrawOffsetArray already set: the whole box, picture and text, comes back in.
void dsHudFit( int x , int y , int w , int h );


int dsTextLineOut( HDC hdc , int x, int y, LPCTSTR lpszString , int nCount );		//문자열 출력
int dsGetDrawOffset( int *sx , int *sy );		//메뉴 좌표 보정
int dsMenuCursorPos( POINT *lpCursorPos , int Mode );	//메뉴커서 시물레이션

//색깔있는 상자 그린다
int dsDrawColorBox( DWORD Color ,int x, int y, int sizeX, int sizeY );
int dsDrawColorBoxFloat( DWORD Color ,float x, float y, float sizeX, float sizeY );

//그림 출력
int dsDrawTexImage( int Mat , int x, int y, int w, int h , DWORD Transp , int specular = 0);

int dsDrawTexImageFloat( int Mat , float x, float y, float w, float h , DWORD dwColor , int specular =0 );

int dsDrawTexImage( int Mat, int x, int y, int w, int h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp);
int dsDrawTexImageFloat( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, int Transp);

int dsDrawTexImageFloatColor( int Mat, float x, float y, float w, float h, float surW, float surH, float tLeft, float tTop, float tRight, float tBottom, DWORD dwColor );

#endif