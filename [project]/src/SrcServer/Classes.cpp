// Classes.cpp - the balance of the 11 classes (part 6 of the Biblia). See classes.md.
//   1. the skills hit in percent of the attack (ClassesTabela.h, made by tools/classes/gerar.py) and the buffs, heals and
//      summons are in percent too (ClassesConta.h). The curve of each class puts the eleven within 10% of each other.
//   2. the Quebra: skills that hold fill the bar of a boss; full, it falls for 8 seconds and is hit twice as hard.
//   3. the Dom of each class: /dom, against the target (or for the group). Born at rank 2 of the Ordem; half between players.
//
// Classes.txt (server folder, read again every 5 minutes) turns all of it off ("ligada 0": the old numbers come back) and
// tunes it. To the site's page (dom.js):
//   #PTDAILY|DOM|E|class;tier;rank in the Ordem;seconds to wait;whole wait;free reset still there;power;seconds of effect
//   #PTDAILY|DOM|U|class;power;seconds;name     somebody used the Dom, his own or of the group
//   #PTDAILY|DOM|Q|percent;seconds down;name    the Quebra of the boss he fights; -1: it is gone
//   #PTDAILY|DOM|N|text                         a notice
// To the game, only after it asked with /dom_jogo (an older one would write the line in the chat):
//   #PTDOM|S|percent;seconds    attack speed        #PTDOM|R    give the skill points back
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "..\\pvpfield.h"
#include "onserver.h"
#include "..\\sinbaram\\ClassesConta.h"
#include "..\\sinbaram\\ClassesTabela.h"
#include "EloConta.h"
#include "Elos.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
int GetCritical( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , int Critical_Hit );		// Svr_Damge.cpp
int rsSendAttackUser( rsPLAYINFO *a , rsPLAYINFO *b , int Power , int AttackState , short sParam1 , short sParam2 );
int rsKS_CanHit( rsPLAYINFO *p , smCHAR *lpChar );
int rsSendPlainBlow( smCHAR *from , rsPLAYINFO *to , int power , int rating=0 );					// OnSever.cpp
int Cacadas_IsBoss( smCHAR *lpChar );												// Cacadas.cpp
int Pvp_IsBoss( smCHAR *lpChar );													// Pvp.cpp
int Jornada_IsBoss( smCHAR *lpChar );												// Jornada.cpp: by class, or in the boss list of the map
int Masmorras_IsBoss( smCHAR *lpChar );												// Masmorras.cpp
int Pvp_CanHit( rsPLAYINFO *a , rsPLAYINFO *b );
int Pvp_IsField( int field );
int Ordem_Rank( rsPLAYINFO *p );													// Ordem.cpp
int Segredos_Near( rsPLAYINFO *p , int rare , int *x , int *z );					// Segredos.cpp

#define CL_FEET		700			// how far the group and the target of a Dom may be
#define CL_FACTS	64			// targets with something on them at the same time

struct sCL_CFG { int on, dom, wait, waitMemory, breaks, down, twice, reset; short curve[CL_JOBS][4]; };
static sCL_CFG Cfg;
static int CfgLoaded = 0;
static DWORD dwCfg = 0;

// what is on a target, a monster or a player
struct sCL_FACT {
	DWORD serial, seen;
	int brecha, guizo, mesa, pausa, element, before, pct;		// element 1 + sITEMINFO_, its resistance before
	DWORD tBrecha, tGuizo, tMesa, tPausa, tElement;
	int fill, broken; DWORD tDown;
	int more, crit, faster; DWORD tMore, tCrit, tFaster;		// of an Elo (Elos.cpp). A larger Dom wins
	smCHAR *who; int said, saidDown;
};
static sCL_FACT Fact[CL_FACTS];

struct sCL_ME {
	char name[32]; DWORD serial;
	int game, reset, said;
	DWORD tDom, tFill, tMemoryUsed, tHint;
	int shield; DWORD tShield;
	rsPLAYINFO *guard; DWORD guardSerial, tGuard; int guardPct;		// the Cavaleiro who takes part of his damage
	int memory; DWORD tMemory;
	int eye; DWORD tEye;
	int hold, eloEye; DWORD tHold, tEloEye, tSpeed; int speed;		// of an Elo; the attack speed is of the Dom too
	DWORD foe, tFoe;												// the last player he hit
	DWORD boss;														// whose bar his page shows
};
static sCL_ME Me[CONNECTMAX];

static const char *JobName[CL_JOBS] = { "" , "Lutador" , "Mecanico" , "Arqueira" , "Pikeman" , "Atalanta" , "Cavaleiro" , "Mago" , "Sacerdotisa" , "Assassina" , "Xama" , "Artista" };

// ---- Classes.txt ----
static void Config()
{
	char line[200], word[40]; FILE *fp;
	if ( CfgLoaded && GetTickCount()-dwCfg<300000 ) return;
	CfgLoaded = 1; dwCfg = GetTickCount();
	sCL_CFG c = { 1 , 1 , 60 , 300 , 1 , 8 , 200 , 1 };
	memcpy( c.curve , ClassesCurva , sizeof(c.curve) );
	fp = fopen( "Classes.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int a = 0, b = 0, v[4];
			if ( line[0]=='/' || sscanf( line , "%39s %d %d" , word , &a , &b )<2 ) continue;
			if ( !lstrcmpi( word , "ligada" ) ) c.on = a;
			else if ( !lstrcmpi( word , "dom" ) ) c.dom = a;
			else if ( !lstrcmpi( word , "espera" ) && a>=5 && a<=3600 ) { c.wait = a; if ( b>=30 && b<=7200 ) c.waitMemory = b; }
			else if ( !lstrcmpi( word , "quebra" ) ) c.breaks = a;
			else if ( !lstrcmpi( word , "queda" ) && a>=1 && a<=30 ) { c.down = a; if ( b>=100 && b<=400 ) c.twice = b; }
			else if ( !lstrcmpi( word , "refazer" ) ) c.reset = a;
			else for ( int j=1; j<CL_JOBS; j++ ) if ( !lstrcmpi( word , JobName[j] ) && sscanf( line , "%*s %d %d %d %d" , &v[0] , &v[1] , &v[2] , &v[3] )==4 )
				for ( int i=0; i<4; i++ ) if ( v[i]>=20 && v[i]<=500 ) c.curve[j][i] = (short)v[i];
		}
		fclose( fp );
	}
	Cfg = c;
}

int Classes_On() { Config(); return Cfg.on; }

