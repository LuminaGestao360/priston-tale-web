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
#include "Wardrobe.h"

#include "Pet.h"
#include "sinbaram\\sinPetBonus.h"
#ifdef PT_WEB
int PtWeb_BagRoom( DWORD dwCode );
#endif
#ifdef PT_WEB
#include <emscripten.h>
#include <string>
#endif

extern int	AttFlag;					// playmain.cpp: attack button held
extern int	AutoCameraFlag;				// Winmain.cpp: the camera follows the walk
extern int	rsCompString( char *src1 , char *src2 );
extern char *rsGetWord( char *q , char *p );

sAUTOHUNT AutoHunt = { FALSE, 640, 50, 30, TRUE, 1500, 0, 10, 0, FALSE, TRUE, TRUE, 3, 60, FALSE, LOOT_GOLD, TRUE };

static DWORD dwNextPotionTime = 0;

// The player takes over: any click of theirs pauses the hunt (and drops its attack-hold), and it
// comes back by itself once they have stood still for AutoHunt.PauseMs without clicking.
extern int MouseButton[3];		// Winmain.cpp, set by the game's own mouse handling
static DWORD dwAhUserTime = 0;
static int AhPrevMouse = 0;
static int AhPaused = FALSE;
static int AhAnchorX = 0, AhAnchorZ = 0;	// where the hunt started (AutoHunt.Leash)

static void SetAnchor()
{
	if ( !lpCurPlayer ) return;
	AhAnchorX = lpCurPlayer->pX>>FLOATNS;
	AhAnchorZ = lpCurPlayer->pZ>>FLOATNS;
}

// Within the leash (AutoHunt.Leash) of where the hunt started: x, z in map units.
static int InLeash( int x, int z )
{
	if ( AutoHunt.Leash<=0 ) return TRUE;
	int dx = x-AhAnchorX, dz = z-AhAnchorZ;
	return dx*dx+dz*dz <= AutoHunt.Leash*AutoHunt.Leash;
}

// The walk of "Ir e cacar" (further down) also takes the hunt to its monsters: to the next ones when there is none in
// reach, and around a wall to the one it is going for.
#define SEEK_IDLE		1500		// ms without a target before looking further
#define SEEK_FAR		2048		// how far the game shows monsters
#define SEEK_ASK		8000		// ms between two questions to the server
#define SEEK_PATROL		12000		// ms without a target before going back to where monsters died
static int   GoTarget = -1;			// sField index to reach, -1 = not walking
static int   GoTouch = FALSE;		// this walk is of the phone's hand button (Touch_Frame): not told to the page
static int   GoSeek = FALSE;		// the walk of now is of the hunt itself: not told to the page
static int   GoSeekWall = FALSE;	// ...around a wall, to a monster in reach
static DWORD dwSeekIdle = 0;		// since when there is no target
static DWORD dwSeekAsk = 0;			// next question to the server
static void *lpSeekFor = 0;			// monster or item it walks to, skipped for a while if there is no way
static DWORD dwSeekSerial = 0;
static DWORD dwSeekTried = 0;		// the one already walked to around a wall: the second time it is skipped
static int   SeekIsLoot = FALSE;
#define SEEK_SPOTS		8
static struct { int field, x, z; DWORD seen; } SeekSpot[SEEK_SPOTS];		// where monsters of the hunt died
static void SeekStop();
static void GoStop( const char *szState );
static int  SeekWalk( int x, int z, int reach );
static int  CurFieldIdx();
static int  SeekWalled( int x, int z );
int SendChatMessageToServer( char *szChatMessage );		// netplay.cpp

static void SeekAddSpot( int x, int z )
{
	int field = CurFieldIdx(), best = 0;
	for ( int i=0; i<SEEK_SPOTS; i++ ) {
		if ( SeekSpot[i].seen && SeekSpot[i].field==field && abs( SeekSpot[i].x-x )<500 && abs( SeekSpot[i].z-z )<500 ) { best = i; break; }
		if ( SeekSpot[i].seen<SeekSpot[best].seen ) best = i;
	}
	SeekSpot[best].field = field; SeekSpot[best].x = x; SeekSpot[best].z = z; SeekSpot[best].seen = dwPlayTime|1;
}

// Stuck guard: a monster whose life does not drop, or an item that is never picked up, is
// skipped for a while (on a pillar, behind a wall, another player's, bag full...).
#define AH_IGNORE_MAX	16
struct sAH_IGNORE { void *lpObj; DWORD dwSerial; DWORD dwUntil; };
static sAH_IGNORE AhIgnore[AH_IGNORE_MAX];
static void *lpAhTrack = 0;			// what the hunt is going for now
static DWORD dwAhTrackSerial = 0;
static DWORD dwAhTrackStart = 0;
static int   AhTrackLife = 0;

static int IsIgnored( void *lpObj, DWORD dwSerial )
{
	for ( int i=0; i<AH_IGNORE_MAX; i++ )
		if ( AhIgnore[i].lpObj==lpObj && AhIgnore[i].dwSerial==dwSerial && AhIgnore[i].dwUntil>dwPlayTime ) return TRUE;
	return FALSE;
}

static void Ignore( void *lpObj, DWORD dwSerial, DWORD dwMs )
{
	int best = 0;
	for ( int i=0; i<AH_IGNORE_MAX; i++ ) {
		if ( AhIgnore[i].dwUntil<=dwPlayTime ) { best = i; break; }
		if ( AhIgnore[i].dwUntil<AhIgnore[best].dwUntil ) best = i;
	}
	AhIgnore[best].lpObj = lpObj;
	AhIgnore[best].dwSerial = dwSerial;
	AhIgnore[best].dwUntil = dwPlayTime + dwMs;
}

// Drops: the server puts a dead monster's items on the ground only when its death animation
// has run (about two seconds after the kill), so the hunt remembers where its monsters died,
// waits there a moment for the drop, and picks up items near those spots even past the range.
#define AH_KILL_MAX		8
#define AH_DROP_WAIT	2500		// ms to wait at a kill for its drop
#define AH_KILL_KEEP	30000		// ms an item near a kill spot is still worth going back for
#define AH_KILL_NEAR	128			// how near a kill spot an item counts as its drop
struct sAH_KILL { int x, z; DWORD dwWaitUntil; DWORD dwUntil; };
static sAH_KILL AhKill[AH_KILL_MAX];
static smCHAR *lpAhFight = 0;		// the monster the hunt is fighting, to see it die
static DWORD dwAhFightSerial = 0;
static int AhFightX = 0, AhFightZ = 0;

static void AddKill( int x, int z )
{
	int best = 0;
	for ( int i=0; i<AH_KILL_MAX; i++ ) {
		if ( AhKill[i].dwUntil<=dwPlayTime ) { best = i; break; }
		if ( AhKill[i].dwUntil<AhKill[best].dwUntil ) best = i;
	}
	AhKill[best].x = x;
	AhKill[best].z = z;
	AhKill[best].dwWaitUntil = dwPlayTime + AH_DROP_WAIT;
	AhKill[best].dwUntil = dwPlayTime + AH_KILL_KEEP;
}

// The kill spot an item lies on (its drop), or -1.
static int KillSpotOf( int x, int z )
{
	for ( int i=0; i<AH_KILL_MAX; i++ ) {
		if ( AhKill[i].dwUntil<=dwPlayTime ) continue;
		int dx = x-AhKill[i].x, dz = z-AhKill[i].z;
		if ( dx*dx+dz*dz <= AH_KILL_NEAR*AH_KILL_NEAR ) return i;
	}
	return -1;
}

static int WaitingForDrop()
{
	for ( int i=0; i<AH_KILL_MAX; i++ )
		if ( AhKill[i].dwWaitUntil>dwPlayTime ) return TRUE;
	return FALSE;
}

// Each frame: note where the monster being fought is, and when it dies, its spot.
static void WatchFight()
{
	smCHAR *lpChar = ( MsTraceMode && lpCharMsTrace ) ? lpCharMsTrace : 0;
	if ( lpAhFight && ( lpChar!=lpAhFight || lpAhFight->dwObjectSerial!=dwAhFightSerial ||
		 lpAhFight->smCharInfo.Life[0]<=0 ) ) {
		int dead = !lpAhFight->Flag || lpAhFight->dwObjectSerial!=dwAhFightSerial ||
			lpAhFight->smCharInfo.Life[0]<=0 ||
			( lpAhFight->MotionInfo && lpAhFight->MotionInfo->State==CHRMOTION_STATE_DEAD );
		if ( dead ) {
			AddKill( AhFightX, AhFightZ );
			SeekAddSpot( AhFightX, AhFightZ );
			if ( !MsTraceMode ) lpCurPlayer->MoveFlag = FALSE;	// stand there, not walk on toward the mouse
		}
		lpAhFight = 0;
	}
	if ( lpChar && lpChar->smCharInfo.State==smCHAR_STATE_ENEMY && lpChar->smCharInfo.Life[0]>0 ) {
		lpAhFight = lpChar;
		dwAhFightSerial = lpChar->dwObjectSerial;
		AhFightX = lpChar->pX>>FLOATNS;
		AhFightZ = lpChar->pZ>>FLOATNS;
	}
}

// Called while the hunt is going for lpObj: TRUE when it has been stuck on it too long.
static int Stuck( void *lpObj, DWORD dwSerial, int life, DWORD dwMaxMs )
{
	if ( lpObj!=lpAhTrack || dwSerial!=dwAhTrackSerial || life!=AhTrackLife ) {
		lpAhTrack = lpObj;
		dwAhTrackSerial = dwSerial;
		AhTrackLife = life;
		dwAhTrackStart = dwPlayTime;
		return FALSE;
	}
	return ( dwPlayTime-dwAhTrackStart )>dwMaxMs;
}

// Messages: Windows-1252, as the chat font draws them.
#define AH_MSG_ON		"> Auto ca\xE7" "a ligada."
#define AH_MSG_OFF		"> Auto ca\xE7" "a desligada."
#define AH_MSG_DEAD		"> Auto ca\xE7" "a desligada: o personagem morreu."
#define AH_MSG_NOPOT	"> Auto ca\xE7" "a desligada: acabaram as po\xE7\xF5" "es de vida do cinto."
#define AH_MSG_HELP		"> /auto  |  vida 50  |  mana 30  |  raio 640  |  skill on/off  |  coleta ouro/tudo/off"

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
	int paused = AutoHunt.On && AhPaused;
	EM_ASM( { Module['ptAutoHunt'] = !!$0; Module['ptAutoHuntPaused'] = !!$1; if ( Module['ptAutoHuntChanged'] ) Module['ptAutoHuntChanged']( !!$0, !!$1 ); }, on, paused );
#endif
}

void AutoHunt_Set( int on )
{
	on = on ? TRUE : FALSE;
	if ( on==AutoHunt.On ) return;
	AutoHunt.On = on;
	lpAhFight = 0;
	memset( AhKill, 0, sizeof(AhKill) );
	AhPaused = FALSE;
	SetAnchor();
	SeekStop();
	if ( on && GoTarget>=0 ) GoStop( "stopped" );		// turned on by hand on the way: it hunts here
	dwSeekIdle = dwSeekAsk = 0;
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

// Alive, here and an enemy: a monster, or a player the PVP rules let us strike now.
static int IsFoe( smCHAR *lpChar )
{
	if ( !lpChar->Flag || !lpChar->dwObjectSerial || !lpChar->MotionInfo ) return FALSE;
	if ( lpChar->smCharInfo.State!=smCHAR_STATE_ENEMY ) return FALSE;
	if ( lpChar->smCharInfo.Brood==smCHAR_MONSTER_USER ) return FALSE;		// summoned by a player
	if ( lpChar->smCharInfo.Life[0]<=0 ) return FALSE;
	if ( lpChar->MotionInfo->State==CHRMOTION_STATE_DEAD ) return FALSE;
	return (lpChar->dwLastTransTime+DISPLAY_TRANS_TIME_OVER)>=dwPlayTime;
}

static int IsTarget( smCHAR *lpChar )
{
	if ( !IsFoe( lpChar ) ) return FALSE;
	if ( lpChar->PkMode_CharState ) return FALSE;							// a player: the hunt never fights one
	return !IsIgnored( lpChar, lpChar->dwObjectSerial );
}

// A monster next to the character that is swinging: most likely hitting us, so it goes first.
// A monster is seen swinging only for a moment between long pauses, so one seen swinging next to
// the character is remembered as hitting it for a few seconds.
#define AH_THREAT_MAX	16
#define AH_THREAT_NEAR	160
#define AH_THREAT_KEEP	4000
struct sAH_THREAT { smCHAR *lpChar; DWORD dwSerial; DWORD dwUntil; };
static sAH_THREAT AhThreat[AH_THREAT_MAX];

static int IsNearMe( smCHAR *lpChar )
{
	int dx = ( lpChar->pX - lpCurPlayer->pX )>>FLOATNS;
	int dz = ( lpChar->pZ - lpCurPlayer->pZ )>>FLOATNS;
	return dx*dx+dz*dz <= AH_THREAT_NEAR*AH_THREAT_NEAR;
}

static int IsSwinging( smCHAR *lpChar )
{
	int st = lpChar->MotionInfo->State;
	return st==CHRMOTION_STATE_ATTACK || st==CHRMOTION_STATE_SKILL;
}

static int IsHittingMe( smCHAR *lpChar )
{
	if ( !IsNearMe( lpChar ) ) return FALSE;
	if ( IsSwinging( lpChar ) ) return TRUE;
	for ( int i=0; i<AH_THREAT_MAX; i++ )
		if ( AhThreat[i].lpChar==lpChar && AhThreat[i].dwSerial==lpChar->dwObjectSerial && AhThreat[i].dwUntil>dwPlayTime ) return TRUE;
	return FALSE;
}

// Each frame: remember the monsters swinging next to the character.
static void WatchThreats()
{
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		smCHAR *lpChar = &chrOtherPlayer[cnt];
		if ( !lpChar->Flag || !lpChar->MotionInfo || lpChar->smCharInfo.State!=smCHAR_STATE_ENEMY ) continue;
		if ( lpChar->smCharInfo.Life[0]<=0 || !IsSwinging( lpChar ) || !IsNearMe( lpChar ) ) continue;
		int slot = -1, old = 0;
		for ( int i=0; i<AH_THREAT_MAX; i++ ) {
			if ( AhThreat[i].lpChar==lpChar && AhThreat[i].dwSerial==lpChar->dwObjectSerial ) { slot = i; break; }
			if ( AhThreat[i].dwUntil<AhThreat[old].dwUntil ) old = i;
		}
		if ( slot<0 ) slot = old;
		AhThreat[slot].lpChar = lpChar;
		AhThreat[slot].dwSerial = lpChar->dwObjectSerial;
		AhThreat[slot].dwUntil = dwPlayTime + AH_THREAT_KEEP;
	}
}

// The nearest item worth picking up (gold, or anything with AH_LOOT_ALL): within reach, or the
// drop of one of the hunt's kills (up to twice the reach). Its kill stops waiting for a drop.
static scITEM *NearestLoot()
{
	if ( !AutoHunt.LootMask ) return 0;
	scITEM *lpBest = 0;
	int bestDist = 0;
	int range = AutoHunt.Range;
	int farReach = range*2>2048 ? 2048 : range*2;
	for ( int cnt=0; cnt<DISP_ITEM_MAX; cnt++ ) {
		scITEM *lpItem = &scItems[cnt];
		if ( !lpItem->Flag || !lpItem->ItemCode ) continue;
		if ( !PtLoot_Wants( lpItem->ItemCode, AutoHunt.LootMask ) || PtLoot_WasThrown( lpItem ) ) continue;
		if ( IsIgnored( lpItem, (DWORD)lpItem->ItemCode ) ) continue;
		int dx = ( lpItem->pX - lpCurPlayer->pX )>>FLOATNS;
		int dz = ( lpItem->pZ - lpCurPlayer->pZ )>>FLOATNS;
		if ( abs(dx)>farReach || abs(dz)>farReach ) continue;
		int dist = dx*dx + dz*dz;
		if ( dist>farReach*farReach ) continue;
		if ( !InLeash( lpItem->pX>>FLOATNS, lpItem->pZ>>FLOATNS ) ) continue;
		int spot = KillSpotOf( lpItem->pX>>FLOATNS, lpItem->pZ>>FLOATNS );
		if ( spot>=0 ) AhKill[spot].dwWaitUntil = 0;			// its drop has come
		else if ( dist>range*range ) continue;
		if ( PtPet_WillFetch( lpItem ) ) continue;				// his companion brings it: he goes on fighting (Pet.cpp)
		if ( !lpBest || dist<bestDist ) {
			lpBest = lpItem;
			bestDist = dist;
		}
	}
#ifdef PT_WEB
	if ( lpBest && ( (DWORD)lpBest->ItemCode & sinITEM_MASK2 )!=sinGG1 &&			// no room for it: it stays there, and he goes on
		( sinChar->Weight[0]>=sinChar->Weight[1] || PtWeb_BagRoom( (DWORD)lpBest->ItemCode )==-1 ) ) {
		Ignore( lpBest, (DWORD)lpBest->ItemCode, 15000 );
		return 0;
	}
#endif
	return lpBest;
}

// Another player stands next to this monster (most likely fighting it): leave it to them.
static int NearOtherPlayer( smCHAR *lpMon )
{
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		smCHAR *lpChar = &chrOtherPlayer[cnt];
		if ( !lpChar->Flag || lpChar==lpCurPlayer || lpChar->smCharInfo.State!=smCHAR_STATE_USER || lpChar->PartyFlag ) continue;	// party members share
		if ( lpChar->smCharInfo.Life[0]<=0 ) continue;
		int dx = ( lpChar->pX - lpMon->pX )>>FLOATNS;
		int dz = ( lpChar->pZ - lpMon->pZ )>>FLOATNS;
		if ( dx*dx+dz*dz <= 160*160 ) return TRUE;
	}
	return FALSE;
}

// Any life potion left in the belt (slots 1-3).
static int HasLifePotion()
{
	for ( int i=0; i<3; i++ ) {
		int idx = sInven[i+10].ItemIndex;
		if ( !idx ) continue;
		sITEM *lpItem = &cInvenTory.InvenItem[idx-1];
		if ( lpItem->Flag && lpItem->sItemInfo.PotionCount>0 && ( lpItem->CODE & sinITEM_MASK2 )==sinPL1 ) return TRUE;
	}
	return FALSE;
}

static smCHAR *NearestMonster( int onlyHittingMe )
{
	smCHAR *lpBest = 0;
	int bestDist = 0;
	int range = AutoHunt.Range;
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		smCHAR *lpChar = &chrOtherPlayer[cnt];
		if ( !IsTarget( lpChar ) ) continue;
		if ( onlyHittingMe && !IsHittingMe( lpChar ) ) continue;
		int dx = ( lpChar->pX - lpCurPlayer->pX )>>FLOATNS;
		int dz = ( lpChar->pZ - lpCurPlayer->pZ )>>FLOATNS;
		if ( abs(dx)>range || abs(dz)>range ) continue;
		int dist = dx*dx + dz*dz;
		if ( dist>range*range ) continue;
		if ( !onlyHittingMe ) {				// one hitting us is always fair game
			if ( !InLeash( lpChar->pX>>FLOATNS, lpChar->pZ>>FLOATNS ) ) continue;
			if ( AutoHunt.NoSteal && NearOtherPlayer( lpChar ) ) continue;
		}
		if ( !lpBest || dist<bestDist ) {
			lpBest = lpChar;
			bestDist = dist;
		}
	}
	return lpBest;
}

#ifdef PT_WEB
// The phone's attack buttons in PVP (PtWeb_Attack). PkMode_CharState is set only while the server lets us strike
// that player: the opponent of a duel or of the arena once the fight begins, everybody but party and clan in the
// War Zone (smCHAR::Main, character.cpp).
#define RIVAL_KEEP		5000		// ms the rival of the last blows stays the first choice
static smCHAR *lpRival = 0;
static DWORD dwRivalSerial = 0;
static DWORD dwRivalUntil = 0;

static int IsRival( smCHAR *lpChar )
{
	return lpChar->PkMode_CharState==smCHAR_STATE_USER && IsFoe( lpChar ) && lpChar->PlayVanish<=0;	// hidden by Vanish: not found for the player
}

