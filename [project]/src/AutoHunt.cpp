// AutoHunt.cpp - "auto caca" (auto up): see AutoHunt.h.
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "netplay.h"
#include "sinbaram\\sinlinkheader.h"
#include "field.h"
#include "playsub.h"
#include "AutoHunt.h"

#ifdef PT_WEB
#include <emscripten.h>
#endif

extern int	AttFlag;					// playmain.cpp: attack button held
extern int	AutoCameraFlag;				// Winmain.cpp: the camera follows the walk
extern int	rsCompString( char *src1 , char *src2 );
extern char *rsGetWord( char *q , char *p );

sAUTOHUNT AutoHunt = { FALSE, 640, 50, 30, TRUE };

static DWORD dwNextPotionTime = 0;

// Messages: Windows-1252, as the chat font draws them.
#define AH_MSG_ON		"> Auto ca\xE7" "a ligada. /auto para desligar."
#define AH_MSG_OFF		"> Auto ca\xE7" "a desligada."
#define AH_MSG_DEAD		"> Auto ca\xE7" "a desligada: o personagem morreu."
#define AH_MSG_HELP		"> /auto  |  /auto vida 50  |  /auto mana 30  |  /auto raio 640  |  /auto skill on/off"

// The chat box takes a writable string.
static void Say( const char *szMsg )
{
	char szBuff[256];
	lstrcpyn( szBuff, szMsg, sizeof(szBuff) );
	AddChatBuff( szBuff, 0 );
}

static void SayState()
{
#ifdef PT_WEB
	int on = AutoHunt.On;
	EM_ASM( { Module['ptAutoHunt'] = !!$0; if ( Module['ptAutoHuntChanged'] ) Module['ptAutoHuntChanged']( !!$0 ); }, on );
#endif
}

void AutoHunt_Set( int on )
{
	on = on ? TRUE : FALSE;
	if ( on==AutoHunt.On ) return;
	AutoHunt.On = on;
	if ( !on && lpCharMsTrace ) {
		AttAutoCont = FALSE;
		CancelAttack();
	}
	Say( on ? AH_MSG_ON : AH_MSG_OFF );
	SayState();
}

// A potion of this kind (sinPL1 life / sinPM1 mana) from the belt, if there is one and the
// character can drink now.
static int DrinkPotion( DWORD dwKind )
{
	for ( int i=0; i<3; i++ ) {
		int idx = sInven[i+10].ItemIndex;
		if ( !idx ) continue;
		sITEM *lpItem = &cInvenTory.InvenItem[idx-1];
		if ( !lpItem->Flag || lpItem->sItemInfo.PotionCount<=0 ) continue;
		if ( ( lpItem->CODE & sinITEM_MASK2 )!=dwKind ) continue;
		if ( cWareHouse.OpenFlag || cTrade.OpenFlag || cCraftItem.OpenFlag ) return FALSE;
		if ( sinActionPotion() ) {
			pUsePotion = lpItem;
			return TRUE;
		}
		return FALSE;
	}
	return FALSE;
}

static int IsTarget( smCHAR *lpChar )
{
	if ( !lpChar->Flag || !lpChar->dwObjectSerial || !lpChar->MotionInfo ) return FALSE;
	if ( lpChar->smCharInfo.State!=smCHAR_STATE_ENEMY ) return FALSE;
	if ( lpChar->smCharInfo.Brood==smCHAR_MONSTER_USER ) return FALSE;		// summoned by a player
	if ( lpChar->smCharInfo.Life[0]<=0 ) return FALSE;
	if ( lpChar->MotionInfo->State==CHRMOTION_STATE_DEAD ) return FALSE;
	if ( (lpChar->dwLastTransTime+DISPLAY_TRANS_TIME_OVER)<dwPlayTime ) return FALSE;
	return TRUE;
}

static smCHAR *NearestMonster()
{
	smCHAR *lpBest = 0;
	int bestDist = 0;
	int range = AutoHunt.Range;
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		smCHAR *lpChar = &chrOtherPlayer[cnt];
		if ( !IsTarget( lpChar ) ) continue;
		int dx = ( lpChar->pX - lpCurPlayer->pX )>>FLOATNS;
		int dz = ( lpChar->pZ - lpCurPlayer->pZ )>>FLOATNS;
		if ( abs(dx)>range || abs(dz)>range ) continue;
		int dist = dx*dx + dz*dz;
		if ( dist>range*range ) continue;
		if ( !lpBest || dist<bestDist ) {
			lpBest = lpChar;
			bestDist = dist;
		}
	}
	return lpBest;
}

