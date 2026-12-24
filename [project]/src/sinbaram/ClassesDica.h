// The lines under a skill in percent (part 6 of the Biblia; classes.md): the numbers of the old rule leave the window and
// the ones of ClassesTabela.h and ClassesConta.h, with which the server hits, take their place. Included by sinSkill.cpp.
#pragma once
#include "NewClassSkill.h"
#include "ClassesConta.h"
#include "ClassesTabela.h"

struct sCL_LINE { unsigned int code; const char *label; int top; const char *form; };

static const short *Classes_Row( unsigned int code )
{
	for ( int i=0; i<CLASSES_TABELA; i++ ) if ( ClassesTabela[i].code==code ) return ClassesTabela[i].pct;
	return NULL;
}

// a line of the old damage, of a skill that is in the table
static int Classes_OldLine( const char *label , const char *value )
{
	const char *old[] = { DamageName , DamageAddName , AddMaxDamage , PlusDamageName , AddPercentDamage4 , FireAttackDamageAdd , IceAttackDamageAdd ,
		IncreAttack4 , SparkDamage , FireDamage , IceDamage , LightningDamage , FireDamage2 , IceDamage2 , sinAddDamage7 , LinghtingAddDamage4 , FireDamage4 ,
		ChargingAddPercentDamage4 , PlusDamage4 , LightningAddDamage3 , PtSkillLabel( "Attack Power:\r" ) , PtSkillLabel( "Damage Boost:\r" ) ,
		PtSkillLabel( "Damage boost:\r" ) , PtSkillLabel( "Base Damage:\r" ) , PtSkillLabel( "Weapon Damage:\r" ) , PtSkillLabel( "After Damage:\r" ) ,
		PtSkillLabel( "Added damage:\r" ) , PtSkillLabel( "Adding attacking rate:\r" ) , PtSkillLabel( "Attacking rate for range:\r" ) };
	for ( int i=0; i<(int)( sizeof(old)/sizeof(old[0]) ); i++ ) if ( !lstrcmp( label , old[i] ) ) return TRUE;
	return !lstrcmp( label , AreaDamage4 ) && strchr( value , '-' );		// (in Portuguese its name is also the one of the reach)
}

