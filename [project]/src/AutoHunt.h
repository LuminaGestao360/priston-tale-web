// AutoHunt.h - "auto caca" (auto up): the character hunts by itself.
//
// While it is on, each frame the character picks the nearest live monster within reach and
// attacks it (a monster hitting us first; loot when life is fine; a target that never loses life,
// or an item never picked up, is skipped for a while) (with the right-button skill when one is set and the option is on), and drinks a
// life or mana potion from the belt (slots 1-3) when either falls below its threshold. It never
// attacks in a town and turns itself off when the character dies.
//
// Turned on and off with the chat command /auto (see AutoHunt_ChatCommand), and on the web by
// the page (PtWeb_AutoHunt, used by the site's buttons).
#pragma once

struct sAUTOHUNT {
	int		On;
	int		Range;			// how far to look for monsters, in world units (64 = one map cell)
	int		LifePct;		// drink a life potion below this % of max life (0 = never)
	int		ManaPct;		// drink a mana potion below this % of max mana (0 = never)
	int		UseSkill;		// attack with the right-button skill when one is set
	// options of the page's window (site autohunt.js, PtWeb_AutoHuntOpt)
	int		PauseMs;		// a click of the player pauses the hunt; it comes back after this long standing still
	int		StaminaPct;		// drink a stamina potion below this % (0 = never)
	int		SkillManaPct;	// use the skill only with at least this % of mana
	int		Leash;			// stay within this distance of where the hunt started (0 = anywhere)
	int		StopNoPotion;	// turn off when the belt has no life potion left
	int		NoSteal;		// leave monsters another player is next to
	int		HitMeFirst;		// a monster hitting the character goes first
	int		AreaMin;		// use an area skill with at least this many monsters around its centre
	int		HealPct;		// use a chosen healing skill below this % of life
	int		Combo;			// the chosen attack skills follow each other, instead of always the first that is ready
	int		LootMask;		// what he picks up, by kind: LOOT_ in sinPetBonus.h
	int		Hands;			// what of it falls at his feet he picks up even without the hunt (HandsTick, Pet.cpp)
};

#define AH_OPT_PAUSE		1
#define AH_OPT_STAMINA		2
#define AH_OPT_SKILLMANA	3
#define AH_OPT_LEASH		4
#define AH_OPT_STOPNOPOT	5
#define AH_OPT_NOSTEAL		6
#define AH_OPT_HITMEFIRST	7
#define AH_OPT_AREAMIN		8
#define AH_OPT_HEAL			9
#define AH_OPT_COMBO		10
#define AH_OPT_LOOTMASK	11
#define AH_OPT_HANDS		12

// the three choices of the chat command, and of a page from before the kinds
#define AH_LOOT_OFF		0
#define AH_LOOT_GOLD	1
#define AH_LOOT_ALL		2

extern sAUTOHUNT AutoHunt;

// The crosses of the bosses on the minimap and on the big map (web page only: PtWeb_MapMark)
#define MAPMARK_MAX		48
struct sMAPMARK { int field, x, z, kind; };		// sField index, map units, 0 nothing / 1 will be born here / 2 is here
extern sMAPMARK MapMarks[MAPMARK_MAX];
void DrawMapMark( int cx, int cy, int kind, int r );	// playsub.cpp

// The skills the player chose for the hunt (page only: PtWeb_AutoHuntSkill). With none chosen it attacks with the
// right-button skill, as always.
#define AH_SKILL_BUFF	1		// on oneself: cast when it is not active
#define AH_SKILL_AREA	2		// several monsters at once
#define AH_SKILL_HIT	3		// the target alone
#define AH_SKILL_HEAL	4
#define AH_SKILL_PASSIVE	5		// always at work: only shown
struct sSKILL;
int  AutoHunt_OwnSkills();						// any attack skill chosen, and the hunt on?
sSKILL *AutoHunt_AttackSkill( smCHAR *lpTarget );	// the chosen one to strike this monster with now (0: the normal attack)

void AutoHunt_Set( int on );
void AutoHunt_Enter();							// a character enters the world (SetGameMode, Winmain.cpp)
void AutoHunt_Frame();							// once per frame, from PlayPat3D (playmain.cpp)
int  PtGo_Walking();								// the character is on a walk of its own (GoTo_Frame)
int  AutoHunt_ChatCommand( char *szMessage );	// TRUE when the message was an /auto command