void AutoHunt_Frame()
{
	if ( !AutoHunt.On || !lpCurPlayer || !lpCurPlayer->MotionInfo ) return;

	int state = lpCurPlayer->MotionInfo->State;
	if ( state==CHRMOTION_STATE_DEAD || sinGetLife()<=0 ) {
		AutoHunt.On = FALSE;
		AttAutoCont = FALSE;
		CancelAttack();
		Say( AH_MSG_DEAD );
		SayState();
		return;
	}

	// potions first: a life potion when low, then mana
	if ( dwNextPotionTime<dwPlayTime && state!=CHRMOTION_STATE_EAT ) {
		int life = sinGetLife(), lifeMax = sinChar->Life[1];
		int mana = sinGetMana(), manaMax = sinChar->Mana[1];
		int drank = FALSE;
		if ( AutoHunt.LifePct && lifeMax>0 && life*100<lifeMax*AutoHunt.LifePct ) drank = DrinkPotion( sinPL1 );
		if ( !drank && AutoHunt.ManaPct && manaMax>0 && mana*100<manaMax*AutoHunt.ManaPct ) drank = DrinkPotion( sinPM1 );
		if ( drank ) dwNextPotionTime = dwPlayTime + 1500;
	}

	// never in town; never while the player is trading, eating or already on a target
	if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_VILLAGE ) return;
	if ( cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag ) return;
	if ( lpCurPlayer->PlayStunCount ) return;
	if ( state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_EAT ) return;
	if ( MsTraceMode && ( lpCharMsTrace || lpMsTraceItem ) ) return;

	smCHAR *lpTarget = NearestMonster();
	if ( !lpTarget ) return;

	// as if the player had clicked the monster (TraceAttackPlay) and held Shift (keep attacking)
	// the right-button skill while there is mana for it; the normal attack otherwise
	int manaMax = sinChar->Mana[1];
	int skillOk = AutoHunt.UseSkill && sinSkill.pRightSkill && ( manaMax<=0 || sinGetMana()*10>=manaMax );
	SelMouseButton = skillOk ? 2 : 1;
	MsTraceMode = TRUE;
	lpCharMsTrace = lpTarget;
	AttFlag = TRUE;
	AttAutoCont = TRUE;
	AutoCameraFlag = FALSE;
}

static int ReadOnOff( char *szWord, int *lpValue )
{
	if ( !lstrcmpi( szWord, "on" ) || !lstrcmpi( szWord, "sim" ) || !lstrcmp( szWord, "1" ) ) { *lpValue = TRUE; return TRUE; }
	if ( !lstrcmpi( szWord, "off" ) || !lstrcmpi( szWord, "nao" ) || !lstrcmp( szWord, "0" ) ) { *lpValue = FALSE; return TRUE; }
	return FALSE;
}

int AutoHunt_ChatCommand( char *szMessage )
{
	int len = rsCompString( "/auto", szMessage );
	if ( !len ) len = rsCompString( "/AUTO", szMessage );
	if ( !len ) return FALSE;
	char c = szMessage[len];
	if ( c && c!=' ' && c!='\t' ) return FALSE;		// another command that starts with /auto

	char szWord[64], szValue[64], szMsg[128];
	char *lpBuff = rsGetWord( szWord, szMessage+len );
	rsGetWord( szValue, lpBuff );
	int value = atoi( szValue );
	int onOff;

	if ( !szWord[0] ) AutoHunt_Set( !AutoHunt.On );
	else if ( ReadOnOff( szWord, &onOff ) ) AutoHunt_Set( onOff );
	else if ( !lstrcmpi( szWord, "vida" ) && szValue[0] ) {
		AutoHunt.LifePct = value<0 ? 0 : value>95 ? 95 : value;
		wsprintf( szMsg, "> Auto ca\xE7" "a: po\xE7\xE3o de vida abaixo de %d%%", AutoHunt.LifePct );
		AddChatBuff( szMsg, 0 );
	}
	else if ( !lstrcmpi( szWord, "mana" ) && szValue[0] ) {
		AutoHunt.ManaPct = value<0 ? 0 : value>95 ? 95 : value;
		wsprintf( szMsg, "> Auto ca\xE7" "a: po\xE7\xE3o de mana abaixo de %d%%", AutoHunt.ManaPct );
		AddChatBuff( szMsg, 0 );
	}
	else if ( !lstrcmpi( szWord, "raio" ) && szValue[0] ) {
		AutoHunt.Range = value<128 ? 128 : value>2048 ? 2048 : value;
		wsprintf( szMsg, "> Auto ca\xE7" "a: procura monstros at\xE9 %d de dist\xE2ncia", AutoHunt.Range );
		AddChatBuff( szMsg, 0 );
	}
	else if ( !lstrcmpi( szWord, "skill" ) && ReadOnOff( szValue, &onOff ) ) {
		AutoHunt.UseSkill = onOff;
		Say( onOff ? "> Auto ca\xE7" "a: usa a skill do bot\xE3o direito" : "> Auto ca\xE7" "a: s\xF3 ataque normal" );
	}
	else Say( AH_MSG_HELP );
	return TRUE;
}

#ifdef PT_WEB
// The page's buttons: 1 on, 0 off, -1 toggle.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AutoHunt( int on )
{
	AutoHunt_Set( on<0 ? !AutoHunt.On : on );
}
#endif
