// AutoHunt.h - "auto caca" (auto up): the character hunts by itself.
//
// While it is on, each frame the character picks the nearest live monster within reach and
// attacks it (with the right-button skill when one is set and the option is on), and drinks a
// life or mana potion from the belt (slots 1-3) when either falls below its threshold. It never
// attacks in a town and turns itself off when the character dies.
//
// Turned on and off with the chat command /auto (see AutoHunt_ChatCommand), and on the web by
// the page (PtWeb_AutoHunt, used by the site's buttons).
#pragma once

struct sAUTOHUNT {
	int		On;
	int		Range;			// how far to look for monsters, in world units (64 = one map cell)
	int		LifePct;		// drink a life potion below this % of max life (0 = never)
	int		ManaPct;		// drink a mana potion below this % of max mana (0 = never)
	int		UseSkill;		// attack with the right-button skill when one is set
};

extern sAUTOHUNT AutoHunt;

void AutoHunt_Set( int on );
void AutoHunt_Frame();							// once per frame, from PlayPat3D (playmain.cpp)
int  AutoHunt_ChatCommand( char *szMessage );	// TRUE when the message was an /auto command
