// Titulo.h - the titles under the names (Titulo.cpp) and the modules that give them. See titulo.md.
#pragma once
enum { TIT_CASAMENTO = 1 , TIT_CONVITE , TIT_ELOS , TIT_SEGREDO , TIT_JORNADA , TIT_ORDEM , TIT_MASMORRA , TIT_PVP , TIT_DIVINO , TIT_TORRE , TIT_TORNEIO };
enum { TIT_COMUM = 1 , TIT_RARO , TIT_EPICO , TIT_LENDARIO , TIT_PROCURADO };		// how rare: the colour under the name

// a title the character does not have yet. have/need: how far he is (need 0: there is nothing to count)
struct sTITLE_LEFT { char text[48]; int src, tier, have, need, param; char what[64]; };		// param and what (UTF-8): for the page's "how to get it"

// each writes the titles still missing in out and returns how many
int Jornada_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );
int Elos_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );
int Convite_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );
int Ordem_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );
int Masmorras_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );
int Torre_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );
int Divino_TitlesLeft( rsPLAYINFO *p , sTITLE_LEFT *out , int max );

int Jornada_TitleChapter( const char *szTitle , int *gold , int *tier );		// the chapter that gives it (0: none)
void Titulo_Refresh( rsPLAYINFO *p );								// a title came or went
