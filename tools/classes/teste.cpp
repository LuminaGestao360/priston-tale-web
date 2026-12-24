// Checks the sums of the balance (sinbaram/ClassesConta.h) and the table of the skills (ClassesTabela.h), without the server:
//   g++ -D__int64="long long" -I"[project]/src/sinbaram" tools/classes/teste.cpp -o /tmp/classes && /tmp/classes
#include <stdio.h>
#include "ClassesConta.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}

int main()
{
	is( "grau 0" , Classes_Grow( 20 , 0 ) , 0 );
	is( "grau 1 da 40%" , Classes_Grow( 20 , 1 ) , 8 );
	is( "grau 10" , Classes_Grow( 20 , 10 ) , 20 );
	is( "grau acima de 10" , Classes_Grow( 20 , 12 ) , 20 );
	for ( int top=1; top<=120; top++ ) for ( int r=2; r<=10; r++ ) if ( Classes_Grow( top , r )<Classes_Grow( top , r-1 ) ) is( "nunca desce" , top , r );
	is( "conta grande sem estourar" , Classes_Of( 30000 , 1000 ) , 300000 );
	is( "cura de quem tem 5000" , Classes_Of( 5000 , Classes_Grow( CL_HEALING , 10 ) ) , 900 );

	short c[4] = { 90 , 130 , 100 , 80 };
	is( "abaixo do 60" , Classes_Line( c , 1 ) , 90 );
	is( "80" , Classes_Line( c , 80 ) , 110 );
	is( "150" , Classes_Line( c , 150 ) , 100 );
	is( "200" , Classes_Line( c , 200 ) , 80 );
	is( "acima do 200" , Classes_Line( c , 230 ) , 80 );

	is( "sem Dom no posto 1" , Classes_Tier( 1 ) , 0 );
	is( "nasce no posto 2" , Classes_Tier( 2 ) , 1 );
	is( "posto 3" , Classes_Tier( 3 ) , 1 );
	is( "posto 4" , Classes_Tier( 4 ) , 2 );
	is( "posto 10" , Classes_Tier( 10 ) , 5 );
	is( "sem Dom, sem forca" , Classes_DomPower( 1 , 0 , 0 ) , 0 );
	for ( int j=1; j<CL_JOBS; j++ ) {
		int base = Classes_DomBase( j ).power;
		is( "o Dom nasce com a forca da Biblia" , Classes_DomPower( j , 1 , 0 ) , base );
		is( "entre jogadores, metade" , Classes_DomPower( j , 1 , 1 ) , ( base+1 )/2 );
		if ( Classes_DomPower( j , 5 , 0 )<=base ) is( "cresce com o posto" , j , 0 );
		if ( Classes_DomBase( j ).seconds<1 ) is( "tempo do Dom" , j , 0 );
	}

	is( "quem controla enche inteiro" , Classes_BreakFill( 7 , 0 ) , CL_BREAK_HIT );
	is( "quem nao controla, metade" , Classes_BreakFill( 1 , 0 ) , CL_BREAK_HIT/2 );
	is( "com A Pausa" , Classes_BreakFill( 7 , 100 ) , CL_BREAK_HIT*2 );
	is( "a segunda queda pede mais" , Classes_BreakNeed( 1 ) , 150 );
	is( "e para de crescer" , Classes_BreakNeed( 9 ) , Classes_BreakNeed( 4 ) );

	is( "chefe: no maximo 1% da vida" , Classes_Cut( 500000 , 1000000 , 100000 , 1 ) , 10000 );
	is( "chefe: no maximo 8 golpes" , Classes_Cut( 500000 , 1000000 , 100 , 1 ) , 800 );
	is( "monstro comum: 10 golpes" , Classes_Cut( 50000 , 60000 , 1000 , 0 ) , 10000 );
	is( "corte pequeno passa" , Classes_Cut( 300 , 60000 , 1000 , 0 ) , 300 );
	printf( bad ? "%d erros\n" : "tudo certo\n" , bad );
	return bad!=0;
}
