// The companions ("Pets", pets.md): who they are, how they grow and the help they give their owner.
// The server (SrcServer\Pets.cpp) keeps them and gives the EXP, the gold and its part in the Forca do Mundo; the game (Pet.cpp)
// draws them, heals, and adds the rest in SetItemToChar (sinInvenTory.cpp), as the wings' (sinAsaBonus.h).
// Nothing of it works against players nor in the Torneio dos Campeoes.
// The site shows the same numbers (src/game-page-site/pets-historia.js): keep the two in step.
#pragma once

#define PET_KINDS		56
#define PET_LEVELS		30
#define PET_STARTERS	4			// 1 to 4: the little dragons; the first of them is free
#define PET_HEAL_MS		10000
enum { PET_FETCH_NONE, PET_FETCH_RARE, PET_FETCH_ALL };		// what its owner lets it pick up, as it was before LOOT_

// What is picked up from the ground, a bit for each kind of thing: the pet has its own choice (Pet.cpp) and so has the
// character (AutoHunt.cpp). The page has the same numbers (src/game-page-site/coleta.js)
#define LOOT_GOLD		1
#define LOOT_POTION		2
#define LOOT_SHELTOM	4
#define LOOT_WEAPON		8
#define LOOT_ARMOR		16			// armours, shields, boots, gloves and bracelets
#define LOOT_JEWEL		32			// rings, amulets and orbs
#define LOOT_OTHER		64			// crystals, forces, keys, quest and event things
#define LOOT_GOOD		128			// of sheltoms, weapons, armours and jewels, only what is good for his level
#define LOOT_ALL		127
#define LOOT_RARE		( LOOT_ALL-LOOT_GOLD-LOOT_POTION+LOOT_GOOD )

enum { PET_COMUM = 1, PET_RARO, PET_PRIME, PET_BOSS, PET_ULTIMATE };
enum { PET_ATAQUE = 1, PET_CURA, PET_DEFESA, PET_BUFF, PET_SORTE };

static const struct sPETBONUS { int Rarity, Role; } sinPetBonus[PET_KINDS+1] = {
	{ 0, 0 },
	{ PET_RARO,	PET_ATAQUE },	// 1 Terry
	{ PET_RARO,	PET_CURA },		// 2 Nepsys
	{ PET_RARO,	PET_BUFF },		// 3 Io
	{ PET_RARO,	PET_DEFESA },	// 4 Mute
	{ PET_COMUM,	PET_CURA },		// 5 Hopy
	{ PET_COMUM,	PET_BUFF },		// 6 Cuepy
	{ PET_COMUM,	PET_DEFESA },	// 7 Cogumelo
	{ PET_COMUM,	PET_ATAQUE },	// 8 Rabie
	{ PET_RARO,	PET_DEFESA },	// 9 Caracol de Guerra
	{ PET_RARO,	PET_CURA },		// 10 Kakoa
	{ PET_RARO,	PET_SORTE },	// 11 Mimico
	{ PET_RARO,	PET_ATAQUE },	// 12 Grifo
	{ PET_PRIME,	PET_ATAQUE },	// 13 Bonehound
	{ PET_PRIME,	PET_CURA },		// 14 Serpente de Gelo
	{ PET_PRIME,	PET_DEFESA },	// 15 Escorpiao de Cristal
	{ PET_PRIME,	PET_BUFF },		// 16 Dragao de Quartzo
	{ PET_PRIME,	PET_ATAQUE },	// 17 Dente-de-Sabre
	{ PET_PRIME,	PET_SORTE },	// 18 Lobo Dourado
	{ PET_BOSS,	PET_BUFF },		// 19 Fada do Outono
	{ PET_BOSS,	PET_DEFESA },	// 20 Lobo Ancestral
	{ PET_BOSS,	PET_ATAQUE },	// 21 Dama das Chamas
	{ PET_BOSS,	PET_CURA },		// 22 Lord Hopy
	{ PET_ULTIMATE,	PET_DEFESA },	// 23 Babel
	{ PET_ULTIMATE,	PET_ATAQUE },	// 24 Kelvezu
	{ PET_ULTIMATE,	PET_BUFF },		// 25 Midranda
	{ PET_ULTIMATE,	PET_CURA },		// 26 Aragonian
	{ PET_ULTIMATE,	PET_SORTE },	// 27 Samsara
	{ PET_ULTIMATE,	PET_ATAQUE },	// 28 Eragon
	{ PET_COMUM,	PET_SORTE },	// 29 Escaravelho
	{ PET_COMUM,	PET_CURA },		// 30 Minigue
	{ PET_COMUM,	PET_ATAQUE },	// 31 Abelha Guerreira
	{ PET_COMUM,	PET_DEFESA },	// 32 Doral
	{ PET_RARO,	PET_DEFESA },	// 33 Tartaruga Canhao
	{ PET_RARO,	PET_ATAQUE },	// 34 Tarantula de Gelo
	{ PET_RARO,	PET_SORTE },	// 35 Hopy Fantasma
	{ PET_RARO,	PET_BUFF },		// 36 Gargula Azul
	{ PET_RARO,	PET_CURA },		// 37 Mistico
	{ PET_RARO,	PET_ATAQUE },	// 38 Rainha Aranha
	{ PET_PRIME,	PET_SORTE },	// 39 Peixe Abissal
	{ PET_PRIME,	PET_DEFESA },	// 40 Quartzossauro
	{ PET_PRIME,	PET_ATAQUE },	// 41 Lobo Mecanico
	{ PET_PRIME,	PET_BUFF },		// 42 Espirito de Cristal
	{ PET_PRIME,	PET_ATAQUE },	// 43 Ametista
	{ PET_PRIME,	PET_CURA },		// 44 Nihil
	{ PET_BOSS,	PET_ATAQUE },	// 45 Furia
	{ PET_BOSS,	PET_SORTE },	// 46 Najan
	{ PET_ULTIMATE,	PET_BUFF },		// 47 Deius
	{ PET_ULTIMATE,	PET_DEFESA },	// 48 Draxos
	{ PET_ULTIMATE,	PET_CURA },		// 49 Yagditha
	{ PET_RARO,	PET_CURA },		// 50 Arraia
	{ PET_RARO,	PET_ATAQUE },	// 51 Morcego Rei
	{ PET_RARO,	PET_BUFF },		// 52 Rei Hopy
	{ PET_RARO,	PET_DEFESA },	// 53 Dama Sombria
	{ PET_RARO,	PET_ATAQUE },	// 54 Sereia Guerreira
	{ PET_PRIME,	PET_SORTE },	// 55 Olho de Fogo
	{ PET_PRIME,	PET_BUFF },		// 56 Perma
};

