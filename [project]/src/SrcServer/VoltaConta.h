// VoltaConta.h - the sums of Volta.cpp, apart so that tools/volta/teste.cpp can check them without the game
#pragma once
struct sVT_CFG { int on, days, exp, hours; };
struct sVT { int last; __int64 until; int away, seen; };		// day he last played, end of the bonus, days he was away, window seen

// He came into the world today. charLast is the last day of this character (Novidades.cpp), used when the account has no
// file yet. TRUE: he was away long enough, and the bonus starts now.
static int Volta_Came( sVT *v , const sVT_CFG *c , int charLast , int today , __int64 now )
{
	int last = v->last>0 ? v->last : charLast;
	v->last = today;
	if ( !c->on || c->days<1 || last<=0 || today-last<c->days ) return 0;
	v->away = today-last; v->until = now+(__int64)c->hours*3600; v->seen = 0;
	return 1;
}

static int Volta_Left( const sVT *v , const sVT_CFG *c , __int64 now )		// seconds of bonus left
{
	if ( !c->on || v->until<=now ) return 0;
	__int64 left = v->until-now, most = (__int64)c->hours*3600;
	return (int)( left<most ? left : most );		// a clock that went back, or fewer hours in Volta.txt
}
