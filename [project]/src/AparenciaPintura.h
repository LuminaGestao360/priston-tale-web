// AparenciaPintura.h - see AparenciaPintura.cpp.
#ifndef _APARENCIA_PINTURA_H
#define _APARENCIA_PINTURA_H

#ifndef _WINDEF_
#ifndef PTLOOK_ALONE
#include <windows.h>
#else
typedef unsigned char	BYTE;
typedef unsigned int	DWORD;
#endif
#endif

// The look (PtLook_Of, Aparencia.h): bits 0-3 hair colour, 4-7 eyes, 8-11 mark, 16-31 the signature. 0 in a part =
// as the picture was drawn. Without the signature (old saves) the whole of it is ignored.
#define PTLOOK_SIGN			0xA5C30000
#define PTLOOK_SIGN_MASK	0xFFFF0000
#define PTLOOK_HAIR( d )	( (d)&15 )
#define PTLOOK_EYE( d )		( ( (d)>>4 )&15 )
#define PTLOOK_MARK( d )	( ( (d)>>8 )&15 )
#define PTLOOK_HAIR_MAX		9		// black, brown, red, blond, silver, blue, green, pink, purple
#define PTLOOK_EYE_MAX		7		// blue, green, brown, amber, grey, violet, red
#define PTLOOK_MARK_MAX		6		// make-up, war paint, scar, tribal, dark band, freckles

int PtLook_Find( const char *szPath );				// the head picture's number, -1 for any other picture
DWORD PtLook_Relevant( int Tex, DWORD dwLook );		// the parts of the look that change this picture
// lpBits: B, G, R(, A), read from the file
void PtLook_Paint( int Tex, DWORD dwBits, BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp );

#endif
