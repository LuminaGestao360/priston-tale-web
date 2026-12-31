// PaginaHud.h - see PaginaHud.cpp
#ifndef _PAGINAHUD_H_
#define _PAGINAHUD_H_

#define PT_HUD_BAR		1		// the page draws the life, the skills and the buttons: no bottom bar while no window is open
#define PT_HUD_MAPNAME	2		// the page writes the name of the place over the minimap

#ifdef PT_WEB
extern int PtHudBits;
extern int PtHudBuffX, PtHudBuffY;		// how far the icons of the effects are from their place at the top left
int PtHud_Slide();						// how far down the bottom bar is: 0 in its place
int PtHud_MapX();						// the minimap's top left corner
int PtHud_MapY();
float PtHud_TargetX();					// the middle of the small picture of the chosen monster or player, parts of the screen
float PtHud_TargetY();
void PtHud_Frame();						// what the page asked for, once a frame
void PtEffects_Frame();					// HaPremiumItem.cpp: the same, an item of the bag to use
#else
#define PtHudBits 0
#define PtHudBuffX 0
#define PtHudBuffY 0
inline int PtHud_Slide() { return 0; }
#define PtHud_MapX() (656+(WinSizeX-800))
#define PtHud_MapY() (426+(WinSizeY-600))
#define PtHud_TargetX() 0.92f
#define PtHud_TargetY() 0.1f
inline void PtHud_Frame() {}
inline void PtEffects_Frame() {}
#endif
#endif
