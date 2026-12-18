// Wardrobe.cpp - "guarda-roupa" (transmog): see Wardrobe.h.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "sinbaram\\sinlinkheader.h"
#include "playsub.h"
#include "Wardrobe.h"

#ifdef PT_WEB
#include <emscripten.h>
#endif

extern int	rsCompString( char *src1 , char *src2 );

DWORD WardrobeLook = 0;

#define WR_MSG_OFF		"> Guarda-roupa: visual normal."
#define WR_MSG_HELP		"> /visual off  (o visual normal)  |  no site: bot\xE3o Guarda-roupa"

static void Say( const char *szMsg )
{
	char szBuff[256];
	lstrcpyn( szBuff, szMsg, sizeof(szBuff) );
	AddChatBuff( szBuff, 0 );
}

// An armour or a robe the item table knows: its entry, else NULL.
static sITEM *ArmorEntry( DWORD dwCode )
{
	DWORD dwFam = dwCode & sinITEM_MASK2;
	if ( dwFam!=sinDA1 && dwFam!=sinDA2 ) return NULL;
	for ( int cnt=0; cnt<MAX_ITEM; cnt++ )
		if ( sItem[cnt].CODE==dwCode ) return &sItem[cnt];
	return NULL;
}

DWORD Wardrobe_Show( DWORD dwArmor )
{
	if ( !WardrobeLook || !dwArmor ) return dwArmor;
	if ( (WardrobeLook&sinITEM_MASK2)!=(dwArmor&sinITEM_MASK2) ) return dwArmor;		// robe over armour: no
	if ( !ArmorEntry( WardrobeLook ) ) return dwArmor;
	return WardrobeLook;
}

#ifdef PT_WEB
EM_JS( void, WardrobeTell, ( const char *name, unsigned armor, const char *armorName, unsigned look, unsigned unlocked, const char *unlockedName ), {
	var s = { name: UTF8ToString( name ), armor: armor>>>0, armorName: armorName ? UTF8ToString( armorName ) : '',
			  look: look>>>0, unlocked: unlocked>>>0, unlockedName: unlockedName ? UTF8ToString( unlockedName ) : '' };
	Module['ptWardrobe'] = s;
	if ( Module['ptWardrobeChanged'] ) Module['ptWardrobeChanged']( s );
} );
#endif

// Tells the page: the character, the armour worn, the look shown, and what was just unlocked.
static void Notify( DWORD dwUnlocked )
{
#ifdef PT_WEB
	if ( !lpCurPlayer ) return;
	sITEM *lpArmor = ArmorEntry( sinWornArmorCode );
	sITEM *lpNew = ArmorEntry( dwUnlocked );
	WardrobeTell( lpCurPlayer->smCharInfo.szName, sinWornArmorCode, lpArmor ? lpArmor->ItemNameIndex : 0,
				  WardrobeLook, lpNew ? dwUnlocked : 0, lpNew ? lpNew->ItemNameIndex : 0 );
#endif
}

void Wardrobe_ArmorWorn( DWORD dwCode )
{
	Notify( dwCode );
}

static void SetLook( DWORD dwCode )
{
	if ( dwCode && !ArmorEntry( dwCode ) ) dwCode = 0;
	WardrobeLook = dwCode;
	if ( lpCurPlayer && lpCurPlayer->MotionInfo ) sinRefreshBodyLook();
	Notify( 0 );
}

int Wardrobe_ChatCommand( char *szMessage )
{
	if ( szMessage[0]!='/' ) return FALSE;
	char szCmd[64];
	int n = 0;
	char *p = szMessage+1;
	while ( *p && *p!=' ' && n<(int)sizeof(szCmd)-1 ) szCmd[n++] = *p++;
	szCmd[n] = 0;
	if ( lstrcmpi( szCmd, "visual" )!=0 ) return FALSE;
	while ( *p==' ' ) p++;
	if ( lstrcmpi( p, "off" )==0 || lstrcmpi( p, "normal" )==0 ) {
		SetLook( 0 );
		Say( WR_MSG_OFF );
	}
	else Say( WR_MSG_HELP );
	return TRUE;
}

#ifdef PT_WEB
// The page: show this look (an armour or robe code), 0 for the armour worn; -1 only reports.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Wardrobe( int code )
{
	if ( code==-1 ) Notify( 0 );
	else SetLook( (DWORD)code );
}
#endif
