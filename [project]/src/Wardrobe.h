// Wardrobe.h - "guarda-roupa" (transmog): the body can show another armour or robe than the one worn.
//
// Every armour or robe the character puts on unlocks its look. The player picks one of the
// looks unlocked (on the web, from the site's Guarda-roupa panel) and the body shows it while
// the worn armour keeps its stats. A look shows only over an armour of the same kind (armour
// over armour, robe over robe), and the costume slot, when its view is on, still wins over it.
// Others see the look too: it is the body item the client sends (wStickItems), as with costumes.
//
// The looks unlocked and the one chosen are kept per character in the save the server stores
// (sGAME_SAVE_INFO dwWardrobe_*, record.h): written with the rest of the save, read at login.
#pragma once

struct sGAME_SAVE_INFO;

extern DWORD WardrobeLook;					// the look chosen (an armour or robe code), 0: none

DWORD Wardrobe_Show( DWORD dwArmor );		// what the body shows for this worn armour
void  Wardrobe_ArmorWorn( DWORD dwCode );	// the armour slot changed (playsub.cpp): unlocks it
void  Wardrobe_Frame();						// once per frame: does what the page asked for
int   Wardrobe_ChatCommand( char *szMessage );	// /visual: TRUE when it was ours
void  Wardrobe_Record( sGAME_SAVE_INFO *lpSave );		// into the save (RecordGameData)
void  Wardrobe_Restore( sGAME_SAVE_INFO *lpSave );	// from the save, at login
