// MontariaPintura.h - see MontariaPintura.cpp.
#ifndef _MONTARIA_PINTURA_H
#define _MONTARIA_PINTURA_H

#ifndef _WINDEF_
#ifndef PTCROMA_ALONE
#include <windows.h>
#else
typedef unsigned char	BYTE;
typedef unsigned int	DWORD;
#endif
#endif

#define CROMA_MAX	7		// 1..7; 0 is the mount as the artist drew it

int  Croma_Find( const char *szPath );		// the mount picture's number, -1 for a picture that takes no croma
// lpBits: B, G, R(, A), read from the file. Mount: its place in MountList (which seven colours it has).
void Croma_Paint( int Tex, int Mount, int Croma, BYTE *lpBits, int Width, int Height, int Pitch, int Bytes, int BottomUp );

#endif
