// Torre.h - Aeternum, a Torre do Infinito (Torre.cpp). See torre.md.
#pragma once
#define TORRE_ID		200			// floor N is dungeon 200+N in Masmorras.cpp, which runs its rooms and its boss
#define TORRE_FLOORS	20			// room for the floors to come
#define TORRE_CLASSES	11

struct sTORRE {						// what Torre.txt says of a floor beyond a dungeon's lines (filled by Masmorras.cpp)
	int bars, guards, fury;			// life bars of the boss, monsters it calls at each, percent of attack it gains
	int level, life, attack, gift;	// "rigor": level of the floor, percent of the life and of the attack of that level, what the boss does (GIFT_)
	int aging; char relic[TORRE_CLASSES][12];		// the weapon of each class for the Golpe Final of the conquest
	char last[120];					// one of these for the Golpe Final of the other victories
};
struct sTORRE_INFO { int minLevel, lives, minutes; const char *name , *boss , *levels , *text , *drops , *memory , *chest; sTORRE *t; };

int Masmorras_TorreInfo( int floor , sTORRE_INFO *i );		// Masmorras.cpp; FALSE: no such floor

void Torre_Line( const char *line );						// Masmorras.cpp reads the file: a line that is only the tower's
int Torre_CanEnter( rsPLAYINFO *p , int floor );			// tells the character why not
int Torre_Prize( rsPLAYINFO *p , int floor );				// would beating it give him a prize today?
void Torre_Won( rsPLAYINFO **who , int n , int floor , int ms , const char *last , int training );
int Torre_Titles( rsPLAYINFO *p , char out[][48] , int max );
int Torre_ChatCommand( rsPLAYINFO *p , char *szChatCommand );
void Torre_OnGuardian( rsPLAYINFO *p , int wall );						// Svr_Damge.cpp: the NPC, or the crystal with the names
void Torre_Forget( const char *szName );
