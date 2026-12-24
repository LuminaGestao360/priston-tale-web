// The steps of the wing that evolves (Asas.cpp, asas.md), with nothing of the server in them: tools/asas/teste.cpp checks them alone.
//
// It is ONE wing, that changes form eight times. Each form asks for a level, plumes of its chapters of the Jornada, the
// trophy of the boss that closes them, a setting (engaste) and Lembrancas. It never fails and nothing is ever lost.
#pragma once

#define AE_FORMS		8
#define AE_SETTINGS		4		// engaste: simples, forte, raro, lendario
#define AE_WINGS		14		// the wings drawn (ASA_KINDS)
#define AE_CHAPTERS		12

struct sAE_FORM {
	int wing;						// which of the wings drawn it is
	int level, plumes, setting, lemb;		// setting 0: none
	int chapter[2];					// its plumes come from these chapters
	const char *map;				// the trophy: the first boss in this map's own list
	const char *boss;
};
struct sAE_CFG { sAE_FORM form[AE_FORMS+1]; int settingPrice[AE_SETTINGS+1] , plumeOne; };		// plumeOne: 1 in so many monsters

inline sAE_CFG AsaEvo_Default()
{
	sAE_CFG c = { {
		{ 0 } ,
		{ 1  , 40  , 8  , 0 , 100   , { 1 , 1 }   , "ruin-1"     , "Guilty Gorden" } ,
		{ 11 , 60  , 10 , 1 , 300   , { 2 , 2 }   , "dun-3"      , "Bloody Rose" } ,
		{ 2  , 80  , 8  , 1 , 600   , { 3 , 3 }   , "Dun-6a"     , "Fury" } ,
		{ 10 , 100 , 21 , 2 , 1000  , { 4 , 5 }   , "Boss"       , "Kelvezu" } ,
		{ 3  , 120 , 27 , 2 , 2000  , { 6 , 7 }   , "Stemple"    , "Midranda" } ,
		{ 13 , 145 , 18 , 3 , 4000  , { 8 , 8 }   , "Oblivion"   , "Samsara" } ,
		{ 14 , 170 , 42 , 3 , 8000  , { 9 , 10 }  , "LLCave2"    , "Hellbeast" } ,
		{ 12 , 200 , 54 , 4 , 12000 , { 11 , 12 } , "LLDungeon2" , "Eragon" } } ,
		{ 0 , 500 , 1000 , 2500 , 5000 } , 500 };
	return c;
}

// The form whose plumes chapter cap gives (0: none)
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

// What is missing for form f, the first thing in the window's order
inline int AsaEvo_Missing( const sAE_CFG &c , int f , int level , int plumes , int trophy , int settings , int lemb )
{
	if ( f<1 || f>AE_FORMS ) return AE_LAST;
	const sAE_FORM &w = c.form[f];
	if ( level<w.level ) return AE_LEVEL;
	if ( plumes<w.plumes ) return AE_PLUMES;
	if ( !trophy ) return AE_TROPHY;
	if ( w.setting && settings<=0 ) return AE_SETTING;
	if ( lemb<w.lemb ) return AE_LEMB;
	return AE_OK;
}

// How many of the hunted plumes a form takes: those of the seals go first
inline int AsaEvo_HuntedSpent( int need , int fromSeals ) { return need>fromSeals ? need-fromSeals : 0; }
