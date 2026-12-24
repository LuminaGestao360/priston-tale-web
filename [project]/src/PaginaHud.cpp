// PaginaHud.cpp - the game's own HUD given over to the page (celular.md)
//
// On a phone the bottom bar of the PC (orbs, potions, buttons of 24 pixels) is too small to read or to touch, and the
// minimap sits where the right thumb works. The page draws its own there and says so with PtWeb_Hud:
//   bits          PT_HUD_* of PaginaHud.h
//   buffX, buffY  moves the icons of the effects (blessings, potions with a time), in the game's pixels
//   mapX, mapY    where the minimap goes; -1 = where it always was
// The bar still comes back under the bag, the status and the skills: those windows are drawn around it.
// Nobody calls it (a PC, an older page): everything stays where it was.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "sinbaram\\sinlinkheader.h"
#include "field.h"
#include "playsub.h"
#include "FullZoomMap.h"
#include "PaginaHud.h"

#ifdef PT_WEB
#include <emscripten.h>

extern int GameMode;
extern int ExitButtonClick;
extern int EachTradeButton;
extern "C" int PtWeb_TouchUi( int x , int y );		// Winmain.cpp

int PtHudBits = 0;
int PtHudBuffX = 0, PtHudBuffY = 0;
static int HudMapX = -1, HudMapY = -1;

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Hud( int bits , int buffX , int buffY , int mapX , int mapY )
{
	PtHudBits = bits;
	PtHudBuffX = buffX; PtHudBuffY = buffY;
	HudMapX = mapX; HudMapY = mapY;
	return bits;
}

int PtHud_MapX() { return HudMapX>=0 ? HudMapX : 656+(WinSizeX-800); }
int PtHud_MapY() { return HudMapY>=0 ? HudMapY : 426+(WinSizeY-600); }

// Where the small picture of the chosen monster or player goes (its middle, in the game's pixels; -1 = where it always
// was, the top right corner, which on a phone is the minimap's)
static int HudTargetX = -1, HudTargetY = -1;
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_HudTarget( int x , int y )
{
	HudTargetX = x; HudTargetY = y;
	return TRUE;
}
float PtHud_TargetX() { return HudTargetX>=0 ? (float)HudTargetX/WinSizeX : 0.92f; }
float PtHud_TargetY() { return HudTargetY>=0 ? (float)HudTargetY/WinSizeY : 0.1f; }

// Ends the talk with an NPC (its large picture and the text under it), as walking away does. Done by the game in its
// own step: a function called by the page cannot open files.
static int HudEndTalk = 0;
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_EndTalk()
{
	HudEndTalk = 1;
	return DispEachMode ? TRUE : FALSE;
}
// The large map (the place and the whole land), as a double click on the minimap opens it: 1 open, 0 close.
static int HudBigMap = -1;
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_BigMap( int on )
{
	HudBigMap = on ? 1 : 0;
	return TRUE;
}
void PtHud_Frame()
{
	if ( HudBigMap>=0 ) {
		int on = HudBigMap;
		HudBigMap = -1;
		if ( on ) sinCheck_ShowHelpMap();
		else if ( g_IsDxProjectZoomIn>0 ) SetFullZoomMap( 0 );
	}
	if ( !HudEndTalk ) return;
	HudEndTalk = 0;
	if ( !DispEachMode ) return;
	if ( SkillMasterFlag ) sinSkillMasterClose();
	CancelAttack();
	DispEachMode = 0;
	CloseEachPlayer();
}

// the windows at the bottom, also while they slide away
static int HudPanel()
{
	return cInvenTory.OpenFlag || cCharStatus.OpenFlag || cSkill.OpenFlag ||
		sinMoveKindInter[SIN_INVENTORY]>0 || sinMoveKindInter[SIN_CHARSTATUS]>0 || sinMoveKindInter[SIN_SKILL]>0;
}

int PtHud_Slide()
{
	if ( !( PtHudBits&PT_HUD_BAR ) || GameMode!=2 ) return 0;
	return HudPanel() || MouseItem.Flag || ExitButtonClick ? 0 : 256;
}

// Module.ptVitals, for the page's own bars. exp: thousandths of a percent of the level (0 to 100000).
// open: 1 bag, 2 status, 4 skills, 8 a shop, 16 trade, 32 warehouse, 64 another window that takes every click,
// 128 the minimap is on, 256 something held by the pointer, 512 talking to an NPC (its large picture),
// 1024 the large map.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Vitals()
{
	if ( GameMode!=2 || !lpCurPlayer || !sinChar ) return FALSE;
	int open = 0;
	if ( cInvenTory.OpenFlag ) open |= 1;
	if ( cCharStatus.OpenFlag ) open |= 2;
	if ( cSkill.OpenFlag ) open |= 4;
	if ( cShop.OpenFlag || cCharShop.OpenFlag || cMyShop.OpenFlag ) open |= 8;
	if ( cTrade.OpenFlag ) open |= 16;
	if ( cWareHouse.OpenFlag ) open |= 32;
	// a point where nothing is drawn: only what takes every click answers. Not the "trade, party" box of a player one
	// has chosen, which leaves the hands free, nor an item on the pointer (256)
	if ( !EachTradeButton && !MouseItem.Flag && PtWeb_TouchUi( WinSizeX/2 , -1000 ) ) open |= 64;
	if ( cInterFace.sInterFlags.MapOnFlag ) open |= 128;
	if ( MouseItem.Flag ) open |= 256;
	if ( DispEachMode && chrEachPlayer.Flag ) open |= 512;
	if ( g_IsDxProjectZoomIn>0 ) open |= 1024;

	int exp = 0;
	if ( sinChar->Level>0 ) {
		double from = (double)GetNextExp( sinChar->Level-1 ) , to = (double)GetNextExp( sinChar->Level );
		if ( to>from ) exp = (int)( ( (double)GetXorExp64( sinChar )-from )*100000.0/( to-from ) );
		if ( exp<0 ) exp = 0;
		if ( exp>99999 ) exp = 99999;
	}
	EM_ASM( {
		var o = {}; o.hp = $0; o.hpMax = $1; o.mp = $2; o.mpMax = $3; o.sp = $4; o.spMax = $5; o.exp = $6; o.level = $7;
		o.open = $8; o.points = $9; o.skillPoints = $10; o.field = $11;
		var s = ''; for ( var p = $12; HEAPU8[p]; p++ ) s += String.fromCharCode( HEAPU8[p] );
		o.name = s; Module['ptVitals'] = o;
	} , (int)sinGetLife() , (int)sinChar->Life[1] , (int)sinGetMana() , (int)sinChar->Mana[1] , (int)sinGetStamina() , (int)sinChar->Stamina[1] ,
		exp , (int)sinChar->Level , open , (int)sinChar->StatePoint , (int)sinSkill.SkillPoint ,
		lpCurPlayer->OnStageField>=0 ? (int)StageField[ lpCurPlayer->OnStageField ]->FieldCode : -1 , lpCurPlayer->smCharInfo.szName );
	return TRUE;
}
#endif
