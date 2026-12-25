// The sums of the Elos (Elos.cpp), with nothing of the server in them: tools/elos/teste.cpp checks them alone.
#pragma once
#include "ElosTabela.h"

#define ELO_CLASSES	11
#define ELO_COUNT	66

// 1 to 11 each, in any order: 0 to 65, in the order of EloName; -1: not a pair of classes
inline int Elo_Index( int a , int b )
{
	if ( a>b ) { int t = a; a = b; b = t; }
	if ( a<1 || b>ELO_CLASSES ) return -1;
	return ( a-1 )*ELO_CLASSES-( a-1 )*( a-2 )/2+( b-a );
}
inline int Elo_Id( int index ) { return index>=0 && index<ELO_COUNT ? EloName[index].id : 0; }
inline int Elo_FromId( int id ) { return Elo_Index( id/100 , id%100 ); }

// Time a is before time b, on a clock that goes around; 0 is a place never used, before any other. A plain subtraction
// calls 0 the newest while the clock is in its upper half, and then no place is ever free
inline int Elo_Older( unsigned a , unsigned b ) { return a!=b && ( !a || ( b && (int)( a-b )<0 ) ); }

struct sELO_EFFECT {
	int more;			// Lutador: the target takes so much more from everybody
	int shield;			// Mecanico: a shield of so much of the life
	int crit;			// Arqueira: more critical on the target
	int bar;			// points of the Quebra bar (Pikeman gives more)
	int speed;			// Atalanta: attack speed
	int guard;			// Cavaleiro: the group takes so much less
	int dom;			// Mago: the Dom of each one comes back so many seconds sooner
	int heal;			// Sacerdotisa: so much of the life
	int eye;			// Assassina: more against who is below 20% of life
	int mana;			// Xama: so much of the mana
	int pausa;			// Artista: the bar fills so much faster while it lasts
};

inline int Elo_Scale( int v , int force ) { return ( v*force+50 )/100; }

// The two halves together. Two of the same class: one half, half as strong again
inline sELO_EFFECT Elo_Effect( int a , int b , int bar , int force )
{
	sELO_EFFECT e = { 0,0,0,0,0,0,0,0,0,0,0 };
	e.bar = bar;
	for ( int k=0; k<( a==b ? 1 : 2 ); k++ ) {
		int j = k ? b : a;
		if ( j<1 || j>ELO_CLASSES ) continue;
		int v = Elo_Scale( EloBase[j] , a==b ? force*3/2 : force );
		switch( j ) {
		case 1: e.more = v; break;
		case 2: e.shield = v; break;
		case 3: e.crit = v; break;
		case 4: e.bar += v; break;
		case 5: e.speed = v; break;
		case 6: e.guard = v; break;
		case 7: e.dom = v; break;
		case 8: e.heal = v; break;
		case 9: e.eye = v; break;
		case 10: e.mana = v; break;
		case 11: e.pausa = v; break;
		}
	}
	return e;
}

// the titles of who knows many of them: how many it takes
#define ELO_TITLES	4
inline int Elo_TitleAt( int i ) { static const int at[ELO_TITLES] = { 10 , 25 , 45 , ELO_COUNT }; return at[i]; }
