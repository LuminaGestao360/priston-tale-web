// Efeitos.cpp - ending an effect of the Item Shop (or a Force) before its time, so that another one may be used. See
// efeitos.md. Server side only.
//
// Chat: /efeito_cancelar N    N: 1 to 13, the kind of nsPremiumItem (HaPremiumItem.h); 100 the Force. What was left of the
//                             time is lost. A package (Bronze, Prata...) is one purchase with two effects: both end.
// To the game: smTRANSCODE_PREMIUMITEM_INIT with each kind that ended (HaPremiumItem.cpp, EndEffect).
//       /efeito_dados         answers the line below
// Page: #PTDAILY|EF|1|k,k with the missions request (/diarias_dados): this server knows the command (an older one would say
// the command aloud in the chat), and the two kinds that came in one package, or 0.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSendGameServer_PrimeItem( rsPLAYINFO *lpPlayInfo );		// OnSever.cpp

static void Ended( rsPLAYINFO *p , int kind )
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t);
	t.code = smTRANSCODE_PREMIUMITEM_INIT;
	t.WParam = kind;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
}

static int TakeOff( DWORD &dwTime )
{
	int on = dwTime>(DWORD)tServerTime;
	dwTime = 0;
	return on;
}

static void Cancel( rsPLAYINFO *p , int kind )
{
	if ( kind==100 ) {
		p->dwForceOrb_Code = p->dwForceOrb_Time = p->dwForceOrb_Damage = 0;
		p->dwForceOrb_SaveCode = p->dwForceOrb_SaveTime = p->dwForceOrb_SaveDamage = p->dwForceOrb_NextSetTime = 0;
		Ended( p , kind );
		return;
	}

	int pack = p->dwPrimeItem_PackageCode;
	int drop = pack>=PRIME_ITEM_PACKAGE_BRONZE && pack<=PRIME_ITEM_PACKAGE_ULTRA;		// EXP and drop
	int mana = pack>=PRIME_ITEM_PACKAGE_BRONZE2 && pack<=PRIME_ITEM_PACKAGE_ULTRA2;	// EXP and less mana

	switch ( kind ) {
	case nsPremiumItem::THIRD_EYES:
	case nsPremiumItem::EXPUP_POTION:
	case nsPremiumItem::MANA_REDUCE_P: {
		// The code of the package says how strong each half is, and a potion used later changes the code: half of a
		// cheap package left alone would become as strong as the dear potion. So the halves go together.
		int both = ( drop && kind!=nsPremiumItem::MANA_REDUCE_P ) || ( mana && kind!=nsPremiumItem::THIRD_EYES );
		if ( kind==nsPremiumItem::THIRD_EYES || ( both && drop ) )
			if ( TakeOff( p->dwTime_PrimeItem_X2 ) || kind==nsPremiumItem::THIRD_EYES ) Ended( p , nsPremiumItem::THIRD_EYES );
		if ( kind==nsPremiumItem::EXPUP_POTION || both )
			if ( TakeOff( p->dwTime_PrimeItem_ExpUp ) || kind==nsPremiumItem::EXPUP_POTION ) Ended( p , nsPremiumItem::EXPUP_POTION );
		if ( kind==nsPremiumItem::MANA_REDUCE_P || ( both && mana ) )
			if ( TakeOff( p->dwTime_PrimeItem_ManaReduce ) || kind==nsPremiumItem::MANA_REDUCE_P ) Ended( p , nsPremiumItem::MANA_REDUCE_P );
		if ( both || kind==nsPremiumItem::EXPUP_POTION ) p->dwPrimeItem_PackageCode = PRIME_ITEM_PACKAGE_NONE;
		break;
	}
	case nsPremiumItem::VAMPIRIC_CUS:		p->dwTime_PrimeItem_VampCuspid = 0; Ended( p , kind ); break;
	case nsPremiumItem::VAMPIRIC_CUS_EX:	p->dwTime_PrimeItem_VampCuspid_EX = 0; Ended( p , kind ); break;
	case nsPremiumItem::MANA_RECHAR_P:		p->dwTime_PrimeItem_ManaRecharg = 0; Ended( p , kind ); break;
	case nsPremiumItem::MIGHT_OF_AWELL:
		p->dwTime_PrimeItem_MightofAwell = p->dwTime_PrimeItem_MightofAwell2 = 0; Ended( p , kind ); break;
	case nsPremiumItem::PHENIX_PET:			p->dwTime_PrimeItem_PhenixPet = 0; Ended( p , kind ); break;
	case nsPremiumItem::HELP_PET_TERRY:
	case nsPremiumItem::HELP_PET_NEPSYS:
	case nsPremiumItem::HELP_PET_IO:
	case nsPremiumItem::HELP_PET_MUTE:		p->dwTime_PrimeItem_HelpPet = 0; Ended( p , kind ); break;
	case nsPremiumItem::STAMINA_REDUCE_P:	p->dwTime_PrimeItem_StaminaReduce = 0; Ended( p , kind ); break;
	default: return;
	}
	p->dwPrimeItem_NextSetTime = 0;			// now, and not in the next minute
	rsSendGameServer_PrimeItem( p );
}

void Efeitos_SendState( rsPLAYINFO *p )
{
	int pack = p->dwPrimeItem_PackageCode;
	const char *s = pack>=PRIME_ITEM_PACKAGE_BRONZE && pack<=PRIME_ITEM_PACKAGE_ULTRA ? "#PTDAILY|EF|1|1,2" :
		pack>=PRIME_ITEM_PACKAGE_BRONZE2 && pack<=PRIME_ITEM_PACKAGE_ULTRA2 ? "#PTDAILY|EF|1|2,6" : "#PTDAILY|EF|1|0";
	SendQuickMessage2( p , (char *)s );
}

int Efeitos_ChatCommand( rsPLAYINFO *p , char *s )
{
	if ( !p || !p->lpsmSock ) return FALSE;
	if ( !strcmp( s , "/efeito_dados" ) ) {
		Efeitos_SendState( p );
		return TRUE;
	}
	if ( strncmp( s , "/efeito_cancelar" , 16 ) || ( s[16] && s[16]!=' ' ) ) return FALSE;
	Cancel( p , atoi( s+16 ) );
	return TRUE;
}
