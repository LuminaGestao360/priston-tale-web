// Wings.cpp - asas: see Wings.h.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "sinbaram\\sinlinkheader.h"
#include "HoBaram\\NewEffect\\HoEffect\\HoEffectMain.h"
#include "HoBaram\\NewEffect\\HoEffect\\HoEffectController.h"
#include "Wings.h"

#include "playsub.h"

// The wing items: three costume codes of the 3215 table (CA166, CA185, CA189), given over to the
// wings (their names are in sinItem_Costume.h, their server side in GameServer\OpenItem).
static const DWORD WingCodes[3] = { sinCA1|0x5200, sinCA1|0x6500, sinCA1|0x6900 };
static const char *WingScripts[3] = {
	"Effect\\NewEffect\\CostumeWingEffect.lua",
	"Effect\\NewEffect\\CostumeWingRedEffect.lua",
	"Effect\\NewEffect\\CostumeWingBlueEffect.lua",
};

// Where the wings sit: on this bone (the upper back), this far behind it and up from it (in game
// units, before the character's turn), turned this much (ANGLE units, 4096 a full turn).
#define WING_BONE		"Bip01 Spine2"
static int WingBack = -4, WingUp = 0, WingTurn = 0;

int Wings_TypeOfCode( DWORD dwCode )
{
	for ( int k=0; k<3; k++ )
		if ( dwCode && dwCode==WingCodes[k] ) return WING_WHITE+k;
	return WING_NONE;
}

void Wings_SetMine( int type )
{
	if ( !lpCurPlayer || (int)( lpCurPlayer->smCharInfo.dwCostumeWing&0xFF )==type ) return;
	lpCurPlayer->smCharInfo.dwCostumeWing = type;
	lpCurPlayer->smCharInfo.bUpdateInfo[0]++;		// the others ask for the new character info
	ReformCharForm();
	SendSetObjectSerial( lpCurPlayer->dwObjectSerial );
}

// one flapping effect per character that shows wings
struct WingFx { smCHAR *lpChar; DWORD dwSerial; int type; HoEffectGroup *lpGroup; DWORD dwLastDraw; DWORD dwLastMain; };
#define MAX_WINGFX	128
static WingFx Fx[MAX_WINGFX];

static void FreeFx( WingFx &f )
{
	if ( f.lpGroup ) delete f.lpGroup;
	memset( &f, 0, sizeof(f) );
}

static WingFx *GetFx( smCHAR *lpChar, int type, DWORD dwNow )
{
	WingFx *lpFree = 0;
	for ( int i=0; i<MAX_WINGFX; i++ ) {
		WingFx &f = Fx[i];
		if ( f.lpChar==lpChar && f.dwSerial==lpChar->dwObjectSerial ) {
			if ( f.type!=type || !f.lpGroup || !f.lpGroup->IsLive() ) { FreeFx( f ); lpFree = &f; break; }
			return &f;
		}
		if ( f.lpChar && dwNow-f.dwLastDraw>3000 ) FreeFx( f );		// not drawn for a while: gone
		if ( !f.lpChar && !lpFree ) lpFree = &f;
	}
	if ( !lpFree ) return 0;
	lpFree->lpGroup = MainWindow.LoadScript( (char *)WingScripts[type-1] );
	if ( !lpFree->lpGroup ) return 0;
	lpFree->lpChar = lpChar;
	lpFree->dwSerial = lpChar->dwObjectSerial;
	lpFree->type = type;
	lpFree->dwLastMain = dwNow;
	return lpFree;
}

void Wings_Draw( smCHAR *lpChar, smPAT3D *lpAnim, POINT3D *lpPosi, POINT3D *lpAngle, POINT3D *lpCamPosi, POINT3D *lpCamAngle )
{
	if ( !lpChar || !lpAnim ) return;
	int type = lpChar->smCharInfo.dwCostumeWing&0xFF;
	if ( type<WING_WHITE || type>WING_BLUE ) return;
	smOBJ3D *bip = lpAnim->GetObjectFromName( (char *)WING_BONE );
	if ( !bip ) return;

	DWORD dwNow = GetCurrentTime();
	WingFx *f = GetFx( lpChar, type, dwNow );
	if ( !f ) return;
	f->dwLastDraw = dwNow;

	// the bone's place this frame (relative to the character, turned with it), then back and up
	int ay = lpAngle->y & ANGCLIP;
	point3 pos, ang;
	pos.x = (float)( lpPosi->x + bip->mWorld._41 )/256.f;
	pos.y = (float)( lpPosi->y + bip->mWorld._42 )/256.f + WingUp;
	pos.z = (float)( lpPosi->z + bip->mWorld._43 )/256.f;
	pos.x += WingBack*(float)GetSin[ay]/65536.f;
	pos.z += WingBack*(float)GetCos[ay]/65536.f;
	ang.x = 0;
	ang.y = (float)( ( ay + WingTurn )&ANGCLIP );
	ang.z = 0;
	f->lpGroup->SetCalcTranslate( &pos, &ang );

	DWORD dt = dwNow - f->dwLastMain;
	if ( dt>200 ) dt = 200;
	if ( dt ) { f->lpGroup->Main( dt/1000.f ); f->dwLastMain = dwNow; }
	f->lpGroup->UpdateView( lpCamPosi->x, lpCamPosi->y, lpCamPosi->z, lpCamAngle->x, lpCamAngle->y, lpCamAngle->z );
}

static void Say( const char *szMsg )
{
	char szBuff[256];
	lstrcpyn( szBuff, szMsg, sizeof(szBuff) );
	AddChatBuff( szBuff, 0 );
}

// /asa: shows how the wings sit now; "/asa <back> <up> <turn>" moves them (for fitting them).
int Wings_ChatCommand( char *szMessage )
{
	if ( szMessage[0]!='/' ) return FALSE;
	if ( _strnicmp( szMessage+1, "asa", 3 )!=0 || ( szMessage[4] && szMessage[4]!=' ' ) ) return FALSE;
	char *p = szMessage+4;
	int v[3], n = 0;
	while ( n<3 ) {
		while ( *p==' ' ) p++;
		if ( !*p ) break;
		v[n++] = atoi( p );
		while ( *p && *p!=' ' ) p++;
	}
	if ( n==3 ) { WingBack = v[0]; WingUp = v[1]; WingTurn = v[2]; }
	char szBuff[128];
	wsprintf( szBuff, "> Asas: tras %d, cima %d, giro %d", WingBack, WingUp, WingTurn );
	Say( szBuff );
	return TRUE;
}
