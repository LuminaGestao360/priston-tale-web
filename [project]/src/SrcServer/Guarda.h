// Guarda.h - see Guarda.cpp
#pragma once
FILE *Guarda_Abrir( const char *szFile );					// a text file to be written whole; NULL: cannot
int Guarda_Fechar( FILE *fp , const char *szFile );			// it takes the place of the old one. FALSE: the old one stays
int Guarda_Trocar( const char *szTemp , const char *szFile );	// a finished file takes the place of another
int Premio_Dar( rsPLAYINFO *p , const char *szCode , const char *szDoc );	// FALSE: no such item (or it could not be written)
void Premio_Entregar( rsPLAYINFO *p );						// what waits goes to the Item Distributor, as far as it fits
void Personagem_Apagado( const char *szID , const char *szName );
