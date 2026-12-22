// The light help the wings give their wearer (asas.md). As the costumes' (sinCostumeBonus.h): added in SetItemToChar
// (sinInvenTory.cpp), no damage, none in the Torneio dos Campeoes. The server says which wings he wears and how
// far they have been strengthened (SrcServer\Asas.cpp, "#PTAURA|"). The site shows the same numbers
// (src/game-page-site/asas-historia.js): keep the two in step.
#pragma once

#define ASA_KINDS		14
#define ASA_LEVELS		5
// "per level" stats: ASA_BONUS_BASE + half the character's level, 20% more for each strengthening
#define ASA_BONUS_BASE	10

struct sASABONUS {
	int		Life, Mana, Defense, Rating;				// 1: per level
	float	Absorb, Speed, RegenLife, RegenMana, RegenStamina;		// each but Speed: +1 at strengthening 3, +2 at 5
};
static const sASABONUS sinAsaBonus[ASA_KINDS+1] = {
	//life mana def rating	absorb speed	regen: life mana stamina
	{ 0, 0, 0, 0,			0, 0,			0, 0, 0 },
	{ 1, 0, 0, 0,			0, 0,			0, 0, 1 },		// 1 Folha
	{ 0, 0, 0, 1,			0, 1,			0, 0, 0 },		// 2 Andorinha
	{ 0, 1, 0, 0,			0, 0,			0, 1, 0 },		// 3 Cristal
	{ 1, 1, 0, 0,			0, 0,			0, 0, 0 },		// 4 Estrela
	{ 0, 0, 1, 0,			1, 0,			0, 0, 0 },		// 5 Castelo
	{ 0, 0, 0, 1,			0, 0,			1, 0, 0 },		// 6 Brasa
	{ 0, 0, 1, 1,			0, 0,			0, 0, 0 },		// 7 Masmorra
	{ 1, 0, 1, 0,			0, 0,			0, 0, 0 },		// 8 Gloria
	{ 1, 1, 1, 1,			1, 1,			1, 1, 1 },		// 9 Mestre (GM)
	{ 0, 0, 0, 1,			0, 1,			0, 0, 1 },		// 10 Corvo
	{ 0, 1, 0, 0,			0, 1,			0, 1, 0 },		// 11 Fada
	{ 0, 0, 1, 0,			1, 0,			0, 0, 1 },		// 12 Dragao
	{ 0, 1, 1, 0,			0, 0,			0, 1, 0 },		// 13 Mare
	{ 1, 0, 0, 0,			0, 1,			1, 0, 0 },		// 14 Fenix
};
