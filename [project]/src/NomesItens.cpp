// NomesItens.cpp - an item's name in Portuguese, only where it is shown (traducao.md).
// The server already gives new items their Portuguese name (SrcServer/Nomes.cpp). An item a player already had keeps
// the English one inside: the name is part of the item's check sum (playsub.cpp). So never write the result back.
#include <string.h>
#include "NomesItens.hpp"
#ifndef PT_SERVER_EXE			// server.exe shows nothing and has no language setting
#include "lang\\pt_lang.h"

static const char *const Table[][2] = {
#include "NomesItens.h"
};
#endif

char *NomeItemPt( const char *name )
{
#ifndef PT_SERVER_EXE
	int a = 0, b = (int)( sizeof(Table)/sizeof(Table[0]) )-1;
	if ( name && PtLang_Get()==PT_LANG_BRAZIL ) {
		while ( a<=b ) {
			int m = ( a+b )/2, c = strcmp( name , Table[m][0] );
			if ( !c ) return (char *)Table[m][1];
			if ( c<0 ) b = m-1; else a = m+1;
		}
	}
#endif
	return (char *)name;
}
