// The light help each costume gives its wearer (loja.md). SetItemToChar (sinInvenTory.cpp) adds it and
// the item tooltip (sinItem.cpp) lists it. It goes by the item's code, so costumes people already have count
// too. No bonus raises damage, and none counts in the Torneio dos Campeoes (COSTUME_NO_BONUS_FIELD).
// The site's scripts/loja/gerar.py reads the two tables below for the shop's texts: keep one row per line.
#pragma once

#define COSTUME_NO_BONUS_FIELD	83		// Rival Ground, the tournament's arena (SrcServer\Torneio.cpp)
#define COSTUME_BONUS_BASE		20		// the stats marked "per level" give this much plus the character's level

struct sCOSTUMEBONUS {
	const char	*Name;
	int			LevLife, LevMana, LevDefense, LevRating;	// 1: COSTUME_BONUS_BASE + level
	float		Absorb, Speed;
	float		RegenLife, RegenMana, RegenStamina;
};

static const sCOSTUMEBONUS sinCostumeBonus[] = {
	//name			life mana def rating	absorb speed	regen: life mana stamina
	{ "Vigor",			1, 0, 0, 0,			0, 0,			1, 0, 0 },
	{ "Guarda",			0, 0, 1, 0,			2, 0,			0, 0, 0 },
	{ "Mira",			0, 0, 0, 1,			1, 0,			0, 0, 0 },
	{ "Viagem",			0, 0, 0, 0,			0, 1,			1, 1, 1 },
	{ "Magia",			0, 1, 0, 0,			0, 0,			0, 2, 0 },
};
#define COSTUME_BONUS_COUNT	((int)(sizeof(sinCostumeBonus)/sizeof(sinCostumeBonus[0])))

// Which costumes give each bonus, in the order above (item file codes, all four cuts of each look).
static const char *sinCostumeBonusCodes[COSTUME_BONUS_COUNT] = {
	"CA569 CA570 CA669 CA670 CA551 CA552 CA651 CA652 CA549 CA550 CA649 CA650 CA557 CA558 CA657 CA658 CA515 CA516 CA615 CA616 CA547 CA548 CA647 CA648 CA166 CA167 CA168 CA169 CA266 CA267 CA268 CA269",	// Vigor
	"CA573 CA574 CA673 CA674 CA567 CA568 CA667 CA668 CA563 CA564 CA663 CA664 CA565 CA566 CA665 CA666 CA143 CA145 CA243 CA245 CA185 CA186 CA187 CA188 CA285 CA286 CA287 CA288 CA521 CA522 CA523 CA524 CA621 CA622 CA623 CA624",	// Guarda
	"CA571 CA572 CA671 CA672 CA577 CA578 CA677 CA678 CA189 CA190 CA191 CA192 CA289 CA290 CA291 CA292 CA135 CA137 CA235 CA237 CA509 CA510 CA511 CA512 CA609 CA610 CA611 CA612",	// Mira
	"CA575 CA576 CA675 CA676 CA559 CA560 CA659 CA660 CA561 CA562 CA661 CA662 CA193 CA194 CA195 CA196 CA293 CA294 CA295 CA296 CA131 CA133 CA232 CA234 CA507 CA508 CA607 CA608",	// Viagem
	"CA553 CA554 CA653 CA654 CA555 CA556 CA655 CA656 CA531 CA532 CA533 CA534 CA631 CA632 CA633 CA634 CA517 CA518 CA519 CA520 CA617 CA618 CA619 CA620",	// Magia
};

// Rarity: Comum, Raro, Prime (loja.md). The bonus grows with it: "per level" stats x1, x1.5 and x2, the others
// +1 and +2. The two lists below say which looks are Raro and Prime; every other costume is Comum.
#define COSTUME_TIERS	3
static const char *sinCostumeTierName[COSTUME_TIERS] = { "Comum", "Raro", "Prime" };

// The looks that monsters drop (SrcServer\TrajesDrop.cpp), all without expiry: four codes per look, in the
// order armour male, armour female, robe male, robe female.
static const char *sinCostumeDropCodes[COSTUME_TIERS] = {
	"CA531 CA533 CA631 CA633 CA515 CA516 CA615 CA616 CA547 CA548 CA647 CA648 CA555 CA556 CA655 CA656 CA557 CA558 CA657 CA658 CA559 CA560 CA659 CA660 CA561 CA562 CA661 CA662",	// cai: Comum
	"CA521 CA523 CA621 CA623 CA551 CA552 CA651 CA652 CA553 CA554 CA653 CA654 CA563 CA564 CA663 CA664 CA565 CA566 CA665 CA666 CA567 CA568 CA667 CA668",	// cai: Raro
	"CA549 CA550 CA649 CA650 CA569 CA570 CA669 CA670 CA571 CA572 CA671 CA672 CA573 CA574 CA673 CA674 CA575 CA576 CA675 CA676 CA577 CA578 CA677 CA678",	// cai: Prime
};
// Raro and Prime that only the shop or the Passe give.
static const char *sinCostumeShopCodes[COSTUME_TIERS] = {
	"",	// loja: Comum
	"CA522 CA524 CA622 CA624 CA143 CA145 CA243 CA245",	// loja: Raro
	"CA166 CA167 CA168 CA169 CA266 CA267 CA268 CA269 CA185 CA186 CA187 CA188 CA189 CA190 CA191 CA192 CA285 CA286 CA287 CA288 CA289 CA290 CA291 CA292 CA509 CA510 CA511 CA512 CA609 CA610 CA611 CA612 CA517 CA518 CA519 CA520 CA617 CA618 CA619 CA620 CA507 CA508 CA607 CA608",	// loja: Prime
};

// TRUE when szCode ("CA569") is in a list "CA569 CA570 ..."
inline int sinCostume_InList( const char *szList , const char *szCode )
{
	for ( ; *szList; szList += 6 ) {
		if ( _strnicmp( szList , szCode , 5 )==0 ) return 1;
		if ( !szList[5] ) break;
	}
	return 0;
}

// The costume's bonus at this level, rarity included: *b gets the final numbers. Returns the rarity plus 1, 0: not a costume.
int sinCostumeBonus_Of( DWORD dwCode , int Level , sCOSTUMEBONUS *b );
int sinCostumeBonus_Here();								// FALSE on the tournament's map