// ---- who ----
static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->smCharInfo.szName[0]; }
static int JobOf( rsPLAYINFO *p ) { int j = (int)p->smCharInfo.JOB_CODE; return j>0 && j<CL_JOBS ? j : 0; }
static int Before( DWORD t ) { return t && (int)( t-dwPlayServTime )>0; }		// still running
static int PvpPlace( rsPLAYINFO *p ) { int f = (int)p->Position.Area; return Pvp_IsField( f ) || f==rsCASTLE_FIELD; }
static int Magic( rsPLAYINFO *p ) { int j = JobOf( p ); return j==JOBCODE_MAGICIAN || j==JOBCODE_PRIESTESS || j==JOBCODE_SHAMAN; }
static int IsBoss( smCHAR *c ) { return c && ( Jornada_IsBoss( c ) || Masmorras_IsBoss( c ) || Cacadas_IsBoss( c ) || Pvp_IsBoss( c ) ); }
// The stuns of the skills spare the bosses (Svr_Damge.cpp). Switched off, only the class counts, as before
int Classes_IsBoss( smCHAR *c ) { return Classes_On() ? IsBoss( c ) : c && c->smCharInfo.wPlayClass[0]==MONSTER_CLASS_BOSS; }

static int Alive( smCHAR *c )
{
	return c && c->Flag && c->smCharInfo.State==smCHAR_STATE_ENEMY && c->MotionInfo && c->MotionInfo->State!=CHRMOTION_STATE_DEAD && c->smCharInfo.Life[0]>0;
}

static int Near( rsPLAYINFO *p , int x , int z , int feet )
{
	__int64 a = ( p->Position.x-x )>>FLOATNS, b = ( p->Position.z-z )>>FLOATNS;
	return a*a+b*b<=(__int64)feet*feet;
}

static void Reset_Read( sCL_ME *w );

static sCL_ME *Get( rsPLAYINFO *p )
{
	int i = p ? (int)( p-rsPlayInfo ) : -1;
	if ( i<0 || i>=CONNECTMAX || !p->smCharInfo.szName[0] ) return NULL;
	sCL_ME *w = &Me[i];
	if ( w->serial==p->dwObjectSerial && !lstrcmpi( w->name , p->smCharInfo.szName ) ) return w;
	DWORD dom = 0, memory = 0;
	if ( !lstrcmpi( w->name , p->smCharInfo.szName ) ) { dom = w->tDom; memory = w->tMemoryUsed; }		// coming back does not shorten the wait
	ZeroMemory( w , sizeof(*w) );
	lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	w->serial = p->dwObjectSerial;
	w->tDom = dom; w->tMemoryUsed = memory;
	Reset_Read( w );
	return w;
}

static sCL_FACT *FactOf( DWORD serial , int make )
{
	int old = 0;
	if ( !serial ) return NULL;
	for ( int i=0; i<CL_FACTS; i++ ) {
		if ( Fact[i].serial==serial ) { Fact[i].seen = dwPlayServTime; return &Fact[i]; }
		if ( !Fact[i].serial ) { if ( Fact[old].serial ) old = i; }
		else if ( Fact[old].serial && !Fact[i].element && (int)( Fact[i].seen-Fact[old].seen )<0 ) old = i;
	}
	if ( !make || Fact[old].element ) return NULL;
	ZeroMemory( &Fact[old] , sizeof(sCL_FACT) );
	Fact[old].serial = serial; Fact[old].seen = dwPlayServTime;
	Fact[old].said = -1;
	return &Fact[old];
}

static void Say( rsPLAYINFO *p , const char *line ) { if ( Ready( p ) ) SendQuickMessage2( p , (char *)line ); }
static void Notice( rsPLAYINFO *p , const char *text ) { char m[240]; wsprintf( m , "#PTDAILY|DOM|N|%s" , text ); Say( p , m ); }

// p first, and then who is with him in the group, near him and in the same map
static int Group( rsPLAYINFO *p , rsPLAYINFO **out )
{
	int n = 0; rsPLAYINFO *m = p->dwPartyInfo ? p->lpPartyMaster : NULL;
	out[n++] = p;
	if ( m ) for ( int i=0; i<PARTY_PLAYER_MAX && n<PARTY_PLAYER_MAX; i++ ) {
		rsPLAYINFO *o = m->lpPartyPlayers[i];
		if ( o && o!=p && Ready( o ) && o->Position.Area==p->Position.Area && o->smCharInfo.Life[0]>0 && Near( o , p->Position.x , p->Position.z , CL_FEET ) ) out[n++] = o;
	}
	return n;
}

// The same, for the group buffs (OnSever.cpp): out has room for PARTY_PLAYER_MAX
int Classes_Group( rsPLAYINFO *p , rsPLAYINFO **out )
{
	static const char *volatile szMark = "BUFFS-DE-GRUPO";		// the VPS script looks for this text
	(void)szMark;
	return Group( p , out );
}

static void Restore( rsPLAYINFO *p , int code , int amount )
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t); t.code = code; t.WParam = amount; t.EParam = p->dwObjectSerial;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
}

// ---- 1. percent ----
// one blow of the attack his sheet shows. What hits by itself comes without it: then, the last he sent (sLimitDamage has 20% of slack)
static int Attack( rsPLAYINFO *p , short *power )
{
	int a = power ? power[0] : 0, b = power ? power[1] : 0;
	if ( b<=0 ) { a = p->sLimitDamage[0]*100/120; b = p->sLimitDamage[1]*100/120; }
	return b>a ? GetRandomPos( a , b ) : b>0 ? b : 1;
}

static int Top( rsPLAYINFO *p ) { int b = p->sLimitDamage[1]*100/120; return b>0 ? b : 1; }

static const sCLASSES_SKILL *Row( int play , int job )
{
	for ( int i=0; i<CLASSES_TABELA; i++ ) if ( ClassesTabela[i].play==play && ClassesTabela[i].job==job ) return &ClassesTabela[i];
	return NULL;
}

static int Better( int best , DWORD t , int v ) { return Before( t ) && v>best ? v : best; }

// the largest buff of the attack that is on him, in percent
int Classes_Buff( rsPLAYINFO *p )
{
	int v = 0;
	v = Better( v , p->dwSkill_PowerEnhance_Time , p->dwSkill_PowerEnhance_Param );
	v = Better( v , p->dwSkill_Amplified_Time , p->dwSkill_Amplified_Param );
	v = Better( v , p->dwSkill_ThirdAnima_Time , p->dwSkill_ThirdAnima_Param );
	v = Better( v , p->dwSkill_ForceOfNature_Time , p->wSkill_ForceOfNature_Param[0] );
	v = Better( v , p->dwSkill_GodsBless_Time , p->dwSkill_GodsBless_Param );
	v = Better( v , p->dwSkill_TriumphOfValhalla_Time , p->dwSkill_TriumphOfValhalla_Param );
	v = Better( v , p->dwSkill_HallOfValhalla_Time , p->wSkill_HallOfValhalla_Param[1] );
	v = Better( v , p->dwSkill_Berserker_Time , Classes_Grow( ( p->dwSkill_Berserker_Param & 0x100 ) ? CL_BLOODY : CL_BERSERKER , ( p->dwSkill_Berserker_Param & 0xF )+1 ) );
	v = Better( v , p->dwSkill_FrostJavelin_Time , Classes_Grow( CL_FROST , (int)p->dwSkill_FrostJavelin_Param+1 ) );
	if ( Magic( p ) ) v = Better( v , p->dwSkill_SpiritElemental_Time , p->dwSkill_SpiritElemental_Param );
	return v>CL_AMPLIFIED ? CL_AMPLIFIED : v;			// (one from before a change of Classes.txt)
}

