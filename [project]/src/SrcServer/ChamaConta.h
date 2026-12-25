// The sums of the Chama do Cla (Chama.cpp), with nothing of the server in them: tools/chama/teste.cpp checks them alone.
#pragma once

#define CHAMA_GOALS	5

struct sCHAMA_CFG {
	int on;
	int quota[CHAMA_GOALS];		// for each member: Selos, Elos, masmorras together, bosses, help
	int cap;					// one person counts at most so many quotas in each goal
	int need, people;			// goals and accounts that light the Chama
	int least, most;			// members that the goals are worked out for
	int lemb;					// Lembrancas of who earned the week
};
inline sCHAMA_CFG Chama_Default() { sCHAMA_CFG c = { 1 , { 2 , 10 , 2 , 10 , 3 } , 3 , 3 , 3 , 3 , 30 , 30 }; return c; }

// seconds since 1970 in Brasilia's time (time( NULL )-10800): the number of the week, that turns on Monday at midnight
inline int Chama_Week( __int64 local ) { return (int)( ( local/86400+3 )/7 ); }
inline __int64 Chama_WeekStart( int week ) { return ( (__int64)week*7-3 )*86400; }

inline int Chama_Members( const sCHAMA_CFG &c , int active ) { return active<c.least ? c.least : active>c.most ? c.most : active; }
inline int Chama_Target( const sCHAMA_CFG &c , int goal , int members ) { return c.quota[goal]*members; }

// how much of n still counts for who already did so much
inline int Chama_Counts( const sCHAMA_CFG &c , int goal , int did , int n )
{
	int room = c.quota[goal]*c.cap-did;
	return n<0 || room<=0 ? 0 : n>room ? room : n;
}

// the share that makes the week his: the quota of any goal
inline int Chama_Earned( const sCHAMA_CFG &c , const int got[CHAMA_GOALS] )
{
	for ( int g=0; g<CHAMA_GOALS; g++ ) if ( c.quota[g]>0 && got[g]>=c.quota[g] ) return 1;
	return 0;
}
inline int Chama_Met( const sCHAMA_CFG &c , const int got[CHAMA_GOALS] , int members )
{
	int mask = 0;
	for ( int g=0; g<CHAMA_GOALS; g++ ) if ( c.quota[g]>0 && got[g]>=Chama_Target( c , g , members ) ) mask |= 1<<g;
	return mask;
}
inline int Chama_Bits( int mask ) { int n = 0; for ( ; mask; mask>>=1 ) n += mask&1; return n; }
