// Contratos.h - what the two files of the NPC contracts share: Contratos.cpp (the list, the windows, the hand in) and
// Missoes.cpp (the contracts that are lived on the map: find, follow clues, hold a place, duel; and the Marcos). See contratos.md.
#ifndef _CONTRATOS_HEADER
#define _CONTRATOS_HEADER

#define CT_MAX 256
#define CT_NPCS 64
#define CT_CACHE 256
#define CT_ACTIVE_MAX 3
#define CT_MARKS 64				// Marcos.txt: one for each map of the Jornada
#define CT_MARKS_ID 90001		// the line of the character's file that holds them (state 3: an older server.exe skips it)

// TIPO of a contract, the 15th field of its line. The page knows them by number (contratos.js).
enum { CT_KILL , CT_FIND , CT_CLUE , CT_CARRY , CT_HOLD , CT_DUEL };

struct sCT {
	int id, npc, minLevel, lvA, lvB, boss, goal, repeat;
	char title[40]; char story[200]; char prizeText[80]; char codes[100];
	int after, afterPick;			// only offered once that contract was delivered (and with that choice, 0 = any)
	char maps[160]; int exp;
	int kind, arg;					// CT_CLUE: % of a clue per kill; CT_CARRY: the NPC who receives
	char foe[32], foeName[32];		// CT_DUEL: the monster (the *Name of its .inf) and the name it wears
	char steps[600];				// what each place or clue says, separated by ';'
	int choice; char opt[2][64]; char codesB[100];
};

struct sCTCHAR {
	char name[32]; int dirty;
	int id[CT_MAX], state[CT_MAX], kills[CT_MAX], next[CT_MAX]; int n;		// state 1 accepted, 2 delivered (kills = the choice)
	unsigned marks[2];
};

extern sCT Cts[CT_MAX];
extern int CtCount;

// Contratos.cpp
void Contratos_CheckLoad();
sCTCHAR *Contratos_Get( rsPLAYINFO *p );
sCT *Contratos_Find( int id );
void Contratos_Save( sCTCHAR *c );
void Contratos_SaveAll();													// the kills not yet written
void Contratos_Notice( rsPLAYINFO *p , const char *text );
int Contratos_InMaps( sCT *ct , STG_AREA *a );
void Contratos_Step( rsPLAYINFO *p , sCTCHAR *c , int slot , sCT *ct );		// one more place, clue or deed; at the goal it tells where to go back

// Missoes.cpp
void Missoes_Tick();
int Missoes_Field( sCT *ct );												// the first map of the contract, -1 = anywhere
int Missoes_Clue( rsPLAYINFO *p , sCT *ct , int have );						// did this kill leave a clue?
int Missoes_MayEnter( rsPLAYINFO *p , sFIELD *f );							// a map of the hunt open to his level
int Missoes_Best( rsPLAYINFO *p , int lvA , int lvB );						// the best map for him to hunt monsters of these levels, -1 = none
int Missoes_Where( rsPLAYINFO *p , sCT *ct );								// where to go for a contract that names no map, -1 = none
void Missoes_Forget( rsPLAYINFO *p );										// the guide on the screen is sent again
int Marcos_ChatCommand( rsPLAYINFO *p , char *szChatCommand );
int Marcos_Count( rsPLAYINFO *p );

// Chefes.cpp
int Chefes_Next( rsPLAYINFO *p , int lvA , int lvB , int skip , int *minutes , char *name , int size );	// the map of the next boss
void Chefes_MapName( int field , char *name , int size );

#endif