// What a buff is worth, when it is cast (OnSever.cpp): old is what the game had
int Classes_BuffOf( int top , int point , int half , int old )
{
	if ( !Classes_On() ) return old;
	int v = Classes_Grow( top , point+1 );
	return half ? ( v+1 )/2 : v;
}

// more against one kind of monster, as each skill always had
static int Kind( int play , int point , smCHAR *c )
{
	int b = c ? (int)c->smCharInfo.Brood : -1;
	switch( play ) {
	case SKILL_PLAY_JUMPING_CRASH: case SKILL_PLAY_PERFECT_AIM: case SKILL_PLAY_TWIST_JAVELIN: case SKILL_PLAY_DESTROYER:
		return b==smCHAR_MONSTER_DEMON ? 30 : 0;
	case SKILL_PLAY_BRUTAL_SWING:	return b==smCHAR_MONSTER_DEMON ? 40 : 0;
	case SKILL_PLAY_BONE_SMASH:		return b==smCHAR_MONSTER_DEMON ? B_Crash_DemonDamage[point] : 0;
	case SKILL_PLAY_WIND_ARROW:		return b==smCHAR_MONSTER_NORMAL ? 30 : 0;
	case SKILL_PLAY_FIRE_JAVELIN:	return b==smCHAR_MONSTER_MUTANT ? 20 : 0;		// (50% of its fire part)
	case SKILL_PLAY_HOLY_BOLT:		return b==smCHAR_MONSTER_UNDEAD ? 100 : 0;
	case SKILL_PLAY_GRAND_CROSS:	return b==smCHAR_MONSTER_UNDEAD ? Grand_Cross_UndeadDamage[point] : 0;
	case SKILL_PLAY_SAINT_BLADE:	return b==smCHAR_MONSTER_UNDEAD ? Saint_Blade_Undead[point] : 0;
	case SKILL_PLAY_SPARK_SHIELD:	return b==smCHAR_MONSTER_MECHANIC ? 50 : 0;
	case SKILL_PLAY_IMPULSION: case SKILL_PLAY_MAGNETIC_SPHERE:
		return b==smCHAR_MONSTER_MECHANIC ? 30 : 0;
	}
	return 0;
}

static void Element( TRANS_ATTACKDATA *ad , int percent )		// how much of the blow the resistance looks at
{
	int e = Classes_Of( ad->Power , percent );
	ad->AttackState &= 0xFFFFF;
	ad->AttackState |= ( e>2047 ? 2047 : e )<<20;
}

static void Fill( rsPLAYINFO *p , smCHAR *c , int play );
static int NoMark( rsPLAYINFO *p , smCHAR *c );

static void Elo( rsPLAYINFO *p , smCHAR *c )		// a skill of p hit c
{
	if ( Alive( c ) && !c->lpMasterPlayInfo && IsBoss( c ) && !NoMark( p , c ) && rsKS_CanHit( p , c ) ) Elos_Hit( p , c );
}

// A blow of a skill, after the old rule accepted it (rsSetSkillAttack): its state, critical and stun stay, the power is this
void Classes_Skill( rsPLAYINFO *p , smCHAR *c , TRANS_ATTACKDATA *ad , TRANS_ATTACKDATA2 *ad2 )
{
	int play = ad2->SkillCode&0xFF, point = ( ( ad2->SkillCode>>8 )&0xF )-1, many = ( ad2->SkillCode>>12 )&0xF, pct = 0, old, top;
	if ( !Classes_On() || point<0 || point>9 ) return;
	const sCLASSES_SKILL *r = Row( play , JobOf( p ) );
	if ( r && c ) Elo( p , c );
	if ( r ) {
		pct = r->pct[point];
		if ( play==SKILL_PLAY_MULTI_SPARK ) pct = pct*many*4/( 3*M_Spark_Num[point]+2 );				// half of them to all of them come
		if ( play==SKILL_PLAY_CHARGING_STRIKE && ad2->Power2[0] ) pct = pct*60/100;		// let go before it was charged
		if ( play==SKILL_PLAY_SPLIT_JAVELIN ) pct = pct*ad2->Power2[0]/( Split_Javelin_AttackNum[point]>0 ? Split_Javelin_AttackNum[point] : 1 );
	}
	else switch( play ) {
	case SKILL_PLAY_FALCON:			// the Falcao Dourado makes the damage of the Falcao larger, as always
		old = p->dwSKill_Falcon_Damage[1]; top = Falcon_Damage[9][1]>0 ? Falcon_Damage[9][1] : 1;
		pct = old<=top ? CL_FALCON*( 40+60*old/top )/100 : CL_FALCON*old/top;
		break;
	case SKILL_PLAY_MAGNETIC_SPHERE:	pct = Classes_Grow( CL_SPHERE , (int)p->dwSkill_MagneticSphere_Param+1 );	break;
	case SKILL_PLAY_SPARK_SHIELD:		pct = Classes_Grow( CL_SPARK_SHIELD , point+1 );	break;
	case SKILL_PLAY_DANCING_SWORD:		pct = Classes_Grow( CL_SWORD , (int)( p->dwSkill_DancingSword_Param>>16 )+1 );	break;
	case SKILL_PLAY_SUMMON_MUSPELL:		pct = Classes_Grow( CL_MUSPELL , (int)( p->dwSkill_SummonMuspell_Param&0xFF )+1 );	break;
	default: return;
	}
	ad->Power = Classes_Of( Attack( p , ad2->Power ) , pct );
	ad->Power += Classes_Of( ad->Power , Kind( play , point , c ) );
	if ( ad->Power<1 ) ad->Power = 1;
	if ( play==SKILL_PLAY_FIRE_JAVELIN || ( play==SKILL_PLAY_ELEMENTAL_SHOT && many==0 ) ) Element( ad , 40 );
	if ( c ) Fill( p , c , play );
}

// The buffs on a blow, in place of the old additions (rsSetSkillPlus)
void Classes_Plus( rsPLAYINFO *p , TRANS_ATTACKDATA *ad , TRANS_ATTACKDATA2 *ad2 )
{
	int v = Classes_Buff( p );
	ad2->Power[0] += (short)Classes_Of( ad2->Power[0] , v );
	ad2->Power[1] += (short)Classes_Of( ad2->Power[1] , v );
	ad->Power += Classes_Of( ad->Power , v );
	if ( Before( p->dwSkill_FrostJavelin_Time ) && !ad2->SkillCode && ( ad2->dwWeaponCode&sinITEM_MASK2 )==sinWT1 ) {
		ad->AttackState |= ( sITEMINFO_ICE+1 )<<16;			// the javelin is of ice, and slows
		Element( ad , CL_FROST );
	}
}