// How one is right now. Stage: 0 filhote, 1 jovem, 2 adulto, 3 desperto: the evolutions, at levels 10, 20 and 30.
// Star: how strengthened, 0 to PET_STARS. Heart: the affinity, from the minutes they have fought together.
// Hungry: helps by half.
struct sPETNOW { int Kind, Level, Stage, Star, Heart, Hungry; };

#define PET_STARS		5
#define PET_HEARTS		5
static const int sinPetHeart[PET_HEARTS] = { 60, 300, 1200, 3000, 6000 };		// minutes: 1, 5, 20, 50 and 100 hours

inline int sinPet_HeartOf( int minutes )		{ int h = 0; while ( h<PET_HEARTS && minutes>=sinPetHeart[h] ) h++; return h; }
inline int sinPet_Half( const sPETNOW &n , int v )	{ return n.Hungry ? ( v+1 )/2 : v; }
// Every one: percent of EXP, 1 to 16
inline int sinPet_Exp( const sPETNOW &n )		{ return sinPet_Half( n , sinPetBonus[n.Kind].Rarity + n.Level/5 + n.Heart ); }
// The strength of its role, 1 to 11. Every one: damage and life in the Forca do Mundo
// (SrcServer\Forca.cpp), Ataque more of damage, Defesa more of life. Cura: percent of the life, every
// PET_HEAL_MS. Defesa: half of it, in absorption. Sorte: three times it, percent more gold.
inline int sinPet_Power( const sPETNOW &n )		{ return sinPet_Half( n , sinPetBonus[n.Kind].Rarity + n.Stage + ( n.Star+1 )/2 ); }
inline int sinPet_Absorb( const sPETNOW &n )	{ return ( sinPet_Power( n )+1 )/2; }
inline int sinPet_Gold( const sPETNOW &n )		{ return sinPet_Power( n )*3; }
// Points in the character sheet. Ataque: rating. Defesa: defense. Buff: life, mana and rating
inline int sinPet_Stat( const sPETNOW &n )		{ return sinPet_Half( n , ( 10 + n.Level*2 )*( 3+sinPetBonus[n.Kind].Rarity )*( 10+n.Star )/40 ); }
inline int sinPet_Regen( const sPETNOW &n )		{ return n.Stage>=3 ? 3 : n.Stage>=1 ? 2 : 1; }		// Cura: mana. Buff: stamina
// Points from this level to the next. Each phase asks for more, so that one that walks with him from the first level is
// jovem near his level 50, adulto near 100 and ready to awaken near 160
inline int sinPet_Need( int level )				{ return ( level<10 ? 3 : level<20 ? 12 : 30 )*level*level; }
inline int sinPet_Top( int stage )				{ return stage>=2 ? PET_LEVELS : ( stage+1 )*10; }	// it grows no more until it evolves

// What one treat makes it grow (percent of the level it is at), and how many take it to the next level from the points it has
inline int sinPet_Treat( int level , int percent )
{
	int points = ( sinPet_Need( level )*percent+99 )/100;
	return points<20 ? 20 : points;			// always worth it
}
inline int sinPet_Treats( int level , int xp , int percent )
{
	int left = sinPet_Need( level )-xp, points = sinPet_Treat( level , percent );
	return left<=0 ? 0 : ( left+points-1 )/points;
}
