// PaginaChat.h - see PaginaChat.cpp
#ifndef _PAGINACHAT_H_
#define _PAGINACHAT_H_

#define PT_PAGE_CHAT	1
#define PT_PAGE_GROUP	2
#define PT_PAGE_CLAN	4
#define PT_PAGE_QUEST	8
#define PT_PAGE_CASTLE	16			// the castle war: scoreboard, end and the owner's table (castelo.md)

#ifdef PT_WEB
extern int PtPageUi;		// the windows the page draws
void PtPage_Frame();
int PtPage_ChatOpen( const char *szChannel , const char *szName );
int PtPage_Party( int Kind , const char *szData );
int PtPage_Call( int Bit , const char *szFunc , const char *szName );
#else
#define PtPageUi 0
inline void PtPage_Frame() {}
inline int PtPage_ChatOpen( const char * , const char * ) { return 0; }
inline int PtPage_Party( int , const char * ) { return 0; }
inline int PtPage_Call( int , const char * , const char * ) { return 0; }
#endif
#endif
