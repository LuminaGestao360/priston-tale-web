// The sums of the Companhia (Companhia.cpp), with nothing of the server in them: tools/companhia/teste.cpp checks them alone.
#pragma once

#define CIA_COUNT		2
#define CIA_DEFENDER	0
#define CIA_HEALER		1

// why one is not in the world
#define CIA_HERE		0
#define CIA_TOWN		1		// waits at the gate
#define CIA_AWAY		2		// arena, castle, SOD, the clock of a dungeon: only players
#define CIA_GROUP		3		// gave the place to a player of the group
#define CIA_FALLEN		4		// comes back by itself
#define CIA_RESTING		5		// the owner stood still for too long
#define CIA_GROWN		6		// the owner passed the level
#define CIA_OFF			7

// Which of the two stay (bits) with this many players in the group. Each player that comes takes a place; only the
// leader keeps them, or six players would bring twelve. A Sacerdotisa takes the healer's place, anybody else the defender's
inline int Cia_Stay( int players , int leader , int priestess )
{
	if ( players<=1 ) return 3;
	if ( !leader || players>2 ) return 0;
	return priestess ? 1<<CIA_DEFENDER : 1<<CIA_HEALER;
}

// Life[] is a short in the packets
inline int Cia_Life( int ownerLife , int percent )
{
	int n = ownerLife/100*percent+ownerLife%100*percent/100;
	return n<50 ? 50 : n>30000 ? 30000 : n;
}

// percent of the owner's blow, but never less than the level gives: a Mago's weapon hits little without his skills
inline int Cia_Damage( int ownerDamage , int level , int percent )
{
	int a = ownerDamage*percent/100, b = level*percent/50+1;
	return a>b ? a : b;
}

// what a cure gives to who has life of max, 0 if there is no need yet
inline int Cia_Heal( int life , int max , int below , int percent )
{
	if ( life<=0 || max<=0 || life*100/max>=below ) return 0;
	int n = max*percent/100;
	if ( n<1 ) n = 1;
	return life+n>max ? max-life : n;
}