// the ones that are not in the table: which line, how much at rank 10, and how it is written
static const char *Classes_NewLine( unsigned int code , const char *label , int rank )
{
	const sCL_LINE t[] = {
		{ SKILL_TRIUMPH_OF_VALHALLA , MaxDamagePlus2 , CL_VALHALLA , "+%d%%\r" } , { SKILL_BERSERKER , PlusDamageName , CL_BERSERKER , "+%d%%\r" } ,
		{ SKILL_BLOODY_BERSERKER , PlusDamageName , CL_BLOODY , "+%d%%\r" } , { SKILL_POWER_ENHANCEMENT , PtSkillLabel( "Attack Power:\r" ) , CL_ENHANCE , "+%d%%\r" } ,
		{ SKILL_AMPLIFIED , PtSkillLabel( "Attack Power:\r" ) , CL_AMPLIFIED , "+%d%%\r" } , { SKILL_THIRD_ANIMA , PtSkillLabel( "Magic Damage:\r" ) , CL_ANIMA , "+%d%%\r" } ,
		{ SKILL_SPIRIT_ELEMENTAL , IncreMagicDamage , CL_ELEMENTAL , "+%d%%\r" } , { SKILL_FORCE_OF_NATURE , AddDamage4 , CL_NATURE , "+%d%%\r" } ,
		{ SKILL_GOD_BLESS , IncreAttack4 , CL_BLESS , "+%d%%\r" } , { SKILL_FROST_JAVELIN , AddIceDamage4 , CL_FROST , "+%d%%\r" } ,
		{ SKILL_ENCHANT_WEAPON , FireDamage , CL_FIRE , "+%d%%\r" } , { SKILL_ENCHANT_WEAPON , IceDamage , CL_ICE , "+%d%%\r" } ,
		{ SKILL_ENCHANT_WEAPON , LightningDamage , CL_LIGHTNING , "+%d%%\r" } , { SKILL_BOOST_HEALTH , LifeUp4 , CL_BOOST_HEALTH , "+%d%%\r" } ,
		{ SKILL_HEALING , sinAddLife , CL_HEALING , "%d%%\r" } , { SKILL_GRAND_HEALING , sinAddLife , CL_GRAND_HEALING , "%d%%\r" } ,
		{ SKILL_FALCON , DamageName , CL_FALCON , "%d%%\r" } , { SKILL_MAGNETIC_SPHERE , IncreAttack4 , CL_SPHERE , "%d%%\r" } ,
		{ SKILL_SPARK_SHIELD , SparkDamage10 , CL_SPARK_SHIELD , "%d%%\r" } , { SKILL_DANCING_SWORD , FireDamage2 , CL_SWORD , "%d%%\r" } ,
		{ SKILL_DANCING_SWORD , IceDamage2 , CL_SWORD , "%d%%\r" } , { SKILL_SUMMON_MUSPELL , DamageName , CL_MUSPELL , "%d%%\r" } ,
		{ SKILL_SUMMON_RAMIEL , PtSkillLabel( "Attack Power:\r" ) , CL_MUSPELL , "%d%%\r" } , { SKILL_VENOM_SPEAR , PoisonDamage3 , CL_VENOM , "%d%%\r" } ,
		{ SKILL_NC_POLLUTION , PtSkillLabel( "Poison Damage:\r" ) , CL_POISON , "%d%%\r" } ,
		{ SKILL_METAL_GOLEM , DamageName , CL_GOLEM , "%d%%\r" } , { SKILL_METAL_GOLEM , GolemLife4 , CL_GOLEM_LIFE , "%d%%\r" } ,
		{ SKILL_RECALL_WOLVERIN , DamageName , CL_BEAST , "%d%%\r" } , { SKILL_RECALL_WOLVERIN , WolverinLife4 , CL_BEAST_LIFE , "%d%%\r" } ,
		{ SKILL_FIRE_ELEMENTAL , DamageName , CL_FLAME , "%d%%\r" } , { SKILL_FIRE_ELEMENTAL , WolverinLife4 , CL_FLAME_LIFE , "%d%%\r" } ,
		{ SKILL_SUMMON_ARCUDA , PtSkillLabel( "Attack Power:\r" ) , CL_BEAST , "%d%%\r" } , { SKILL_SUMMON_ARCUDA , PtSkillLabel( "Life:\r" ) , CL_BEAST_LIFE , "%d%%\r" } ,
		{ SKILL_NC_RECALL_BLOODYKNIGHT , PtSkillLabel( "Attack Power:\r" ) , CL_KNIGHT , "%d%%\r" } ,
		{ SKILL_NC_RECALL_BLOODYKNIGHT , PtSkillLabel( "Vitality:\r" ) , CL_KNIGHT_LIFE , "%d%%\r" } };
	static char out[32];
	for ( int i=0; i<(int)( sizeof(t)/sizeof(t[0]) ); i++ ) if ( t[i].code==code && !lstrcmp( label , t[i].label ) ) {
		wsprintf( out , t[i].form , Classes_Grow( t[i].top , rank ) );
		return out;
	}
	return NULL;
}

static int Classes_CutLine( char *&p , char *out , int size )
{
	char *end = strchr( p , '\r' );
	if ( !end || end-p+2>size ) return FALSE;
	memcpy( out , p , end-p+1 ); out[end-p+1] = 0; p = end+1;
	return TRUE;
}

// label and value are what this rank just wrote in the two columns, one line for each "\r"
static void Classes_Dica( unsigned int code , int rank , char *label , char *value , int &lines )
{
	static char outLabel[2000], outValue[2000];
	char l[256], v[256], *pl = label, *pv = value; int count = 0, said = 0;
	const short *row = Classes_Row( code );
	if ( rank<1 || rank>10 ) return;
	outLabel[0] = outValue[0] = 0;
	if ( row ) {		// first of all, how much of his attack the skill hits with
		lstrcpy( outLabel , DamageName ); wsprintf( outValue , "%d%%\r" , row[rank-1] );
		count = 1;
	}
	while ( *pl || *pv ) {
		if ( !Classes_CutLine( pl , l , sizeof(l) ) || !Classes_CutLine( pv , v , sizeof(v) ) ) return;		// not one for one: leave it as it was
		if ( lstrlen( outLabel )+lstrlen( l )>=(int)sizeof(outLabel) || lstrlen( outValue )+lstrlen( v )>=(int)sizeof(outValue) ) return;
		said++;
		if ( row && Classes_OldLine( l , v ) ) continue;
		const char *now = Classes_NewLine( code , l , rank );
		lstrcat( outLabel , l ); lstrcat( outValue , now ? now : v );
		count++;
	}
	lstrcpy( label , outLabel ); lstrcpy( value , outValue );
	lines += count-said;
}