// The area skills, after rsSetSkillRangeAttack accepted them. The main target takes the whole blow and those around it 70%
void Classes_Area( rsPLAYINFO *p , smCHAR *c , TRANS_ATTACKDATA *ad , TRANS_SKIL_ATTACKDATA *sd , TRANS_SKIL_ATTACKDATA2 *ra )
{
	int play = ra->SkillCode&0xFF, point = ( ( ra->SkillCode>>8 )&0xF )-1, full, in = 0, own;
	if ( !Classes_On() || point<0 || point>9 ) return;
	const sCLASSES_SKILL *r = Row( play , JobOf( p ) );
	smCHAR *first = c;
	for ( int i=0; i<sd->TargetCount; i++ ) {
		if ( ra->dwMainTargetObject && sd->dwTarObjectSerial[i]==ra->dwMainTargetObject ) { in = 1; continue; }
		smCHAR *o = srFindCharFromSerial( sd->dwTarObjectSerial[i] , ra->Area[0] );
		if ( !o ) continue;
		if ( !first ) first = o;
		if ( IsBoss( o ) ) { Fill( p , o , play ); if ( r ) Elo( p , o ); }
	}
	if ( c ) Fill( p , c , play );
	if ( c && r ) Elo( p , c );
	if ( !r ) {
		if ( play==SKILL_PLAY_ENCHANT_WEAPON ) sd->Power = 1+Classes_Of( Attack( p , ra->Power ) , 15 );		// the lightning that jumps
		return;
	}
	full = Classes_Of( Attack( p , ra->Power ) , r->pct[point] );
	full += Classes_Of( full , Classes_Buff( p ) );
	// these three and Perforation roll the critical of each target in RecvRangeAttack
	own = play==SKILL_PLAY_PERFORATION || play==SKILL_PLAY_CYCLONE_STRIKE || play==SKILL_PLAY_MORTAL_BLOW || play==SKILL_PLAY_LAND_MINING;
	int hit = full;
	if ( first && !Magic( p ) && ra->Critical[0]>0 && rand()%100<GetCritical( p , first , ra->Critical[0] ) ) {
		smTRANS_COMMAND t;
		hit = Classes_Of( full , 170+( Before( p->dwSkill_AssassinEye_Time ) ? Assassin_Eye_AddCritical[ p->dwSkill_AssassinEye_Param%10 ] : 0 ) );
		ZeroMemory( &t , sizeof(t) );
		t.code = smTRANSCODE_ATTACK_RESULT; t.size = sizeof(t); t.WParam = 1;
		p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	}
	if ( ad->Power>0 && ( c || ra->dwMainTargetObject ) ) {
		sd->Power = Classes_Of( own ? full : hit , 70 );
		ad->Power = in ? hit-Classes_Of( hit , 70 ) : hit;
	}
	else { sd->Power = own ? full : hit; if ( ad->Power>0 ) ad->Power = hit; }
	if ( sd->Power<1 ) sd->Power = 1;
}

// Enchant Weapon on a blow: kind 0 ice, 1 lightning, 2 fire. -1: the old numbers
int Classes_Enchant( int kind , int rank , int power )
{
	if ( !Classes_On() ) return -1;
	int v = Classes_Of( power , Classes_Grow( kind==0 ? CL_ICE : kind==1 ? CL_LIGHTNING : CL_FIRE , rank ) );
	return v<1 ? 1 : v>2047 ? 2047 : v;
}

// the poison, each second
int Classes_Poison( rsPLAYINFO *p , int top , int rank , int old )
{
	if ( !p || !Classes_On() ) return old;
	int v = Classes_Of( Classes_Of( Top( p ) , Classes_Grow( top , rank ) ) , Classes_Line( Cfg.curve[JobOf( p )] , p->smCharInfo.Level ) );
	return v<1 ? 1 : v>3000 ? 3000 : v;
}

int Classes_LifeCut( rsPLAYINFO *p , smCHAR *c , int cut )
{
	return Classes_On() && p && c ? Classes_Cut( cut , c->smCharInfo.Life[1] , Top( p ) , IsBoss( c ) ) : cut;
}

// Healing: of the life of who receives it. The towers of the castle keep the old number.
int Classes_Heal( DWORD serial , int rank , int old )
{
	if ( !Classes_On() ) return old;
	rsPLAYINFO *o = srFindUserFromSerial( serial );
	if ( o ) return Classes_Of( o->smCharInfo.Life[1] , Classes_Grow( CL_HEALING , rank ) );
	smCHAR *c = srFindCharFromSerial( serial );
	return c && c->lpMasterPlayInfo ? Classes_Of( c->smCharInfo.Life[1] , Classes_Grow( CL_HEALING , rank ) ) : old;
}

int Classes_GrandHeal( rsPLAYINFO *o , int rank , int old )
{
	return Classes_On() && o ? Classes_Of( o->smCharInfo.Life[1] , Classes_Grow( CL_GRAND_HEALING , rank ) ) : old;
}

void Classes_GrandHealSelf( rsPLAYINFO *p , int rank )		// the game heals only the others
{
	if ( Classes_On() && Ready( p ) && p->smCharInfo.Life[0]>0 ) Restore( p , smTRANSCODE_VAMPRIC_CUSPID , 1+Classes_GrandHeal( p , rank , 0 ) );
}

// a creature that a skill called: in percent of its owner, and never less than it had
void Classes_Summon( rsPLAYINFO *p , smCHAR *c , int play , int point )
{
	if ( !Classes_On() || !p || !c ) return;
	int life = CL_BEAST_LIFE, hit = CL_BEAST;
	if ( play==SKILL_PLAY_METAL_GOLEM ) { life = CL_GOLEM_LIFE; hit = CL_GOLEM; }
	else if ( play==SKILL_PLAY_NC_RECALL_BLOODYKNIGHT ) { life = CL_KNIGHT_LIFE; hit = CL_KNIGHT; }
	else if ( play==SKILL_PLAY_FIRE_ELEMENTAL ) { life = CL_FLAME_LIFE; hit = CL_FLAME; }
	int curve = Classes_Line( Cfg.curve[JobOf( p )] , p->smCharInfo.Level );
	life = Classes_Of( p->smCharInfo.Life[1] , Classes_Grow( life , point+1 ) );
	if ( life>30000 ) life = 30000;
	if ( life>c->smCharInfo.Life[1] ) c->smCharInfo.Life[0] = c->smCharInfo.Life[1] = (short)life;
	for ( int i=0; i<2; i++ ) {
		int v = Classes_Of( Classes_Of( p->sLimitDamage[i]*100/120 , Classes_Grow( hit , point+1 ) ) , curve );
		if ( v>30000 ) v = 30000;
		if ( v>c->smCharInfo.Attack_Damage[i] ) c->smCharInfo.Attack_Damage[i] = v;
	}
}

