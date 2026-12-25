// Ordem.h - what the three files of the class Orders share: Ordem.cpp (oath, posts, trials, week), OrdemProva.cpp (the
// class challenge) and OrdemCasas.cpp (the 11 houses in the world, the statues and the Espelho do mes). See ordem.md.
#ifndef _ORDEM_HEADER
#define _ORDEM_HEADER

#define ORD_CLASSES 11
#define ORD_POSTS 10				// 1 Iniciado ... 10 Eterno; a character's rank is its post less 1
#define ORD_KINDS 5
#define ORD_NEED_KINDS 3			// this many of the five trials give the post
#define ORD_MARKS 3
#define ORD_SEDE 47					// field.cpp: the Salao das Onze
enum { ORD_HUNT , ORD_HELP , ORD_EXPLORE , ORD_CRAFT , ORD_PROVE , ORD_PROMOTE };		// trials; also what gives points

struct sORDCHAR {
	char name[32];
	int joined, kills, bosses, rank, cls;		// rank 0 to 9
	int have[ORD_KINDS];						// towards the next post
	int marks;									// bits of the marks found for the next post
	int visited;								// has been to the house: from then on the trip is free
	int hint;									// the day the skill master last told where the house is
	int week, month;							// where its line was last found (a hint, always checked)
	int dirty;
};

extern const char *OrdemName[ORD_CLASSES+1];		// "do Punho Ardente"
extern const char *OrdemPost[ORD_POSTS+1];

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );
extern STG_AREA *FindStageField( int x, int z );						// OnSever.cpp
void Oferenda_AddLemb( const char *szID , int add );					// Oferenda.cpp
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp

// Ordem.cpp
void Ordem_CheckLoad();
sORDCHAR *Ordem_Get( rsPLAYINFO *p );
sORDCHAR *Ordem_Named( const char *szName );
void Ordem_Save( sORDCHAR *c );
int Ordem_Class( rsPLAYINFO *p , sORDCHAR *c );		// the Order sworn, or the one its class would swear
void Ordem_Notice( rsPLAYINFO *p , const char *text );
void Ordem_Send( rsPLAYINFO *p );
int Ordem_InMap( STG_AREA *a , const char *map );	// "" = anywhere
const char *Ordem_HuntMap( sORDCHAR *c );			// where the next trial hunts (the last one, for who has every post)
void Ordem_Proved( rsPLAYINFO *p );
int Ordem_Playing( rsPLAYINFO *p );
INT64 Ordem_LocalSecs();							// seconds since a Monday, Brasilia time

// OrdemProva.cpp
void Prova_Config( const char *line );
void Prova_Start( rsPLAYINFO *p );
void Prova_Stop( rsPLAYINFO *p );
void Prova_OnKill( rsPLAYINFO *p , smCHAR *m );
void Prova_Tick();
int Prova_Around( rsPLAYINFO *p , smCHAR **mob , DWORD *serial , int mobs , int max , int count , int seconds );
void Prova_Dismiss( smCHAR **mob , DWORD *serial , int count );

// OrdemCasas.cpp
void Casas_ConfigStart();
void Casas_Config( const char *line );
void Casas_Tick( int second );						// second: once a second; the statues and prizes every 10
int Casas_At( rsPLAYINFO *p , int cls );			// is he at that Order's house?
int Casas_Place( int cls , int *field , int *x , int *z );		// where who travels arrives
const char *Casas_Where( int cls );
void Casas_Send( rsPLAYINFO *p );					// the houses and the 11 Espelhos
int Casas_SendMirror( rsPLAYINFO *p , int cls );
void Mes_Add( rsPLAYINFO *p , sORDCHAR *c , int pts );
void Mes_Send( rsPLAYINFO *p , sORDCHAR *c );
int Mes_ChatCommand( rsPLAYINFO *p , char *szChatCommand );

#endif
