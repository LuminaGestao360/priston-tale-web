// Festas.cpp - the festive dates of the page's calendar (festas.md)
//
// The dates live on the page (festas.js): it tells the game what to show, so a feast begins and ends by
// itself, with no restart of server.exe. Only what is seen changes; nothing here reaches the server.
//   Module.ptFesta.natal	read at login: 1 loads the Christmas maps of Ricarten and Pillai, as the
//				server's *ENABLE_CHRISTMAS does (either one is enough)
//   Module.ptFesta.verao	read as Ricarten is loaded: 1 puts the summer pool on its big fountain. The pieces
//				(verao_*.smd, made by tools/temas/verao.py) are models of their own, like the map's
//				v-ani: the map file stays the same, nobody bumps into them and the server ignores them
//   PtWeb_Festa(effect,side,up,ahead,sound)	one firework: a script of Effect\Particle\Script, by its
//				number in s_Effects. side and up are a place on the screen, in % of the way from the
//				player to its edge (-100 left, 100 right or top), so it is seen at any zoom, camera
//				angle and screen shape; ahead: world units beyond the player. sound: 1 = with its
//				bang. Returns 1 if it was taken: 0 = outside a town, or too many waiting
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "field.h"
#include "effectsnd.h"
#include "HoBaram\\HoLinkHeader.h"
#include "HoBaram\\HoNewParticleLinkHeader.h"
#include "Festas.h"

#ifdef PT_WEB
#include <emscripten.h>

static char *s_Effects[] = {
	"FireCrackerNormal", "FireCrackerStar", "FireCrackerMoon", "FireCrackerHeart", "FireCrackerAll",
	"FireCrackerBombStar", "FireCrackerBombMoon", "FireCrackerBombHeart",
	// written into the game's files by the page (festas.js)
	"FestaOuro", "FestaVerde", "FestaAzul", "FestaRosa", "FestaBranco",
	"FestaConfete",		// kept for Carnaval: the page does not write it yet
};
#define FESTA_EFFECTS	(int)( sizeof(s_Effects)/sizeof(s_Effects[0]) )
#define FESTA_WAITING	16

struct FestaShot { int Effect, Side, Up, Ahead, Sound; };
static FestaShot s_Shots[FESTA_WAITING];
static int s_nShots = 0;

// the camera (Winmain.cpp): its turn, and the tilt and distance on the screen
extern int any, ViewAnx, ViewDist;
extern int WinSizeX, WinSizeY;

static int InTown()
{
	if ( !lpCurPlayer || lpCurPlayer->OnStageField<0 ) return FALSE;
	sFIELD *f = StageField[lpCurPlayer->OnStageField];
	return f && f->State==FIELD_STATE_VILLAGE;
}

// A function called by the page cannot open files, and a new effect is read from one: it waits for the game's own step
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Festa( int effect , int side , int up , int ahead , int sound )
{
	if ( effect<0 || effect>=FESTA_EFFECTS || s_nShots>=FESTA_WAITING || !InTown() ) return FALSE;
	FestaShot s = { effect , side , up , ahead , sound };
	s_Shots[s_nShots++] = s;
	return TRUE;
}

int PtFesta_Christmas()
{
	return MAIN_THREAD_EM_ASM_INT( { var f = Module['ptFesta']; return f && f.natal ? 1 : 0; } );
}

int PtFesta_Summer()
{
	return MAIN_THREAD_EM_ASM_INT( { var f = Module['ptFesta']; return f && f.verao ? 1 : 0; } );
}

// the names end in .ase, as all the maps' do: the game opens the .smd
static char *s_Summer[] = {
	"field\\ricarten\\verao_agua.ase", "field\\ricarten\\verao_beira.ase",
	"field\\ricarten\\verao_praca.ase", "field\\ricarten\\verao_varais.ase",
};

void PtFesta_AddObjects( char *szStage , smSTAGE_OBJECT *lpObjects )
{
	if ( !lpObjects || !strstr( szStage , "village-2" ) || !PtFesta_Summer() ) return;
	for ( int i=0; i<(int)( sizeof(s_Summer)/sizeof(s_Summer[0]) ); i++ ) {
		// an older site does not list them: only a lookup, nothing is downloaded
		char szSmd[128];
		lstrcpy( szSmd , s_Summer[i] );
		lstrcpy( strrchr( szSmd , '.' ) , ".smd" );
		if ( GetFileAttributes( szSmd )!=INVALID_FILE_ATTRIBUTES ) lpObjects->AddObjectFile( s_Summer[i] );
	}
}

void PtFesta_Frame()
{
	if ( !s_nShots ) return;
	if ( InTown() ) {
		for ( int i=0; i<s_nShots; i++ ) {
			FestaShot &s = s_Shots[i];
			// half the picture's height is 3/8 of the distance: viewdistZ is WinSizeY*800/600
			int High = ( ViewDist+s.Ahead )*3/8;
			int Wide = High*WinSizeX/max( WinSizeY , 1 );
			GetMoveLocation( Wide*s.Side/100*fONE , High*s.Up/100*fONE , s.Ahead*fONE , ViewAnx&ANGCLIP , any , 0 );
			POINT3D Pos;
			Pos.x = lpCurPlayer->pX+GeoResult_X;
			Pos.y = lpCurPlayer->pY+max( GeoResult_Y , 24*fONE );		// never under the ground
			Pos.z = lpCurPlayer->pZ+GeoResult_Z;
			g_NewParticleMgr.Start( s_Effects[s.Effect] , Pos );
			if ( s.Sound ) esPlaySound( 23+( rand()%3 ) , 300 );
		}
	}
	s_nShots = 0;
}

#else

int  PtFesta_Christmas() { return 0; }
int  PtFesta_Summer() { return 0; }
void PtFesta_AddObjects( char * , smSTAGE_OBJECT * ) {}
void PtFesta_Frame() {}

#endif