// Swinging or shooting at us, from any distance
static int IsStrikingMe( smCHAR *lpChar )
{
	return lpChar->chrAttackTarget==lpCurPlayer && IsSwinging( lpChar );
}

static void SetRival( smCHAR *lpChar )
{
	lpRival = lpChar;
	dwRivalSerial = lpChar->dwObjectSerial;
	dwRivalUntil = dwPlayTime + RIVAL_KEEP;
}

static int DistTo( smCHAR *lpChar )		// squared, map units
{
	int dx = ( lpChar->pX - lpCurPlayer->pX )>>FLOATNS;
	int dz = ( lpChar->pZ - lpCurPlayer->pZ )>>FLOATNS;
	if ( abs(dx)>4096 || abs(dz)>4096 ) return 0x7FFFFFFF;
	return dx*dx+dz*dz;
}

// The rival of the last blows, theirs or ours, while within range; 0 when there is none
static smCHAR *LastRival( int range )
{
	if ( !lpRival || dwRivalUntil<=dwPlayTime || lpRival->dwObjectSerial!=dwRivalSerial ) return 0;
	return IsRival( lpRival ) && DistTo( lpRival )<=range*range ? lpRival : 0;
}

static smCHAR *NearestRival( int range )
{
	smCHAR *lpBest = 0;
	int bestDist = range*range;
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		smCHAR *lpChar = &chrOtherPlayer[cnt];
		if ( !IsRival( lpChar ) ) continue;
		int dist = DistTo( lpChar );
		if ( dist>bestDist ) continue;
		lpBest = lpChar;
		bestDist = dist;
	}
	return lpBest;
}

// Each frame: remember the rival of the last blows. The one we are fighting stays, whoever else strikes.
static void Rival_Frame()
{
	if ( !lpCurPlayer || GameMode!=2 ) { lpRival = 0; return; }
	if ( MsTraceMode && lpCharMsTrace && IsRival( lpCharMsTrace ) ) { SetRival( lpCharMsTrace ); return; }
	if ( LastRival( 2048 ) && !IsStrikingMe( lpRival ) ) return;
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ )
		if ( IsRival( &chrOtherPlayer[cnt] ) && IsStrikingMe( &chrOtherPlayer[cnt] ) ) { SetRival( &chrOtherPlayer[cnt] ); return; }
}
#endif

//////////////////////////////////////////////////////////////////////////////
// The skills the player chose (celular.md, autohunt.md)
//////////////////////////////////////////////////////////////////////////////
#include "SkillSub.h"
#ifndef SIN_SKILL_USE_NOT
#define SIN_SKILL_USE_NOT		0x04000000		// passive skill (sinbaram/sinSkill_Info.h)
#endif
int sinCheckSkillUseOk( sSKILL *lpSkill );		// sinbaram/SkillFunction/Morayion.cpp

struct sAH_SKILL {
	DWORD	CODE;
	DWORD	dwNext;			// not again before this
	int		Seen;			// it shows among the active skills while it lasts
};
static sAH_SKILL AhSkill[SIN_MAX_USE_SKILL];
static int AhSkillN = 0;

// Cast on the spot, hitting around the character (OpenPlaySkill, SkillSub.cpp)
static DWORD dwAhAreaSelf[] = { SKILL_PIKE_WIND, SKILL_GROUND_PIKE, SKILL_VENOM_SPEAR, SKILL_ROAR, SKILL_DIASTROPHISM,
	SKILL_EXTINCTION, SKILL_COMPULSION, SKILL_DISTORTION, SKILL_DIVINE_LIGHTNING, 0 };
// Cast on a monster, hitting others too (PlaySkillAttack, and the events of the motion in character.cpp)
static DWORD dwAhAreaTarget[] = { SKILL_GREAT_SMASH, SKILL_CYCLONE_STRIKE, SKILL_MECHANIC_BOMB, SKILL_SPARK, SKILL_EXPANSION, SKILL_TORNADO,
	SKILL_ELEMENTAL_SHOT, SKILL_BOMB_SHOT, SKILL_PERFORATION, SKILL_ARROW_OF_RAGE, SKILL_PHOENIX_SHOT, SKILL_SWORD_BLAST,
	SKILL_BRANDISH, SKILL_PIERCING, SKILL_SWORD_OF_JUSTICE, SKILL_SHIELD_STRIKE, SKILL_SOUL_SUCKER,
	SKILL_LIGHTNING_JAVELIN, SKILL_STORM_JAVELIN, SKILL_FIRE_BALL, SKILL_WATORNADO, SKILL_M_METEO, SKILL_FLAME_WAVE,
	SKILL_CHAIN_LIGHTNING, SKILL_GLACIAL_SPIKE, SKILL_RAGE_OF_ZECRAM, SKILL_X_RAGE, SKILL_IMPULSION, SKILL_LAND_MINING,
	SKILL_MORTAL_BLOW, SKILL_GALAXY_COUP, SKILL_CIRCLE_TRAP, SKILL_FINAL_SPEAR, SKILL_NATURE_SPLASH, 0 };
// On oneself
static DWORD dwAhBuff[] = { SKILL_EXTREME_SHIELD, SKILL_PHYSICAL_ABSORB, SKILL_SCOUT_HAWK, SKILL_MAXIMIZE, SKILL_AUTOMATION,
	SKILL_FALCON, SKILL_GOLDEN_FALCON, SKILL_CONCENTRATION, SKILL_SWIFT_AXE, SKILL_METAL_ARMOR, SKILL_SPARK_SHIELD,
	SKILL_HOLY_BODY, SKILL_HOLY_VALOR, SKILL_DRASTIC_SPIRIT, SKILL_DIVINE_INHALATION, SKILL_WINDY, SKILL_TRIUMPH_OF_VALHALLA,
	SKILL_HOLY_REFLECTION, SKILL_VIRTUAL_LIFE, SKILL_AGONY, SKILL_ZENITH, SKILL_ENCHANT_WEAPON, SKILL_ENERGY_SHIELD,
	SKILL_SPIRIT_ELEMENTAL, SKILL_DANCING_SWORD, SKILL_MAGNETIC_SPHERE, SKILL_METAL_GOLEM, SKILL_BERSERKER,
	SKILL_BLOODY_BERSERKER, SKILL_HYPER_SONIC, SKILL_POWER_ENHANCEMENT, SKILL_AMPLIFIED, SKILL_HOLY_BENEDIC, SKILL_TALARIA,
	SKILL_SUMMON_ARCUDA, SKILL_SUMMON_RAMIEL, SKILL_BLESSING_KRISHNA, SKILL_THIRD_ANIMA, SKILL_VAGUE,
	SKILL_RECALL_WOLVERIN, SKILL_FORCE_OF_NATURE, SKILL_GODLY_SHIELD, SKILL_GOD_BLESS, SKILL_HALL_OF_VALHALLA,
	SKILL_FROST_JAVELIN, SKILL_REGENERATION_FIELD, SKILL_SUMMON_MUSPELL, SKILL_FIRE_ELEMENTAL, 0 };

static int InCodes( DWORD *lpList, DWORD CODE )
{
	for ( ; *lpList; lpList++ ) if ( *lpList==CODE ) return TRUE;
	return FALSE;
}

// AH_SKILL_*, or 0: passive, not learned, or nothing to hunt with. *lpSelf: cast on the spot, without a target
static int SkillKind( sSKILL *lpSkill, int *lpSelf )
{
	*lpSelf = FALSE;
	if ( !lpSkill->Flag || lpSkill->Point<=0 || !lpSkill->CODE || lpSkill->CODE==SKILL_NORMAL_ATTACK ) return 0;
	sNCSKILL *nc = NC_FindCode( lpSkill->CODE );
	if ( nc ) {
		if ( !nc->Play ) return 0;
		switch ( nc->Kind ) {
		case NCK_BUFF: case NCK_SUMMON:	*lpSelf = TRUE; return AH_SKILL_BUFF;
		case NCK_DEBUFF_SELF: case NCK_POISON_SELF: case NCK_MAGIC_AREA_SELF: *lpSelf = TRUE; return AH_SKILL_AREA;
		case NCK_AREA_TGT: case NCK_AREA_SELF: case NCK_MAGIC_AREA: return AH_SKILL_AREA;
		case NCK_HIT: case NCK_MAGIC: case NCK_DEBUFF_TGT: return AH_SKILL_HIT;
		}
		return 0;
	}
	if ( ( lpSkill->Skill_Info.USECODE & SIN_SKILL_USE_NOT ) || lpSkill->CODE==SKILL_RESURRECTION || lpSkill->CODE==SKILL_VANISH ) return 0;
	if ( lpSkill->CODE==SKILL_HEALING || lpSkill->CODE==SKILL_GRAND_HEALING ) { *lpSelf = TRUE; return AH_SKILL_HEAL; }
	if ( InCodes( dwAhBuff, lpSkill->CODE ) ) { *lpSelf = TRUE; return AH_SKILL_BUFF; }
	if ( InCodes( dwAhAreaSelf, lpSkill->CODE ) ) { *lpSelf = TRUE; return AH_SKILL_AREA; }
	if ( InCodes( dwAhAreaTarget, lpSkill->CODE ) ) return AH_SKILL_AREA;
	return AH_SKILL_HIT;
}

static sSKILL *LearnedSkill( DWORD CODE )
{
	for ( int i=1; i<SIN_MAX_USE_SKILL; i++ )
		if ( sinSkill.UseSkill[i].Flag && sinSkill.UseSkill[i].CODE==CODE ) return &sinSkill.UseSkill[i];
	return 0;
}

// The game lets only one buff of each line of this table be active: casting one drops the other (SwitchSkill,
// Tempskron.cpp). The line, from 1, or 0.
extern DWORD sinSkillswitchCODE[10][10];
static int SwitchLine( DWORD CODE )
{
	for ( int i=0; i<10; i++ ) for ( int j=0; j<10; j++ )
		if ( sinSkillswitchCODE[i][j]==CODE ) return i+1;
	return 0;
}
static int SwitchedByAnother( DWORD CODE )
{
	int line = SwitchLine( CODE );
	if ( !line ) return FALSE;
	for ( int j=0; j<10; j++ ) {
		DWORD other = sinSkillswitchCODE[line-1][j];
		if ( other && other!=CODE && cSkill.SearchContiueSkill( other ) ) return TRUE;
	}
	return FALSE;
}

// Charged, with the mana, stamina and weapon it asks for
static int SkillReady( sSKILL *lpSkill )
{
	return lpSkill->UseSkillFlag && lpSkill->Point<=10 && sinCheckSkillUseOk( lpSkill );
}

static int MonstersAround( smCHAR *lpCenter )
{
	int n = 0;
	for ( int cnt=0; cnt<OTHER_PLAYER_MAX; cnt++ ) {
		smCHAR *lpChar = &chrOtherPlayer[cnt];
		if ( !lpChar->Flag || !IsTarget( lpChar ) ) continue;
		int dx = ( lpChar->pX - lpCenter->pX )>>FLOATNS, dz = ( lpChar->pZ - lpCenter->pZ )>>FLOATNS;
		if ( dx*dx+dz*dz<=100*100 ) n++;
	}
	return n;
}

static int SkillManaOk()
{
	int manaMax = sinChar->Mana[1];
	return manaMax<=0 || sinGetMana()*100>=manaMax*AutoHunt.SkillManaPct;
}

// The chosen attack skill whose turn it is: in the order of the player, the first that is ready; in a combo, the first
// ready one after the last used, so that they follow each other. An area only with enough monsters around. -1: none.
static int AhComboPos = 0;			// AutoHunt.Combo: where the sequence is
static int AhComboPick = -1;		// chosen for the blow that is about to start
static int NextAttack( smCHAR *lpTarget )
{
	for ( int k=0; k<AhSkillN; k++ ) {
		int i = AutoHunt.Combo ? ( AhComboPos+k )%AhSkillN : k, self;
		sSKILL *lpSkill = LearnedSkill( AhSkill[i].CODE );
		int kind = lpSkill ? SkillKind( lpSkill, &self ) : 0;
		if ( kind!=AH_SKILL_AREA && kind!=AH_SKILL_HIT ) continue;
		if ( self && AhSkill[i].dwNext>dwPlayTime ) continue;
		smCHAR *lpCenter = self ? lpCurPlayer : lpTarget;
		if ( kind==AH_SKILL_AREA && ( !lpCenter || MonstersAround( lpCenter )<AutoHunt.AreaMin ) ) continue;
		if ( !self && !lpTarget ) continue;
		if ( SkillReady( lpSkill ) ) return i;
	}
	return -1;
}

// The chosen skill to cast on the spot now: a buff that ran out, a heal when life is low, an area with enough
// monsters around. 0 when there is none.
static sAH_SKILL *SelfCastDue( sSKILL **lplpSkill )
{
	for ( int pass=AH_SKILL_HEAL; pass; pass = pass==AH_SKILL_HEAL ? AH_SKILL_BUFF : pass==AH_SKILL_BUFF ? AH_SKILL_AREA : 0 )
		for ( int i=0; i<AhSkillN; i++ ) {
			int self;
			sSKILL *lpSkill = LearnedSkill( AhSkill[i].CODE );
			if ( !lpSkill || SkillKind( lpSkill, &self )!=pass || !self ) continue;
			if ( pass==AH_SKILL_BUFF && cSkill.SearchContiueSkill( lpSkill->CODE ) ) {
				AhSkill[i].Seen = TRUE;
				AhSkill[i].dwNext = 0;
				continue;
			}
			if ( AhSkill[i].dwNext>dwPlayTime ) continue;
			if ( pass==AH_SKILL_BUFF && SwitchedByAnother( lpSkill->CODE ) ) continue;
			if ( pass==AH_SKILL_HEAL && ( sinChar->Life[1]<=0 || sinGetLife()*100>=sinChar->Life[1]*AutoHunt.HealPct ) ) continue;
			if ( pass==AH_SKILL_AREA && ( !AutoHunt.UseSkill || !SkillManaOk() || NextAttack( MsTraceMode ? lpCharMsTrace : 0 )!=i ) ) continue;
			if ( !SkillReady( lpSkill ) ) continue;
			*lplpSkill = lpSkill;
			return &AhSkill[i];
		}
	return 0;
}

static int SelfCast( sAH_SKILL *lpAh, sSKILL *lpSkill )
{
	int self, kind = SkillKind( lpSkill, &self );
	if ( !OpenPlaySkill( lpSkill ) ) {
		lpAh->dwNext = dwPlayTime+15000;		// something it asks for is missing: not at every step
		return FALSE;
	}
	// a buff that never shows among the active skills cannot be watched: once a minute
	if ( kind==AH_SKILL_AREA ) { AhComboPos = (int)( lpAh-AhSkill )+1; AhComboPick = -1; }
	lpAh->dwNext = dwPlayTime + ( kind==AH_SKILL_BUFF ? ( lpAh->Seen ? 3000 : 60000 ) : 1500 );
	return TRUE;
}

int AutoHunt_OwnSkills()
{
	if ( !AutoHunt.On || AhPaused || !AutoHunt.UseSkill ) return FALSE;
	for ( int i=0; i<AhSkillN; i++ ) {
		int self;
		sSKILL *lpSkill = LearnedSkill( AhSkill[i].CODE );
		int kind = lpSkill ? SkillKind( lpSkill, &self ) : 0;
		if ( kind==AH_SKILL_AREA || kind==AH_SKILL_HIT ) return TRUE;
	}
	return FALSE;
}

sSKILL *AutoHunt_AttackSkill( smCHAR *lpTarget )
{
	if ( !lpTarget || !SkillManaOk() ) return 0;
	int i = NextAttack( lpTarget );
	if ( i<0 ) return 0;
	int self;
	sSKILL *lpSkill = LearnedSkill( AhSkill[i].CODE );
	if ( SkillKind( lpSkill, &self ) && self ) return 0;		// SelfCastDue casts it, between two blows
	AhComboPick = i;
	return lpSkill;
}

static void GoTo_Frame();
#ifdef PT_WEB
static void SkillButton_Frame();		// the phone's skill buttons
#endif

#ifdef PT_WEB
static void Touch_Frame();		// end of this file
#endif
static void Titles_Frame();
void PtAura_Frame();		// auravisual.cpp
void PtPet_Frame();			// Pet.cpp
void sinCostumeBonus_Frame();	// sinInvenTory.cpp

// A life potion when low, then mana, then stamina: in the hunt and on the way to it.
static void DrinkWhenLow( int state )
{
	if ( dwNextPotionTime>=dwPlayTime || state==CHRMOTION_STATE_EAT ) return;
	int life = sinGetLife(), lifeMax = sinChar->Life[1];
	int mana = sinGetMana(), manaMax = sinChar->Mana[1];
	int stam = sinGetStamina(), stamMax = sinChar->Stamina[1];
	int drank = FALSE;
	if ( AutoHunt.LifePct && lifeMax>0 && life*100<lifeMax*AutoHunt.LifePct ) drank = DrinkPotion( sinPL1 );
	if ( !drank && AutoHunt.ManaPct && manaMax>0 && mana*100<manaMax*AutoHunt.ManaPct ) drank = DrinkPotion( sinPM1 );
	if ( !drank && AutoHunt.StaminaPct && stamMax>0 && stam*100<stamMax*AutoHunt.StaminaPct ) drank = DrinkPotion( sinPS1 );
	if ( drank ) dwNextPotionTime = dwPlayTime + 1500;
}

// What the hunt is going for stands behind a wall: walks around it, once. FALSE: skip it.
static int SeekAround( void *lpObj, DWORD dwSerial, int x, int z, int loot )
{
	if ( dwSeekTried==dwSerial || !SeekWalled( x, z ) || !SeekWalk( x, z, 90 ) ) return FALSE;
	dwSeekTried = dwSerial;
	lpSeekFor = lpObj; dwSeekSerial = dwSerial; SeekIsLoot = loot;
	GoSeekWall = TRUE;
	return TRUE;
}

// Nothing in reach. It used to stand there until a monster was born next to it; now it goes to the nearest one the game
// knows of, else to where the server says that they are (the answer comes to SeekPlaceLine), else back to where the
// last ones died.
static void SeekNext()
{
	if ( !dwSeekIdle ) dwSeekIdle = dwPlayTime|1;
	int idle = (int)( dwPlayTime-dwSeekIdle );
	if ( idle<SEEK_IDLE ) return;
	int range = AutoHunt.Range;
	AutoHunt.Range = SEEK_FAR;
	smCHAR *lpFar = NearestMonster( FALSE );
	AutoHunt.Range = range;
	if ( lpFar ) {
		if ( SeekWalk( lpFar->pX>>FLOATNS, lpFar->pZ>>FLOATNS, 220 ) ) { lpSeekFor = lpFar; dwSeekSerial = lpFar->dwObjectSerial; SeekIsLoot = FALSE; }
		else Ignore( lpFar, lpFar->dwObjectSerial, 30000 );
		return;
	}
	int px = lpCurPlayer->pX>>FLOATNS, pz = lpCurPlayer->pZ>>FLOATNS;
	if ( AutoHunt.Leash>0 ) {			// it stays around where it started, and waits there
		if ( abs( px-AhAnchorX )>200 || abs( pz-AhAnchorZ )>200 ) SeekWalk( AhAnchorX, AhAnchorZ, 100 );
		return;
	}
	if ( dwSeekAsk<dwPlayTime ) {
		char szBuff[32] = "/onde_cacar";
		dwSeekAsk = dwPlayTime+SEEK_ASK;
		SendChatMessageToServer( szBuff );
		return;
	}
	if ( idle<SEEK_PATROL ) return;
	int best = -1, field = CurFieldIdx();
	for ( int i=0; i<SEEK_SPOTS; i++ ) {
		if ( !SeekSpot[i].seen || SeekSpot[i].field!=field ) continue;
		if ( abs( SeekSpot[i].x-px )<400 && abs( SeekSpot[i].z-pz )<400 ) { SeekSpot[i].seen = dwPlayTime|1; continue; }
		if ( best<0 || SeekSpot[i].seen<SeekSpot[best].seen ) best = i;
	}
	if ( best<0 ) return;
	SeekSpot[best].seen = dwPlayTime|1;
	SeekWalk( SeekSpot[best].x, SeekSpot[best].z, 220 );
	dwSeekIdle = dwPlayTime|1;
}