// ---- 2. the Quebra, and what is on the target ----
static int Control( int play )
{
	switch( play ) {
	case SKILL_PLAY_GROUND_PIKE: case SKILL_PLAY_PIKEWIND: case SKILL_PLAY_NC_SOUL_SHOCK: case SKILL_PLAY_NC_WISP: case SKILL_PLAY_NC_BLIND:
	case SKILL_PLAY_DISTORTION: case SKILL_PLAY_DIASTROPHISM: case SKILL_PLAY_VIS_TENUS: case SKILL_PLAY_NC_SOUL_MANACLE: case SKILL_PLAY_NC_CURSE_LAZY:
	case SKILL_PLAY_NC_WAR_CRY: case SKILL_PLAY_NC_LEAP_SMASH: case SKILL_PLAY_EVADE_SHOT: case SKILL_PLAY_THUNDER_ROPE: case SKILL_PLAY_CIRCLE_TRAP:
	case SKILL_PLAY_GLACIAL_SPIKE: case SKILL_PLAY_CHAIN_LIGHTNING: case SKILL_PLAY_ROAR: case SKILL_PLAY_POWER_DASH: case SKILL_PLAY_SHIELD_STRIKE:
		return TRUE;
	}
	return FALSE;
}

static void SayBar( sCL_FACT *f )
{
	char m[120]; int left = Before( f->tDown ) ? (int)( f->tDown-dwPlayServTime+999 )/1000 : 0, pct = f->fill*100/Classes_BreakNeed( f->broken );
	if ( pct>100 ) pct = 100;
	if ( f->said==pct && f->saidDown==left ) return;
	f->said = pct; f->saidDown = left;
	wsprintf( m , "#PTDAILY|DOM|Q|%d;%d;%.60s" , pct , left , f->who->smCharInfo.szName );
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) && rsPlayInfo[i].dwTarObjSerial==f->serial ) {
		sCL_ME *w = Get( &rsPlayInfo[i] );
		if ( w ) { w->boss = f->serial; Say( &rsPlayInfo[i] , m ); }
	}
}

static void FillBar( rsPLAYINFO *p , smCHAR *c , int points )
{
	sCL_FACT *f = FactOf( c->dwObjectSerial , TRUE );
	if ( !f || Before( f->tDown ) ) return;
	f->who = c;
	f->fill += points;
	if ( f->fill>=Classes_BreakNeed( f->broken ) ) {
		f->fill = 0; f->broken++;
		f->tDown = dwPlayServTime+Cfg.down*1000;
		c->PlayStunCount = 16*Cfg.down;
	}
	SayBar( f );
}

static void Fill( rsPLAYINFO *p , smCHAR *c , int play )
{
	if ( !Cfg.breaks || !Control( play ) || !Alive( c ) || !IsBoss( c ) || !rsKS_CanHit( p , c ) ) return;
	sCL_ME *w = Get( p ); sCL_FACT *f = FactOf( c->dwObjectSerial , FALSE );
	if ( !w || Before( w->tFill ) ) return;
	w->tFill = dwPlayServTime+CL_BREAK_WAIT;
	p->dwTarObjSerial = c->dwObjectSerial;
	int faster = f && Before( f->tPausa ) ? f->pausa : 0;
	if ( f && Before( f->tFaster ) && f->faster>faster ) faster = f->faster;
	FillBar( p , c , Classes_BreakFill( JobOf( p ) , faster ) );
}

static int NoRule( rsPLAYINFO *p , smCHAR *c ) { return !p || !c || c->lpMasterPlayInfo || !Classes_On(); }
static int NoMark( rsPLAYINFO *p , smCHAR *c ) { return c->PartyFlag==rsHARDCORE_EVENT_FLAG || p->Position.Area==rsCASTLE_FIELD; }

// Every blow on a monster (Aura_Damage): the curve of the class and what is on the target
int Classes_Damage( rsPLAYINFO *p , smCHAR *c , int damage )
{
	if ( damage<=0 || NoRule( p , c ) ) return damage;
	__int64 v = (__int64)damage*Classes_Line( Cfg.curve[JobOf( p )] , p->smCharInfo.Level )/100;
	if ( !NoMark( p , c ) ) {
		sCL_FACT *f = FactOf( c->dwObjectSerial , FALSE ); sCL_ME *w = Get( p );
		int more = f && Before( f->tBrecha ) ? f->brecha : 0;
		if ( f && Before( f->tMore ) && f->more>more ) more = f->more;
		if ( w && c->smCharInfo.Life[0]<c->smCharInfo.Life[1]/5 ) more += Better( Before( w->tEye ) ? w->eye : 0 , w->tEloEye , w->eloEye );
		v = v*( 100+more )/100;
	}
	return v<1 ? 1 : v>1000000 ? 1000000 : (int)v;
}

// The same blow, at the very end: a boss that fell takes it doubled. It stops at the life left: Life is a short.
int Classes_Last( rsPLAYINFO *p , smCHAR *c , int damage )
{
	if ( damage<=0 || NoRule( p , c ) ) return damage;
	if ( !NoMark( p , c ) ) {
		sCL_FACT *f = FactOf( c->dwObjectSerial , FALSE );
		if ( f && Before( f->tDown ) ) {
			damage = damage>1000000 ? damage : damage*Cfg.twice/100;
			c->PlayStunCount = 1+(int)( f->tDown-dwPlayServTime )*16/1000;		// each blow wakes the monster: this one does not
		}
	}
	return damage>c->smCharInfo.Life[0] ? c->smCharInfo.Life[0] : damage;
}

int Classes_Critical( DWORD target )		// the Guizo, for everybody who hits it
{
	sCL_FACT *f = FactOf( target , FALSE );
	return f ? Better( Before( f->tGuizo ) ? f->guizo : 0 , f->tCrit , f->crit ) : 0;
}

int Classes_CanVanish( rsPLAYINFO *p )
{
	sCL_FACT *f = FactOf( p->dwObjectSerial , FALSE );
	if ( !f || !Before( f->tGuizo ) ) return TRUE;
	Notice( p , "O Guizo est\341 em voc\352: n\343o d\341 para sumir agora." );
	return FALSE;
}

// ---- the blow that a player takes ----
// from a monster (c) or a player (a). It returns what he takes; -1: nothing at all
int Classes_Guard( rsPLAYINFO *p , smCHAR *c , rsPLAYINFO *a , int power )
{
	if ( power<=0 || !Classes_On() || !Ready( p ) ) return power;
	sCL_ME *w = Get( p );
	if ( !w ) return power;
	if ( w->guard && Before( w->tGuard ) ) {				// Ninguem Passa
		rsPLAYINFO *k = w->guard; int part = Classes_Of( power , w->guardPct );
		if ( k==p ) power -= part/2;						// alone, he only holds better
		else if ( Ready( k ) && k->dwObjectSerial==w->guardSerial && k->Position.Area==p->Position.Area && k->smCharInfo.Life[0]>part ) {
			power -= part;
			if ( c && part>0 ) rsSendPlainBlow( c , k , part );
		}
		else w->guard = NULL;
	}
	if ( c && Before( w->tHold ) ) power -= Classes_Of( power , w->hold );		// an Elo of the Cavaleiro
	if ( w->shield>0 && Before( w->tShield ) ) {			// Conserto
		int took = power<w->shield ? power : w->shield;
		w->shield -= took; power -= took;
		if ( power<=0 ) return -1;
	}
	int left = power-(int)( a ? 0 : p->smCharInfo.Absorption );
	if ( w->memory && Before( w->tMemory ) && left>=p->smCharInfo.Life[0] && p->smCharInfo.Life[0]>0 ) {		// Lembranca Emprestada
		int keep = Classes_Of( p->smCharInfo.Life[1] , w->memory );
		w->memory = 0; w->tMemoryUsed = dwPlayServTime|1;
		if ( p->smCharInfo.Life[0]<keep ) Restore( p , smTRANSCODE_VAMPRIC_CUSPID , keep-p->smCharInfo.Life[0] );
		Notice( p , "A Lembran\347a Emprestada segurou voc\352." );
		return -1;
	}
	return power;
}

