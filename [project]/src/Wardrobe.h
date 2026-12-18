// Wardrobe.h - "guarda-roupa" (transmog): the body can show another armour or robe than the one worn.
//
// Every armour or robe the character puts on unlocks its look. The player picks one of the
// looks unlocked (on the web, from the site's Guarda-roupa panel, which keeps the list per
// character) and the body shows it while the worn armour keeps its stats. A look shows only
// over an armour of the same kind (armour over armour, robe over robe), and the costume slot,
// when its view is on, still wins over it. Others see the look too: it is the body item the
// client sends (wStickItems), as with costumes.
//
// Prototype: the list of looks lives in the browser (localStorage), not on the server.
#pragma once

extern DWORD WardrobeLook;					// the look chosen (an armour or robe code), 0: none

DWORD Wardrobe_Show( DWORD dwArmor );		// what the body shows for this worn armour
void  Wardrobe_ArmorWorn( DWORD dwCode );	// the armour slot changed (playsub.cpp): unlocks it
int   Wardrobe_ChatCommand( char *szMessage );	// /visual: TRUE when it was ours
