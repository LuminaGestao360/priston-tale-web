// Wings.h - asas: wings on a character's back, from a wing item in the costume slot.
//
// The wings are the costume wing effect of the PT client data (Effect\NewEffect\CostumeWing*Effect.lua:
// the flapping Wing*.smd meshes), three colours. Three costume items are wings (Wings_TypeOfCode); worn
// in the costume slot they show wings and leave the body as it is (armour, or the guarda-roupa look).
// Everyone sees them: the type goes out in smCHAR_INFO dwCostumeWing with the character info, and
// character.cpp draws them on the back of whoever has one (Wings_Draw).
#pragma once

class smCHAR;
class smPAT3D;
struct POINT3D;

#define WING_NONE	0
#define WING_WHITE	1
#define WING_RED	2
#define WING_BLUE	3

int  Wings_TypeOfCode( DWORD dwCode );		// WING_* for a wing item, WING_NONE for anything else
void Wings_SetMine( int type );				// the player's wings (the costume slot changed): tells the others
// draw the wings of this character, after its body (the bones are posed for this frame)
void Wings_Draw( smCHAR *lpChar, smPAT3D *lpAnim, POINT3D *lpPosi, POINT3D *lpAngle, POINT3D *lpCamPosi, POINT3D *lpCamAngle );
int  Wings_ChatCommand( char *szMessage );	// /asa: TRUE when it was ours
