// The sums of the Forca do Mundo (Forca.cpp), with nothing of the server in them: tools/forca/teste.cpp checks them alone.
// Everything is in tenths of a percent: 5 is +0.5%.
#pragma once

enum { FM_ASA , FM_SELOS , FM_PET , FM_ORDEM , FM_CASAMENTO , FM_ALBUM , FM_OFICIO , FM_MARCOS , FM_CLA , FM_KINDS };
enum { FM_DANO , FM_VIDA };

#define FM_WINGS	14
#define FM_ORDERS	10		// ranks of the Ordem in Forca.txt: today's four, and room for the ten to come
#define FM_BODAS	5
#define FM_CLANS	4

struct sFORCA_CFG {
	int on, top;						// top: the most the whole sum gives
	int max[FM_KINDS];					// what the window shows as the most of each source
	int wing[FM_WINGS+1], glow;			// the wing's form; for each level of its glow
	int silver, gold;					// for each chapter with that seal on every map
	int petMain, petOther, petEven;		// for each point of the pet's power (1 to 11): its role's side, the other side, both
	int petMainMax, petOtherMax, petEvenMax;
	int album, albumEach;				// album for every albumEach species
	int order[FM_ORDERS], bodas[FM_BODAS];
	int marks, marksEach;				// marks for every marksEach Marcos found (Missoes.cpp)
	int clan[FM_CLANS];					// weeks of the Chama do Cla (Chama.cpp) for each 1%
	int war;							// percent of it that counts between players
};

inline sFORCA_CFG Forca_Default()
{
	sFORCA_CFG c = { 1 , 800 , { 170 , 120 , 100 , 100 , 100 , 80 , 50 , 40 , 40 } ,
		//   Folha Andorinha Cristal                               Corvo Fada Dragao Mare Fenix
		{ 0 , 20 , 40 , 60 , 0 , 0 , 0 , 0 , 0 , 0 , 50 , 30 , 120 , 80 , 100 } , 10 ,
		5 , 5 ,
		15 , 5 , 10 , 150 , 50 , 100 ,
		10 , 7 ,
		{ 10 , 20 , 30 , 40 , 50 , 60 , 70 , 80 , 90 , 100 } , { 20 , 20 , 40 , 80 , 100 } ,
		5 , 8 ,
		{ 2 , 6 , 12 , 24 } ,
		50 };
	return c;
}

inline int Forca_Least( int a , int b ) { return a<b ? a : b; }

// The best form among those he has, not the one he wears: the look is free. The glow goes with him from form to form.
inline int Forca_Wing( const sFORCA_CFG &c , int mask , int glow )
{
	int best = 0;
	for ( int i=1; i<=FM_WINGS; i++ ) if ( ( mask & (1<<i) ) && c.wing[i]>best ) best = c.wing[i];
	return best ? best+glow*c.glow : 0;
}

// side: the pet's role gives more damage (FM_DANO), more life (FM_VIDA), or the same of both (-1)
inline int Forca_Pet( const sFORCA_CFG &c , int power , int side , int what )
{
	if ( power<=0 ) return 0;
	if ( side<0 ) return Forca_Least( power*c.petEven , c.petEvenMax );
	return side==what ? Forca_Least( power*c.petMain , c.petMainMax ) : Forca_Least( power*c.petOther , c.petOtherMax );
}

inline int Forca_Album( const sFORCA_CFG &c , int species ) { return c.albumEach>0 ? species/c.albumEach*c.album : 0; }

inline int Forca_Marks( const sFORCA_CFG &c , int found ) { return c.marksEach>0 ? Forca_Least( found/c.marksEach*c.marks , c.max[FM_MARCOS] ) : 0; }

// next: the weeks that the following 1% asks for, 0 when there is none
inline int Forca_Clan( const sFORCA_CFG &c , int weeks , int *next )
{
	int n = 0;
	while ( n<FM_CLANS && weeks>=c.clan[n] ) n++;
	if ( next ) *next = n<FM_CLANS ? c.clan[n] : 0;
	return Forca_Least( n*10 , c.max[FM_CLA] );
}

inline int Forca_Sum( const sFORCA_CFG &c , const int part[FM_KINDS][2] , int what )
{
	int s = 0;
	if ( !c.on ) return 0;
	for ( int i=0; i<FM_KINDS; i++ ) s += part[i][what];
	return Forca_Least( s , c.top );
}

// v made stronger by so many tenths of a percent
inline __int64 Forca_Apply( __int64 v , int tenths ) { return v*( 1000+tenths )/1000; }