// "#PTDAILY|ONDE|field|x|z", the answer to /onde_cacar (server Jornada.cpp)
static void SeekPlaceLine( const char *szLine )
{
	int field, x, z;
	if ( sscanf( szLine, "#PTDAILY|ONDE|%d|%d|%d", &field, &x, &z )!=3 ) return;
	if ( !AutoHunt.On || AhPaused || !dwSeekIdle || GoSeek || field!=CurFieldIdx() || AutoHunt.Leash>0 ) return;
	SeekWalk( x, z, 220 );
}

void AutoHunt_Frame()
{
	GoTo_Frame();
#ifdef PT_WEB
	SkillButton_Frame();
	Rival_Frame();
	Touch_Frame();
#endif
	Titles_Frame();
	Wardrobe_Frame();
	PtAura_Frame();
	PtPet_Frame();
	sinCostumeBonus_Frame();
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

	// the hunt plays for the player: without this, 3 minutes with the mouse still and no blow did
	// any damage (dm_SendTransDamage, Damage.cpp)
	dwLastMouseMoveTime = dwPlayTime;

	WatchFight();
	WatchThreats();

	DrinkWhenLow( state );

	// out of life potions: stop rather than fight on without them
	if ( AutoHunt.StopNoPotion && !HasLifePotion() ) {
		AutoHunt.On = FALSE;
		AhPaused = FALSE;
		AttAutoCont = FALSE;
		SeekStop();
		Say( AH_MSG_NOPOT );
		SayState();
		return;
	}

	// the player's own clicks pause the hunt; it comes back once they stand still
	{
		int down = ( MouseButton[0] || MouseButton[1] ) ? TRUE : FALSE;
		if ( down ) dwAhUserTime = dwPlayTime;
		if ( down && !AhPrevMouse ) {
			if ( !AhPaused ) {
				AhPaused = TRUE;
				SayState();
			}
			AttAutoCont = FALSE;			// the click's own action is done once, not held by the hunt
		}
		AhPrevMouse = down;
		if ( AhPaused ) {
			if ( down || dwPlayTime-dwAhUserTime < (DWORD)AutoHunt.PauseMs ) return;
			if ( lpCurPlayer->MoveFlag || state==CHRMOTION_STATE_WALK || state==CHRMOTION_STATE_RUN ||
				 state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_EAT ) {
				dwAhUserTime = dwPlayTime - AutoHunt.PauseMs + 400;		// still busy: look again shortly
				return;
			}
			AhPaused = FALSE;
			MsTraceMode = FALSE;
			lpCharMsTrace = 0;
			lpMsTraceItem = 0;
			SetAnchor();					// the player chose a new spot: hunt around it
			SayState();
		}
	}

	// never in town; never while the player is trading, eating or already on a target
	if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_VILLAGE ) return;
	if ( cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag ) return;
	if ( lpCurPlayer->PlayStunCount ) return;
	if ( AhComboPick>=0 && state==CHRMOTION_STATE_SKILL ) { AhComboPos = AhComboPick+1; AhComboPick = -1; }	// it was used: the next one's turn
	if ( state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_EAT ) {
		// one blow follows the other without a pause: this one is the last when there is something to cast
		sSKILL *lpSkill = 0;
		if ( AttAutoCont && SelfCastDue( &lpSkill ) ) AttAutoCont = FALSE;
		return;
	}
	// the chosen buffs, heals and areas around the character, between one blow and the next
	{
		sSKILL *lpSkill = 0;
		sAH_SKILL *lpAh = SelfCastDue( &lpSkill );
		if ( lpAh ) {
			if ( MsTraceMode && ( lpCharMsTrace || lpMsTraceItem ) ) {		// let go of the target: picked again afterwards
				AttAutoCont = FALSE;
				CancelAttack();
				MsTraceMode = FALSE;
				lpCharMsTrace = 0;
				lpMsTraceItem = 0;
			}
			if ( SelfCast( lpAh, lpSkill ) ) return;
		}
	}
	// already going for something: give up on it if nothing has changed for too long, or when a
	// monster is hitting the character and that is not the one it is going for (fight back first)
	smCHAR *lpHitter = AutoHunt.HitMeFirst ? NearestMonster( TRUE ) : 0;
	if ( MsTraceMode && lpMsTraceItem && lpHitter ) {
		CancelAttack();					// the item waits: it is picked up once nothing is hitting
	}
	else if ( MsTraceMode && lpCharMsTrace && lpHitter && lpCharMsTrace!=lpHitter &&
			  !( IsTarget( lpCharMsTrace ) && IsHittingMe( lpCharMsTrace ) ) ) {
		AttAutoCont = FALSE;
		CancelAttack();
	}
	if ( GoSeek ) {
		// on its way: a monster that hits, or one in reach, ends the walk
		if ( GoSeekWall ? !lpHitter : !lpHitter && !NearestMonster( FALSE ) ) return;
		SeekStop();
	}
	if ( MsTraceMode && lpCharMsTrace ) {
		dwSeekIdle = 0;
		if ( Stuck( lpCharMsTrace, lpCharMsTrace->dwObjectSerial, lpCharMsTrace->smCharInfo.Life[0], 2500 ) &&
			SeekAround( lpCharMsTrace, lpCharMsTrace->dwObjectSerial, lpCharMsTrace->pX>>FLOATNS, lpCharMsTrace->pZ>>FLOATNS, FALSE ) ) {
			AttAutoCont = FALSE;
			CancelAttack();
			return;
		}
		if ( Stuck( lpCharMsTrace, lpCharMsTrace->dwObjectSerial, lpCharMsTrace->smCharInfo.Life[0], 8000 ) ) {
			Ignore( lpCharMsTrace, lpCharMsTrace->dwObjectSerial, 20000 );
			AttAutoCont = FALSE;
			CancelAttack();
		}
		return;
	}
	if ( MsTraceMode && lpMsTraceItem ) {
		dwSeekIdle = 0;
		if ( Stuck( lpMsTraceItem, (DWORD)lpMsTraceItem->ItemCode, 0, 2500 ) &&
			SeekAround( lpMsTraceItem, (DWORD)lpMsTraceItem->ItemCode, lpMsTraceItem->pX>>FLOATNS, lpMsTraceItem->pZ>>FLOATNS, TRUE ) ) {
			CancelAttack();
			return;
		}
		if ( Stuck( lpMsTraceItem, (DWORD)lpMsTraceItem->ItemCode, 0, 6000 ) ) {
			Ignore( lpMsTraceItem, (DWORD)lpMsTraceItem->ItemCode, 60000 );
			CancelAttack();
		}
		return;
	}

	// 1) a monster hitting us; 2) loot, only with life above the potion line (fight and drink first);
	// 3) the nearest monster
	smCHAR *lpTarget = lpHitter;
	if ( !lpTarget ) {
		int lifeMax = sinChar->Life[1];
		int lifeOk = lifeMax<=0 || sinGetLife()*100 >= lifeMax*( AutoHunt.LifePct ? AutoHunt.LifePct : 30 );
		scITEM *lpLoot = lifeOk ? NearestLoot() : 0;
		if ( lpLoot ) {
			Stuck( lpLoot, (DWORD)lpLoot->ItemCode, 0, 6000 );
			MsTraceMode = TRUE;
			lpMsTraceItem = lpLoot;
			lpCharMsTrace = 0;
			AutoCameraFlag = FALSE;
			return;
		}
		// a monster just died: stay a moment for its drop before going for the next one
		if ( AutoHunt.LootMask && WaitingForDrop() ) return;
		lpTarget = NearestMonster( FALSE );
	}
	if ( !lpTarget ) { SeekNext(); return; }
	dwSeekIdle = 0;
	Stuck( lpTarget, lpTarget->dwObjectSerial, lpTarget->smCharInfo.Life[0], 8000 );

	// as if the player had clicked the monster (TraceAttackPlay) and held Shift (keep attacking)
	// the right-button skill while there is mana for it; the normal attack otherwise
	int manaMax = sinChar->Mana[1];
	int skillOk = AutoHunt.UseSkill && !AutoHunt_OwnSkills() && sinSkill.pRightSkill && ( manaMax<=0 || sinGetMana()*100>=manaMax*AutoHunt.SkillManaPct );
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
	else if ( !lstrcmpi( szWord, "coleta" ) && szValue[0] ) {
		if ( !lstrcmpi( szValue, "ouro" ) ) AutoHunt.LootMask = LOOT_GOLD;
		else if ( !lstrcmpi( szValue, "tudo" ) ) AutoHunt.LootMask = LOOT_ALL;
		else if ( ReadOnOff( szValue, &onOff ) && !onOff ) AutoHunt.LootMask = 0;
		else { Say( AH_MSG_HELP ); return TRUE; }
		Say( AutoHunt.LootMask==LOOT_ALL ? "> Auto ca\xE7" "a: pega ouro e itens" :
			 AutoHunt.LootMask ? "> Auto ca\xE7" "a: pega s\xF3 ouro" : "> Auto ca\xE7" "a: n\xE3o pega nada do ch\xE3o" );
	}
	else Say( AH_MSG_HELP );
	return TRUE;
}

#ifdef PT_WEB
// The page's buttons: 1 on, 0 off, -1 toggle.
// The page tells the game the mouse is over one of its own windows or buttons (outside the game picture),
// so the camera does not spin when the pointer is at the left or right edge (Winmain.cpp).
int PtWebUiHover = 0;
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_UiHover( int on )
{
	PtWebUiHover = on;
}

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AutoHunt( int on )
{
	AutoHunt_Set( on<0 ? !AutoHunt.On : on );
}

// The page's auto hunt window (site autohunt.js): every option at once, without chat messages.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AutoHuntConfig( int range, int lifePct, int manaPct, int useSkill, int loot )
{
	AutoHunt.Range = range<128 ? 128 : range>2048 ? 2048 : range;
	AutoHunt.LifePct = lifePct<0 ? 0 : lifePct>95 ? 95 : lifePct;
	AutoHunt.ManaPct = manaPct<0 ? 0 : manaPct>95 ? 95 : manaPct;
	AutoHunt.UseSkill = useSkill ? TRUE : FALSE;
	AutoHunt.LootMask = loot==AH_LOOT_ALL ? LOOT_ALL : loot==AH_LOOT_OFF ? 0 : LOOT_GOLD;
}

// What it is doing, for the window: 0 off, 1 in a town (nothing to hunt), 2 fighting, 3 picking up, 4 going to the monsters,
// 5 waiting for them, 6 paused by the player, 7 on the trip of "Ir e cacar"
static int Doing()
{
	if ( GoTarget>=0 && !GoTouch && !GoSeek ) return 7;
	if ( !AutoHunt.On ) return 0;
	if ( AhPaused ) return 6;
	if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_VILLAGE ) return 1;
	if ( GoSeek ) return 4;
	if ( MsTraceMode && lpMsTraceItem ) return 3;
	return MsTraceMode && lpCharMsTrace || !dwSeekIdle ? 2 : 5;
}

// ...and what is set now (chat commands may have changed it too), to Module.ptAutoHuntInfo, at once.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AutoHuntState()
{
	int inGame = lpCurPlayer && GameMode==2 ? 1 : 0;
	EM_ASM( { var o = {}; o.on = $0; o.range = $1; o.life = $2; o.mana = $3; o.skill = $4; o.loot = $5; o.inGame = $6; o.paused = $7;
		o.name = $8 ? UTF8ToString( $8 ) : ''; o.doing = $9; Module['ptAutoHuntInfo'] = o; },
		AutoHunt.On ? 1 : 0, AutoHunt.Range, AutoHunt.LifePct, AutoHunt.ManaPct, AutoHunt.UseSkill ? 1 : 0, AutoHunt.LootMask, inGame,
		AutoHunt.On && AhPaused ? 1 : 0, inGame ? lpCurPlayer->smCharInfo.szName : 0, inGame ? Doing() : 0 );
}

// One option of the page's window (AH_OPT_* in AutoHunt.h).
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AutoHuntOpt( int id, int value )
{
	switch ( id ) {
	case AH_OPT_PAUSE:		AutoHunt.PauseMs = value<500 ? 500 : value>10000 ? 10000 : value; break;
	case AH_OPT_STAMINA:	AutoHunt.StaminaPct = value<0 ? 0 : value>95 ? 95 : value; break;
	case AH_OPT_SKILLMANA:	AutoHunt.SkillManaPct = value<0 ? 0 : value>90 ? 90 : value; break;
	case AH_OPT_LEASH:		AutoHunt.Leash = value<=0 ? 0 : value<256 ? 256 : value>4096 ? 4096 : value; SetAnchor(); break;
	case AH_OPT_STOPNOPOT:	AutoHunt.StopNoPotion = value ? TRUE : FALSE; break;
	case AH_OPT_NOSTEAL:	AutoHunt.NoSteal = value ? TRUE : FALSE; break;
	case AH_OPT_HITMEFIRST:	AutoHunt.HitMeFirst = value ? TRUE : FALSE; break;
	case AH_OPT_AREAMIN:	AutoHunt.AreaMin = value<1 ? 1 : value>10 ? 10 : value; break;
	case AH_OPT_COMBO:		AutoHunt.Combo = value ? TRUE : FALSE; AhComboPos = 0; AhComboPick = -1; break;
	case AH_OPT_LOOTMASK:	AutoHunt.LootMask = value & 255; break;
	case AH_OPT_HANDS:		AutoHunt.Hands = value ? TRUE : FALSE; break;
	case AH_OPT_HEAL:		AutoHunt.HealPct = value<10 ? 10 : value>95 ? 95 : value; break;
	}
}

std::string PtFs_DataName( const char *szRel );		// web/ptwin/src/ptwin_fs.cpp

// The picture of a skill's button, as the game data names it
static std::string SkillPicture( sSKILL *lpSkill )
{
	static const char *szDir[] = { "Mecha", "Fighter", "Pikeman", "Archer", "Knight", "Atalanta", "Priestess", "Magician", "Assassin", "Shaman", "Martial" };
	static DWORD dwGroup[] = { GROUP_MECHANICIAN, GROUP_FIGHTER, GROUP_PIKEMAN, GROUP_ARCHER, GROUP_KNIGHT, GROUP_ATALANTA, GROUP_PRIESTESS, GROUP_MAGICIAN,
		GROUP_ASSASSIN, GROUP_SHAMAN, GROUP_MARTIALARTIST };
	char szFile[128];
	const char *szClass = "";
	for ( int j=0; j<11; j++ ) if ( ( lpSkill->CODE & 0xFF000000 )==dwGroup[j] ) szClass = szDir[j];
	wsprintf( szFile, "Image/SinImage/Skill/%s/Button/%s.bmp", szClass, lpSkill->FileName );
	return PtFs_DataName( szFile );
}

// Learned, and one the player casts (not a passive one)
static int SkillForButton( sSKILL *lpSkill )
{
	return lpSkill->Flag && lpSkill->Point>0 && lpSkill->CODE && lpSkill->CODE!=SKILL_NORMAL_ATTACK &&
		!( lpSkill->Skill_Info.USECODE & SIN_SKILL_USE_NOT );
}

// The skills the player can put on the keys F1 to F8, for the phone's buttons: Module.ptSkillKeys =
// [{ code, name, file, point, key, ready }, ...]; key 1 to 8, 0 without one; ready 0 while it recharges. How many.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_SkillKeys()
{
	int n = 0;
	EM_ASM( { Module['ptSkillKeys'] = Array(); } );
	if ( !lpCurPlayer || GameMode!=2 ) return 0;
	for ( int i=1; i<SIN_MAX_USE_SKILL; i++ ) {
		sSKILL *lpSkill = &sinSkill.UseSkill[i];
		if ( !SkillForButton( lpSkill ) ) continue;
		EM_ASM( {
			var latin = function ( p ) { var s = ''; for ( ; HEAPU8[p]; p++ ) s += String.fromCharCode( HEAPU8[p] ); return s; };
			var o = {}; o.code = $0>>>0; o.name = latin( $1 ); o.file = latin( $2 ); o.point = $3; o.key = $4; o.ready = $5;
			Module['ptSkillKeys'].push( o );
		}, lpSkill->CODE, lpSkill->Skill_Info.SkillName[0] ? lpSkill->Skill_Info.SkillName : lpSkill->sSkillName, SkillPicture( lpSkill ).c_str(), lpSkill->Point,
			lpSkill->ShortKey>=1 && lpSkill->ShortKey<=8 ? lpSkill->ShortKey : 0, lpSkill->UseSkillFlag ? 1 : 0 );
		n++;
	}
	return n;
}

// Puts a skill on a key, 1 to 8, as holding the right mouse button on it and pressing F1 to F8 does; the key's old
// skill loses it. code 0 empties the key. Saved with the character, as always.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_SkillKeySet( int code, int key )
{
	if ( !lpCurPlayer || GameMode!=2 || key<1 || key>8 ) return FALSE;
	sSKILL *lpNew = code ? LearnedSkill( (DWORD)code ) : 0;
	if ( code && ( !lpNew || !SkillForButton( lpNew ) ) ) return FALSE;
	for ( int i=0; i<SIN_MAX_USE_SKILL; i++ )
		if ( sinSkill.UseSkill[i].ShortKey==key ) sinSkill.UseSkill[i].ShortKey = 0;
	if ( lpNew ) {
		lpNew->ShortKey = key;
		lpNew->MousePosi = 2;		// SIN_MOUSE_POSI_RIGHT, sinSkill.cpp
	}
	return TRUE;
}

// A phone button's skill: it becomes the right button's one, and one that is cast on the spot (buff, heal, area around)
// is cast in the next step, without a target. The game itself does that with a right click; the page may not, because
// casting opens files. Returns 0 the key is empty, 1 needs a target (PtWeb_Attack 2), 2 cast on the spot, 3 recharging,
// 4 not in town.
static sSKILL *lpSkillButton = 0;
static DWORD dwSkillButtonTime = 0;
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_SkillButton( int key )
{
	if ( !lpCurPlayer || GameMode!=2 || key<1 || key>8 ) return 0;
	for ( int i=1; i<SIN_MAX_USE_SKILL; i++ ) {
		int self = FALSE;
		sSKILL *lpSkill = &sinSkill.UseSkill[i];
		if ( lpSkill->ShortKey!=key || !SkillForButton( lpSkill ) ) continue;
		sinSkill.pRightSkill = lpSkill;
		SkillKind( lpSkill, &self );
		if ( lpSkill->CODE==SKILL_VANISH ) self = TRUE;
		if ( !self ) return 1;
		if ( lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_VILLAGE ) return 4;
		if ( !lpSkill->UseSkillFlag ) return 3;
		lpSkillButton = lpSkill;
		dwSkillButtonTime = dwPlayTime;
		return 2;
	}
	return 0;
}

static void SkillButton_Frame()
{
	if ( !lpSkillButton ) return;
	if ( !lpCurPlayer || !lpCurPlayer->MotionInfo || dwPlayTime-dwSkillButtonTime>1500 || !lpSkillButton->UseSkillFlag ) { lpSkillButton = 0; return; }
	int state = lpCurPlayer->MotionInfo->State;
	if ( state==CHRMOTION_STATE_DEAD ) { lpSkillButton = 0; return; }
	// as the right click: not in the middle of a blow (it waits for its end, up to 1,5 s)
	if ( state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_EAT ) return;
	sSKILL *lpSkill = lpSkillButton;
	lpSkillButton = 0;
	OpenPlaySkill( lpSkill );
}

// Learned, and always at work: nothing to cast
static int IsPassive( sSKILL *lpSkill )
{
	if ( !lpSkill->Flag || lpSkill->Point<=0 || !lpSkill->CODE || lpSkill->CODE==SKILL_NORMAL_ATTACK ) return FALSE;
	sNCSKILL *nc = NC_FindCode( lpSkill->CODE );
	return nc ? !nc->Play : ( lpSkill->Skill_Info.USECODE & SIN_SKILL_USE_NOT )!=0;
}

