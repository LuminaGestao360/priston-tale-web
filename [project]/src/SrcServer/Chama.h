// Chama.h - the week, the strength and the book of a clan (Chama.cpp). See chama.md.
#pragma once

enum { CH_SELO , CH_ELO , CH_MASMORRA , CH_CHEFE , CH_AJUDA , CH_GOALS };

void Chama_Add( rsPLAYINFO *p , int goal , int n );
void Chama_OnKill( rsPLAYINFO *p , smCHAR *c );							// OnSever.cpp and Grupo.cpp: for each one who has the kill
void Chama_OnDungeon( rsPLAYINFO *p , int low , int people , int counts );	// Masmorras.cpp
void Chama_Note( int clan , char kind , const char *a , const char *b );	// a line in the book of the clan
void Chama_NoteOf( const char *szName , char kind , const char *a , const char *b );	// of the clan of this character, if any
int Chama_Weeks( rsPLAYINFO *p );										// weeks that count now: 0 for who is in no clan
void Chama_Tick();
int Chama_ChatCommand( rsPLAYINFO *p , char *s );
void Chama_Forget( const char *szName );

// ClanInGame.cpp
int rsClan_OfChar( const char *szChaName , int *lpRank );
int rsClan_Info( int ClanID , char *szName , char *szNote , char *szFounder , DWORD *lpMarkNum , int *lpMoney , DWORD *lpRegiTime );
void rsClan_Tell( int ClanID , const char *szMsg );
int rsClan_Active( int ClanID , DWORD since );							// members seen in the game since then
