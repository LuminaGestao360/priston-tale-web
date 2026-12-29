// Aparencia.h - the look a player chose when creating the character: hair colour, eyes and mark
// (aparencia.md). It lives in the end of smCHAR_INFO::szModelName2, the head's file name, so it is
// saved with the character and the other players get it with the rest of him. The head's pictures are
// painted here, on this machine.
#ifndef _APARENCIA_H
#define _APARENCIA_H

#include "AparenciaPintura.h"

#define PTLOOK_FREE_HAIRS	13			// hairs to choose from in the creation: all of a class (HEAREPOTION_MAX)

// In a character of the selection list (_TRANS_CHAR_INFO::dwTemp): [0] this, [1] the look
#define PTLOOK_LIST_SIGN	0x4B4F4F4C

// Why in the name's own room: of another player the server sends only the first 192 bytes
// (smCHAR_INFO_QUICK_SIZE), and every one of them has a use, but a head's name never passes 31
// letters (CheckUserModel) of the 60 it has.
#define PTLOOK_PLACE		40
inline DWORD PtLook_Of( const smCHAR_INFO *lpInfo )
{
	DWORD dwLook;
	memcpy( &dwLook, lpInfo->szModelName2+PTLOOK_PLACE, sizeof(dwLook) );
	return ( dwLook&PTLOOK_SIGN_MASK )==PTLOOK_SIGN && lstrlen( lpInfo->szModelName2 )<PTLOOK_PLACE ? dwLook : 0;
}
inline void PtLook_Put( smCHAR_INFO *lpInfo, DWORD dwLook )		// 0 = none
{
	memcpy( lpInfo->szModelName2+PTLOOK_PLACE, &dwLook, sizeof(dwLook) );
}

extern DWORD PtLook_New;				// the look of the character being created
extern int PtLook_Turn;					// how far he is turned on that screen (ANGLE_*)
extern int PtLook_Near;					// 1 the face, 0 more of the body
extern int PtLook_Page;					// the page draws that screen's buttons (PtWeb_CreateUi)

void PtLook_Begin( smCHAR *lpChar );	// around the drawing of his head: his own pictures in it
void PtLook_End();
class smMATERIAL_GROUP;
void PtCroma_Begin( smMATERIAL_GROUP *lpGroup, int Mount, int Croma );	// the same around a mount (Mount.cpp); ends with PtLook_End
void PtLook_Clear();					// drops the painted pictures

// smTexture.cpp, before that: TRUE when this picture has to be made larger to be painted, and its new size
int PtLook_Larger( int Width, int Height, int *lpWidth, int *lpHeight );
// smTexture.cpp, after a picture was read from its file and before it goes to the video card
void PtLook_Loaded( BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp );

char *PtLook_HairName( int JobCode, int Hair );		// playsub.cpp: the head's file, Hair from 0
// The head to load for szHead: the class's plain one with the same hair, when he hides the helmet of his
// rank. smCHAR_INFO::szModelName2 always keeps the real one (AddLoaderPattern puts it back).
const char *PtLook_ShownHead( DWORD dwLook, const char *szHead );
// "Ver o futuro" (aparencia.md): what a class wears at level 200, with this hair
int PtLook_FutureBody( int JobCode, char *szFile );				// FALSE = the class has none
void PtLook_FutureHead( int JobCode, int Hair, char *szFile );
DWORD PtLook_FutureWeapon( int JobCode );
extern int PtLook_Future;				// the creation screen shows it now: the class fights, as in the field
int PtLook_HairNumber( const char *szHead );		// the other way, for any class and rank; -1 = not a head

#endif