// The skills the character learned that the hunt can use, and the passive ones, to be shown: Module.ptAutoHuntSkills = [{ code, name, kind, point, on, file, line }],
// kind AH_SKILL_*; line: buffs of the same line drop each other, 0 none; file is the button's picture in the game data. How many.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_AutoHuntSkills()
{
	int n = 0;
	EM_ASM( { Module['ptAutoHuntSkills'] = Array(); } );
	if ( !lpCurPlayer || GameMode!=2 ) return 0;
	for ( int i=1; i<SIN_MAX_USE_SKILL; i++ ) {
		sSKILL *lpSkill = &sinSkill.UseSkill[i];
		int self, kind = SkillKind( lpSkill, &self ), on = 0;
		if ( !kind && IsPassive( lpSkill ) ) kind = AH_SKILL_PASSIVE;
		if ( !kind ) continue;
		for ( int j=0; j<AhSkillN; j++ ) if ( AhSkill[j].CODE==lpSkill->CODE ) on = 1;
		EM_ASM( {
			var latin = function ( p ) { var s = ''; for ( ; HEAPU8[p]; p++ ) s += String.fromCharCode( HEAPU8[p] ); return s; };
			var o = {}; o.code = $0>>>0; o.name = latin( $1 ); o.kind = $2; o.point = $3; o.on = $4; o.file = latin( $5 ); o.line = $6;
			Module['ptAutoHuntSkills'].push( o );
		}, lpSkill->CODE, lpSkill->Skill_Info.SkillName[0] ? lpSkill->Skill_Info.SkillName : lpSkill->sSkillName, kind, lpSkill->Point, on, SkillPicture( lpSkill ).c_str(), kind==AH_SKILL_BUFF ? SwitchLine( lpSkill->CODE ) : 0 );
		n++;
	}
	return n;
}

// Chooses a skill for the hunt (in the order asked: the first ones go first) or drops it; code 0 drops all.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AutoHuntSkill( int code, int on )
{
	int i;
	AhComboPos = 0; AhComboPick = -1;
	if ( !code ) { AhSkillN = 0; return; }
	for ( i=0; i<AhSkillN; i++ ) if ( AhSkill[i].CODE==(DWORD)code ) break;
	if ( on && i==AhSkillN && AhSkillN<SIN_MAX_USE_SKILL ) {
		AhSkill[AhSkillN].CODE = (DWORD)code;
		AhSkill[AhSkillN].dwNext = 0;
		AhSkill[AhSkillN++].Seen = FALSE;
	}
	if ( !on && i<AhSkillN ) {
		for ( AhSkillN--; i<AhSkillN; i++ ) AhSkill[i] = AhSkill[i+1];
	}
}

// The phone's attack buttons (site mobile.js): go for the nearest live monster within range as
// if it had been clicked, with the normal attack (1) or the right-button skill (2), and keep at
// it until it falls (as with Shift held). Returns 0 when nothing is in reach, 1 when a target
// was picked, 2 when already fighting a live monster with that button (nothing changed, so the
// page can call it again while the button is held). Works in town too. Another player is a target only
// where PVP is on (IsRival): the one of the last blows first, then one next to us, else whoever is nearest, rival or monster.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Attack( int button, int range )
{
	if ( !lpCurPlayer || GameMode!=2 ) return 0;
	if ( !sinChar || sinGetLife()<=0 || lpCurPlayer->PlayStunCount ) return 0;		// Life[0] is kept scrambled
	dwLastMouseMoveTime = dwPlayTime;		// the player is there: no blow does damage after 3 minutes without the mouse (Damage.cpp)
	int sel = ( button==2 && sinSkill.pRightSkill ) ? 2 : 1;
	range = range<128 ? 128 : range>2048 ? 2048 : range;
	smCHAR *lpTarget = LastRival( range );
	if ( MsTraceMode && lpCharMsTrace && SelMouseButton==sel &&
		 ( IsRival( lpCharMsTrace ) || ( IsTarget( lpCharMsTrace ) && !lpTarget ) ) ) return 2;	// a monster is left for the rival who strikes

	if ( !lpTarget ) {
		int saved = AutoHunt.Range;
		AutoHunt.Range = range;
		lpTarget = NearestMonster( TRUE );
		if ( !lpTarget ) lpTarget = NearestMonster( FALSE );
		AutoHunt.Range = saved;
		smCHAR *lpNear = NearestRival( range );
		if ( lpNear && ( !lpTarget || IsNearMe( lpNear ) || DistTo( lpNear )<=DistTo( lpTarget ) ) ) lpTarget = lpNear;
	}
	if ( !lpTarget ) return 0;

	SelMouseButton = sel;
	MsTraceMode = TRUE;
	lpCharMsTrace = lpTarget;
	lpMsTraceItem = 0;
	AttFlag = TRUE;
	AttAutoCont = TRUE;
	AutoCameraFlag = FALSE;
	return 1;
}

// What is in the belt's three potion slots, for the phone's potion buttons (site mobile.js):
// Module.ptBelt = [kind, count] x3; kind 1 life, 2 mana, 3 stamina, 0 empty or not a potion.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Belt()
{
	int kind[3] = { 0, 0, 0 }, count[3] = { 0, 0, 0 };
	if ( lpCurPlayer && GameMode==2 ) {
		for ( int i=0; i<3; i++ ) {
			int idx = sInven[i+10].ItemIndex;
			if ( !idx ) continue;
			sITEM *lpItem = &cInvenTory.InvenItem[idx-1];
			if ( !lpItem->Flag ) continue;
			DWORD code = lpItem->CODE & sinITEM_MASK2;
			kind[i] = code==sinPL1 ? 1 : code==sinPM1 ? 2 : code==sinPS1 ? 3 : 0;
			count[i] = kind[i] ? lpItem->sItemInfo.PotionCount : 0;
		}
	}
	EM_ASM( { Module['ptBelt'] = Array( $0, $1, $2, $3, $4, $5 ); }, kind[0], count[0], kind[1], count[1], kind[2], count[2] );
}

// The missions window (site daily.js) asks the server for its data (Daily.cpp /diarias_dados).
int SendChatMessageToServer( char *szChatMessage );		// netplay.cpp
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_DailyRequest()
{
	char szBuff[32] = "/diarias_dados";
	if ( !lpCurPlayer || GameMode!=2 ) return FALSE;
	// the little dragon this character met: 0 none, 1 Terry, 2 Nepsys, 3 Io, 4 Mute (site cartas.js signs the letters)
	EM_ASM( { Module['ptDragon'] = $0; } , PtPet_Dragon() ? PtPet_Dragon() : cHelpPet.PetKind );
	return SendChatMessageToServer( szBuff );
}

// The page's windows (site loja.js typeCommand) send their /commands here, one letter at a time and a 0 to send:
// typing them into the chat box lost every second one, because the box stays open after a line is sent and the
// next Enter closes it.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_CmdChar( int ch )
{
	static char szCmd[80]; static int len = 0;
	if ( ch ) { if ( len<(int)sizeof(szCmd)-1 ) szCmd[len++] = (char)ch; return TRUE; }
	szCmd[len] = 0; len = 0;
	if ( !lpCurPlayer || GameMode!=2 || szCmd[0]!='/' ) return FALSE;
	return SendChatMessageToServer( szCmd );
}

// The same for the GM commands this game runs by itself (site gm.js): the line runs in the game's own loop.
int PtGm_QueueLine( const char *szLine );		// sinInterFace.cpp
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_GmLineChar( int ch )
{
	static char szLine[80]; static int len = 0;
	if ( ch ) { if ( len<(int)sizeof(szLine)-1 ) szLine[len++] = (char)ch; return TRUE; }
	szLine[len] = 0; len = 0;
	if ( !lpCurPlayer || GameMode!=2 ) return FALSE;
	return PtGm_QueueLine( szLine );
}


// ---------------------------------------------------------------------------------------------
// Item Distributor window (site distribuidor.js). The server lists what waits (Boas.cpp /distribuidor_dados);
// the page takes one item at a time with PtWeb_ExpressTake(code), which checks the bag's room first like the
// game's own box did. The server answers each take (netplay.cpp smTRANSCODE_ITEM_EXPRESS) with the next
// waiting item: PtWeb_ExpressReply keeps that answer from opening the old box, and when nobody asked
// (the player clicked the Distributor NPC) it opens the page's window instead.
#ifdef PT_WEB
static int PtExpressWait = 0;
static DWORD PtExpressTime = 0;

// Room in the bag for this item? Like cINVENTORY::CheckInvenEmpty, but without loading its picture: this runs inside
// a call from the page, where opening a file (it may wait for a download) kills the game. The picture is loaded when
// the item arrives, inside the game's own loop. -2: this game does not know the item (older than the server).
int PtWeb_BagRoom( DWORD dwCode )		// Pet.cpp too
{
	sITEM it;
	memset( &it , 0 , sizeof(sITEM) );
	int i;
	for ( i=0; i<MAX_ITEM; i++ ) if ( sItem[i].CODE==dwCode ) break;
	if ( i==MAX_ITEM ) return -2;
	it.CODE = dwCode; it.w = sItem[i].w; it.h = sItem[i].h;
	memcpy( &cTrade.CheckItem , &cInvenTory.InvenItem , sizeof(cTrade.CheckItem) );
	return cTrade.TradeCheckEmptyArea( &it ) ? 1 : -1;
}

// 1 asked, 0 failed, -1 no room in the bag, -3 too much gold for the bag (amount: how much this one is), -2 item unknown to this game (it stays in the Distributor)
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_ExpressTake( int code , int amount )
{
	if ( !lpCurPlayer || GameMode!=2 || !code ) return 0;
	if ( (DWORD)code==(sinGG1|sin01) ) {
		if ( sinChar->Money>sinMoneyLimit()-amount ) return -3;
	} else if ( (DWORD)code!=(sinGG1|sin02) ) {		// EXP takes no room
		int room = PtWeb_BagRoom( (DWORD)code );
		if ( room!=1 ) return room;
	}
	if ( !SendItemExpress( (DWORD)code ) ) return 0;
	PtExpressWait++; PtExpressTime = dwPlayTime;
	return 1;
}

int PtWeb_ExpressReply( DWORD dwItemCode )
{
	if ( PtExpressWait>0 && dwPlayTime-PtExpressTime>8000 ) PtExpressWait = 0;
	if ( PtExpressWait>0 ) { PtExpressWait--; return TRUE; }
	EM_ASM({ if ( Module.ptOpenDistribuidor ) Module.ptOpenDistribuidor(); });
	return TRUE;
}
#endif

// Daily.cpp's #PTDAILY| line, from netplay.cpp, to the page (Module.ptDaily) instead of the chat
void PtWeb_DailyToPage( const char *szData )
{
	MAIN_THREAD_EM_ASM( { var f = Module['ptDaily']; if ( f ) try { f( UTF8ToString( $0 ) ); } catch ( e ) {} }, szData );
}
#endif



// ---------------------------------------------------------------------------------------------
// The blows that a boss announces (server Chefes.cpp): "#PTDAILY|H|G|kind;ms;radius;x;z;x;z...". Drawn on the ground until
// they fall: a ring, and a stain that grows until it fills it. kind 0 red: get out. kind 1 green: only in there is safe.
#ifdef PT_WEB
#define PT_BLOW_SPOTS	4
static struct { int kind, wait, radius, n, field, x[PT_BLOW_SPOTS], z[PT_BLOW_SPOTS]; DWORD start; } PtBlow;

void PtWeb_BlowLine( const char *szLine )			// from netplay.cpp, every #PTDAILY line
{
	int v[3+PT_BLOW_SPOTS*2], n = 0; const char *p = szLine+13;
	SeekPlaceLine( szLine );
	if ( strncmp( szLine , "#PTDAILY|H|G|" , 13 ) || !lpCurPlayer ) return;
	while ( n<3+PT_BLOW_SPOTS*2 && *p ) {
		v[n++] = atoi( p );
		while ( *p && *p!=';' ) p++;
		if ( *p ) p++;
	}
	if ( n<5 ) return;
	PtBlow.kind = v[0]; PtBlow.wait = v[1]>0 ? v[1] : 1; PtBlow.radius = v[2]; PtBlow.n = ( n-3 )/2;
	for ( int i=0; i<PtBlow.n; i++ ) { PtBlow.x[i] = v[3+i*2]; PtBlow.z[i] = v[4+i*2]; }
	PtBlow.field = lpCurPlayer->OnStageField; PtBlow.start = dwPlayTime;
}

// the band between two circles on the ground, over everything: it must be seen through the boss and the crowd
static void Blow_Band( smSTAGE3D *lpStage , int x , int z , double inner , double outer , DWORD color )
{
	const int parts = 48;
	RECT rect; POINT was[2], pos[2]; int seen = 0;
	D3DTLVERTEX v[4];
	ZeroMemory( v , sizeof(v) );
	for ( int k=0; k<4; k++ ) { v[k].rhw = 1; v[k].color = color; }
	for ( int i=0; i<=parts; i++ ) {
		double a = i*6.2831853/parts;
		int ok = 1;
		for ( int k=0; k<2; k++ ) {
			double r = k ? outer : inner;
			int px = ( x+(int)( r*cos( a ) ) )<<FLOATNS, pz = ( z+(int)( r*sin( a ) ) )<<FLOATNS;
			int py = lpStage->GetHeight( px , pz );
			if ( py==CLIP_OUT || abs( py-lpCurPlayer->pY )>120*fONE ) py = lpCurPlayer->pY;		// a hole or a wall there
			if ( smRender.GetRect2D( px , py+4*fONE , pz , 8*fONE , 8*fONE , &rect , &pos[k] )<40*fONE ) ok = 0;	// behind the camera
		}
		if ( ok && seen ) {
			v[0].sx = (float)was[0].x; v[0].sy = (float)was[0].y; v[1].sx = (float)was[1].x; v[1].sy = (float)was[1].y;
			v[2].sx = (float)pos[0].x; v[2].sy = (float)pos[0].y; v[3].sx = (float)pos[1].x; v[3].sy = (float)pos[1].y;
			lpD3DDevice->DrawPrimitive( D3DPT_TRIANGLESTRIP , D3DFVF_TLVERTEX , v , 4 , NULL );
		}
		was[0] = pos[0]; was[1] = pos[1]; seen = ok;
	}
}

void PtWeb_BlowDraw( int x , int y , int z , int ax , int ay , int az )		// Winmain.cpp, after the 3D of the frame
{
	if ( !PtBlow.n || !lpCurPlayer || lpCurPlayer->OnStageField<0 || lpCurPlayer->OnStageField!=PtBlow.field ) return;
	smSTAGE3D *lpStage = smGameStage[ PtBlow.field ];
	if ( !lpStage ) return;
	int gone = (int)( dwPlayTime-PtBlow.start );
	if ( gone>PtBlow.wait+350 ) { PtBlow.n = 0; return; }
	int fell = gone>=PtBlow.wait;
	DWORD rgb = PtBlow.kind ? 0x5AFF78 : 0xFF3C28;
	smRender.SetCameraPosi( x , y , z , ax , ay , az );
	lpD3DDevice->BeginScene();
	lpD3DDevice->SetTexture( 0 , 0 );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE , FALSE );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_CULLMODE , D3DCULL_NONE );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ALPHABLENDENABLE , TRUE );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_SRCBLEND , D3DBLEND_SRCALPHA );
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_DESTBLEND , D3DBLEND_INVSRCALPHA );
	for ( int i=0; i<PtBlow.n; i++ ) {
		double r = PtBlow.radius, now = fell ? r : r*gone/PtBlow.wait;
		Blow_Band( lpStage , PtBlow.x[i] , PtBlow.z[i] , 0 , now , ( fell ? 0x90000000 : 0x48000000 ) | rgb );
		Blow_Band( lpStage , PtBlow.x[i] , PtBlow.z[i] , r-7 , r , 0xE0000000 | ( fell ? 0xFFFFFF : rgb ) );
	}
	lpD3DDevice->SetRenderState( D3DRENDERSTATE_ZENABLE , TRUE );
	lpD3DDevice->EndScene();
}
#endif

// ---------------------------------------------------------------------------------------------
// Titles under the names of the players on the map (server Titulo.cpp). The game asks the server for
// the titles of this map's players every 20 seconds and when the map changes; the answer, lines
// "#PTTITLE|-|" (start) and "#PTTITLE|name|title" (netplay.cpp hands them to PtWeb_TitleLine), is kept here
// and playmain.cpp draws each title small under the player's name (PtWeb_TitleOf).
int SendChatMessageToServer( char *szChatMessage );		// netplay.cpp
#ifdef PT_WEB
#define PT_TITLE_MAX	96
static struct { char name[32]; char text[48]; } PtTitles[PT_TITLE_MAX];
static int PtTitleCount = 0;

// the Mestre das Ordens NPC (netplay.cpp, smTRANSCODE_WING_NPC code 9) asks the page to open the Ordem window
void PtWeb_OpenOrdem()
{
	EM_ASM({ if ( Module.ptOpenOrdem ) Module.ptOpenOrdem(); });
}

// an NPC with contracts (netplay.cpp, smTRANSCODE_WING_NPC codes 21..29, Contratos.txt) asks the page to open its window
void PtWeb_OpenNpc( int npc )
{
	EM_ASM({ if ( Module.ptOpenContratos ) Module.ptOpenContratos($0); }, npc);
}

void PtWeb_TitleLine( const char *szLine )		// "#PTTITLE|name|text"
{
	char name[32], text[48]; const char *p = szLine+9, *bar;
	bar = strchr( p , '|' );
	if ( !bar || bar-p<1 || bar-p>=32 ) return;
	memcpy( name , p , bar-p ); name[bar-p] = 0;
	lstrcpyn( text , bar+1 , sizeof(text) );
	if ( name[0]=='-' && !name[1] ) { PtTitleCount = 0; return; }
	for ( int i=0; i<PtTitleCount; i++ )
		if ( !lstrcmpi( PtTitles[i].name , name ) ) { lstrcpy( PtTitles[i].text , text ); return; }
	if ( PtTitleCount<PT_TITLE_MAX ) {
		lstrcpy( PtTitles[PtTitleCount].name , name );
		lstrcpy( PtTitles[PtTitleCount].text , text );
		PtTitleCount++;
	}
}

const char *PtWeb_TitleOf( const char *szName )
{
	for ( int i=0; i<PtTitleCount; i++ )
		if ( !lstrcmpi( PtTitles[i].name , szName ) ) return PtTitles[i].text;
	return NULL;
}

static void Titles_Frame()
{
	static DWORD dwLast = 0; static int lastField = -2;
	if ( !lpCurPlayer || GameMode!=2 ) return;
	if ( lpCurPlayer->OnStageField!=lastField || (dwPlayTime-dwLast)>20000 ) {
		char szBuff[32] = "/titulos_mapa";
		lastField = lpCurPlayer->OnStageField;
		dwLast = dwPlayTime;
		SendChatMessageToServer( szBuff );
	}
}
#else
static void Titles_Frame() {}
#endif

// ---------------------------------------------------------------------------------------------
// "Ir até" / "Ir e caçar" (site guia.js): the character walks by itself to another map, through
// the field gates (the points where walking on loads the next map, field.cpp FieldGate), the way a
// player holding the mouse would. The route is a breadth-first search over the gates, worked out
// again every second from the map the character is on. Maps reached only by portal or teleport
// (dungeons) are not reachable this way: PtWeb_GoToField answers -1 and the page shows the route.
// Any click of the player, death, or a wall it cannot get past for long stops the walk.
// The map the character is on goes to the page as Module.ptField (and Module.ptFieldChanged()).
#include "smlib3d\\smGeosub.h"

static int  GoHunt = FALSE;			// start the auto hunt on arrival
static int  GoNextX, GoNextZ;		// the gate walked to now (world units)
static int  GoHaveNext = FALSE;
static int  GoPoint = FALSE;		// on the target map, walk on to GoPointX,GoPointZ (PtWeb_GoToPoint)
static int  GoPointX, GoPointZ;
#define GO_POINT_NEAR	220			// map units: close enough to see and fight
static int  GoPointNear = GO_POINT_NEAR;	// how near is there
static int  GoTaken = FALSE;		// it ended because the player took over
static DWORD dwGoRoute = 0;			// next route search
static DWORD dwGoCheck = 0;			// progress check
static int  GoBestDist = 0;
static int  GoStuck = 0;			// failed progress checks in a row
static DWORD dwGoSide = 0;			// stepping aside until then
static int  GoSideAngle = 0;
static int  LastFieldIdx = -2;
static int  GoLegX, GoLegZ;			// where the walk to this gate began
static int  GoMouseUp = FALSE;		// the mouse was let go since the walk started (a new click stops it)

