// Passo.h - how the player's own character walks past walls, monsters and people (fisica.md)
#pragma once
class smCHAR;

smCHAR *Passo_Move( int step );		// smCHAR::MoveAngle2 for lpCurPlayer, going round what is in the way. The one it walked into, or 0
void Passo_Stand();					// standing: a step out of the person it stopped inside of
