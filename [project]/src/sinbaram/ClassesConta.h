// The sums of the balance of the 11 classes (part 6 of the Biblia; classes.md), with nothing of the server or of the game
// in them: the server hits with them (SrcServer\Classes.cpp), the game shows them (sinSkill.cpp, sinInvenTory.cpp,
// SkillSub.cpp) and tools/classes/teste.cpp checks them alone. The attack skills are in ClassesTabela.h.
#pragma once

#define CL_JOBS		12		// JOBCODE 1 to 11
#define CL_CROWN	10		// a skill has ten ranks

// What a skill gives at rank 10, in percent. Two buffs of the attack never add: the largest counts.
enum {
	CL_BERSERKER = 12 , CL_BLOODY = 18 , CL_ENHANCE = 18 , CL_AMPLIFIED = 20 , CL_ANIMA = 20 , CL_ELEMENTAL = 10 ,
	CL_NATURE = 10 , CL_BLESS = 8 , CL_VALHALLA = 10 , CL_FROST = 10 ,			// FON and Valhalla: half of it to the others
	CL_BOOST_HEALTH = 12 , CL_HEALING = 18 , CL_GRAND_HEALING = 12 ,			// of the life of who receives it
	CL_FIRE = 12 , CL_LIGHTNING = 9 , CL_ICE = 6 ,								// Enchant Weapon
	CL_FALCON = 60 , CL_SPHERE = 15 , CL_SPARK_SHIELD = 40 , CL_SWORD = 40 , CL_MUSPELL = 35 ,		// what hits by itself, of the attack
	CL_VENOM = 20 , CL_POISON = 25 ,											// of the attack, each second
	CL_GOLEM_LIFE = 120 , CL_GOLEM = 60 , CL_BEAST_LIFE = 90 , CL_BEAST = 60 , CL_KNIGHT_LIFE = 110 , CL_KNIGHT = 60 ,
	CL_FLAME_LIFE = 80 , CL_FLAME = 55
};

// rank 1 gives 40% of what rank 10 gives, and it grows in a straight line
inline int Classes_Grow( int top , int rank )
{
	if ( rank<1 ) return 0;
	if ( rank>CL_CROWN ) rank = CL_CROWN;
	int v = ( top*( 360+60*( rank-1 ) )+450 )/900;
	return v<1 ? 1 : v;
}

inline int Classes_Of( __int64 v , int percent ) { return (int)( v*percent/100 ); }

// between the levels 60, 100, 150 and 200 in a straight line
inline int Classes_Line( const short c[4] , int level )
{
	static const int at[4] = { 60 , 100 , 150 , 200 };
	if ( level<=at[0] ) return c[0];
	for ( int i=1; i<4; i++ ) if ( level<=at[i] ) return c[i-1]+( c[i]-c[i-1] )*( level-at[i-1] )/( at[i]-at[i-1] );
	return c[3];
}

// ---- the Dom: the ability of each class, born at rank 2 of the Ordem ----
struct sCL_DOM { int power, seconds; };
inline sCL_DOM Classes_DomBase( int job )
{
	static const sCL_DOM d[CL_JOBS] = { { 0 , 0 } ,
		{ 8 , 10 } ,		// Lutador, Brecha: the target takes more from everybody
		{ 10 , 15 } ,		// Mecanico, Conserto: a shield of so much of the life of each one of the group
		{ 8 , 15 } ,		// Arqueira, Guizo: more critical against the target, who can not vanish
		{ 100 , 2 } ,		// Pikeman, Passo Firme: pulls everything around the target; the reach in percent
		{ 10 , 15 } ,		// Atalanta, Primeira Luz: attack speed to the group
		{ 50 , 8 } ,		// Cavaleiro, Ninguem Passa: takes so much of the damage of an ally
		{ 30 , 15 } ,		// Mago, Chama Antiga: the target gets weak to one element
		{ 20 , 30 } ,		// Sacerdotisa, Lembranca Emprestada: who would fall stays with so much of the life
		{ 30 , 15 } ,		// Assassina, Olho na Nevoa: interrupts, and hits more below 20% of life
		{ 10 , 10 } ,		// Xama, Mesa Posta: the target hits less, and the group gets mana back
		{ 100 , 10 } };		// Artista, A Pausa: the Quebra fills so much more
	return d[ job>0 && job<CL_JOBS ? job : 0 ];
}

// 0: has no Dom yet; 1 to 5: ranks 2, 4, 6, 8 and 10
inline int Classes_Tier( int posto ) { return posto<2 ? 0 : posto>=10 ? 5 : posto/2; }

inline int Classes_DomPower( int job , int tier , int pvp )
{
	int v = tier<1 ? 0 : ( Classes_DomBase( job ).power*( 90+10*tier )+50 )/100;
	return pvp ? ( v+1 )/2 : v;
}
#define CL_MESA_MANA	15

// ---- the Quebra of the bosses ----
enum { CL_BREAK_FULL = 100 , CL_BREAK_HIT = 8 , CL_BREAK_MS = 8000 , CL_BREAK_WAIT = 3000 };
// who has the job of holding the fight (Controlar) fills it whole; the others, half
inline int Classes_Holds( int job ) { return job==3 || job==4 || job==7 || job==8 || job==9 || job==10 || job==11; }
inline int Classes_BreakFill( int job , int extra ) { return ( Classes_Holds( job ) ? CL_BREAK_HIT : CL_BREAK_HIT/2 )*( 100+extra )/100; }
inline int Classes_BreakNeed( int broken ) { return CL_BREAK_FULL+CL_BREAK_FULL/2*( broken>4 ? 4 : broken ); }		// each one after the first is harder

// ---- what takes a part of the life of the target ----
inline int Classes_Cut( int cut , int life , int attack , int boss )
{
	__int64 most = boss ? (__int64)life/100 : (__int64)attack*10;
	if ( boss && most>(__int64)attack*8 ) most = (__int64)attack*8;
	if ( most<1 ) most = 1;
	return cut>most ? (int)most : cut;
}