// ---------------------------------------------------------------------------------------------
// Path inside a map: A* over a grid of GP_CELL map units laid on the ground around the player and
// the gate. A step from a cell to its neighbour is allowed when the game's own move test
// (smSTAGE3D::CheckNextMove, the one that stops a player at walls) lets the character go straight
// there. The search runs a little each frame (GP_BUDGET_MS) and the character waits for it; without a path found it falls back to stepping aside at walls.
#define GP_CELL		32				// map units per cell
#define GP_SIZE		256				// cells per side of the searched box
#define GP_CELLS	(GP_SIZE*GP_SIZE)
#define GP_HEAP		(GP_CELLS*2)
#define GP_BUDGET_MS	5
#define GP_BUDGET_MAX	40
#define GP_MAX_PATH	1024

static int   GpG[GP_CELLS];			// cost so far
static int   GpY[GP_CELLS];			// ground height there (fixed point)
static int   GpParent[GP_CELLS];
static BYTE  GpState[GP_CELLS];		// 0 unseen, 1 open, 2 closed
static DWORD GpHeap[GP_HEAP];		// open list: (f<<16 | ... ) kept as two arrays
static int   GpHeapF[GP_HEAP];
static int   GpHeapN = 0;

// Some maps are wider than the box (8192 units), and the only way goes round outside it: in Vila Ruinen, from the gate of
// the Terra Amaldicoada to the one of the Castelo dos Perdidos, the character walked to the end of a dead end and stayed
// there. When the small cells do not get near the gate, the search is made again with cells twice as big.
static int   GpCell = GP_CELL;
static int   GpWideX = 0x7FFFFFFF, GpWideZ = 0;	// the gate that needed it: the next searches for it start with the big ones
#define GP_CLOSE	( 12*12 )		// GpH of 12 cells: a gate just past the ground, as near as one gets
static int   GpActive = FALSE;		// a search is running
static int   GpOx, GpOz;			// box corner (map units)
static int   GpStart, GpGoal;		// cells
static int   GpStartX, GpStartZ;	// the player where the search started (map units)
static int   GpGoalX, GpGoalZ;		// what the search goes for (map units, the gate)
static int   GpPartial = FALSE;		// the gate is outside the box: the path ends at its edge
static int   GpExpanded = 0;
static int   GpBest, GpBestH;		// the cell searched so far that is nearest the gate

static int   GpPathX[GP_MAX_PATH], GpPathZ[GP_MAX_PATH];
static int   GpPathN = 0;			// a path to follow (0 = none)
static int   GpPathI = 0;			// waypoint walked to now
static int   GpPathFailed = FALSE;	// no path for this gate: walk straight / step aside
static DWORD dwGpLook = 0;			// next look-ahead (skip waypoints in plain view)

static double GpNowMs()
{
#ifdef PT_WEB
	return emscripten_get_now();
#else
	return (double)GetTickCount();
#endif
}

// Can the character walk straight from (x,y,z) (fixed point) for dist (fixed point) at angle?
// *lpY gets the ground height at the end. Tries both loaded map halves, like smCHAR::MoveAngle2.
// Goes in short steps, as a walking character does: stairs and slopes only pass a little at a time.
#define GP_SUBSTEP	(8*fONE)
static int GpCanStep1( int x, int y, int z, int angle, int dist, POINT3D *lpEnd )
{
	POINT3D Posi, Angle;
	for ( int s=0; s<2; s++ ) {
		if ( !smGameStage[s] ) continue;
		Posi.x = x; Posi.y = y; Posi.z = z;
		Angle.x = 0; Angle.y = angle & ANGCLIP; Angle.z = 0;
		if ( smGameStage[s]->CheckNextMove( &Posi, &Angle, lpEnd, dist,
			lpCurPlayer->Pattern->SizeWidth, lpCurPlayer->Pattern->SizeHeight, 0 )==1 ) return TRUE;
	}
	return FALSE;
}

// Spots where the character got jammed on this walk, or would (GpCheckPath), in map units: the search goes round them.
// Why: the walk test and the real movement disagree at some posts and fences.
#define GP_BAD_MAX	32
#define GP_BAD_NEAR	22
static int GpBadX[GP_BAD_MAX], GpBadZ[GP_BAD_MAX];
static int GpBadN = 0;

// a little ahead of (x, z)
static void GpAddBad( int x, int z, int angle )
{
	if ( GpBadN>=GP_BAD_MAX ) return;
	GpBadX[GpBadN] = x + ( ( ( GetSin[angle&ANGCLIP]>>FLOATNS )*30 )>>FLOATNS );
	GpBadZ[GpBadN] = z + ( ( ( GetCos[angle&ANGCLIP]>>FLOATNS )*30 )>>FLOATNS );
	GpBadN++;
}

static int GpBadSpot( int x, int z )
{
	for ( int i=0; i<GpBadN; i++ )
		if ( abs( GpBadX[i]-x )<GP_BAD_NEAR && abs( GpBadZ[i]-z )<GP_BAD_NEAR ) return TRUE;
	return FALSE;
}

static int GpCanStep( int x, int y, int z, int angle, int dist, int *lpY )
{
	if ( !lpCurPlayer || !lpCurPlayer->Pattern ) return FALSE;
	POINT3D End;
	int y0 = y;
	while ( dist>0 ) {
		int d = dist>GP_SUBSTEP ? GP_SUBSTEP : dist;
		if ( !GpCanStep1( x, y, z, angle, d, &End ) ) return FALSE;
		if ( y-End.y > 32*fONE ) return FALSE;		// a drop, not a walk
		x = End.x; y = End.y; z = End.z;
		if ( GpBadN && GpBadSpot( x>>FLOATNS, z>>FLOATNS ) ) return FALSE;
		dist -= d;
	}
	if ( abs( y-y0 ) > 48*fONE ) return FALSE;
	*lpY = y;
	return TRUE;
}

// One step of a running character, as MoveAngle2 takes it (it slides along walls). FALSE = the wall stops it.
static int GpWalkStep( POINT3D *lpPosi, int angle )
{
	POINT3D Angle, End;
	if ( !lpCurPlayer->Pattern ) return FALSE;
	Angle.x = 0; Angle.y = angle & ANGCLIP; Angle.z = 0;
	for ( int s=0; s<2; s++ ) {
		if ( !smGameStage[s] || smGameStage[s]->CheckNextMove( lpPosi, &Angle, &End, ( lpCurPlayer->MoveSpeed*460 )>>8,
			lpCurPlayer->Pattern->SizeWidth, lpCurPlayer->Pattern->SizeHeight, 0 )<=0 ) continue;
		if ( lpPosi->y-End.y > 32*fONE ) return FALSE;
		*lpPosi = End;
		return TRUE;
	}
	return FALSE;
}

// Would the character get there (map units), always aiming at it? lpPosi is left where it ends up.
#define GP_NEAR		(GP_CELL*3/4)
static int GpWalks( POINT3D *lpPosi, int tx, int tz )
{
	int x = lpPosi->x>>FLOATNS, z = lpPosi->z>>FLOATNS;
	int left = (int)sqrt( (double)(tx-x)*(tx-x) + (double)(tz-z)*(tz-z) ) + GP_CELL;		// steps are longer than 1 unit
	for ( ; left>0; left-- ) {
		x = lpPosi->x>>FLOATNS; z = lpPosi->z>>FLOATNS;
		if ( (tx-x)*(tx-x)+(tz-z)*(tz-z) <= GP_NEAR*GP_NEAR ) return TRUE;
		if ( !GpWalkStep( lpPosi, GetRadian2D( x, z, tx, tz ) ) ) return FALSE;
	}
	return FALSE;
}

static void GpCellXZ( int c, int *x, int *z )
{
	*x = GpOx + ( c%GP_SIZE )*GpCell + GpCell/2;
	*z = GpOz + ( c/GP_SIZE )*GpCell + GpCell/2;
}

static int GpH( int c )
{
	int dx = abs( c%GP_SIZE - GpGoal%GP_SIZE ), dz = abs( c/GP_SIZE - GpGoal/GP_SIZE );
	int mn = dx<dz ? dx : dz, mx = dx<dz ? dz : dx;
	return ( mn*14 + ( mx-mn )*10 ) * 6/5;		// octile, a little greedy (faster, near-shortest)
}

static void GpPush( int c, int f )
{
	if ( GpHeapN>=GP_HEAP ) return;
	int i = GpHeapN++;
	while ( i>0 ) {
		int p = ( i-1 )>>1;
		if ( GpHeapF[p]<=f ) break;
		GpHeap[i] = GpHeap[p]; GpHeapF[i] = GpHeapF[p]; i = p;
	}
	GpHeap[i] = c; GpHeapF[i] = f;
}

static int GpPop()
{
	if ( GpHeapN<=0 ) return -1;
	int top = (int)GpHeap[0];
	GpHeapN--;
	DWORD c = GpHeap[GpHeapN]; int f = GpHeapF[GpHeapN];
	int i = 0;
	while ( 1 ) {
		int l = i*2+1, r = l+1, m = i;
		int mf = f;
		if ( l<GpHeapN && GpHeapF[l]<mf ) { m = l; mf = GpHeapF[l]; }
		if ( r<GpHeapN && GpHeapF[r]<mf ) { m = r; mf = GpHeapF[r]; }
		if ( m==i ) break;
		GpHeap[i] = GpHeap[m]; GpHeapF[i] = GpHeapF[m]; i = m;
	}
	if ( GpHeapN>0 ) { GpHeap[i] = c; GpHeapF[i] = f; }
	return top;
}

static int GpClampCell( int v ) { return v<0 ? 0 : v>=GP_SIZE ? GP_SIZE-1 : v; }

// Start a search from the player to the gate at (gx, gz) map units.
static void GpBegin( int gx, int gz )
{
	int px = lpCurPlayer->pX>>FLOATNS, pz = lpCurPlayer->pZ>>FLOATNS;
	GpCell = gx==GpWideX && gz==GpWideZ ? GP_CELL*2 : GP_CELL;
	const int half = GP_SIZE*GpCell/2, margin = 12*GpCell;
	// box centre half way between player and gate, moved back so the player is well inside
	int cx = ( px+gx )/2, cz = ( pz+gz )/2;
	if ( cx-px > half-margin ) cx = px + half-margin;
	if ( px-cx > half-margin ) cx = px - ( half-margin );
	if ( cz-pz > half-margin ) cz = pz + half-margin;
	if ( pz-cz > half-margin ) cz = pz - ( half-margin );
	GpOx = cx-half; GpOz = cz-half;

	int sx = GpClampCell( ( px-GpOx )/GpCell ), sz = GpClampCell( ( pz-GpOz )/GpCell );
	int ex = ( gx-GpOx )/GpCell, ez = ( gz-GpOz )/GpCell;
	GpPartial = ( ex<0 || ez<0 || ex>=GP_SIZE || ez>=GP_SIZE );
	ex = GpClampCell( ex ); ez = GpClampCell( ez );
	GpStart = sz*GP_SIZE+sx; GpGoal = ez*GP_SIZE+ex;
	GpStartX = px; GpStartZ = pz; GpGoalX = gx; GpGoalZ = gz;

	memset( GpState, 0, sizeof(GpState) );
	GpHeapN = 0; GpExpanded = 0;
	GpG[GpStart] = 0; GpY[GpStart] = lpCurPlayer->pY; GpParent[GpStart] = -1; GpState[GpStart] = 1;
	GpPush( GpStart, GpH( GpStart ) );
	GpBest = GpStart; GpBestH = GpH( GpStart );
	GpActive = TRUE;
	GpPathN = 0; GpPathI = 0;
}

// Walks the path found with the steps of a real character. Where it would jam, that spot is marked and the search
// starts again. Why: the search tries longer steps, to be fast, and some stairs and posts pass only those; the
// character then stopped at each of them for GO_JAM_MS.
static void GpCheckPath()
{
	POINT3D Posi;
	Posi.x = lpCurPlayer->pX; Posi.y = lpCurPlayer->pY; Posi.z = lpCurPlayer->pZ;
	for ( int i=GpPathI; i<GpPathN; i++ ) {
		if ( GpWalks( &Posi, GpPathX[i], GpPathZ[i] ) ) continue;
		int x = Posi.x>>FLOATNS, z = Posi.z>>FLOATNS;
		if ( GpBadN>=GP_BAD_MAX || Posi.x==lpCurPlayer->pX && Posi.z==lpCurPlayer->pZ ) return;	// jammed right here: Go steps aside
		GpAddBad( x, z, GetRadian2D( x, z, GpPathX[i], GpPathZ[i] ) );
		GpBegin( GpGoalX, GpGoalZ );
		return;
	}
}

static void GpFinish( int c )
{
	int n = 0;
	for ( int k=c; k>=0 && n<GP_MAX_PATH; k=GpParent[k] ) n++;
	GpPathN = n;
	int i = n-1;
	for ( int k=c; k>=0 && i>=0; k=GpParent[k], i-- ) GpCellXZ( k, &GpPathX[i], &GpPathZ[i] );
	GpPathI = n>1 ? 1 : 0;
	GpActive = FALSE;
	dwGpLook = 0;
	GoBestDist = 0x7FFFFFFF;		// a new way to go: progress is measured along it from now
	GpCheckPath();
}

