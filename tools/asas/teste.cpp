// Checks the steps of the wing that evolves (SrcServer/AsaConta.h) against the table of asas.md, without the server:
//   g++ -D__int64="long long" -I"[project]/src/SrcServer" tools/asas/teste.cpp -o /tmp/asas && /tmp/asas
#include <stdio.h>
#include "AsaConta.h"
#include "ForcaConta.h"
#include "../sinbaram/sinAsaBonus.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}

int main()
{
	sAE_CFG c = AsaEvo_Default();
	sFORCA_CFG f = Forca_Default();
	static const int force[AE_FORMS+1] = { 0 , 20 , 30 , 40 , 50 , 60 , 80 , 100 , 120 };
	int lemb = 0, levels = 0, all = 0, g[AP_KINDS];
	for ( int i=1; i<=AE_FORMS; i++ ) {
		is( "forca da forma" , Forca_Wing( f , AsaEvo_Mask( c , i ) , 0 ) , force[i] );
		is( "forca com brilho 5" , Forca_Wing( f , AsaEvo_Mask( c , i ) , 5 ) , force[i]+50 );
		if ( c.form[i].plumes ) is( "a troca nao custa Plumas" , i , 0 );
		if ( c.feather[i]<=c.feather[i-1] ) is( "a pena encarece a cada forma" , i , 0 );
		all += c.feather[i]*AE_FEATHERS;
		if ( c.form[i].level<=levels ) is( "nivel sobe" , i , 0 );
		levels = c.form[i].level; lemb += c.form[i].lemb;
	}
	is( "Lembrancas das oito formas" , lemb , 27900 );
	is( "Plumas das oitenta penas" , all , 4520 );
	for ( int cap=1; cap<=AE_CHAPTERS; cap++ ) if ( !AsaEvo_FormOfChapter( c , cap ) ) is( "capitulo sem forma" , cap , 0 );
	is( "capitulo 5" , AsaEvo_FormOfChapter( c , 5 ) , 4 );
	is( "capitulo 13" , AsaEvo_FormOfChapter( c , 13 ) , 0 );
	is( "comeca do zero" , AsaEvo_Start( 39 ) , 0 );
	is( "quem ja tinha Cristal" , c.form[AsaEvo_Start( 150 )].wing , 3 );
	is( "quem ja tinha Andorinha" , c.form[AsaEvo_Start( 119 )].wing , 2 );
	is( "falta nivel" , AsaEvo_Missing( c , 1 , 39 , 0 , 8 , 1 , 0 , 100 ) , AE_LEVEL );
	is( "a Folha so pede o nivel 40" , AsaEvo_Missing( c , 1 , 40 , 0 , 0 , 0 , 0 , 0 ) , AE_OK );
	c.form[1].plumes = 8; c.form[1].lemb = 100;
	is( "mesmo com um Asas.txt antigo" , AsaEvo_Missing( c , 1 , 40 , 0 , 0 , 0 , 0 , 0 ) , AE_OK );
	is( "falta trofeu" , AsaEvo_Missing( c , 2 , 60 , 10 , 0 , 0 , 1 , 9999 ) , AE_TROPHY );
	is( "a Fada pede as dez penas" , AsaEvo_Missing( c , 2 , 60 , 9 , 9999 , 1 , 1 , 9999 ) , AE_PLUMES );
	is( "e o engaste" , AsaEvo_Missing( c , 2 , 60 , 10 , 0 , 1 , 0 , 9999 ) , AE_SETTING );
	is( "faltam Lembrancas" , AsaEvo_Missing( c , 2 , 60 , 10 , 0 , 1 , 1 , 299 ) , AE_LEMB );
	is( "depois do Dragao" , AsaEvo_Missing( c , 9 , 200 , 10 , 99 , 1 , 1 , 99999 ) , AE_LAST );
	is( "sem forma nao ha pena" , AsaEvo_CanPut( c , 0 , 0 , 999 , 1 ) , 0 );
	is( "paga quantas pode" , AsaEvo_CanPut( c , 1 , 0 , 17 , 10 ) , 2 );
	is( "ate a decima" , AsaEvo_CanPut( c , 1 , 8 , 999 , 10 ) , 2 );
	is( "nunca mais do que pediu" , AsaEvo_CanPut( c , 3 , 0 , 999 , 1 ) , 1 );
	is( "total" , AsaEvo_Total( 8 , 10 ) , AE_FULL );
	is( "sem asa" , AsaEvo_Total( 0 , 0 ) , 0 );
	is( "gasta primeiro as que nao pode dar" , AsaEvo_Loose( 5 , 3 ) , 3 );
	AsaPena_Sum( 0 , g ); is( "sem penas" , g[AP_VIDA]+g[AP_DEFESA]+g[AP_PRECISAO]+g[AP_MANA]+g[AP_ABSORCAO] , 0 );
	AsaPena_Sum( 1 , g ); is( "a primeira da vida" , g[AP_VIDA] , 10 );
	AsaPena_Sum( 12 , g ); is( "a segunda forma vale mais" , g[AP_VIDA] , 45 );
	AsaPena_Sum( AE_FULL , g );
	is( "vida no fim" , g[AP_VIDA] , 660 ); is( "defesa no fim" , g[AP_DEFESA] , 440 ); is( "precisao no fim" , g[AP_PRECISAO] , 440 );
	is( "mana no fim" , g[AP_MANA] , 440 ); is( "absorcao no fim" , g[AP_ABSORCAO] , 8 );
	// a aura que evolui
	sAE_CFG a = AsaEvo_Default();
	int passos = 0, lembAura = 0;
	for ( int i=1; i<=AE_FORMS; i++ ) { passos += a.feather[i]*ALMA_STEPS; lembAura += AsaAlma_Lemb( a , i ); }
	is( "Plumas da aura toda" , passos , 2260 );
	is( "Lembrancas da aura toda" , lembAura , 13950 );
	is( "aura pede nivel" , AsaAlma_Missing( a , 2 , 59 , 5 , 9999 ) , ALMA_LEVEL );
	is( "aura pede os cinco passos" , AsaAlma_Missing( a , 2 , 60 , 4 , 9999 ) , ALMA_STEPS_MISSING );
	is( "aura pede Lembrancas" , AsaAlma_Missing( a , 2 , 60 , 5 , 149 ) , ALMA_LEMB );
	is( "aura evolui" , AsaAlma_Missing( a , 2 , 60 , 5 , 150 ) , ALMA_OK );
	is( "aura na ultima forma" , AsaAlma_Missing( a , 9 , 200 , 5 , 99999 ) , ALMA_LAST );
	puts( bad ? "com erros" : "tudo certo" );
	return bad!=0;
}
