// Wardrobe.cpp - "guarda-roupa" (transmog): see Wardrobe.h.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "sinbaram\\sinlinkheader.h"
#include "record.h"
#include "playsub.h"
#include "Wardrobe.h"
#include "Aparencia.h"

#ifdef PT_WEB
#include <emscripten.h>
#endif

DWORD WardrobeLook = 0;

#define WR_WORDS		4					// DWORDs of bits per kind: item numbers 0..127
#define WR_MAXNUM		(WR_WORDS*32)
static DWORD WardrobeBits[2][WR_WORDS];		// [0] armours (sinDA1), [1] robes (sinDA2)
static int WardrobeLoaded = FALSE;			// the save was read (no message for what is worn at login)

#define WR_MSG_OFF		"> Guarda-roupa: visual normal."
#define WR_MSG_NEW		"> Guarda-roupa: novo visual liberado."
#define WR_MSG_HELP		"> /visual off  (o visual normal)  |  no site: bot\xE3o Guarda-roupa"

static void Say( const char *szMsg )
{
	char szBuff[256];
	lstrcpyn( szBuff, szMsg, sizeof(szBuff) );
	AddChatBuff( szBuff, 0 );
}

// 0 armour, 1 robe, -1 neither
static int Kind( DWORD dwCode )
{
	DWORD dwFam = dwCode & sinITEM_MASK2;
	if ( dwFam==sinDA1 ) return 0;
	if ( dwFam==sinDA2 ) return 1;
	return -1;
}

// An armour or a robe the item table knows: its entry, else NULL.
static sITEM *ArmorEntry( DWORD dwCode )
{
	if ( Kind( dwCode )<0 ) return NULL;
	for ( int cnt=0; cnt<MAX_ITEM; cnt++ )
		if ( sItem[cnt].CODE==dwCode ) return &sItem[cnt];
	return NULL;
}

// Looks of the Passe do Viajante (VIP): the server sends the codes while the Passe is active (Vip.cpp, through the
// page: PtWeb_PasseLook). They are usable while listed, whether or not the character ever wore them; when the
// Passe ends the page clears the list and the body goes back to the armour worn. Nothing is saved: the server
// decides each login, so a costume of the Passe is never kept for good.
#define WR_PASSE_MAX	24
static DWORD PasseLooks[WR_PASSE_MAX];
static int PasseCount = 0;

static int IsPasseLook( DWORD dwCode )
{
	for ( int i=0; i<PasseCount; i++ ) if ( PasseLooks[i]==dwCode ) return TRUE;
	return FALSE;
}

static int IsUnlocked( DWORD dwCode )
{
	if ( IsPasseLook( dwCode ) ) return TRUE;
	int k = Kind( dwCode );
	int n = (dwCode>>8)&0xFF;
	if ( k<0 || n>=WR_MAXNUM ) return FALSE;
	return ( WardrobeBits[k][n>>5]>>(n&31) )&1;
}

// TRUE when it was new
static int Unlock( DWORD dwCode )
{
	int k = Kind( dwCode );
	int n = (dwCode>>8)&0xFF;
	if ( k<0 || n>=WR_MAXNUM || !ArmorEntry( dwCode ) ) return FALSE;
	if ( IsUnlocked( dwCode ) ) return FALSE;
	WardrobeBits[k][n>>5] |= 1u<<(n&31);
	return TRUE;
}

DWORD Wardrobe_Show( DWORD dwArmor )
{
	if ( !WardrobeLook || !dwArmor ) return dwArmor;
	if ( Kind( WardrobeLook )!=Kind( dwArmor ) ) return dwArmor;		// robe over armour: no
	if ( !IsUnlocked( WardrobeLook ) || !ArmorEntry( WardrobeLook ) ) return dwArmor;
	return WardrobeLook;
}

#ifdef PT_WEB
// The page gets the character, the armour worn, the look shown, the looks unlocked (codes) and
// the one just unlocked; names come from PtWeb_WardrobeName. helmet: 1 shown, 0 hidden (PtWeb_HideHelmet).
EM_JS( void, WardrobeTell, ( const char *name, unsigned armor, unsigned look, const unsigned *codes, int count, unsigned unlocked, int helmet ), {
	var nameOf = function ( c ) { var p = Module['_PtWeb_WardrobeName']( c ); return p ? UTF8ToString( p ) : ''; };
	var looks = [];
	for ( var i = 0; i < count; i++ ) {
		var c = HEAPU32[ ( codes >> 2 ) + i ];
		looks.push( { code: c, name: nameOf( c ) } );
	}
	var s = { name: UTF8ToString( name ), armor: armor >>> 0, armorName: armor ? nameOf( armor ) : '',
			  look: look >>> 0, looks: looks, unlocked: unlocked >>> 0, helmet: helmet };
	Module['ptWardrobe'] = s;
	if ( Module['ptWardrobeChanged'] ) Module['ptWardrobeChanged']( s );
} );

extern "C" EMSCRIPTEN_KEEPALIVE const char *PtWeb_WardrobeName( unsigned code )
{
	sITEM *lpItem = ArmorEntry( code );
	return lpItem ? lpItem->ItemNameIndex : "";
}
#endif