static const int GpDX[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
static const int GpDZ[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };

// Run the search for a few ms. Returns TRUE while still searching.
static int GpStep()
{
	if ( !GpActive ) return FALSE;
	double t0 = GpNowMs();
	// a third of the frame: on a slow device, with few frames, the search would take many seconds
	static double last = 0;
	double budget = ( t0-last )/3;
	if ( budget<GP_BUDGET_MS ) budget = GP_BUDGET_MS;
	if ( budget>GP_BUDGET_MAX ) budget = GP_BUDGET_MAX;
	last = t0;
	int done = 0;
	while ( 1 ) {
		if ( ( done&15 )==15 && GpNowMs()-t0 > budget ) return TRUE;
		if ( done>=2000 ) return TRUE;
		int c = GpPop();
		if ( c<0 || GpExpanded>40000 ) {
			if ( GpBestH>GP_CLOSE && GpCell==GP_CELL ) {
				GpWideX = GpGoalX; GpWideZ = GpGoalZ;
				GpBegin( GpGoalX, GpGoalZ );
				return TRUE;
			}
			// the gate itself is out of reach of the grid (it often sits just past the ground of
			// this map): go to the nearest place found, then straight on through the gate
			if ( GpBest!=GpStart && GpBestH < GpH( GpStart ) ) { GpFinish( GpBest ); return FALSE; }
			GpActive = FALSE; GpPathFailed = TRUE;	// no way found: walk straight / step aside
			return FALSE;
		}
		if ( GpState[c]==2 ) continue;
		GpState[c] = 2; GpExpanded++; done++;
		{ int h = GpH( c ); if ( h<GpBestH ) { GpBestH = h; GpBest = c; } }
		int cx = c%GP_SIZE, cz = c/GP_SIZE;
		if ( abs( cx-GpGoal%GP_SIZE )<=1 && abs( cz-GpGoal/GP_SIZE )<=1 ) { GpFinish( c ); return FALSE; }
		int x, z;
		if ( c==GpStart ) { x = GpStartX; z = GpStartZ; } else GpCellXZ( c, &x, &z );
		for ( int d=0; d<8; d++ ) {
			int nx = cx+GpDX[d], nz = cz+GpDZ[d];
			if ( nx<0 || nz<0 || nx>=GP_SIZE || nz>=GP_SIZE ) continue;
			int n = nz*GP_SIZE+nx;
			if ( GpState[n]==2 ) continue;
			int g = GpG[c] + ( d<4 ? 10 : 14 );
			if ( GpState[n]==1 && GpG[n]<=g ) continue;
			int tx, tz, ny;
			GpCellXZ( n, &tx, &tz );
			int len = (int)sqrt( (double)(tx-x)*(tx-x) + (double)(tz-z)*(tz-z) );
			if ( len>0 && !GpCanStep( x<<FLOATNS, GpY[c], z<<FLOATNS, GetRadian2D( x, z, tx, tz ), len<<FLOATNS, &ny ) ) continue;
			if ( len<=0 ) ny = GpY[c];
			GpG[n] = g; GpY[n] = ny; GpParent[n] = c; GpState[n] = 1;
			GpPush( n, g+GpH( n ) );
		}
	}
}

// Jammed: around the same place for GO_JAM_MS, whatever the path says (measuring along the path alone
// let the walk look for a new way and take the same one for ever).
#define GO_JAM_MS	4000
#define GO_JAM_NEAR	110
#define GO_JAM_MAX	10
static int   GoJamX, GoJamZ;
static DWORD dwGoJam = 0;			// 0 = no place measured yet
static int   GoJams = 0;

static void GoJamReset() { dwGoJam = 0; GoJams = 0; GpBadN = 0; }

// Which way to step aside when jammed: the turn from the wanted angle, nearest to it first, that really leads
// somewhere, walked in the steps of a running character (MoveAngle2), not in the longer ones of the search.
// Why: on the wall step near Ricarten's warehouse the search found a way that the character could not take, and
// the fixed turns to the back were blocked too, so a new player's first "Ir e cacar" ended there.
#define GO_FREE_STEPS	60
#define GO_FREE_ENOUGH	90
static int GoFreeTurn( int wish, int first )
{
	int best = 0, bestLen = -1;
	for ( int k=1; k<16; k++ ) {
		int turn = ( ( k+1 )>>1 )*( ANGLE_45>>1 );
		if ( ( k&1 )==first ) turn = -turn;
		POINT3D Posi;
		Posi.x = lpCurPlayer->pX; Posi.y = lpCurPlayer->pY; Posi.z = lpCurPlayer->pZ;
		for ( int i=0; i<GO_FREE_STEPS && GpWalkStep( &Posi, wish+turn ); i++ );
		int dx = ( Posi.x-lpCurPlayer->pX )>>FLOATNS, dz = ( Posi.z-lpCurPlayer->pZ )>>FLOATNS;
		int len = (int)sqrt( (double)dx*dx + (double)dz*dz );
		if ( len>bestLen ) { bestLen = len; best = turn; }
		if ( len>=GO_FREE_ENOUGH ) break;
	}
	return best;
}

static void GpReset()
{
	GpActive = FALSE; GpPathN = 0; GpPathI = 0; GpPathFailed = FALSE;
}

static int CurFieldIdx()
{
	if ( !lpCurPlayer || lpCurPlayer->OnStageField<0 || lpCurPlayer->OnStageField>1 ) return -1;
	sFIELD *f = StageField[ lpCurPlayer->OnStageField ];
	if ( !f ) return -1;
	int i = (int)( f - sField );
	return ( i>=0 && i<FIELD_MAX ) ? i : -1;
}

// How the character leaves the map it is on, set by GoRoute
#define GO_GATE		0		// walks past the border, at a gate
#define GO_WARP		1		// stands on a portal
#define GO_TRIP		2		// the free trip to a town of the Atlas
static int   GoKind = GO_GATE;
static int   GoNextField = -1;		// the map after this one
static int   GoTripRow = -1;		// GO_TRIP: its row (AtlasTrip)
static int   GoTripOnly = FALSE;	// got stuck here: leave only by the trip
static int   GoNoTrip = FALSE;		// the trip failed: on foot for the rest of the walk
static int   GoNeed = 0;			// level asked by the map that was refused
static int   GoLastIdx = -1;		// the map the walk is in
static int   GoCameFrom = -1;		// ...and the one before
static int   GoGateX, GoGateZ;		// the gate or portal of this map
static int   GoCross = 0;			// 1 straight on past the gate, 2 by the search, into the next map
static int   GoCrossX, GoCrossZ;
static DWORD dwGoCross = 0, dwGoWait = 0, dwGoTrip = 0, dwGoArrive = 0;
#define GO_CROSS_MS	1000
static int   GoCrossPX, GoCrossPZ;	// where it was when GoCrossLeft was set: moving on sets both again
static int   GoCrossBack = FALSE;	// going back to the gate, to try another heading from it
static int   GoCrossLeft = 0;		// ms without getting on until it steps aside
static int   GoCrossTry = 0;
extern int FieldLimitLevel_Table[];	// field.cpp
#ifdef PT_WEB
extern int TelePort_FieldNum[][3];	// HaPremiumItem.cpp
extern const int TelePort_FieldCount;
static int  AtlasTown( int i );
static int  AtlasWhyNot( int i );
static int  AtlasWhyWalk( int i );
static void AtlasTrip( int row );
#endif

static int FieldLevel( int i )
{
	return sField[i].LimitLevel>FieldLimitLevel_Table[i] ? sField[i].LimitLevel : FieldLimitLevel_Table[i];
}

#define GO_COST_MAP		10
#define GO_COST_TRIP	25			// worth it when it saves more than two maps
static int   GoCostTo[FIELD_MAX];
static short GoPrev[FIELD_MAX], GoHow[FIELD_MAX];		// how: 0.. gate, 100.. portal, 1000.. free trip

static void GoRelax( int f, sFIELD *lpNext, int cost, int how, int level )
{
	if ( !lpNext ) return;
	int n = (int)( lpNext-sField );
	if ( n<0 || n>=FIELD_MAX || GoCostTo[f]+cost>=GoCostTo[n] || ( level>=0 && FieldLevel( n )>level ) ) return;
	GoCostTo[n] = GoCostTo[f]+cost; GoPrev[n] = f; GoHow[n] = how;
}

// The cheapest way from one map to every other, by gates, portals and, from the map of now, free trips. level -1: whatever
// the levels of the maps.
static void GoSearch( int from, int to, int level )
{
	static BYTE done[FIELD_MAX];
	for ( int i=0; i<FIELD_MAX; i++ ) { GoCostTo[i] = 0x3FFFFFFF; GoPrev[i] = -1; done[i] = 0; }
	GoCostTo[from] = 0;
	while ( 1 ) {
		int f = -1;
		for ( int i=0; i<FIELD_MAX; i++ ) if ( !done[i] && GoCostTo[i]<0x3FFFFFFF && ( f<0 || GoCostTo[i]<GoCostTo[f] ) ) f = i;
		if ( f<0 || f==to ) return;
		done[f] = 1;
		sFIELD *p = &sField[f];
		{
			// Portals first: Pillai and Estrada do Vento touch only by one, and the gate between them in field.cpp is a
			// made-up place, far from both, there only so that the neighbour is loaded.
			for ( int w=0; w<p->WarpGateCount; w++ ) {
				sWARPGATE *lpWarp = &p->WarpGate[w];
				if ( lpWarp->SpecialEffect==2 || !lpWarp->OutGateCount || ( level>=0 && lpWarp->LimitLevel>level ) ) continue;	// 2: the towns' map of trips
				sFIELD *lpOut = lpWarp->OutGate[0].lpsField;
				int same = lpOut && lpOut!=p;
				for ( int o=1; o<lpWarp->OutGateCount; o++ ) if ( lpWarp->OutGate[o].lpsField!=lpOut ) same = FALSE;
				if ( same ) GoRelax( f, lpOut, GO_COST_MAP, 100+w, level );
			}
			for ( int g=0; g<p->GateCount; g++ ) GoRelax( f, p->FieldGate[g].lpsField, GO_COST_MAP, g, level );
		}
#ifdef PT_WEB
		if ( f==from && !GoSeek && !GoTouch && !GoNoTrip )
			for ( int i=0; i<TelePort_FieldCount; i++ )
				if ( AtlasTown( i ) && !AtlasWhyWalk( i ) ) GoRelax( f, &sField[ TelePort_FieldNum[i][1] ], GO_COST_TRIP, 1000+i, level );
#endif
	}
}

// How to leave field 'from' on the way to field 'to': GoKind, GoNextField and the place of the gate or portal.
// Returns the number of maps to cross, 0 when already there, -1 when there is no way, -2 when only the character's
// level is in the way (GoNeed).
static int GoRoute( int from, int to, int *lpX, int *lpZ )
{
	if ( from<0 || to<0 ) return -1;
	if ( from==to ) return 0;
#ifdef PT_WEB
	if ( GoTripOnly ) {		// the town from where the way on foot is the shortest; it may well come back through this map
		int best = -1, bestCost = 0x3FFFFFFF, keep = GoNoTrip;
		GoNoTrip = TRUE;
		for ( int i=0; i<TelePort_FieldCount; i++ ) {
			if ( !AtlasTown( i ) || AtlasWhyWalk( i ) ) continue;
			GoSearch( TelePort_FieldNum[i][1], to, lpCurPlayer->smCharInfo.Level );
			if ( GoCostTo[to]<bestCost ) { best = i; bestCost = GoCostTo[to]; }
		}
		GoNoTrip = keep;
		if ( best<0 ) return -1;
		GoKind = GO_TRIP; GoTripRow = best; GoNextField = TelePort_FieldNum[best][1]; *lpX = *lpZ = -1-best;
		return bestCost/GO_COST_MAP+1;
	}
#endif
	GoSearch( from, to, lpCurPlayer->smCharInfo.Level );
	if ( GoPrev[to]<0 ) {
		GoSearch( from, to, -1 );
		if ( GoPrev[to]<0 ) return -1;
		GoNeed = 0;
		for ( int cur=to; cur!=from; cur=GoPrev[cur] ) {
			int need = FieldLevel( cur );
			if ( GoHow[cur]>=100 && GoHow[cur]<1000 && sField[GoPrev[cur]].WarpGate[GoHow[cur]-100].LimitLevel>need ) need = sField[GoPrev[cur]].WarpGate[GoHow[cur]-100].LimitLevel;
			if ( need>GoNeed ) GoNeed = need;
		}
		return GoNeed>=1000 ? -1 : -2;		// 1000: closed to players
	}
	int steps = 1, cur = to;
	while ( GoPrev[cur]!=from ) { cur = GoPrev[cur]; steps++; }
	int how = GoHow[cur];
	GoNextField = cur;
	if ( how>=1000 ) { GoKind = GO_TRIP; GoTripRow = how-1000; *lpX = *lpZ = -1-GoTripRow; }
	else if ( how>=100 ) { GoKind = GO_WARP; *lpX = sField[from].WarpGate[how-100].x>>FLOATNS; *lpZ = sField[from].WarpGate[how-100].z>>FLOATNS; }
	else { GoKind = GO_GATE; *lpX = sField[from].FieldGate[how].x; *lpZ = sField[from].FieldGate[how].z; }
	return steps;
}

static void GoReport( const char *szState )
{
#ifdef PT_WEB
	EM_ASM( { var f = Module['ptGoToChanged']; var o = {}; o.state = UTF8ToString( $0 ); o.target = $1; o.hunt = $2; o.need = $3; Module['ptGoTo'] = o; if ( f ) try { f( Module['ptGoTo'] ); } catch ( e ) {} },
		szState, GoTarget, GoHunt ? 1 : 0, GoNeed );
#endif
}

static void GoStop( const char *szState )
{
	if ( GoTarget<0 ) return;
	if ( lpCurPlayer ) lpCurPlayer->MoveFlag = FALSE;
	GpReset();
	GoTaken = !strcmp( szState, "stopped" ) || !strcmp( szState, "dead" );
	if ( !GoTouch && !GoSeek ) GoReport( szState );
	GoTarget = -1;
	GoPoint = FALSE;
	if ( GoSeek ) {
		GoSeek = GoSeekWall = FALSE;
		if ( lpSeekFor && ( !strcmp( szState, "stuck" ) || !strcmp( szState, "noroute" ) ) ) Ignore( lpSeekFor, dwSeekSerial, SeekIsLoot ? 60000 : 30000 );
		lpSeekFor = 0;
	}
}

static void SeekStop() { if ( GoSeek ) GoStop( "stopped" ); }

// Stuck for good: once in each walk it goes back to a town by the free trip and starts again from there.
static void GoGiveUp()
{
	int idx = CurFieldIdx();
	if ( !GoSeek && !GoTouch && !GoTripOnly && !GoNoTrip && idx>=0 && idx!=GoTarget ) {
		GoTripOnly = GoNoTrip = TRUE;			// this one only
		dwGoWait = 0;
		GoHaveNext = FALSE; dwGoRoute = 0; GoStuck = 0; dwGoSide = 0; GoCross = 0;
		GpReset(); GoJamReset();
		return;
	}
	GoStop( "stuck" );
}

// Module.ptField.near: the map files of the maps its gates lead to and of their moving pieces, which the page downloads ahead (site preload.js)
static void FieldReport( int idx )
{
	if ( idx<0 || !lpCurPlayer ) return;
#ifdef PT_WEB
	EM_ASM( { Module['ptFieldNear'] = Array(); } );
	for ( int g=0; g<sField[idx].GateCount; g++ )
		if ( sFIELD *lpNear = sField[idx].FieldGate[g].lpsField ) {
			EM_ASM( { var n = UTF8ToString( $0 ); var a = Module['ptFieldNear']; if ( a.indexOf( n )<0 ) a.push( n ); }, lpNear->szName );
			for ( int s=0; s<lpNear->StgObjCount; s++ )		// its moving pieces, each a file of its own
				EM_ASM( { var a = Module['ptFieldNear']; var n = UTF8ToString( $0 ); if ( a.indexOf( n )<0 ) a.push( n ); }, lpNear->lpStageObjectName[s] );
		}
	EM_ASM( { var o = {}; o.idx = $0; o.name = UTF8ToString( $1 ); o.village = $2; o.level = $3; o.player = UTF8ToString( $4 ); o.walking = $5; o.near = Module['ptFieldNear'];
		Module['ptField'] = o; var f = Module['ptFieldChanged']; if ( f ) try { f( o ); } catch ( e ) {} },
		idx, sField[idx].szName, sField[idx].State==FIELD_STATE_VILLAGE ? 1 : 0, lpCurPlayer->smCharInfo.Level, lpCurPlayer->smCharInfo.szName, GoTarget>=0 && !GoSeek ? 1 : 0 );
#endif
}

// Is there ground of that map under the character?
static int GoGround( int field )
{
	for ( int s=0; s<2; s++ )
		if ( smGameStage[s] && StageField[s]==&sField[field] && lpCurPlayer->Pattern &&
			smGameStage[s]->GetFloorHeight( lpCurPlayer->pX, lpCurPlayer->pY, lpCurPlayer->pZ, lpCurPlayer->Pattern->SizeHeight )!=CLIP_OUT ) return TRUE;
	return FALSE;
}

// The map of the walk. At a border two maps lie one over the other (a whole bridge, from the Jardim da Liberdade to the
// Refugio dos Ancioes) and the game goes from one to the other and back: once in the new one the walk stays in it.
static int GoField()
{
	int idx = CurFieldIdx();
	if ( idx>=0 && GoLastIdx>=0 && idx!=GoLastIdx && idx==GoCameFrom && GoGround( GoLastIdx ) ) return GoLastIdx;
	if ( idx>=0 && idx!=GoLastIdx ) { GoCameFrom = GoLastIdx; GoLastIdx = idx; GoTripOnly = FALSE; dwGoRoute = 0; }
	return idx;
}

static void HuntHere();
static void GoTo_Frame()
{
	if ( !lpCurPlayer || GameMode!=2 || !lpCurPlayer->MotionInfo ) return;

	int idx = CurFieldIdx();
	if ( idx>=0 && idx!=LastFieldIdx ) { LastFieldIdx = idx; FieldReport( idx ); }

	if ( GoTarget<0 ) return;

	// the player clicks the game (a new click, not the one that started the walk): they take over
	if ( !MouseButton[0] && !MouseButton[1] ) GoMouseUp = TRUE;
	else if ( GoMouseUp ) { GoStop( "stopped" ); return; }

	int state = lpCurPlayer->MotionInfo->State;
	if ( state==CHRMOTION_STATE_DEAD ) { GoStop( "dead" ); return; }		// (Life[0] is kept scrambled: not a test)
	int px = lpCurPlayer->pX>>FLOATNS, pz = lpCurPlayer->pZ>>FLOATNS;
	idx = GoField();
	int onPoint = GoPoint && idx==GoTarget;		// on the map: the walk goes on, to the point
	if ( onPoint ) {
		int ddx = GoPointX-px, ddz = GoPointZ-pz;
		if ( abs( ddx )<GoPointNear && abs( ddz )<GoPointNear ) onPoint = FALSE;
	}
	// in the next map, but the one before is still under it: straight on, until it is only in this one
	int entering = GoCross==1 && GoHaveNext && idx==GoNextField && GoCameFrom>=0 && abs( GoGateX-px )<600 && abs( GoGateZ-pz )<600 && GoGround( GoCameFrom );
	if ( !entering ) dwGoArrive = 0;
	else {
		if ( !dwGoArrive ) dwGoArrive = dwPlayTime|1;
		if ( dwPlayTime-dwGoArrive>8000 ) entering = FALSE;
		else onPoint = FALSE;
	}
	if ( idx==GoTarget && !onPoint && !entering ) {
		int hunt = GoHunt;
		GoStop( "arrived" );
		if ( hunt && sField[idx].State!=FIELD_STATE_VILLAGE ) HuntHere();
		return;
	}
	if ( !GoSeek && !GoTouch ) DrinkWhenLow( state );
	if ( lpCurPlayer->PlayStunCount || state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_EAT ) return;
	if ( idx<0 ) return;						// between two maps

	if ( !entering && dwGoRoute<dwPlayTime ) {
		dwGoRoute = dwPlayTime + 1000;
		int x, z;
		int r = 1;
		if ( onPoint ) { x = GoPointX; z = GoPointZ; GoKind = GO_GATE; }
		else r = GoRoute( idx, GoTarget, &x, &z );
		if ( r==-2 ) { GoStop( "level" ); return; }
		if ( r<0 && GoTripOnly ) {					// in a fight there is no trip: a moment of calm may come
			lpCurPlayer->MoveFlag = FALSE;
			if ( !dwGoWait ) dwGoWait = dwPlayTime|1;
			if ( dwPlayTime-dwGoWait>30000 ) GoStop( "stuck" );
			return;
		}
		if ( r<0 ) { GoStop( "noroute" ); return; }
		if ( !GoHaveNext || x!=GoGateX || z!=GoGateZ ) {
			GoLegX = px; GoLegZ = pz; GoGateX = x; GoGateZ = z; GoCross = 0; dwGoWait = 0;
			GoNextX = x; GoNextZ = z; GoHaveNext = TRUE; GoBestDist = 0x7FFFFFFF; GoStuck = 0; dwGoCheck = dwPlayTime + 4000;
			GpReset();
			GoJamReset();
			GpBegin( GoNextX, GoNextZ );
		}
	}
	if ( !GoHaveNext ) return;
#ifdef PT_WEB
	if ( GoKind==GO_TRIP ) {					// the free trip to a town
		lpCurPlayer->MoveFlag = FALSE;
		if ( !dwGoWait ) dwGoWait = dwPlayTime|1;
		if ( dwPlayTime-dwGoWait>15000 ) {
			if ( GoTripOnly ) { GoStop( "stuck" ); return; }
			GoNoTrip = TRUE; dwGoWait = 0; dwGoRoute = 0;
			return;
		}
		if ( dwGoTrip<dwPlayTime ) { dwGoTrip = dwPlayTime+4000; AtlasTrip( GoTripRow ); }
		return;
	}
#endif
	if ( GoKind==GO_WARP && abs( GoGateX-px )<12 && abs( GoGateZ-pz )<12 ) {
		// on the portal: it takes the character by itself, up to 3 s after the last one did (sFIELD::CheckWarpGate)
		lpCurPlayer->MoveFlag = FALSE;
		if ( !dwGoWait ) dwGoWait = dwPlayTime|1;
		if ( dwPlayTime-dwGoWait>20000 ) GoGiveUp();
		return;
	}
	if ( GoCross && GoNextField>=0 && StageField[0]!=&sField[GoNextField] && StageField[1]!=&sField[GoNextField] ) {
		// the next map is still coming (a slow connection): there is no ground to walk on yet
		lpCurPlayer->MoveFlag = FALSE;
		dwGoJam = 0; dwGoCheck = dwPlayTime+3000;
		if ( !dwGoWait ) dwGoWait = dwPlayTime|1;
		if ( dwPlayTime-dwGoWait>90000 ) GoGiveUp();
		return;
	}

	GpStep();
	if ( GpActive && GpPathN==0 && dwGoSide<=dwPlayTime ) {
		// wait for the way instead of walking straight to the gate: straight ahead there may be a cliff. A new
		// character of Pillai fell from the town to the foot of its rock, and there is no way back from there.
		lpCurPlayer->MoveFlag = FALSE;
		dwGoCheck = dwPlayTime + 3000; dwGoJam = 0;
		return;
	}

	// where to walk now: the next waypoint of the path, or straight to the gate
	int wx = GoNextX, wz = GoNextZ;
	if ( GpPathN>0 ) {
		// reached a waypoint: on to the next
		while ( GpPathI<GpPathN ) {
			int ddx = GpPathX[GpPathI]-px, ddz = GpPathZ[GpPathI]-pz;
			if ( ddx*ddx+ddz*ddz > GP_NEAR*GP_NEAR ) break;
			GpPathI++;
		}
		// waypoints in plain view are skipped: the walk goes straight to the farthest one it can
		if ( dwGpLook<dwPlayTime && GpPathI<GpPathN-1 ) {
			dwGpLook = dwPlayTime + 300;
			int last = GpPathI+8 < GpPathN-1 ? GpPathI+8 : GpPathN-1;
			for ( int k=last; k>GpPathI; k-- ) {
				POINT3D Posi;
				Posi.x = lpCurPlayer->pX; Posi.y = lpCurPlayer->pY; Posi.z = lpCurPlayer->pZ;
				if ( GpWalks( &Posi, GpPathX[k], GpPathZ[k] ) ) { GpPathI = k; break; }
			}
		}
		if ( GpPathI<GpPathN ) { wx = GpPathX[GpPathI]; wz = GpPathZ[GpPathI]; }
		else if ( GpPartial ) { GpBegin( GoNextX, GoNextZ ); }		// end of a partial path: look further
		// else: the path is done, the gate is just ahead: walk straight on through it
	}

	// At the gate: straight on, past it, until the next map takes over. The border is not always at the gate: on the bridge
	// from the Jardim da Liberdade to the Refugio dos Ancioes it is more than 160 units further, and the walk, which only
	// went on while nearer than that, turned round to the gate for ever. Straight on into a wall: then by the search, to
	// the nearest place of the next map where its monsters start.
	if ( !onPoint && GoKind==GO_GATE ) {
		int ax = GoGateX-px, az = GoGateZ-pz;
		int away = (int)sqrt( (double)ax*ax + (double)az*az );
		if ( !GoCross && away<160 ) {
			int lx = ax, lz = az, ll = away;
			if ( ll<40 ) { lx = GoGateX-GoLegX; lz = GoGateZ-GoLegZ; ll = (int)sqrt( (double)lx*lx + (double)lz*lz ); }
			if ( ll>0 ) { GoCross = 1; GoCrossX = GoGateX+lx*700/ll; GoCrossZ = GoGateZ+lz*700/ll; GoCrossLeft = GO_CROSS_MS; GoCrossTry = 0; GoCrossBack = FALSE; GoCrossPX = px; GoCrossPZ = pz; GpReset(); GoJamReset(); }
		}
		if ( GoCross==1 ) {
			if ( GoCrossBack && ( away<60 || GoCrossLeft<=0 ) ) {
				GoCrossBack = FALSE; GoCrossLeft = GO_CROSS_MS; GoCrossPX = px; GoCrossPZ = pz;
			}
			wx = GoCrossBack ? GoGateX : GoCrossX; wz = GoCrossBack ? GoGateZ : GoCrossZ;
			if ( abs( px-GoCrossPX )+abs( pz-GoCrossPZ )>60 ) { GoCrossLeft = GO_CROSS_MS; GoCrossPX = px; GoCrossPZ = pz; }
			int step = (int)( dwPlayTime-dwGoCross );
			GoCrossLeft -= step>100 ? 100 : step;		// the next map loads here, and that long frame is not the character's
			dwGoCross = dwPlayTime;
			int blocked = GoCrossLeft<=0;
			if ( blocked && GoCrossTry>=2 && GoCrossTry<10 ) {
				// Not a parapet: the passage is at another angle. Reached from the west, the gate from the Castelo dos
				// Perdidos to the Vila Ruinen left the character at a wall. From the gate again, 25 degrees more to each side.
				int k = GoCrossTry-1;
				double a = ( k&1 ? 1 : -1 )*k*25*3.14159265/180;	// each from the last one: 25, -25, 50, -50...
				double dx = GoCrossX-GoGateX, dz = GoCrossZ-GoGateZ;
				GoCrossX = GoGateX+(int)( dx*cos( a )-dz*sin( a ) );
				GoCrossZ = GoGateZ+(int)( dx*sin( a )+dz*cos( a ) );
				GoCrossBack = TRUE;
				GoCrossTry++; GoCrossLeft = GO_CROSS_MS; blocked = FALSE;
			}
			else if ( blocked && GoCrossTry<2 ) {			// a parapet: along it
				GoSideAngle = GoFreeTurn( GetRadian2D( px, pz, wx, wz ), GoCrossTry&1 );
				dwGoSide = dwPlayTime+700;
				GoCrossTry++; GoCrossLeft = GO_CROSS_MS; blocked = FALSE;
			}
			if ( blocked || away>600 ) {
				GoCross = 2;
				sFIELD *n = &sField[GoNextField];
				GoNextX = n->cX; GoNextZ = n->cZ;
				double best = 0;
				for ( int i=0; i<n->StartPointCnt; i++ ) {
					double cx = n->StartPoint[i].x-GoGateX, cz = n->StartPoint[i].y-GoGateZ, d = cx*cx+cz*cz;
					if ( i && d>=best ) continue;
					best = d; GoNextX = n->StartPoint[i].x; GoNextZ = n->StartPoint[i].y;
				}
				GoStuck = 0; dwGoCheck = dwPlayTime+3000; GpReset(); GoJamReset();
				GpBegin( GoNextX, GoNextZ );
				return;
			}
			dwGoJam = 0; dwGoCheck = dwPlayTime+3000; GoStuck = 0;		// its own time limit above
		}
	}

	if ( !dwGoJam || abs( px-GoJamX )>GO_JAM_NEAR || abs( pz-GoJamZ )>GO_JAM_NEAR ) {
		GoJamX = px; GoJamZ = pz; dwGoJam = dwPlayTime + GO_JAM_MS;
	}
	else if ( dwGoJam<dwPlayTime ) {
		if ( ++GoJams>GO_JAM_MAX ) { GoGiveUp(); return; }
		int a = GetRadian2D( px, pz, wx, wz );
		GpAddBad( px, pz, a );
		// out of here, then the new way
		GoSideAngle = GoFreeTurn( a, GoJams&1 );
		dwGoSide = dwPlayTime + 500 + ( GoJams%4 )*250;
		dwGoJam = dwPlayTime + GO_JAM_MS;
		GpReset();
		GpBegin( GoNextX, GoNextZ );
		return;
	}

	// progress check: towards the waypoint (or gate) walked to
	int dx = wx-px, dz = wz-pz;
	int dist = (int)sqrt( (double)dx*dx + (double)dz*dz );
	int gdx = GoNextX-px, gdz = GoNextZ-pz;
	int gdist = (int)sqrt( (double)gdx*gdx + (double)gdz*gdz );
	int prog = GpPathN>0 && GpPathI<GpPathN ? ( GpPathN-GpPathI )*GpCell*2 + dist : ( gdist<160 ? 160+dist : gdist );
	if ( prog<GoBestDist-24 ) {
		if ( GoBestDist!=0x7FFFFFFF ) GoStuck = 0;		// (a fresh measure after a new path is not progress)
		GoBestDist = prog; dwGoCheck = dwPlayTime + 3000;
	}
	else if ( dwGoCheck<dwPlayTime ) {
		GoStuck++;
		if ( GoStuck>5 ) { GoGiveUp(); return; }
		if ( !GpActive && GoStuck<=3 ) {
			// off the path (pushed by a monster, a player...): look for a way again from here
			GpReset();
			GpBegin( GoNextX, GoNextZ );
		}
		else {
			// no path: step aside, alternately left and right, a little longer each time
			GoSideAngle = GoFreeTurn( GetRadian2D( px, pz, wx, wz ), GoStuck&1 );
			dwGoSide = dwPlayTime + 700 + GoStuck*300;
		}
		dwGoCheck = dwPlayTime + 3000;
		GoBestDist = prog;
	}

	MsTraceMode = FALSE;
	lpCharMsTrace = 0;
	lpMsTraceItem = 0;
	int angle = GetRadian2D( px, pz, wx, wz );
	if ( dwGoSide>dwPlayTime ) angle = ( angle + GoSideAngle ) & ANGCLIP;
	lpCurPlayer->Angle.y = angle;
	lpCurPlayer->MoveFlag = TRUE;
	// Monsters and people are walls for a character (CheckOtherPlayPosi), and the search does not know them: on a narrow
	// way one standing there held the whole trip. This lets it through, as the game does with two that already overlap.
	lpCurPlayer->OverLapPosi = TRUE;
	AutoCameraFlag = TRUE;
}

static void GoBegin()
{
	GoHaveNext = FALSE; dwGoRoute = 0; GoStuck = 0; dwGoSide = 0; GoMouseUp = FALSE;
	GoCross = 0; GoTripOnly = GoNoTrip = FALSE; GoLastIdx = GoCameFrom = -1; dwGoWait = 0; dwGoTrip = 0; dwGoArrive = 0; GoSeek = GoSeekWall = FALSE; lpSeekFor = 0;
	GpReset(); GoJamReset();
}

// Is there a wall on the straight way there?
static int SeekWalled( int x, int z )
{
	POINT3D Posi;
	Posi.x = lpCurPlayer->pX; Posi.y = lpCurPlayer->pY; Posi.z = lpCurPlayer->pZ;
	return !GpWalks( &Posi, x, z );
}

// The hunt walks by itself to a place of this map; it stays on, and the page is not told.
static int SeekWalk( int x, int z, int reach )
{
	int idx = CurFieldIdx();
	if ( idx<0 || GoTarget>=0 ) return FALSE;
	if ( abs( ( lpCurPlayer->pX>>FLOATNS )-x )<reach && abs( ( lpCurPlayer->pZ>>FLOATNS )-z )<reach ) return FALSE;
	GoTarget = idx; GoHunt = FALSE; GoTouch = FALSE;
	GoPoint = TRUE; GoPointX = x; GoPointZ = z; GoPointNear = reach;
	GoBegin();
	GoSeek = TRUE;
	return TRUE;
}

// Arrived: the monsters may be far from the gate, so it looks for them at once.
static void HuntHere()
{
	AutoHunt_Set( TRUE );
	dwSeekIdle = ( dwPlayTime-SEEK_IDLE )|1; dwSeekAsk = 0;
}

#ifdef PT_WEB
// Walk to sField[field]; hunt: turn the auto hunt on when there. Returns the number of maps to
// cross, 0 when already there, -1 when there is no way, -2 when the character is below the level of a map (PtWeb_GoNeed).
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_GoToField( int field, int hunt )
{
	if ( !lpCurPlayer || GameMode!=2 || field<0 || field>=FIELD_MAX ) return -1;
	int x, z, idx = CurFieldIdx();
	int r = GoRoute( idx, field, &x, &z );
	if ( r<0 ) return r;
	if ( r==0 ) { if ( hunt && sField[field].State!=FIELD_STATE_VILLAGE ) HuntHere(); return 0; }
	if ( AutoHunt.On ) AutoHunt_Set( FALSE );
	GoTarget = field; GoHunt = hunt ? TRUE : FALSE; GoPoint = FALSE; GoTouch = FALSE;
	GoBegin();
	GoReport( "walking" );
	return r;
}

// The same, but on to a point of that map (map units): the boss of a Grande Cacada (site cacadas.js).
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_GoToPoint( int field, int px, int pz, int hunt )
{
	if ( !lpCurPlayer || GameMode!=2 || field<0 || field>=FIELD_MAX ) return -1;
	int x, z, r = GoRoute( CurFieldIdx(), field, &x, &z );
	if ( r<0 ) return r;
	if ( AutoHunt.On ) AutoHunt_Set( FALSE );
	GoTarget = field; GoHunt = hunt ? TRUE : FALSE;
	GoPoint = TRUE; GoPointX = px; GoPointZ = pz; GoPointNear = GO_POINT_NEAR; GoTouch = FALSE;
	GoBegin();
	GoReport( "walking" );
	return r;
}

// The same to something near on this map (Touch_Frame), quietly.
static void GoToTouch( int px, int pz )
{
	if ( AutoHunt.On ) AutoHunt_Set( FALSE );
	if ( GoTarget>=0 && !GoTouch ) GoStop( "stopped" );
	GoTarget = CurFieldIdx(); GoHunt = FALSE; GoTouch = TRUE; GoTaken = FALSE;
	GoPoint = TRUE; GoPointX = px; GoPointZ = pz; GoPointNear = 90;
	GoBegin();
}

// A cross on the minimap: where a boss is (kind 2) or will be born (kind 1); kind 0 takes it away. The page sets
// them from the server's lines (site cacadas.js), DrawMapMarks in playsub.cpp draws them.
sMAPMARK MapMarks[MAPMARK_MAX];
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_MapMark( int i, int field, int x, int z, int kind )
{
	if ( i<0 || i>=MAPMARK_MAX ) return;
	MapMarks[i].field = field; MapMarks[i].x = x; MapMarks[i].z = z; MapMarks[i].kind = kind;
}

// How far the character is from mark i, in map units; -1 = no such mark on this map.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_MapMarkDist( int i )
{
	if ( i<0 || i>=MAPMARK_MAX || !MapMarks[i].kind || !lpCurPlayer || GameMode!=2 || MapMarks[i].field!=CurFieldIdx() ) return -1;
	double x = MapMarks[i].x-(lpCurPlayer->pX>>FLOATNS), z = MapMarks[i].z-(lpCurPlayer->pZ>>FLOATNS);
	return (int)sqrt( x*x+z*z );
}

// The level asked by the map that was refused (-2 above, "level"). A page that finds this function also knows that the
// game itself looks for the monsters on arrival, and that a hunt left without them goes on to the next ones.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_GoNeed() { return GoNeed; }

// Module.ptGoRoutes[field] = maps to cross to get there, 0 here, -1 no way, -2 level: the list of "Onde cacar".
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_GoRoutes()
{
	EM_ASM( { Module['ptGoRoutes'] = Array(); } );
	if ( !lpCurPlayer || GameMode!=2 ) return;
	int idx = CurFieldIdx(), x, z, kind = GoKind, next = GoNextField, row = GoTripRow, need = GoNeed;
	for ( int i=0; i<FIELD_MAX; i++ )
		if ( sField[i].szName[0] ) EM_ASM( { Module['ptGoRoutes'][$0] = $1; }, i, GoRoute( idx, i, &x, &z ) );
	GoKind = kind; GoNextField = next; GoTripRow = row; GoNeed = need;
}

// Debug: Module.ptGoDebug = what the walk is doing.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_GoDebug()
{
	int px = lpCurPlayer ? lpCurPlayer->pX>>FLOATNS : 0, pz = lpCurPlayer ? lpCurPlayer->pZ>>FLOATNS : 0;
	EM_ASM( { var a = []; a.push( $0 ); a.push( $1 ); a.push( $2 ); a.push( $3 ); a.push( $4 ); a.push( $5 ); a.push( $6 ); a.push( $7 ); a.push( $8 ); a.push( $9 ); a.push( $10 ); a.push( $11 ); a.push( $12 ); Module['ptGoDebug'] = a; },
		px, pz, GoNextX, GoNextZ, GpActive, GpPathN, GpPathI, GpExpanded, GpPathFailed, GoStuck, GpPartial,
		lpCurPlayer ? (int)lpCurPlayer->smCharInfo.Life[0] : -1, lpCurPlayer && lpCurPlayer->MotionInfo ? lpCurPlayer->MotionInfo->State : -1 );
}

// Stop walking (the player clicked or pressed a key: site guia.js).
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_GoToStop()
{
	GoStop( "stopped" );
}

// Every map's file name, Module.ptFields[index], and the map now (Module.ptField).
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Fields()
{
	EM_ASM( { Module['ptFields'] = []; } );
	for ( int i=0; i<FIELD_MAX; i++ ) {
		if ( !sField[i].szName[0] ) continue;
		EM_ASM( { Module['ptFields'][$0] = UTF8ToString( $1 ); }, i, sField[i].szName );
	}
	FieldReport( CurFieldIdx() );
}
#endif


#ifdef PT_WEB
// The page's quest book (site missoes-jogo.js): how far the character is in the game's own rank-up
// and level quests. Module.ptQuests = { rank, level, log, active: [code, state, ...] }:
//   rank   = sinChar->ChangeJob (0 first rank ... 4 fifth rank);
//   log    = sinQuest_levelLog (bits QUESTBIT_LEVEL_30 = 1, _55 = 2, _70 = 4, _80 = 8, _85 = 16, _90 = 32, _80_2 = 64, _90_2 = 128);
//   active = pairs "quest code, its state" of every quest the character has under way.
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_Quests()
{
	if ( !lpCurPlayer || GameMode!=2 || !sinChar ) return;
	EM_ASM( { var o = {}; o.rank = $0; o.level = $1; o.log = $2; o.active = []; Module['ptQuests'] = o; },
		sinChar->ChangeJob, sinChar->Level, (int)sinQuest_levelLog );
	sQUEST_CHANGEJOB3 *list[] = { &sinQuest_ChangeJob3, &sinQuest_ChangeJob4, &sinQuest_ChangeJob5, &sinQuest_Level30, &sinQuest_Level55,
		&sinQuest_Level55_2, &sinQuest_Level70, &sinQuest_Level80, &sinQuest_Level85, &sinQuest_Level90, &sinQuest_Level80_2, &sinQuest_Level90_2 };
	for ( int i=0; i<(int)( sizeof(list)/sizeof(list[0]) ); i++ )
		if ( list[i]->CODE ) EM_ASM( { Module['ptQuests'].active.push( $0, $1 ); }, (int)list[i]->CODE, list[i]->State );
	sQUEST_CHANGEJOB *job2[] = { &sinQuest_ChangeJob, &sinQuest_ChangeJob2 };
	for ( int i=0; i<2; i++ )
		if ( job2[i]->CODE ) EM_ASM( { Module['ptQuests'].active.push( $0, $1 ); }, (int)job2[i]->CODE, job2[i]->State );
	EM_ASM( { var f = Module['ptQuestsChanged']; if ( f ) try { f( Module['ptQuests'] ); } catch ( e ) {} } );
}

// ---------------------------------------------------------------------------------------------------------------
// More for a finger (celular.md): items on the ground, the townspeople near, the Teleport Core's list, status points.
// The page only asks. What it asks for is done in the next step of the game (Touch_Frame) by the same code a click
// runs, so levels, prices, blocks and the server's checks stay the game's own.
// ---------------------------------------------------------------------------------------------------------------
int PtGroundNames = 0;		// Winmain.cpp: the names of the items on the ground, as with the key A held

static int  TouchWarp = -1;					// 0.. a destination, 100 the castle, 200 close, 300.. the Teleport Core's
static int  TouchStat = 0, TouchStatLeft = 0;
static int  TouchItem = -1; static DWORD dwTouchItemCode = 0;
static DWORD dwTouchNpc = 0;
static int  TouchWalk = FALSE;				// on the way to it, around the walls

static int TouchReady() { return lpCurPlayer && GameMode==2 && sinChar && lpCurPlayer->MotionInfo && sinGetLife()>0; }		// Life[0] is kept scrambled

static int TouchDist( int x , int z )
{
	double dx = ( x-lpCurPlayer->pX )>>FLOATNS , dz = ( z-lpCurPlayer->pZ )>>FLOATNS;
	return (int)sqrt( dx*dx+dz*dz );
}

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_GroundNames( int on ) { PtGroundNames = on ? 1 : 0; }

// Module.ptGround = [{ id, code, name, dist }], as they lie; the page sorts them. How many.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Ground( int range )
{
	int n = 0;
	EM_ASM( { Module['ptGround'] = Array(); } );
	if ( !TouchReady() ) return 0;
	for ( int i=0; i<DISP_ITEM_MAX; i++ ) {
		if ( !scItems[i].Flag || !scItems[i].ItemCode ) continue;
		int dist = TouchDist( scItems[i].pX , scItems[i].pZ );
		if ( dist>range ) continue;
		EM_ASM( {
			var s = ''; for ( var p = $2; HEAPU8[p]; p++ ) s += String.fromCharCode( HEAPU8[p] );
			var o = {}; o.id = $0; o.code = $1>>>0; o.name = s; o.dist = $3;
			Module['ptGround'].push( o );
		} , i , scItems[i].ItemCode , scItems[i].szName , dist );
		n++;
	}
	return n;
}

// Goes there and picks it up, as a click on it. id and code of PtWeb_Ground. FALSE: it is gone.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_GroundPick( int id , int code )
{
	if ( !TouchReady() || id<0 || id>=DISP_ITEM_MAX || !code || !scItems[id].Flag || scItems[id].ItemCode!=code ) return FALSE;
	TouchItem = id; dwTouchItemCode = (DWORD)code; dwTouchNpc = 0; TouchWalk = FALSE;
	return TRUE;
}

// Module.ptNpcs = [{ id, name, dist, x, z }]: the townspeople the game knows of now, those near the character.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Npcs()
{
	int n = 0;
	EM_ASM( { Module['ptNpcs'] = Array(); } );
	if ( !TouchReady() ) return 0;
	for ( int i=0; i<OTHER_PLAYER_MAX; i++ ) {
		smCHAR *c = &chrOtherPlayer[i];
		if ( !c->Flag || c->smCharInfo.State!=smCHAR_STATE_NPC || !c->smCharInfo.szName[0] ) continue;
		EM_ASM( {
			var s = ''; for ( var p = $1; HEAPU8[p]; p++ ) s += String.fromCharCode( HEAPU8[p] );
			var o = {}; o.id = $0>>>0; o.name = s; o.dist = $2; o.x = $3; o.z = $4;
			Module['ptNpcs'].push( o );
		} , c->dwObjectSerial , c->smCharInfo.szName , TouchDist( c->pX , c->pZ ) , c->pX>>FLOATNS , c->pZ>>FLOATNS );
		n++;
	}
	return n;
}

static smCHAR *TouchNpcOf( DWORD id )
{
	for ( int i=0; id && i<OTHER_PLAYER_MAX; i++ )
		if ( chrOtherPlayer[i].Flag && chrOtherPlayer[i].dwObjectSerial==id && chrOtherPlayer[i].smCharInfo.State==smCHAR_STATE_NPC ) return &chrOtherPlayer[i];
	return 0;
}

// Goes to one of them and talks, as a click on it.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_NpcTalk( int id )
{
	if ( !TouchReady() || !TouchNpcOf( (DWORD)id ) ) return FALSE;
	dwTouchNpc = (DWORD)id; TouchItem = -1; TouchWalk = FALSE;
	return TRUE;
}

static int TouchHere( int code ) { return lpCurPlayer->OnStageField>=0 && StageField[ lpCurPlayer->OnStageField ]->FieldCode==code; }

static int TouchWarpCost()
{
	int i = sSinWarpGate.GateUseIndex-4;
	if ( i<0 || i>=6 ) return 0;
	return WarpGateUseCost[i]+( WarpGateUseCost[i]*cSinSiege.GetTaxRate() )/100;
}

static void TouchWarpRow( int id , const char *szName , int level , int cost , int here , int field = -1 )
{
	EM_ASM( {
		var s = ''; for ( var p = $1; HEAPU8[p]; p++ ) s += String.fromCharCode( HEAPU8[p] );
		var o = {}; o.id = $0; o.name = s.trim(); o.level = $2; o.cost = $3; o.here = $4; o.ok = $5; o.field = $6;
		Module['ptWarps'].push( o );
	} , id , szName , level , cost , here , sinChar->Level>=level && sinChar->Money>=cost ? 1 : 0 , field );
}

// The item Teleport Core opens another window, with pages of maps (sinHelp.cpp). Its rows have the ids from 300 on, no
// name and the number of the map in "field": the page knows the names in Portuguese.
extern int TelePort_FieldNum[][3];			// HaPremiumItem.cpp: line of the pages, map, level
extern const int TelePort_FieldCount;
#define TOUCH_CORE		300

static sSINHELP *TouchCore()
{
	for ( int i=0; i<SIN_MAX_HELP_NUMBER; i++ ) if ( sSinHelp[i].KindFlag==SIN_HELP_KIND_TELEPORT_SCROLL ) return &sSinHelp[i];
	return 0;
}

// What a click on a line of that window does (cSINHELP::LButtonDown), or its close button when i is -1
static void TouchCorePick( int i )
{
	sSINHELP *lpHelp = TouchCore();
	if ( !lpHelp || sinMessageBoxShowFlag ) return;
	HelpBoxKindIndex = 0;
	memset( lpHelp , 0 , sizeof(sSINHELP) );
	chaPremiumitem.Using_ItemKind = 0;
	chaPremiumitem.TelePortCore.FieldIndex[0] = 0;
	if ( i<0 ) return;
	chaPremiumitem.TelePortCore.FieldIndex[1] = TelePort_FieldNum[i][0]+1;
	EM_ASM( {
		var s = String( Module['ptWarpName'] || '' ); var n = 0;
		for ( ; n<s.length && n<40; n++ ) HEAPU8[$0+n] = s.charCodeAt( n )<256 ? s.charCodeAt( n ) : 63;		// Windows-1252
		HEAPU8[$0+n] = 0;
	} , chaPremiumitem.TelePortCore.FieldName );
	cMessageBox.ShowMessage3( MESSAGE_TELEPORT_CORE , chaPremiumitem.TelePortCore.FieldName );
}

// The map of the towns' gate or the Teleport Core's window, while open: Module.ptWarps = [{ id, name, level, cost, here,
// ok, field }]. -1: both are closed.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Warps()
{
	EM_ASM( { Module['ptWarps'] = Array(); } );
	if ( !TouchReady() ) return -1;
	int n = 0;
	if ( TouchCore() ) {
		for ( ; n<TelePort_FieldCount; n++ )
			TouchWarpRow( TOUCH_CORE+n , "" , TelePort_FieldNum[n][2] , 0 , TouchHere( TelePort_FieldNum[n][1] ) , TelePort_FieldNum[n][1] );
		return n;
	}
	if ( !sSinWarpGate.ShowFlag ) return -1;
	for ( int i=0; i<sSinWarpGate.GateUseIndex && i<9; i++, n++ ) {
		int here = TouchHere( sinWarpGateCODE[i] );
		TouchWarpRow( i , i<8 ? WarpGateName[i+1] : "Terra do Caos" , FieldLimitLevel_Table[ sinWarpGateCODE[i] ] , i<2 || here ? 0 : TouchWarpCost() , here );
	}
	if ( sHaWarpGate.GateUseIndex>0 ) {
		int here = TouchHere( haWarpGateCODE[0] );
		TouchWarpRow( 100 , HaWarpGateName[0] , 0 , here ? 0 : TouchWarpCost() , here );
		n++;
	}
	return n;
}

// Chooses one (id of PtWeb_Warps; the game then asks yes or no, as always) or, with -1, closes the map.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_WarpPick( int id )
{
	if ( !TouchReady() || ( !sSinWarpGate.ShowFlag && !TouchCore() ) ) return FALSE;
	if ( TouchCore() && id!=-1 ) {
		if ( id<TOUCH_CORE || id>=TOUCH_CORE+TelePort_FieldCount ) return FALSE;
		TouchWarp = id;
		return TRUE;
	}
	if ( id==-1 ) { TouchWarp = 200; return TRUE; }
	if ( !( id>=0 && id<9 && id<sSinWarpGate.GateUseIndex ) && !( id==100 && sHaWarpGate.GateUseIndex>0 ) ) return FALSE;
	TouchWarp = id;
	return TRUE;
}

// Module.ptStats = { free, str, spi, tal, agi, hea, level, job }; free: points still to spend; job: the class, 1 to 11.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Stats()
{
	if ( !TouchReady() ) return -1;
	EM_ASM( {
		var o = {}; o.free = $0; o.str = $1; o.spi = $2; o.tal = $3; o.agi = $4; o.hea = $5; o.level = $6; o.job = $7;
		Module['ptStats'] = o;
	} , (int)sinChar->StatePoint , (int)sinChar->Strength , (int)sinChar->Spirit , (int)sinChar->Talent ,
		(int)sinChar->Dexterity , (int)sinChar->Health , (int)sinChar->Level , (int)sinChar->JOB_CODE );
	return sinChar->StatePoint;
}

// Spends count points on one of them: 1 strength, 2 spirit, 3 talent, 4 agility, 5 health. One a step, so that the
// server's check of the damage is not flooded. Returns how many it will spend.
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_StatAdd( int stat , int count )
{
	if ( !TouchReady() || stat<1 || stat>5 || count<1 || TouchStatLeft ) return 0;
	if ( count>sinChar->StatePoint ) count = sinChar->StatePoint;
	if ( count>50 ) count = 50;
	if ( count<=0 ) return 0;
	TouchStat = stat; TouchStatLeft = count;
	return count;
}

extern int PointButtonPosi;			// sinCharStatus.cpp: the button of the status window under the pointer
extern int sinPointButtonDown;
void TouchBag_Frame();				// sinTouchBag.h
static DWORD dwTouchTrace = 0;		// since when the hand's click is going for its target from the same place
static void *lpTouchTrace = 0;
static int TouchTraceX = 0 , TouchTraceZ = 0;

// ---- the Atlas (atlas.md; the window is the site's atlas.js) ----
// Uses the Teleport Core without its old window: the page shows every map and asks for the trip. To a town it is free,
// with or without the item, from any map of the Atlas and out of a fight.
#define ATLAS_CALM		5000		// ms without losing life before a free trip
static int AtlasOn = 0;				// the page has its window: the item opens that one
static int AtlasGo = -1;			// row of TelePort_FieldNum to travel to in the next Touch_Frame
static DWORD dwAtlasHurt = 0;
static int AtlasLife = 0;
static int AtlasOfWalk = FALSE;		// the trip is a part of the walk of now, which goes on after it
static int AtlasTowns = -1;			// free trips to a town left today, as the server told the page (Atlas.cpp); -1: no limit
static int AtlasHunts = 0;			// trips to a hunting map left today that spend no Teleport Core (the Passe)

int PtAtlas_Town( int field );		// HaPremiumItem.cpp
static int AtlasTown( int i ) { return PtAtlas_Town( TelePort_FieldNum[i][1] ); }

static int AtlasCore( sITEM *lpItems )
{
	for ( int i=0; i<INVENTORY_MAXITEM; i++ )
		if ( lpItems[i].Flag && lpItems[i].sItemInfo.CODE==( sinBI1|sin08 ) ) return i;
	return -1;
}

// 0: may go. 1 level, 2 no Teleport Core, 3 it is in the other half of the bag, 4 a window or an item in the hand is in the
// way, 5 in a fight, 6 not from this place, 7 already there, 8 no free trip left today
static int AtlasWhyNot( int i )
{
	if ( TouchHere( TelePort_FieldNum[i][1] ) ) return 7;
	if ( TelePort_FieldNum[i][2]>sinChar->Level ) return 1;
	if ( lpCurPlayer->OnStageField<0 || StageField[ lpCurPlayer->OnStageField ]->State==FIELD_STATE_ROOM ) return 6;
	if ( AtlasTown( i ) ) {
		int n = 0;
		while ( n<TelePort_FieldCount && !TouchHere( TelePort_FieldNum[n][1] ) ) n++;
		if ( n>=TelePort_FieldCount ) return 6;		// the castle, Bellatra, the arenas and the Masmorras have their own way out
		if ( dwAtlasHurt && dwPlayTime-dwAtlasHurt<ATLAS_CALM ) return 5;
	}
	else if ( AtlasHunts<=0 && AtlasCore( cInvenTory.InvenItem )<0 ) return AtlasCore( cInvenTory.InvenItemTemp )>=0 ? 3 : 2;
	if ( MouseItem.Flag || sinMessageBoxShowFlag || cShop.OpenFlag || cMyShop.OpenFlag || cCharShop.OpenFlag || MyShopSendButton ||
		!chaPremiumitem.CheckWindowOpen() ) return 4;
	return AtlasTown( i ) && !AtlasTowns ? 8 : 0;
}

// The same for a walk: who is where no way on foot leaves (GoTripOnly) may take the trip even with none left, or he
// would be shut in there
static int AtlasWhyWalk( int i )
{
	int why = AtlasWhyNot( i );
	return why==8 && GoTripOnly ? 0 : why;
}

// The page tells what the server answered (atlas.js)
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AtlasLeft( int towns , int hunts )
{
	AtlasTowns = towns<0 ? -1 : towns;
	AtlasHunts = hunts<0 ? 0 : hunts;
}

// HaPremiumItem.cpp: the item was used. TRUE when the page opened its window.
int PtAtlas_Open()
{
	if ( !AtlasOn ) return FALSE;
	EM_ASM( { if ( Module['ptAtlasOpen'] ) setTimeout( Module['ptAtlasOpen'] , 0 ); } );
	return TRUE;
}

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AtlasOn( int on ) { AtlasOn = on ? 1 : 0; }

// Module.ptAtlas = { level, cores (in the open half of the bag), rows: [{ field, level, town, why }] }
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_Atlas()
{
	if ( !TouchReady() ) return -1;
	int cores = 0;
	for ( int i=0; i<INVENTORY_MAXITEM; i++ ) {
		if ( cInvenTory.InvenItem[i].Flag && cInvenTory.InvenItem[i].sItemInfo.CODE==( sinBI1|sin08 ) ) cores++;
		if ( cInvenTory.InvenItemTemp[i].Flag && cInvenTory.InvenItemTemp[i].sItemInfo.CODE==( sinBI1|sin08 ) ) cores++;
	}
	EM_ASM( { var o = {}; o.level = $0; o.cores = $1; o.rows = Array(); Module['ptAtlas'] = o; } , (int)sinChar->Level , cores );
	for ( int i=0; i<TelePort_FieldCount; i++ )
		EM_ASM( {
			var o = {}; o.field = $0; o.level = $1; o.town = $2; o.why = $3;
			Module['ptAtlas'].rows.push( o );
		} , TelePort_FieldNum[i][1] , TelePort_FieldNum[i][2] , AtlasTown( i ) , AtlasWhyNot( i ) );
	return TelePort_FieldCount;
}

// Travels to that map in the next step of the game. 0, or why not (AtlasWhyNot).
extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_AtlasGo( int field )
{
	if ( !TouchReady() ) return 6;
	for ( int i=0; i<TelePort_FieldCount; i++ ) {
		if ( TelePort_FieldNum[i][1]!=field ) continue;
		int why = AtlasWhyNot( i );
		if ( !why ) AtlasGo = i;
		return why;
	}
	return 6;
}

// The first trip (guia.js): a character that just met the dragon goes straight to the first hunting ground of his kingdom,
// among the monsters, instead of a minute and a half through the city. Only from a town and only at the first levels.
static int FirstTripGo = FALSE;

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_FirstTrip()
{
	if ( !TouchReady() || sinChar->Level>3 || lpCurPlayer->OnStageField<0 ) return FALSE;
	if ( StageField[ lpCurPlayer->OnStageField ]->State!=FIELD_STATE_VILLAGE ) return FALSE;
	FirstTripGo = TRUE;
	return TRUE;
}

static void FirstTrip_Frame()
{
	// a new character is born with half of his life, and the first blessings raise it a moment later: whole at every rise
	static DWORD dwWhole = 0; static int Whole = 0;
	if ( dwWhole && dwPlayTime>dwWhole ) dwWhole = 0;
	if ( dwWhole && Whole!=sinChar->Life[1]+sinChar->Mana[1] ) {
		Whole = sinChar->Life[1]+sinChar->Mana[1];
		sinSetLife( sinChar->Life[1] );
		sinSetMana( sinChar->Mana[1] );
	}
	if ( !FirstTripGo ) return;
	FirstTripGo = FALSE;
	int temps = JOB_IS_TEMPSKRON( lpCurPlayer->smCharInfo.JOB_CODE );
	const char *szMap = temps ? "\\forest\\fore-1.ase" : "\\forever-fall\\forever-fall-01.ase";
	int len = lstrlen( szMap );
	for ( int i=0; i<FIELD_MAX; i++ ) {
		int n = lstrlen( sField[i].szName );
		if ( n<len || lstrcmpi( sField[i].szName+n-len , szMap ) ) continue;
		int x = sField[i].cX , z = sField[i].cZ;
		sField[i].cX = temps ? 1479 : 4416; sField[i].cZ = temps ? -12710 : 67336;		// where they are born (.spp)
		if ( GoTarget>=0 ) GoStop( "stopped" );
		WarpField2( i );
		sField[i].cX = x; sField[i].cZ = z;
		dwWhole = dwPlayTime+10000; Whole = 0;
		sinSetStamina( sinChar->Stamina[1] );
		return;
	}
}

static void AtlasTrip( int row )
{
	if ( AtlasWhyWalk( row ) ) return;
	AtlasGo = row; AtlasOfWalk = TRUE;
}

static void Atlas_Frame()
{
	int life = sinGetLife();
	if ( life<AtlasLife ) dwAtlasHurt = dwPlayTime|1;
	AtlasLife = life;
	if ( AtlasGo<0 ) return;
	int i = AtlasGo;
	int walk = AtlasOfWalk;
	AtlasGo = -1; AtlasOfWalk = FALSE;
	if ( walk ? AtlasWhyWalk( i ) : AtlasWhyNot( i ) ) return;
	if ( AutoHunt.On ) AutoHunt_Set( FALSE );
	if ( GoTarget>=0 && !walk ) GoStop( "stopped" );
	int town = AtlasTown( i ) , spare = AtlasHunts>0;
	if ( town || spare ) {		// counted: the page tells the server, whose answer corrects these
		if ( town && AtlasTowns>0 ) AtlasTowns--;
		if ( !town ) AtlasHunts--;
		EM_ASM( { if ( Module['ptAtlasTrip'] ) Module['ptAtlasTrip']( $0 ); } , town );
	}
	if ( !town && spare ) { WarpField2( TelePort_FieldNum[i][1] ); return; }
	if ( !town ) chaPremiumitem.TelePortCore.ItemIndex = AtlasCore( cInvenTory.InvenItem );
	chaPremiumitem.TelePortCore.FieldIndex[1] = TelePort_FieldNum[i][0]+1;
	chaPremiumitem.UseTeleportScrollItem( chaPremiumitem.TelePortCore.ItemIndex );
	chaPremiumitem.TelePortCore.FieldIndex[1] = 0;
}

static void Touch_Frame()
{
	if ( !TouchReady() ) { TouchWarp = TouchItem = AtlasGo = -1; TouchStatLeft = 0; dwTouchNpc = 0; return; }
	Atlas_Frame();
	FirstTrip_Frame();
	TouchBag_Frame();

	if ( TouchWarp>=0 ) {
		int id = TouchWarp;
		TouchWarp = -1;
		if ( TouchCore() ) TouchCorePick( id==200 ? -1 : id-TOUCH_CORE );
		else if ( sSinWarpGate.ShowFlag && !sinMessageBoxShowFlag ) {
			sSinWarpGate.GateSelect = id<9 ? id : -1;
			sHaWarpGate.GateSelect = id==100 ? 0 : -1;
			sSinWarpGate.CancelFlag = id==200;
			cSinWarpGate.LButtonDown( 0 , 0 );
			sSinWarpGate.GateSelect = sHaWarpGate.GateSelect = -1;
			sSinWarpGate.CancelFlag = 0;
		}
	}

	if ( TouchStatLeft>0 ) {
		TouchStatLeft--;
		if ( sinChar->StatePoint<=0 ) TouchStatLeft = 0;
		else {
			int open = cCharStatus.OpenFlag , posi = PointButtonPosi , chat = ChatKindIndexNum , notice = NoticeChatIndexNum;
			ChatKindIndexNum = NoticeChatIndexNum = 0;
			cCharStatus.OpenFlag = 1;
			PointButtonPosi = TouchStat;
			cCharStatus.LButtonDown( 0 , 0 );
			cCharStatus.OpenFlag = open; PointButtonPosi = posi; ChatKindIndexNum = chat; NoticeChatIndexNum = notice;
			sinPointButtonDown = 0;
		}
	}

	// Something in the way of the last steps (an item inside a hedge): the click would run on the spot for ever
	if ( !MsTraceMode || AutoHunt.On || ( lpMsTraceItem ? (void *)lpMsTraceItem : (void *)lpCharMsTrace )!=lpTouchTrace ) dwTouchTrace = 0;
	if ( dwTouchTrace ) {
		int x = lpCurPlayer->pX>>FLOATNS , z = lpCurPlayer->pZ>>FLOATNS;
		if ( abs( x-TouchTraceX )+abs( z-TouchTraceZ )>8 ) { TouchTraceX = x; TouchTraceZ = z; dwTouchTrace = dwPlayTime|1; }
		else if ( (int)( dwPlayTime-dwTouchTrace )>4000 ) {	// several steps share a millisecond, and |1 may be ahead of it
			dwTouchTrace = 0;
			CancelAttack();
			lpCurPlayer->MoveFlag = FALSE;
			EM_ASM( { if ( Module['ptTouchBlocked'] ) Module['ptTouchBlocked'](); } );
		}
	}

	if ( TouchItem<0 && !dwTouchNpc ) return;
	if ( TouchWalk ) {
		if ( GoTarget>=0 && GoTouch ) return;
		if ( GoTarget>=0 || GoTaken ) { TouchWalk = FALSE; TouchItem = -1; dwTouchNpc = 0; return; }	// the player took over
	}
	int state = lpCurPlayer->MotionInfo->State;
	if ( state==CHRMOTION_STATE_ATTACK || state==CHRMOTION_STATE_SKILL || state==CHRMOTION_STATE_EAT ) return;		// after this blow
	scITEM *lpGround = TouchItem>=0 && scItems[TouchItem].Flag && (DWORD)scItems[TouchItem].ItemCode==dwTouchItemCode ? &scItems[TouchItem] : 0;
	smCHAR *lpNpc = TouchNpcOf( dwTouchNpc );
	if ( ( !lpGround && !lpNpc ) || lpCurPlayer->PlayStunCount || MouseItem.Flag || cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag ) {
		TouchWalk = FALSE; TouchItem = -1; dwTouchNpc = 0;
		return;
	}
	// A click walks straight and stops at the first wall: around it goes the walk of the Guide, and the click comes at its
	// end (also when it found no way: an NPC behind a counter)
	if ( !TouchWalk ) {
		int x = lpNpc ? lpNpc->pX : lpGround->pX , z = lpNpc ? lpNpc->pZ : lpGround->pZ;
		POINT3D Posi;
		Posi.x = lpCurPlayer->pX; Posi.y = lpCurPlayer->pY; Posi.z = lpCurPlayer->pZ;
		if ( TouchDist( x , z )>90 && !GpWalks( &Posi , x>>FLOATNS , z>>FLOATNS ) ) {
			TouchWalk = TRUE;
			GoToTouch( x>>FLOATNS , z>>FLOATNS );
			return;
		}
	}
	TouchWalk = FALSE; TouchItem = -1; dwTouchNpc = 0;
	GoStop( "stopped" );
	if ( lpNpc && AutoHunt.On ) AutoHunt_Set( FALSE );
	CancelAttack();
	AttAutoCont = FALSE;
	MsTraceMode = TRUE;
	AutoCameraFlag = FALSE;
	if ( lpNpc ) { SelMouseButton = 1; lpCharMsTrace = lpNpc; AttFlag = TRUE; }
	else lpMsTraceItem = lpGround;
	lpTouchTrace = lpNpc ? (void *)lpNpc : (void *)lpGround;
	dwTouchTrace = dwPlayTime|1; TouchTraceX = lpCurPlayer->pX>>FLOATNS; TouchTraceZ = lpCurPlayer->pZ>>FLOATNS;
}
#endif
