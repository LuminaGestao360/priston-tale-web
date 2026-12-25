// Nomes.h - the names the player sees, in Portuguese (Nomes.cpp, traducao.md)
#ifndef NOMES_H
#define NOMES_H

#define NOMES_ITEM		'I'
#define NOMES_MONSTER	'M'
#define NOMES_NPC		'N'

void Nomes_Apply( char kind , char *name );								// name: 32 bytes
int Nomes_Same( char kind , const char *name , const char *want );
void Nomes_Latin( char *s );												// UTF-8 to the game's letters, in place
const char *Falas_Get( const char *msg );									// an NPC's line in Portuguese, NULL = not in Falas.txt
void Nomes_NoKorean( const char *file , const char *name , char *out );	// out: 32 bytes, may be name itself

#endif
