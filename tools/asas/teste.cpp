// Checks the steps of the wing that evolves (SrcServer/AsaConta.h) against the table of asas.md, without the server:
//   g++ -D__int64="long long" -I"[project]/src/SrcServer" tools/asas/teste.cpp -o /tmp/asas && /tmp/asas
#include <stdio.h>
#include "AsaConta.h"
#include "ForcaConta.h"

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
	static const int maps[AE_FORMS+1] = { 0 , 11 , 10 , 4 , 7 , 9 , 4 , 10 , 9 };		// of its chapters in Jornada.txt
	int lemb = 0, levels = 0;
	for ( int i=1; i<=AE_FORMS; i++ ) {
		is( "forca da forma" , Forca_Wing( f , AsaEvo_Mask( c , i ) , 0 ) , force[i] );
		is( "forca com brilho 5" , Forca_Wing( f , AsaEvo_Mask( c , i ) , 5 ) , force[i]+50 );
		if ( c.form[i].plumes>maps[i]*AsaEvo_SealPlumes( 3 ) ) is( "plumas possiveis so com Selos" , i , 0 );
		if ( c.form[i].level<=levels ) is( "nivel sobe" , i , 0 );
		levels = c.form[i].level; lemb += c.form[i].lemb;
	}
	is( "Lembrancas das oito formas" , lemb , 28000 );
	for ( int cap=1; cap<=AE_CHAPTERS; cap++ ) if ( !AsaEvo_FormOfChapter( c , cap ) ) is( "capitulo sem forma" , cap , 0 );
	is( "capitulo 5" , AsaEvo_FormOfChapter( c , 5 ) , 4 );
	is( "capitulo 13" , AsaEvo_FormOfChapter( c , 13 ) , 0 );
	is( "Prata nos 7 mapas" , 7*AsaEvo_SealPlumes( 2 ) , c.form[4].plumes );
	is( "Ouro nos 9 mapas" , 9*AsaEvo_SealPlumes( 3 ) , c.form[8].plumes );
	is( "comeca do zero" , AsaEvo_Start( 39 ) , 0 );
	is( "quem ja tinha Cristal" , c.form[AsaEvo_Start( 150 )].wing , 3 );
	is( "quem ja tinha Andorinha" , c.form[AsaEvo_Start( 119 )].wing , 2 );
	is( "falta nivel" , AsaEvo_Missing( c , 1 , 39 , 8 , 1 , 0 , 100 ) , AE_LEVEL );
	is( "falta pluma" , AsaEvo_Missing( c , 1 , 40 , 7 , 1 , 0 , 100 ) , AE_PLUMES );
	is( "falta trofeu" , AsaEvo_Missing( c , 1 , 40 , 8 , 0 , 0 , 100 ) , AE_TROPHY );
	is( "a Folha nao pede engaste" , AsaEvo_Missing( c , 1 , 40 , 8 , 1 , 0 , 100 ) , AE_OK );
	is( "a Fada pede" , AsaEvo_Missing( c , 2 , 60 , 10 , 1 , 0 , 9999 ) , AE_SETTING );
	is( "faltam Lembrancas" , AsaEvo_Missing( c , 2 , 60 , 10 , 1 , 1 , 299 ) , AE_LEMB );
	is( "depois do Dragao" , AsaEvo_Missing( c , 9 , 200 , 99 , 1 , 1 , 99999 ) , AE_LAST );
	is( "so Selos" , AsaEvo_HuntedSpent( 8 , 11 ) , 0 );
	is( "3 da cacada" , AsaEvo_HuntedSpent( 8 , 5 ) , 3 );
	puts( bad ? "com erros" : "tudo certo" );
	return bad!=0;
}
