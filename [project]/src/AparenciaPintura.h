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

// The look (PtLook_Of, Aparencia.h): bits 0-3 hair colour, 4-7 and 12 eyes, 8-11 mark, 13 helmet hidden, 14-15 free, 16-31 the signature. 0 in a part =
// as the picture was drawn. Without the signature (old saves) the whole of it is ignored.
#define PTLOOK_SIGN			0xA5C30000
#define PTLOOK_SIGN_MASK	0xFFFF0000
#define PTLOOK_HAIR( d )	( (d)&15 )
#define PTLOOK_EYE( d )		( ( ( (d)>>4 )&15 )|( ( (d)>>8 )&16 ) )
#define PTLOOK_EYE_PUT( e )	( ( ( (e)&15 )<<4 )|( ( (e)&16 )<<8 ) )
#define PTLOOK_EYE_BITS		0x10F0
#define PTLOOK_NOHELMET		0x2000	// the helmet or crown of his rank is not drawn (PtLook_ShownHead)
#define PTLOOK_MARK( d )	( ( (d)>>8 )&15 )
#define PTLOOK_HAIR_MAX		9		// black, brown, red, blond, silver, blue, green, pink, purple
#define PTLOOK_EYE_MAX		27		// blue, green, brown, amber, grey, violet, red, then the drawn ones
#define PTLOOK_EYE_ART		8		// from here on a drawing (EyeArt): their names are in EyeArt, in order
#define PTLOOK_MARK_MAX		15		// make-up, war paint, scar, tribal, dark band, freckles, tear, lightning, runes, skull, blush, beauty spots, jewel, eyeliner, stars

int PtLook_Find( const char *szPath );				// the head picture's number, -1 for any other picture
DWORD PtLook_Relevant( int Tex, DWORD dwLook );		// the parts of the look that change this picture
// A drawn eye needs more points than a small head picture has (some irises are 8 across): TRUE and the
// size to make the picture before it is painted (PtLook_Scale)
int PtLook_Grown( int Tex, DWORD dwBits, int Width, int Height, int *lpWidth, int *lpHeight );
void PtLook_Scale( const BYTE *lpSrc, int Width, int Height, int Pitch, BYTE *lpDst, int Width2, int Height2, int Pitch2, int Bytes );
// lpBits: B, G, R(, A), read from the file
void PtLook_Paint( int Tex, DWORD dwBits, BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp );

#endif
