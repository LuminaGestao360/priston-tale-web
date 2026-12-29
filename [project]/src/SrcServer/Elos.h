// Elos.h - what the Elos (Elos.cpp) and the rest of the server ask of each other. See elos.md.
#pragma once
struct sELO_EFFECT;

void Elos_Hit( rsPLAYINFO *p , smCHAR *c );								// a skill of p hit the boss c (Classes.cpp)
int Classes_Elo( rsPLAYINFO *p , rsPLAYINFO *o , smCHAR *c , const sELO_EFFECT &e , int seconds , rsPLAYINFO **who );	// Classes.cpp
void Elos_Tick();
int Elos_ChatCommand( rsPLAYINFO *p , char *s );
int Elos_Titles( rsPLAYINFO *p , char out[][48] , int max );
void Elos_Forget( const char *szName );