static void Notify( DWORD dwUnlocked )
{
#ifdef PT_WEB
	if ( !lpCurPlayer ) return;
	static unsigned Codes[2*WR_MAXNUM];
	int count = 0;
	for ( int k=0; k<2; k++ )
		for ( int n=0; n<WR_MAXNUM; n++ )
			if ( ( WardrobeBits[k][n>>5]>>(n&31) )&1 ) Codes[count++] = ( k ? sinDA2 : sinDA1 ) | (n<<8);
	for ( int i=0; i<PasseCount && count<2*WR_MAXNUM; i++ ) {
		int k = Kind( PasseLooks[i] ), num = ( PasseLooks[i]>>8 )&0xFF, dup = 0;
		if ( k>=0 && num<WR_MAXNUM && ( ( WardrobeBits[k][num>>5]>>(num&31) )&1 ) ) dup = 1;		// already listed above
		if ( !dup ) Codes[count++] = PasseLooks[i];
	}
	WardrobeTell( lpCurPlayer->smCharInfo.szName, sinWornArmorCode, WardrobeLook, Codes, count, dwUnlocked,
		PtLook_Of( &lpCurPlayer->smCharInfo )&PTLOOK_NOHELMET ? 0 : 1 );
#endif
}

void Wardrobe_ArmorWorn( DWORD dwCode )
{
	int isNew = dwCode && Unlock( dwCode );
	if ( isNew && WardrobeLoaded ) Say( WR_MSG_NEW );
	Notify( isNew ? dwCode : 0 );
}

static void SetLook( DWORD dwCode )
{
	if ( dwCode && ( !ArmorEntry( dwCode ) || !IsUnlocked( dwCode ) ) ) dwCode = 0;
	WardrobeLook = dwCode;
	if ( lpCurPlayer && lpCurPlayer->MotionInfo ) sinRefreshBodyLook();
	Notify( 0 );
}

void Wardrobe_Record( sGAME_SAVE_INFO *lpSave )
{
	lpSave->dwWardrobe_Look = WardrobeLook;
	memcpy( lpSave->dwWardrobe_Armor, WardrobeBits[0], sizeof(lpSave->dwWardrobe_Armor) );
	memcpy( lpSave->dwWardrobe_Robe, WardrobeBits[1], sizeof(lpSave->dwWardrobe_Robe) );
}

void Wardrobe_Restore( sGAME_SAVE_INFO *lpSave )
{
	memcpy( WardrobeBits[0], lpSave->dwWardrobe_Armor, sizeof(WardrobeBits[0]) );
	memcpy( WardrobeBits[1], lpSave->dwWardrobe_Robe, sizeof(WardrobeBits[1]) );
	if ( sinWornArmorCode ) Unlock( sinWornArmorCode );		// worn before the save was read
	WardrobeLook = 0;
	WardrobeLoaded = TRUE;
	SetLook( lpSave->dwWardrobe_Look );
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

// What the page asked for, done here in the game loop: another look may load a model, and opening a file (it may wait
// for a download) inside a call from the page kills the game (Mount.cpp does the same).
static int LookAsked = FALSE;			// PtWeb_Wardrobe: change to LookRequest
static DWORD LookRequest = 0;
static int BodyAsked = FALSE;			// PtWeb_PasseLook: the list changed, dress the body again

static int HelmetAsked = -1;			// PtWeb_HideHelmet: 1 hide, 0 show

// Helmets and crowns are not items: they are part of the head each rank gets (playmodel.h). Hidden, the class's
// plain head with the same hair is loaded in its place (PtLook_ShownHead); the choice goes with the rest of his
// look, so it is saved and the others see it. The rank, the head he owns and what he wears stay as they are.
static void SetHelmet( int Hide )
{
	smCHAR_INFO *lpInfo = &lpCurPlayer->smCharInfo;
	DWORD dwLook = PtLook_Of( lpInfo );
	if ( !!( dwLook&PTLOOK_NOHELMET )!=Hide ) {
		dwLook = ( dwLook&~( PTLOOK_NOHELMET|PTLOOK_SIGN_MASK ) )|( Hide ? PTLOOK_NOHELMET : 0 );
		PtLook_Put( lpInfo, dwLook ? dwLook|PTLOOK_SIGN : 0 );
		if ( lpInfo->szModelName2[0] ) {		// a costume with a head of its own has none here
			lpCurPlayer->PatLoading = TRUE;
			AddLoaderPattern( lpCurPlayer, lpInfo->szModelName, lpInfo->szModelName2 );
		}
		lpInfo->bUpdateInfo[0]++;				// the others ask for him again
		ReformCharForm();
		SendSetObjectSerial( lpCurPlayer->dwObjectSerial );
		SaveGameData();
	}
	Notify( 0 );
}

void Wardrobe_Frame()
{
	if ( !lpCurPlayer || !lpCurPlayer->MotionInfo ) return;
	if ( HelmetAsked>=0 && !lpCurPlayer->PatLoading ) {
		int Hide = HelmetAsked;
		HelmetAsked = -1;
		SetHelmet( Hide );
	}
	if ( !LookAsked && !BodyAsked ) return;
	int look = LookAsked;
	LookAsked = BodyAsked = FALSE;
	if ( look ) SetLook( LookRequest );
	else { sinRefreshBodyLook(); Notify( 0 ); }
}

#ifdef PT_WEB
// The page: show this look (an unlocked armour or robe code), 0 for the armour worn; -1 only reports.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Wardrobe( int code )
{
	if ( code==-1 ) Notify( 0 );
	else { LookRequest = (DWORD)code; LookAsked = TRUE; }
}

// The page: 1 hides the helmet or crown of his rank, 0 shows it
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_HideHelmet( int on ) { HelmetAsked = on ? 1 : 0; }
#endif

#ifdef PT_WEB
// The page (from the server's #PTDAILY|V|T| line): code 0 clears the Passe looks, any other code adds one
// (an armour or robe the item table knows). Only the server's list is trusted by the page; looks are cosmetic.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_PasseLook( int code )
{
	if ( code==0 ) PasseCount = 0;
	else if ( ArmorEntry( (DWORD)code ) && !IsPasseLook( (DWORD)code ) && PasseCount<WR_PASSE_MAX ) PasseLooks[PasseCount++] = (DWORD)code;
	BodyAsked = TRUE;
}
#endif
