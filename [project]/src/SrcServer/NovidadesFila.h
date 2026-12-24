// The queue of the novelties (Novidades.cpp), with nothing of the server in it: tools/novidades/teste.cpp checks it alone.
#pragma once

#define NV_MAX		48
#define NV_GAP		600			// seconds of play between one and the next...
#define NV_CALM		3			// ...and never in the middle of a fight: this long since his last blow...
#define NV_PATIENCE	300			// ...unless he never stops (the auto hunt): then after this much more

struct sNVITEM { int id, level, front; };		// front: goes ahead of the others (the class trials: without them he stops growing)

inline int Novidades_Has( const int *got , int n , int id ) { for ( int i=0; i<n; i++ ) if ( got[i]==id ) return 1; return 0; }

// which one waits now: -1 none
inline int Novidades_Next( const sNVITEM *it , int count , const int *got , int n , int level )
{
	int next = -1;
	for ( int i=0; i<count; i++ ) {
		if ( it[i].level>level || Novidades_Has( got , n , it[i].id ) ) continue;
		if ( it[i].front ) return i;
		if ( next<0 ) next = i;
	}
	return next;
}

// secs: how long he has played. last: when the one before came (-1: none yet). calm: seconds since his last blow
inline int Novidades_Time( int secs , int last , int calm )
{
	if ( last<0 ) return calm>=NV_CALM;
	if ( secs-last<NV_GAP ) return 0;
	return calm>=NV_CALM || secs-last>=NV_GAP+NV_PATIENCE;
}
