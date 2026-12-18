// Mount.h - montarias: the player rides a mount (community models from the RaGEZONE mount pack).
//
// The mount is drawn under the player, and the player's body plays the rider animation
// (game data char\mount\<name>\ and char\mount\rider\<name>-rider.smb). The rider animation
// replaces the body's own motion only while the player is drawn, so the shared skeleton other
// characters use is untouched. Chat: /montar [nome] and /desmontar. Prototype: only the player's
// own client shows the mount for now (others still see the player walking).
#pragma once

class smCHAR;

int  Mount_ChatCommand( char *szMessage );	// /montar, /desmontar: TRUE when it was ours
void Mount_BeginDraw( smCHAR *lpChar );		// smCHAR::Draw, after the pattern is placed
void Mount_EndDraw( smCHAR *lpChar );		// smCHAR::Draw, on the way out
int  Mount_Riding();							// index of the mount ridden, -1 none

// smCHAR::Draw holds one of these: begins on construction, ends on every return.
struct MountDrawScope {
	smCHAR *lpChar;
	MountDrawScope( smCHAR *c ) : lpChar( c ) { Mount_BeginDraw( c ); }
	~MountDrawScope() { Mount_EndDraw( lpChar ); }
};
