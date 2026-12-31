// The buffs a caster shares with the group (grupo.md). The server says who receives them (SrcServer/OnSever.cpp,
// rsRecvProcessSkill); here is how they stay on who received them. PartyFlag 1 in ContinueSkill = from someone else, worth half.
#pragma once

inline int GroupBuff_Is( DWORD code )
{
	switch( code ) {
	case SKILL_ENCHANT_WEAPON: case SKILL_VIRTUAL_LIFE: case SKILL_TRIUMPH_OF_VALHALLA: case SKILL_HALL_OF_VALHALLA:
	case SKILL_FORCE_OF_NATURE: case SKILL_HOLY_VALOR: case SKILL_ZENITH: case SKILL_POWER_ENHANCEMENT:
	case SKILL_NC_ALAS: case SKILL_NC_ADVENT_MIGAL: case SKILL_NC_ADVENT_MIDRANDA: case SKILL_NC_HARD_TRAINING:
		return TRUE;
	}
	return FALSE;
}

inline int GroupBuff_Share( sSKILL *lpSkill , int v ) { return lpSkill->PartyFlag ? ( v+1 )/2 : v; }

int GroupBuff_InParty();									// SkillSub.cpp
sSKILL *GroupBuff_Find( DWORD code );						// what is on him now, NULL = nothing
int GroupBuff_FromOther( DWORD code );						// on him, and only the share of someone else's
int GroupBuff_Receive( DWORD code , int time , int point );	// puts someone else's on: FALSE = he has his own, or no room
