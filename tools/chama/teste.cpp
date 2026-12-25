// Checks the sums of the Chama do Cla (SrcServer/ChamaConta.h) without the server:
//   g++ -D__int64="long long" -I"[project]/src/SrcServer" tools/chama/teste.cpp -o /tmp/chama && /tmp/chama
#include <stdio.h>
#include "ChamaConta.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}

int main()
{
	sCHAMA_CFG c = Chama_Default();
	const __int64 monday = 1798416000;		// 2026-12-28 00:00, a Monday, already in Brasilia's time
	int week = Chama_Week( monday );
	is( "vira na segunda a meia-noite" , Chama_Week( monday-1 ) , week-1 );
	is( "dura ate domingo" , Chama_Week( monday+7*86400-1 ) , week );
	is( "o comeco da semana" , (int)( Chama_WeekStart( week )-monday ) , 0 );

	is( "cla pequeno conta como 3" , Chama_Members( c , 1 ) , 3 );
	is( "cla enorme conta como 30" , Chama_Members( c , 200 ) , 30 );
	is( "chefes de 5 membros" , Chama_Target( c , 3 , 5 ) , 50 );

	is( "o que ainda conta" , Chama_Counts( c , 0 , 5 , 3 ) , 1 );
	is( "ja fez tudo o que conta" , Chama_Counts( c , 0 , 6 , 1 ) , 0 );
	is( "nada negativo" , Chama_Counts( c , 0 , 0 , -2 ) , 0 );

	int me[CHAMA_GOALS] = { 1 , 9 , 1 , 9 , 2 };
	is( "quase nada em tudo nao basta" , Chama_Earned( c , me ) , 0 );
	me[2] = 2;
	is( "a parte de uma meta basta" , Chama_Earned( c , me ) , 1 );

	int got[CHAMA_GOALS] = { 6 , 29 , 6 , 30 , 0 };
	is( "metas cumpridas com 3 membros" , Chama_Met( c , got , 3 ) , 1|4|8 );
	is( "sao tres" , Chama_Bits( Chama_Met( c , got , 3 ) ) , c.need );
	c.quota[0] = 0;
	is( "meta desligada nao conta" , Chama_Met( c , got , 3 ) , 4|8 );
	is( "nem para a pessoa" , Chama_Counts( c , 0 , 0 , 5 ) , 0 );
	// a clan of three: nobody can light the week alone
	c = Chama_Default();
	for ( int g=0; g<CHAMA_GOALS; g++ ) is( "um sozinho no limite" , Chama_Counts( c , g , 0 , 100000 )<=Chama_Target( c , g , c.least ) , 1 );
	printf( bad ? "%d erros\n" : "tudo certo\n" , bad );
	return bad!=0;
}
