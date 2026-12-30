// The steps of the wing that evolves (Asas.cpp, asas.md), with nothing of the server in them: tools/asas/teste.cpp checks them alone.
//
// It is ONE wing, that changes form eight times. In each form it takes ten feathers (penas), paid in Plumas, and every feather
// gives something of its own (AsaPena_Sum, sinAsaBonus.h). With the ten of them, the next form asks for a level, the trophy of
// the boss that closes its chapters of the Jornada, a setting (engaste) and Lembrancas. It never fails and nothing is ever lost.
// The first form asks for nothing but the level: the wing is born by itself (EvoBorn, Asas.cpp), and the way up starts there.
// The Plumas are one purse: dungeons, hunts, the Mare, monsters of level 145 up, the seals and the shop fill it.
#pragma once

#define AE_FORMS		8
#define AE_SETTINGS		4		// engaste: simples, forte, raro, lendario
#define AE_WINGS		22		// the wings drawn (ASA_KINDS)
#define AE_CHAPTERS		12
#define AE_FEATHERS		10		// in each form
#define AE_FULL			( AE_FORMS*AE_FEATHERS )

struct sAE_FORM {
	int wing;						// which of the wings drawn it is
	int level, plumes, setting, lemb;		// plumes: Plumas paid at the change itself, 0 in all; setting 0: none
	int chapter[2];					// the seals of these chapters
	const char *map;				// the trophy: the first boss in this map's own list
	const char *boss;
};
struct sAE_CFG { sAE_FORM form[AE_FORMS+1]; int settingPrice[AE_SETTINGS+1] , plumeOne;		// plumeOne: 1 in so many monsters of the Jornada
	int feather[AE_FORMS+1] , highOne , highLevel , mareOne , huntDiv; };		// feather: Plumas for one, in each form. The rest: AsaEvo_Default

inline sAE_CFG AsaEvo_Default()
{
	sAE_CFG c = { {
		{ 0 } ,
		{ 1  , 40  , 0  , 0 , 0     , { 1 , 1 }   , "ruin-1"     , "Guilty Gorden" } ,
		{ 11 , 60  , 0  , 1 , 300   , { 2 , 2 }   , "dun-3"      , "Bloody Rose" } ,
		{ 2  , 80  , 0  , 1 , 600   , { 3 , 3 }   , "Dun-6a"     , "Fury" } ,
		{ 10 , 100 , 0  , 2 , 1000  , { 4 , 5 }   , "Boss"       , "Kelvezu" } ,
		{ 3  , 120 , 0  , 2 , 2000  , { 6 , 7 }   , "Stemple"    , "Midranda" } ,
		{ 13 , 145 , 0  , 3 , 4000  , { 8 , 8 }   , "Oblivion"   , "Samsara" } ,
		{ 14 , 170 , 0  , 3 , 8000  , { 9 , 10 }  , "LLCave2"    , "Hellbeast" } ,
		{ 12 , 200 , 0  , 4 , 12000 , { 11 , 12 } , "LLDungeon2" , "Eragon" } } ,
		{ 0 , 500 , 1000 , 2500 , 5000 } , 500 ,
		{ 0 , 6 , 10 , 16 , 24 , 36 , 60 , 100 , 200 } ,
		100 , 145 ,			// 1 in 100 monsters of level 145 up
		250 ,				// 1 in 250 where the Mare is up
		20 };				// a Grande Cacada gives its band's highest level / 20, twice that for the first of the day
	return c;
}

// The form that chapter cap belongs to (0: none)
inline int AsaEvo_FormOfChapter( const sAE_CFG &c , int cap )
{
	for ( int f=1; f<=AE_FORMS; f++ ) if ( cap>=c.form[f].chapter[0] && cap<=c.form[f].chapter[1] ) return f;
	return 0;
}

inline int AsaEvo_SealPlumes( int seal ) { return seal<=0 ? 0 : seal==1 ? 1 : seal==2 ? 3 : 6; }		// Bronze 1, Prata 2 more, Ouro 3 more

// Bits of the wings that forms 1 to form are
inline int AsaEvo_Mask( const sAE_CFG &c , int form )
{
	int m = 0;
	for ( int f=1; f<=form && f<=AE_FORMS; f++ ) m |= 1<<c.form[f].wing;
	return m;
}

// Who already played when the wing began to evolve does not go back: his level had freed Folha, Andorinha or Cristal
inline int AsaEvo_Start( int level ) { return level>=120 ? 5 : level>=80 ? 3 : level>=40 ? 1 : 0; }

enum { AE_OK , AE_LAST , AE_LEVEL , AE_PLUMES , AE_TROPHY , AE_SETTING , AE_LEMB };

// What is missing for form f, the first thing in the window's order. feathers: those of the form before it; purse: his Plumas
inline int AsaEvo_Missing( const sAE_CFG &c , int f , int level , int feathers , int purse , int trophy , int settings , int lemb )
{
	if ( f<1 || f>AE_FORMS ) return AE_LAST;
	const sAE_FORM &w = c.form[f];
	if ( level<w.level ) return AE_LEVEL;
	if ( f==1 ) return AE_OK;		// a gift, whatever an older Asas.txt says
	if ( ( f>1 && feathers<AE_FEATHERS ) || purse<w.plumes ) return AE_PLUMES;
	if ( !trophy ) return AE_TROPHY;
	if ( w.setting && settings<=0 ) return AE_SETTING;
	if ( lemb<w.lemb ) return AE_LEMB;
	return AE_OK;
}

// How far the wing has come: every feather of the forms before this one, and those of this one (0 to AE_FULL)
inline int AsaEvo_Total( int form , int feathers ) { return form<1 ? 0 : ( form-1 )*AE_FEATHERS+feathers; }

// Feathers he can put in now, of the n he asks for
inline int AsaEvo_CanPut( const sAE_CFG &c , int form , int feathers , int purse , int n )
{
	if ( form<1 || form>AE_FORMS || n<1 ) return 0;
	int room = AE_FEATHERS-feathers, pay = c.feather[form]>0 ? purse/c.feather[form] : room;
	if ( n>room ) n = room;
	return n>pay ? pay : n;
}

// Of the purse, those dropped by monsters may be given to another player. What is spent takes the others first
inline int AsaEvo_Loose( int loose , int purse ) { return loose>purse ? purse : loose; }

// ---- THE AURA THAT EVOLVES (auras.md) ----
// Every character also has one aura of its own, that changes form eight times beside the wing: it is born at the first form's
// level and each form takes five steps, paid in Plumas at the price of a feather of the wing's same form. With the five, the
// next form asks for that form's level and half its Lembrancas. Its EXP is small on purpose: the auras won by a feat stay
// well above it (Auras.txt).
#define ALMA_STEPS		5
enum { ALMA_OK , ALMA_LAST , ALMA_LEVEL , ALMA_STEPS_MISSING , ALMA_LEMB };

inline int AsaAlma_Lemb( const sAE_CFG &c , int f ) { return f>1 && f<=AE_FORMS ? c.form[f].lemb/2 : 0; }

// What is missing for form f (2 to 8). steps: those put in the form before it
inline int AsaAlma_Missing( const sAE_CFG &c , int f , int level , int steps , int lemb )
{
	if ( f<2 || f>AE_FORMS ) return ALMA_LAST;
	if ( level<c.form[f].level ) return ALMA_LEVEL;
	if ( steps<ALMA_STEPS ) return ALMA_STEPS_MISSING;
	if ( lemb<AsaAlma_Lemb( c , f ) ) return ALMA_LEMB;
	return ALMA_OK;
}