// between players (rsSendAttackUser), after Pvp.txt and the Forca
int Classes_Power( rsPLAYINFO *a , rsPLAYINFO *b , int power )
{
	if ( power<=0 || !Classes_On() ) return power;
	sCL_ME *w = Get( a ); sCL_FACT *f = FactOf( b->dwObjectSerial , FALSE ), *g = FactOf( a->dwObjectSerial , FALSE );
	if ( w ) { w->foe = b->dwObjectSerial; w->tFoe = dwPlayServTime+10000; }
	int more = 100;
	if ( f && Before( f->tBrecha ) ) more += f->brecha;
	if ( f && Before( f->tElement ) ) more += f->pct;
	if ( g && Before( g->tMesa ) ) more -= g->mesa;
	if ( w && Before( w->tEye ) && b->smCharInfo.Life[0]<b->smCharInfo.Life[1]/5 ) more += ( w->eye+1 )/2;
	power = Classes_Of( power , more );
	return power>30000 ? 30000 : power<1 ? 1 : power;
}

// nobody is held for more than 2 seconds by another player
short Classes_Hold( short play , short seconds )
{
	if ( !Classes_On() ) return seconds;
	return ( play==-SKILL_PLAY_ROAR || play==-SKILL_PLAY_SHIELD_STRIKE || play==-SKILL_PLAY_GROUND_PIKE ) && seconds>2 ? 2 : seconds;
}

// ---- 3. the Dom ----
static int Wait( rsPLAYINFO *p ) { return JobOf( p )==JOBCODE_PRIESTESS ? Cfg.waitMemory : Cfg.wait; }

static void SendState( rsPLAYINFO *p , sCL_ME *w )
{
	char m[120]; int job = JobOf( p ), posto = Ordem_Rank( p )+1, tier = Classes_Tier( posto );
	if ( !Cfg.on || !Cfg.dom ) { Say( p , "#PTDAILY|DOM|E|0;0;0;0;0;0;0;0" ); return; }
	wsprintf( m , "#PTDAILY|DOM|E|%d;%d;%d;%d;%d;%d;%d;%d" , job , tier , posto , Before( w->tDom ) ? (int)( w->tDom-dwPlayServTime+999 )/1000 : 0 , Wait( p ) ,
		Cfg.reset && !w->reset ? 1 : 0 , Classes_DomPower( job , tier>0 ? tier : 1 , PvpPlace( p ) ) , Classes_DomBase( job ).seconds );
	Say( p , m );
	w->said = posto;
}

static void Pull( rsPLAYINFO *p , smCHAR *to , int feet )
{
	int n = 0, a = (int)p->Position.Area;
	if ( a<0 || a>=STAGE_AREA_MAX || !StageArea[a].lpStage ) return;
	for ( int i=0; i<STG_MONSTER_MAX && n<12; i++ ) {
		smCHAR *c = StageArea[a].lpCharMonster[i];
		if ( c==to || !Alive( c ) || c->DontMoveFlag || c->lpMasterPlayInfo || c->smCharInfo.Brood==smCHAR_MONSTER_USER || IsBoss( c ) || !rsKS_CanHit( p , c ) ) continue;
		__int64 x = ( c->pX-to->pX )>>FLOATNS, z = ( c->pZ-to->pZ )>>FLOATNS;
		if ( x*x+z*z>(__int64)feet*feet || abs( ( c->pY-to->pY )>>FLOATNS )>80 ) continue;
		static const signed char ring[12][2] = { {30,0},{-30,0},{0,30},{0,-30},{22,22},{-22,22},{22,-22},{-22,-22},{45,10},{-45,-10},{10,-45},{-10,45} };
		c->pX = to->pX+( ring[n][0]<<FLOATNS ); c->pZ = to->pZ+( ring[n][1]<<FLOATNS ); c->pY = to->pY;
		c->PlayStunCount = 16;
		n++;
	}
}

// with nobody in front: what the falcon sees and what the spirits tell
static int Hint( rsPLAYINFO *p , sCL_ME *w , int job )
{
	char m[160]; int x, z, rare = job==JOBCODE_ARCHER;
	static const char *way[8] = { "leste" , "nordeste" , "norte" , "noroeste" , "oeste" , "sudoeste" , "sul" , "sudeste" };
	if ( !rare && job!=JOBCODE_SHAMAN ) return FALSE;
	if ( Before( w->tHint ) ) { Notice( p , rare ? "O falc\343o ainda est\341 voando." : "Os esp\355ritos precisam de um momento." ); return TRUE; }
	w->tHint = dwPlayServTime+60000;
	if ( !Segredos_Near( p , rare , &x , &z ) ) { Notice( p , rare ? "O falc\343o n\343o viu nenhuma criatura rara neste mapa." : "Os esp\355ritos n\343o guardam segredo neste mapa para voc\352." ); return TRUE; }
	__int64 a = x-( p->Position.x>>FLOATNS ), b = z-( p->Position.z>>FLOATNS ); int side;
	__int64 fa = a<0 ? -a : a, fb = b<0 ? -b : b;
	if ( fa>2*fb ) side = a>0 ? 0 : 4; else if ( fb>2*fa ) side = b>0 ? 2 : 6; else side = a>0 ? ( b>0 ? 1 : 7 ) : ( b>0 ? 3 : 5 );
	__int64 far2 = a*a+b*b;
	wsprintf( m , "%s: para %s, %s." , rare ? "O falc\343o viu uma criatura rara" : "Os esp\355ritos sentem um segredo" , way[side] , far2<400*400 ? "bem perto" : far2<1500*1500 ? "no caminho" : "longe daqui" );
	Notice( p , m );
	return TRUE;
}

