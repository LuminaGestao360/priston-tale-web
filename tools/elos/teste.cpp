// Checks the Elos (SrcServer/EloConta.h and ElosTabela.h) without the server:
//   g++ -I"[project]/src/SrcServer" tools/elos/teste.cpp -o /tmp/elos && /tmp/elos
#include <stdio.h>
#include <string.h>
#include "EloConta.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}

int main()
{
	int seen[ELO_COUNT] = { 0 };
	for ( int a=1; a<=ELO_CLASSES; a++ ) for ( int b=1; b<=ELO_CLASSES; b++ ) {
		int i = Elo_Index( a , b ), lo = a<b ? a : b, hi = a<b ? b : a;
		if ( i<0 || i>=ELO_COUNT ) { is( "lugar na lista" , i , 0 ); continue; }
		seen[i]++;
		is( "numero do Elo" , Elo_Id( i ) , lo*100+hi );
		is( "a ordem nao importa" , Elo_Index( b , a ) , i );
		is( "do numero para o lugar" , Elo_FromId( lo*100+hi ) , i );
		sELO_EFFECT e = Elo_Effect( a , b , 4 , 100 ), f = Elo_Effect( b , a , 4 , 100 );
		is( "o mesmo efeito dos dois lados" , memcmp( &e , &f , sizeof(e) ) , 0 );
		is( "todo Elo enche a barra" , e.bar>=4 , 1 );
		is( "o alvo nunca recebe mais que com a Brecha" , e.more<=8 , 1 );
	}
	for ( int i=0; i<ELO_COUNT; i++ ) {
		is( "cada par de classes tem o seu" , seen[i]>0 , 1 );
		is( "nome cabe no aviso" , strlen( EloName[i].name )<=24 , 1 );
	}
	is( "classe 0" , Elo_Index( 0 , 5 ) , -1 );
	is( "classe 12" , Elo_Index( 5 , 12 ) , -1 );
	is( "numero quebrado do arquivo" , Elo_FromId( 1213 ) , -1 );

	sELO_EFFECT light = Elo_Effect( 6 , 8 , 4 , 100 );
	is( "Juramento de Luz protege" , light.guard , 8 );
	is( "e cura" , light.heal , 5 );
	is( "Irmaos de Escudo, metade a mais" , Elo_Effect( 6 , 6 , 4 , 100 ).guard , 12 );
	is( "forca pela metade" , Elo_Effect( 6 , 8 , 4 , 50 ).guard , 4 );
	is( "forca 0 deixa so a barra" , Elo_Effect( 1 , 4 , 4 , 0 ).bar , 4 );
	// the server clock passes 2^31 on a machine that has been on for some time: a free place has to stay the oldest
	is( "lugar vazio, relogio alto" , Elo_Older( 0 , 2913821041u ) , 1 );
	is( "lugar vazio, relogio baixo" , Elo_Older( 0 , 5000 ) , 1 );
	is( "usado nao vem antes do vazio" , Elo_Older( 2913821041u , 0 ) , 0 );
	is( "o mais antigo" , Elo_Older( 2913821041u , 2913822041u ) , 1 );
	is( "na virada do relogio" , Elo_Older( 4294967000u , 500 ) , 1 );
	is( "o ultimo titulo pede todos" , Elo_TitleAt( ELO_TITLES-1 ) , 66 );
	printf( bad ? "%d erros\n" : "tudo certo\n" , bad );
	return bad!=0;
}
