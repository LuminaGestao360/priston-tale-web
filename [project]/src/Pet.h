// Pet.h - the companions ("Pets", pets.md) seen in the game: each walks beside its owner.
#pragma once

class smCHAR;

void PtPet_Line( const char *szLine );		// "#PTPET|player|kind|level;stage;star;hearts;hungry|name" from the server (netplay.cpp)
void PtPet_Frame();							// once a frame in the game: asks the server now and then
void PtPet_Draw( smCHAR *lpOwner );			// smCHAR::Draw, right after the owner's body
void PtPet_Names();							// the names their owners gave them (Winmain.cpp, with the other names)
int  PtPet_My( struct sPETNOW *lpNow );		// the player's own, as the server says, for its bonus: FALSE when none walks with him