static void Use( rsPLAYINFO *p , const char *word )
{
	sCL_ME *w = Get( p ), *o; int job = JobOf( p ), tier, pvp = PvpPlace( p ), n; char m[160];
	rsPLAYINFO *who[PARTY_PLAYER_MAX], *foe = NULL; smCHAR *c = NULL; sCL_FACT *f = NULL;
	if ( !w || !Cfg.on || !Cfg.dom || !job || p->smCharInfo.Life[0]<=0 ) return;
	tier = Classes_Tier( Ordem_Rank( p )+1 );
	if ( tier<1 ) { Notice( p , "O Dom da sua classe nasce no posto 2 da Ordem." ); return; }
	if ( Before( w->tDom ) ) { wsprintf( m , "O Dom volta em %d s." , (int)( w->tDom-dwPlayServTime+999 )/1000 ); Notice( p , m ); return; }

	int group = job==JOBCODE_MECHANICIAN || job==JOBCODE_ATALANTA || job==JOBCODE_KNIGHT || job==JOBCODE_PRIESTESS;
	if ( pvp && Before( w->tFoe ) ) {
		foe = srFindUserFromSerial( w->foe );
		if ( foe && ( !Ready( foe ) || foe->Position.Area!=p->Position.Area || !Near( p , foe->Position.x , foe->Position.z , CL_FEET ) || !Pvp_CanHit( p , foe ) ) ) foe = NULL;
	}
	if ( !foe && p->dwTarObjSerial ) {
		c = srFindCharFromSerial( p->dwTarObjSerial , p->Position.Area );
		if ( !Alive( c ) || c->smCharInfo.Brood==smCHAR_MONSTER_USER || !Near( p , c->pX , c->pZ , CL_FEET ) || !rsKS_CanHit( p , c ) || NoMark( p , c ) ) c = NULL;
	}
	if ( !group && !foe && !c ) {
		if ( !Hint( p , w , job ) ) Notice( p , "Acerte o alvo antes de usar o Dom." );
		return;
	}
	int v = Classes_DomPower( job , tier , pvp ), sec = Classes_DomBase( job ).seconds;
	DWORD until = ( dwPlayServTime+sec*1000 )|1;
	n = Group( p , who );
	if ( !group ) f = FactOf( foe ? foe->dwObjectSerial : c->dwObjectSerial , TRUE );
	if ( !group && !f ) return;
	if ( f && c ) f->who = c;

	switch( job ) {
	case JOBCODE_FIGHTER:		f->brecha = v; f->tBrecha = until; break;
	case JOBCODE_MECHANICIAN:
		for ( int i=0; i<n; i++ ) if ( ( o = Get( who[i] ) )!=NULL ) { o->shield = Classes_Of( who[i]->smCharInfo.Life[1] , v ); o->tShield = until; }
		break;
	case JOBCODE_ARCHER:
		f->guizo = v; f->tGuizo = until;
		if ( foe ) foe->dwSkill_Vanish_Time = 0;
		break;
	case JOBCODE_PIKEMAN:
		if ( foe ) rsSendAttackUser( p , foe , 1 , 0x80 , -SKILL_PLAY_GROUND_PIKE , 2 );
		else { Pull( p , c , 250*v/100 ); if ( IsBoss( c ) && Cfg.breaks ) FillBar( p , c , CL_BREAK_HIT*2 ); }
		break;
	case JOBCODE_ATALANTA:
		wsprintf( m , "#PTDOM|S|%d;%d" , v , sec );
		for ( int i=0; i<n; i++ ) if ( ( o = Get( who[i] ) )!=NULL ) { o->speed = v; o->tSpeed = until; if ( o->game ) Say( who[i] , m ); }
		break;
	case JOBCODE_KNIGHT:
		{	// the one the boss is after; if not, the most hurt of the group
			rsPLAYINFO *k = p; int least = 101;
			for ( int i=1; i<n; i++ ) {
				int life = who[i]->smCharInfo.Life[1]>0 ? who[i]->smCharInfo.Life[0]*100/who[i]->smCharInfo.Life[1] : 100;
				if ( c && c->lpTargetPlayInfo==who[i] ) life = -1;
				if ( life<least ) { least = life; k = who[i]; }
			}
			if ( ( o = Get( k ) )!=NULL ) { o->guard = p; o->guardSerial = p->dwObjectSerial; o->guardPct = v; o->tGuard = until; }
			if ( k!=p ) { wsprintf( m , "%s segura metade dos golpes por voc\352." , p->smCharInfo.szName ); Notice( k , m ); }
		}
		break;
	case JOBCODE_MAGICIAN:
		{
			int e = !lstrcmpi( word , "gelo" ) ? sITEMINFO_ICE : !lstrcmpi( word , "raio" ) ? sITEMINFO_LIGHTING : !lstrcmpi( word , "veneno" ) ? sITEMINFO_POISON : sITEMINFO_FIRE;
			if ( foe ) { f->pct = ( v+3 )/4; f->tElement = until; break; }
			if ( f->element ) c->smCharInfo.Resistance[f->element-1] = (short)f->before;
			f->element = e+1; f->before = c->smCharInfo.Resistance[e]; f->tElement = until;
			if ( c->smCharInfo.Resistance[e]>-v ) c->smCharInfo.Resistance[e] = (short)-v;
		}
		break;
	case JOBCODE_PRIESTESS:
		for ( int i=0; i<n; i++ ) if ( ( o = Get( who[i] ) )!=NULL ) {
			if ( o->tMemoryUsed && dwPlayServTime-o->tMemoryUsed<(DWORD)Cfg.waitMemory*1000 ) continue;		// once in each fight
			o->memory = v; o->tMemory = until;
		}
		break;
	case JOBCODE_ASSASSIN:
		w->eye = v; w->tEye = until;
		if ( c && !IsBoss( c ) ) { c->PlayStunCount = 16; if ( c->MotionInfo->State!=CHRMOTION_STATE_DAMAGE ) c->SetMotionFromCode( CHRMOTION_STATE_DAMAGE ); }
		else if ( c && Cfg.breaks ) FillBar( p , c , CL_BREAK_HIT*2 );
		break;
	case JOBCODE_SHAMAN:
		if ( foe ) { f->mesa = v; f->tMesa = until; }
		else if ( c->PlayHolyMind[1]<=0 || c->PlayHolyMind[0]<=v ) { c->PlayHolyMind[0] = (short)v; c->PlayHolyMind[1] = (short)( 16*sec ); }
		for ( int i=0; i<n; i++ ) if ( who[i]->smCharInfo.Mana[1]>0 ) Restore( who[i] , smTRANSCODE_MANA_RECHARGING , 1+Classes_Of( who[i]->smCharInfo.Mana[1] , CL_MESA_MANA ) );
		break;
	case JOBCODE_MARTIALARTIST:
		if ( foe ) { f->brecha = 4; f->tBrecha = until; }		// a player has no Quebra
		else { f->pausa = v; f->tPausa = until; if ( IsBoss( c ) && Cfg.breaks ) FillBar( p , c , CL_BREAK_HIT ); }
		break;
	}
	w->tDom = ( dwPlayServTime+Wait( p )*1000 )|1;
	wsprintf( m , "#PTDAILY|DOM|U|%d;%d;%d;%s" , job , v , sec , p->smCharInfo.szName );
	for ( int i=0; i<n; i++ ) Say( who[i] , m );
	SendState( p , w );
}

