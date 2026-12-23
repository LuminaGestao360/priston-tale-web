// The legendary veterans of Ricarten (npc-cidades.md): NPCs with a player's body, weapon and wings, for show.
#ifndef _VETERANOS_H_
#define _VETERANOS_H_

class smCHAR;

struct VETERANO {
	const char	*szModel;			// folder of the model, made by tools/cidades/veteranos.py
	DWORD		dwWeapon;
	short		sGlow[4];			// a row of AgingBlinkColor (playsub.cpp)
	int			Wing, WingLevel;	// asas.md; 0: none
};

const VETERANO *Veterano_Of( smCHAR *c );		// NULL: not one of them
int Veterano_NoHat( smCHAR *c );				// no Santa hat: it hides their helmets, and the face of the mage's beast
void Veterano_Arm( smCHAR *c );					// from smCHAR::Draw: puts the weapon in the hand, once its files are here

#endif
