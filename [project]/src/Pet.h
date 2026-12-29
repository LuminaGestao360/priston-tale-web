// Pet.h - the companions ("Pets", pets.md) seen in the game: each walks beside its owner.
#pragma once

class smCHAR;
class scITEM;

void PtPet_Line( const char *szLine );		// "#PTPET|player|kind|level;stage;star;hearts;hungry|name" from the server (netplay.cpp)
void PtPet_Frame();							// once a frame in the game: asks the server now and then
void PtPet_Draw( smCHAR *lpOwner );			// smCHAR::Draw, right after the owner's body
void PtPet_Names();							// the names their owners gave them (Winmain.cpp, with the other names)
int  PtPet_My( struct sPETNOW *lpNow );		// the player's own, as the server says, for its bonus: FALSE when none walks with him
int  PtPet_Dragon();						// the first of the four little dragons he had (1 to 4), 0 when the server has not said
int  PtPet_Brings();						// what is arriving now was picked up by the companion
int  PtPet_HidesGuide();					// the beginner's guide is not to be drawn: his own companion is here
int  PtPet_WillFetch( scITEM *lpItem );		// this one is for his pet to pick up (AutoHunt.cpp leaves it)
int  PtLoot_Wants( int code , int mask );	// is it in this choice (LOOT_, sinPetBonus.h)?
int  PtLoot_WasThrown( scITEM *lpItem );	// he threw it away himself: neither the pet nor the hunt picks it up again
void PtPet_Thrown();						// he throws an item away himself: it does not bring it back
