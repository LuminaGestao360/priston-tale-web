// Checks the sums of the Companhia (SrcServer/CompanhiaConta.h) without the server:
//   g++ -I"[project]/src/SrcServer" tools/companhia/teste.cpp -o /tmp/cia && /tmp/cia
#include <stdio.h>
#include "CompanhiaConta.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}

int main()
{
	const int bento = 1<<CIA_DEFENDER, serena = 1<<CIA_HEALER;
	is( "sozinho, os dois" , Cia_Stay( 1 , 1 , 0 ) , bento|serena );
	is( "dois jogadores, o lider fica com a Serena" , Cia_Stay( 2 , 1 , 0 ) , serena );
	is( "com uma Sacerdotisa, fica o Bento" , Cia_Stay( 2 , 1 , 1 ) , bento );
	is( "quem nao e lider nao traz ninguem" , Cia_Stay( 2 , 0 , 0 ) , 0 );
	for ( int n=3; n<=6; n++ ) is( "grupo de tres ou mais" , Cia_Stay( n , 1 , 0 ) , 0 );

	is( "vida e meia" , Cia_Life( 1000 , 150 ) , 1500 );
	is( "personagem novo" , Cia_Life( 20 , 100 ) , 50 );
	is( "cabe no pacote" , Cia_Life( 30000 , 500 ) , 30000 );
	is( "um quarto do golpe" , Cia_Damage( 400 , 30 , 25 ) , 100 );
	is( "golpe fraco: vale o nivel" , Cia_Damage( 4 , 30 , 25 ) , 16 );

	is( "vida cheia nao pede cura" , Cia_Heal( 100 , 100 , 75 , 6 ) , 0 );
	is( "no limite ainda nao" , Cia_Heal( 75 , 100 , 75 , 6 ) , 0 );
	is( "abaixo do limite" , Cia_Heal( 74 , 100 , 75 , 6 ) , 6 );
	is( "morto nao se cura" , Cia_Heal( 0 , 100 , 75 , 6 ) , 0 );
	is( "vida pequena cura ao menos 1" , Cia_Heal( 5 , 10 , 75 , 6 ) , 1 );
	is( "nunca passa do maximo" , Cia_Heal( 98 , 100 , 100 , 6 ) , 2 );
	printf( bad ? "%d erros\n" : "tudo certo\n" , bad );
	return bad!=0;
}
