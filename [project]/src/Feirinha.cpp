// The merchants of the little fair of Ricarten and Pillai (feirinha.md). They are common NPCs with a common NPC shop;
// here is only the shop balloon over their heads, found by the name in the .npc file. The balloon keeps the color of an
// NPC and the word Mercador, so nobody takes them for a player's shop.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "Feirinha.h"
#include "Veteranos.h"

// up to 30 letters, or the balloon breaks a word in two
static char *Balloons[][2] = {
	{ "Rosa, Mercadora"    , "Rosa, Mercadora: Po\347\365es" },
	{ "Lino, Mercador"     , "Lino, Mercador: Arcos, dardos" },
	{ "Bento, Mercador"    , "Bento, Mercador: Espadas" },
	{ "Celeste, Mercadora" , "Celeste, Mercadora: Cajados" },
	{ "Tom\351, Mercador"  , "Tom\351, Mercador: Armaduras" },
	{ "Clara, Mercadora"   , "Clara, Mercadora: Po\347\365es" },
	{ "Gil, Mercador"      , "Gil, Mercador: Machados" },
	{ "Dalva, Mercadora"   , "Dalva, Mercadora: Po\347\365es" },
	{ "Caio, Mercador"     , "Caio, Mercador: Arcos, dardos" },
	{ "\315ris, Mercadora" , "\315ris, Mercadora: Cajados" },
};

// the veterans, in the order of Veteranos.cpp: the set each one wears, and sells while the open beta is on
static char *Sets[VETERANOS] = {
	"Baldur: set Rubrion 160" , "Nyra: set Azuron 170" , "Aldren: set Nocturne 190" ,
	"Torvan: set Solaris 150" , "Ilara: set Violeth 180" , "Kael: set Eternal 200" ,
};

char *Feirinha_Balloon( smCHAR *c )
{
	if ( const VETERANO *v = Veterano_Of( c ) ) return strstr( c->smCharInfo.szName , "Lend" ) ? Sets[Veterano_Index( v )] : NULL;	// the Vigia da Torre has Aldren's body
	if ( c->smCharInfo.State!=smCHAR_STATE_NPC || !strstr( c->smCharInfo.szName , ", Mercador" ) ) return NULL;
	for ( int i=0; i<(int)( sizeof(Balloons)/sizeof(Balloons[0]) ); i++ )
		if ( !strcmp( c->smCharInfo.szName , Balloons[i][0] ) ) return Balloons[i][1];
	return NULL;
}