// The Elo of p and o on the boss c (Elos.cpp): the halves of the two classes, for everybody of the group near p. It never
// takes the place of something stronger that is there. who: PARTY_PLAYER_MAX places; returns how many got it
int Classes_Elo( rsPLAYINFO *p , rsPLAYINFO *o , smCHAR *c , const sELO_EFFECT &e , int seconds , rsPLAYINFO **who )
{
	int n = Group( p , who ), in = 0; char m[60]; DWORD until = ( dwPlayServTime+seconds*1000 )|1;
	for ( int i=0; i<n; i++ ) if ( who[i]==o ) in = 1;
	if ( !in && n<PARTY_PLAYER_MAX ) who[n++] = o;
	sCL_FACT *f = FactOf( c->dwObjectSerial , TRUE );
	if ( f ) {
		f->who = c;
		if ( e.more ) { f->more = e.more; f->tMore = until; }
		if ( e.crit ) { f->crit = e.crit; f->tCrit = until; }
		if ( e.pausa ) { f->faster = e.pausa; f->tFaster = until; }
	}
	for ( int i=0; i<n; i++ ) {
		rsPLAYINFO *k = who[i]; sCL_ME *w = Get( k );
		if ( !w || !Ready( k ) || k->smCharInfo.Life[0]<=0 ) continue;
		if ( e.shield ) {
			int s = Classes_Of( k->smCharInfo.Life[1] , e.shield );
			if ( !Before( w->tShield ) || w->shield<s ) { w->shield = s; w->tShield = until; }
		}
		if ( e.guard ) { w->hold = e.guard; w->tHold = until; }
		if ( e.eye ) { w->eloEye = e.eye; w->tEloEye = until; }
		if ( e.speed && !( Before( w->tSpeed ) && w->speed>e.speed ) ) {
			w->speed = e.speed; w->tSpeed = until;
			wsprintf( m , "#PTDOM|S|%d;%d" , e.speed , seconds );
			if ( w->game ) Say( k , m );
		}
		if ( e.heal && k->smCharInfo.Life[0]<k->smCharInfo.Life[1] ) Restore( k , smTRANSCODE_VAMPRIC_CUSPID , 1+Classes_Of( k->smCharInfo.Life[1] , e.heal ) );
		if ( e.mana && k->smCharInfo.Mana[1]>0 ) Restore( k , smTRANSCODE_MANA_RECHARGING , 1+Classes_Of( k->smCharInfo.Mana[1] , e.mana ) );
		if ( e.dom && Before( w->tDom ) ) {
			w->tDom = ( w->tDom-e.dom*1000 )|1;
			if ( !Before( w->tDom ) ) w->tDom = 0;
			SendState( k , w );
		}
	}
	if ( Cfg.breaks && e.bar ) FillBar( p , c , e.bar );		// last: it may bring the boss down
	return n;
}

// Once per timer tick, from OnSever.cpp beside Forca_Tick
void Classes_Tick()
{
	static DWORD last = 0, slow = 0;
	if ( dwPlayServTime-last<250 ) return;
	last = dwPlayServTime;
	Config();
	for ( int i=0; i<CL_FACTS; i++ ) {
		sCL_FACT *f = &Fact[i];
		if ( !f->serial ) continue;
		smCHAR *c = f->who; int here = c && c->dwObjectSerial==f->serial && Alive( c );
		if ( f->element && ( !here || !Before( f->tElement ) ) ) {			// its own resistance comes back
			if ( here ) c->smCharInfo.Resistance[f->element-1] = (short)f->before;
			f->element = 0;
		}
		if ( here && f->tDown ) {
			if ( Before( f->tDown ) ) c->PlayStunCount = 1+(int)( f->tDown-dwPlayServTime )*16/1000;
			else f->tDown = 0;
			SayBar( f );
		}
		if ( f->who && !here ) {
			for ( int j=0; j<CONNECTMAX; j++ ) if ( Me[j].boss==f->serial ) { Me[j].boss = 0; Say( &rsPlayInfo[j] , "#PTDAILY|DOM|Q|-1;0;" ); }
			ZeroMemory( f , sizeof(*f) );
		}
		else if ( dwPlayServTime-f->seen>300000 && !f->element ) {
			for ( int j=0; j<CONNECTMAX; j++ ) if ( Me[j].boss==f->serial ) { Me[j].boss = 0; Say( &rsPlayInfo[j] , "#PTDAILY|DOM|Q|-1;0;" ); }
			ZeroMemory( f , sizeof(*f) );
		}
	}
	if ( dwPlayServTime-slow<3000 ) return;
	slow = dwPlayServTime;
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) ) continue;
		sCL_ME *w = Get( p );
		if ( !w ) continue;
		if ( w->said && w->said!=Ordem_Rank( p )+1 ) SendState( p , w );			// a new rank
		if ( w->boss && p->dwTarObjSerial!=w->boss ) { w->boss = 0; Say( p , "#PTDAILY|DOM|Q|-1;0;" ); }
	}
}

// ---- the free reset of the skills, once for each character ----
#define CL_RESET_DIR	"DataServer\\Classes"
#define CL_RESET_FILE	"DataServer\\Classes\\refeitas.txt"

static void Reset_Read( sCL_ME *w )
{
	char line[64]; FILE *fp = fopen( CL_RESET_FILE , "r" );
	w->reset = 0;
	if ( !fp ) return;
	while ( !w->reset && fgets( line , sizeof(line) , fp ) ) { line[strcspn( line , "\r\n" )] = 0; if ( !lstrcmpi( line , w->name ) ) w->reset = 1; }
	fclose( fp );
}

static void Reset( rsPLAYINFO *p , sCL_ME *w )
{
	if ( !Cfg.on || !Cfg.reset ) return;
	if ( w->reset ) { Notice( p , "Este personagem j\341 refez as skills de gra\347a." ); return; }
	if ( !w->game ) { Notice( p , "Atualize a p\341gina do jogo e tente de novo." ); return; }
	CreateDirectory( CL_RESET_DIR , NULL );
	FILE *fp = fopen( CL_RESET_FILE , "a" );
	if ( !fp ) { Notice( p , "N\343o deu para refazer agora. Tente de novo daqui a pouco." ); return; }
	fprintf( fp , "%s\n" , w->name );
	fclose( fp );
	w->reset = 1;
	Say( p , "#PTDOM|R" );
	SendState( p , w );
}

int Classes_ChatCommand( rsPLAYINFO *p , char *s )
{
	int data = !lstrcmpi( s , "/diarias_dados" );
	if ( !data && strncmp( s , "/dom" , 4 ) && lstrcmpi( s , "/refazer_skills" ) ) return FALSE;
	Config();
	sCL_ME *w = Ready( p ) ? Get( p ) : NULL;
	if ( data || !lstrcmpi( s , "/dom_dados" ) ) { if ( w ) SendState( p , w ); return !data; }		// /diarias_dados: the others answer it too
	if ( !lstrcmpi( s , "/dom_jogo" ) ) { if ( w ) w->game = 1; return TRUE; }
	if ( !lstrcmpi( s , "/refazer_skills" ) ) { if ( w ) Reset( p , w ); return TRUE; }
	if ( s[4] && s[4]!=' ' ) return FALSE;
	if ( w ) Use( p , s[4] ? s+5 : "" );
	return TRUE;
}
