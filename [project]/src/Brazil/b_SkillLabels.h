// b_SkillLabels.h - the lines under a skill's text ("Duration:") in Portuguese, for the skills whose lines are
// written directly in the code: the fifth rank (T5TIP in sinbaram\sinSkill.cpp) and the new classes
// (sinbaram\NewClassSkill_Data.h, a generated file). The other skills take theirs from b_sinMsg.h.
#include "..\lang\pt_lang.h"

static const char *PtSkillLabel( const char *text )
{
	static const char *table[][2] = {
		{"Accuracy:\r","Precis\343o:\r"},
		{"Add Defence:\r","Defesa adicional:\r"},
		{"Add Defense:\r","Defesa adicional:\r"},
		{"Add rate on absorb:\r","Absor\347\343o adicional:\r"},
		{"Add vitality:\r","Vida adicional:\r"},
		{"Add. Critical:\r","Cr\355tico adicional:\r"},
		{"Add.Critical:\r","Cr\355tico adicional:\r"},
		{"Added Stamina:\r","Vigor adicional:\r"},
		{"Added damage:\r","Dano adicional:\r"},
		{"Adding attacking rate:\r","Taxa de ATQ adicional:\r"},
		{"Additional percentage of evasion:\r","Esquiva adicional:\r"},
		{"After Damage:\r","Dano posterior:\r"},
		{"Attack Power:\r","Poder de ATQ:\r"},
		{"Attack Range:\r","\301rea de ataque:\r"},
		{"Area:\r","\301rea:\r"},
		{"Attack Speed Boost:\r","Vel. de ATQ adicional:\r"},
		{"Attack Speed:\r","Vel. de ATQ:\r"},
		{"Attacking rate for range:\r","ATQ \340 dist\342ncia:\r"},
		{"Availabe Range:\r","\301rea:\r"},
		{"Base Damage:\r","Dano base:\r"},
		{"Damage Boost:\r","Dano adicional:\r"},
		{"Damage boost:\r","Dano adicional:\r"},
		{"Decrease in damage:\r","Redu\347\343o no dano:\r"},
		{"Decreasing Speed:\r","Redu\347\343o na vel.:\r"},
		{"Defense Rate:\r","Defesa:\r"},
		{"Duration:\r","Dura\347\343o:\r"},
		{"Increase Agility:\r","Agilidade adicional:\r"},
		{"Increase Mana:\r","Mana adicional:\r"},
		{"Increase Spirit:\r","Esp\355rito adicional:\r"},
		{"Increase Stamina:\r","Vigor adicional:\r"},
		{"Increase Strength:\r","For\347a adicional:\r"},
		{"Increasing Critical:\r","Cr\355tico adicional:\r"},
		{"Increasing ability of Accuracy:\r","Precis\343o adicional:\r"},
		{"Increasing ability of accuracy:\r","Precis\343o adicional:\r"},
		{"Increasing ability of evasion:\r","Esquiva adicional:\r"},
		{"Increasing attacking rate(physic):\r","ATQ f\355sico adicional:\r"},
		{"Increasing range:\r","Alcance adicional:\r"},
		{"Life Increase:\r","Vida adicional:\r"},
		{"Life absorb:\r","Absor\347\343o de vida:\r"},
		{"Magic affected range:\r","\301rea m\341gica:\r"},
		{"Max Hits:\r","M\341x. de golpes:\r"},
		{"Max hits:\r","M\341x. de golpes:\r"},
		{"Poison Damage:\r","Dano por veneno:\r"},
		{"Poisoning Time:\r","Dura\347\343o do veneno:\r"},
		{"Range:\r","Dist\342ncia:\r"},
		{"Stun Range:\r","\301rea do atordoamento:\r"},
		{"Vitality:\r","Vida:\r"},
		{"Attack Rating:\r","Precis\343o:\r"},
		{"Weapon Damage:\r","Dano da arma:\r"},
		{"Undead Damage:\r","Dano em mortos-vivos:\r"},
		{"Life:\r","Vida:\r"},
		{"Defense:\r","Defesa:\r"},
		{"Absorption:\r","Absor\347\343o:\r"},
		{"Undead Absorb:\r","Abs. contra mortos-vivos:\r"},
		{"Stun Time:\r","Tempo atordoado:\r"},
		{"Slow:\r","Lentid\343o:\r"},
		{"Slow Time:\r","Tempo da lentid\343o:\r"},
		{"Shot Range:\r","Alcance do tiro:\r"},
		{"Reach:\r","Alcance:\r"},
		{"Move Speed:\r","Vel. ao andar:\r"},
		{"Max Mana:\r","Mana m\341xima:\r"},
		{"Magic Damage:\r","Dano m\341gico:\r"},
		{"Life Drain:\r","Roubo de vida:\r"},
		{"Its Damage:\r","Dano do alvo:\r"},
		{"Critical:\r","Cr\355tico:\r"},
		{"Block:\r","Bloqueio:\r"},
		{"Attack Delay:\r","Intervalo de ATQ:\r"},
		{" sec"," seg."},
	};
#ifndef PT_SERVER_EXE		// server.exe shows no tooltip and has no language setting (lang\pt_lang.cpp)
	if ( text && PtLang_Get()==PT_LANG_BRAZIL ) {
		for( int i=0; i<(int)(sizeof(table)/sizeof(table[0])); i++ )
			if ( lstrcmp(text,table[i][0])==0 ) return table[i][1];
	}
#endif
	return text;
}
