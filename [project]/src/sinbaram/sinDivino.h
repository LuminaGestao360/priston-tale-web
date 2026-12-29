// sinDivino.h - the divine items (divinos.md): earned in the Caminho dos Deuses (SrcServer/Divino.cpp) and never passed on.
// They cannot be sold, dropped, traded or used in a mix. A failure in the aging takes levels and never the item.
#pragma once
#define DIVINO_NUM		0x5000
#define DIVINO_CODES	(sinDA1|DIVINO_NUM),(sinDA2|DIVINO_NUM),(sinDG1|DIVINO_NUM),(sinDB1|DIVINO_NUM),(sinOA2|DIVINO_NUM),(sinOR1|DIVINO_NUM),	\
						(sinDS1|DIVINO_NUM),(sinOM1|DIVINO_NUM),(sinWA1|DIVINO_NUM),(sinWC1|DIVINO_NUM),(sinWD1|DIVINO_NUM),(sinWH1|DIVINO_NUM),	\
						(sinWM1|DIVINO_NUM),(sinWN1|DIVINO_NUM),(sinWP1|DIVINO_NUM),(sinWS1|DIVINO_NUM),(sinWS2|DIVINO_NUM),(sinWT1|DIVINO_NUM),(sinWV1|DIVINO_NUM)
inline int sinDivino_Is( DWORD dwCode )
{
	static const DWORD dwDivino[] = { DIVINO_CODES };
	for ( int i=0; i<(int)( sizeof(dwDivino)/sizeof(dwDivino[0]) ); i++ ) if ( dwDivino[i]==dwCode ) return 1;
	return 0;
}
