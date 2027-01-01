// Mount.h - montarias: the player rides a mount (community models from the RaGEZONE mount pack).
//
// The mount is drawn under the player, and the player's body plays the rider animation
// (game data char\mount\<name>\ and char\mount\rider\<name>-rider.smb). The rider animation
// replaces the body's own motion only while the player is drawn, so the shared skeleton other
// characters use is untouched. Chat: /montar [nome] and /desmontar. Others see the mount through
// smTRANS_PLAYDATA.bUpdateInfo[2] (mount index+1, 0 none) and [3] (its croma, 0 the original colours).
//
// Cromas: seven more colours for each mount (MontariaPintura.cpp). They are bought with gems (SrcServer\Cromas.cpp).
#pragma once

class smCHAR;
struct sGAME_SAVE_INFO;

int  Mount_ChatCommand( char *szMessage );	// /montar, /desmontar: TRUE when it was ours
void Mount_BeginDraw( smCHAR *lpChar );		// smCHAR::Draw, after the pattern is placed
void Mount_EndDraw( smCHAR *lpChar );		// smCHAR::Draw, on the way out
int  Mount_HeadFrame( smCHAR *lpChar );		// smCHAR::Draw, for the head: the rider frame, -1 on foot
int  Mount_Lift( smCHAR *lpChar );			// how much higher the name and the click area go (fONE)
int  Mount_Riding();						// index of the mount ridden, -1 none
int  Mount_SpeedBonus();					// walking speed added by the mount ridden
int  Mount_NoSlow();						// what each mount does for its rider (MP_ in Mount.cpp)
int  Mount_SoftFall();
int  Mount_Cargo();
void Mount_Regen( float *lpLife, float *lpMana );
int  Mount_ItemUse( DWORD dwCode );			// right-click on a mount item: keep it in the collection, or ride / get off
void Mount_DrawTrail( const void *lpWho, const char *szEffect, POINT3D pos );	// particles behind whoever runs, while called every picture
int  Mount_IsItem( DWORD dwCode );							// TRUE for the item of a mount
DWORD Mount_ItemCode( int n );								// the item of the mount n of MountList, 0 when there is none
int  Mount_KeepItem( DWORD dwCode );						// the same, and tells the player that it is not sold nor thrown away
int  Mount_Croma();							// the croma of the mount ridden
void Mount_Record( sGAME_SAVE_INFO *lpSave );		// into the save (RecordGameData)
void Mount_Restore( sGAME_SAVE_INFO *lpSave );	// from the save, at login

#define MOUNT_KEEP_TEXT		"Montaria n\343o se vende na loja"

// smCHAR::Draw holds one of these: begins on construction, ends on every return.
struct MountDrawScope {
	smCHAR *lpChar;
	MountDrawScope( smCHAR *c ) : lpChar( c ) { Mount_BeginDraw( c ); }
	~MountDrawScope() { Mount_EndDraw( lpChar ); }
};
