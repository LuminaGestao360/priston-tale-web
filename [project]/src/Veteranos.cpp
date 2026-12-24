// The legendary veterans of Ricarten: what the NPC file cannot say (npc-cidades.md). The server sends them as
// any other NPC, so they are no players: no account, no connection, not counted online, and nobody can hit them.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "netplay.h"
#include "sinbaram\\sinLinkHeader.h"
#include "Veteranos.h"

static const VETERANO Veteranos[VETERANOS] = {
	{ "char\\npc\\veterano-cavaleiro\\" , sinWS2|0x4B00 , { 250, 130,  30, 0 } , 14 , 5 },	// Rubrion Sword (160)
	{ "char\\npc\\veterana-assassina\\" , sinWD1|0x4C00 , {  30, 190, 255, 0 } , 10 , 5 },	// Azuron Dagger (170)
	{ "char\\npc\\veterano-mago\\"      , sinWM1|0x4E00 , { 130,   0, 255, 0 } ,  3 , 5 },	// Nocturne Staff (190)
};

const VETERANO *Veterano_Of( smCHAR *c )
{
	if ( c->smCharInfo.State!=smCHAR_STATE_NPC || _strnicmp( c->smCharInfo.szModelName , "char\\npc\\veteran" , 16 ) ) return NULL;
	for ( int i=0; i<VETERANOS; i++ )
		if ( !_strnicmp( c->smCharInfo.szModelName , Veteranos[i].szModel , strlen( Veteranos[i].szModel ) ) ) return &Veteranos[i];
	return NULL;
}

int Veterano_Index( const VETERANO *v )
{
	return (int)( v-Veteranos );
}

int Veterano_NoHat( smCHAR *c )
{
	static const char *Beasts[] = { "char\\monster\\Sabertooth\\" , "char\\monster\\Chimera\\" , "char\\monster\\Wolverin\\" };
	if ( Veterano_Of( c ) ) return TRUE;
	if ( c->smCharInfo.State!=smCHAR_STATE_NPC ) return FALSE;
	for ( int i=0; i<(int)( sizeof(Beasts)/sizeof(Beasts[0]) ); i++ )
		if ( !_strnicmp( c->smCharInfo.szModelName , Beasts[i] , strlen( Beasts[i] ) ) ) return TRUE;
	return FALSE;
}

void Veterano_Arm( smCHAR *c )
{
	const VETERANO *v = Veterano_Of( c );
	if ( !v || c->HvRightHand.dwItemCode==v->dwWeapon ) return;
	c->SetTool( v->dwWeapon , hvPOSI_RHAND );
	if ( c->HvRightHand.dwItemCode!=v->dwWeapon ) return;		// still coming: asked again at the next picture
	c->dwItemSetting = 0;				// held in town too, where players put theirs away
	smEFFECT_ITEM Glow;
	memset( &Glow , 0 , sizeof(Glow) );
	Glow.dwItemCode = v->dwWeapon;
	Glow.ColorBlink = 9;
	memcpy( Glow.sColors , v->sGlow , sizeof(Glow.sColors) );
	c->SetTransEffectItems( &Glow );
}
