// The festive dates, decided by the page's calendar (Festas.cpp, festas.md at the site root)
#ifndef _FESTAS_H_
#define _FESTAS_H_

class smSTAGE_OBJECT;

int  PtFesta_Christmas();	// 1 = the page's calendar says it is Christmas time (asked at login)
int  PtFesta_Summer();		// 1 = the calendar says it is summer: Ricarten's fountain is a pool
void PtFesta_AddObjects( char *szStage , smSTAGE_OBJECT *lpObjects );	// the feast's own pieces, as the map is loaded
void PtFesta_Frame();		// starts the fireworks the page asked for

#endif
