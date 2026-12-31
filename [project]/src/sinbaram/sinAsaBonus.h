// The light help the wings give their wearer (asas.md). As the costumes' (sinCostumeBonus.h): added in SetItemToChar
// (sinInvenTory.cpp), no damage, none in the Torneio dos Campeoes. The server says which wings he wears and how
// far they have been strengthened (SrcServer\Asas.cpp, "#PTAURA|"). The site shows the same numbers
// (src/game-page-site/asas-historia.js): keep the two in step.
#pragma once

#define ASA_KINDS		22
#define ASA_SAVED		14		// strengthening numbers kept in a character's file (it is one brilho for all the wings)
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
	// the collection (15 on): two kinds of help each, as the others
	{ 1, 0, 0, 1,			0, 0,			0, 0, 0 },		// 15 Alvorecer
	{ 0, 0, 1, 0,			1, 0,			0, 0, 0 },		// 16 Guardiao
	{ 1, 1, 0, 0,			0, 0,			0, 0, 0 },		// 17 Serafim
	{ 0, 1, 1, 0,			0, 0,			0, 0, 0 },		// 18 Geada
	{ 0, 1, 0, 0,			0, 1,			0, 0, 0 },		// 19 Tempestade
	{ 0, 0, 0, 1,			0, 1,			0, 0, 0 },		// 20 Relojoeiro
	{ 1, 0, 1, 0,			0, 0,			0, 0, 0 },		// 21 Serpe
	{ 0, 0, 1, 1,			0, 0,			0, 0, 0 },		// 22 Reliquia
};

// What the feathers of the wing that evolves give (asas.md, "As penas"): each form has ten, always in this order, and each gives
// ASA_PENA_VALUE( form ) of its own kind, or 1 of absorption. They add up through the eight forms and count with any wings on
// the back, or none. No damage: that is the Forca do Mundo's. The server tells the page the same numbers (EvoSend).
#define ASA_PENAS		10
#define ASA_FORMAS		8
enum { AP_VIDA , AP_DEFESA , AP_PRECISAO , AP_MANA , AP_ABSORCAO , AP_KINDS };
static const int sinAsaPena[ASA_PENAS] = { AP_VIDA , AP_DEFESA , AP_VIDA , AP_PRECISAO , AP_MANA , AP_VIDA , AP_DEFESA , AP_PRECISAO , AP_MANA , AP_ABSORCAO };
#define ASA_PENA_VALUE( form )	( 5+5*( form ) )
inline void AsaPena_Sum( int total , int *out )		// total: 0 to 80 feathers; out[AP_KINDS]
{
	for ( int k=0; k<AP_KINDS; k++ ) out[k] = 0;
	if ( total>ASA_PENAS*ASA_FORMAS ) total = ASA_PENAS*ASA_FORMAS;
	for ( int i=0; i<total; i++ ) { int k = sinAsaPena[i%ASA_PENAS]; out[k] += k==AP_ABSORCAO ? 1 : ASA_PENA_VALUE( i/ASA_PENAS+1 ); }
}
