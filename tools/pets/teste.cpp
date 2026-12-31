// Checks how a companion grows (sinbaram/sinPetBonus.h) against pets.md, without the server:
//   g++ -I"[project]/src/sinbaram" tools/pets/teste.cpp -o /tmp/pets && /tmp/pets
#include <stdio.h>
#include "sinPetBonus.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}
static int Sum( int from , int to )		// points from the level "from" to the level "to"
{
	int n = 0;
	for ( int i=from; i<to; i++ ) n += sinPet_Need( i );
	return n;
}

int main()
{
	is( "do 1 ao 10" , Sum( 1 , 10 ) , 855 );
	is( "do 10 ao 20" , Sum( 10 , 20 ) , 26220 );
	is( "do 20 ao 30" , Sum( 20 , 30 ) , 182550 );
	for ( int i=1; i<PET_LEVELS-1; i++ ) if ( sinPet_Need( i+1 )<=sinPet_Need( i ) ) is( "cada nivel pede mais" , i , 0 );
	for ( int i=1; i<PET_LEVELS; i++ ) if ( sinPet_Need( i )>30*i*i ) is( "nunca mais do que antes" , i , 0 );
	is( "filhote para no 10" , sinPet_Top( 0 ) , 10 );
	is( "jovem para no 20" , sinPet_Top( 1 ) , 20 );
	is( "adulto para no 30" , sinPet_Top( 2 ) , 30 );
	for ( int k=1; k<=PET_KINDS; k++ ) {
		sPETNOW low = { k, 1, 0, 0, 0, 0 }, high = { k, 30, 3, 5, 5, 0 };
		if ( sinPet_Power( low )<1 || sinPet_Power( high )>11 ) is( "a forca vai de 1 a 11" , k , 0 );
	}
	// treats in gems (10% each) take it from 1 to 30: never more than 10 for a level, and never one too many
	int all = 0;
	for ( int i=1; i<PET_LEVELS; i++ ) {
		int n = sinPet_Treats( i , 0 , 10 ), one = sinPet_Treat( i , 10 );
		if ( n>10 || n*one<sinPet_Need( i ) || ( n-1 )*one>=sinPet_Need( i ) ) is( "petiscos para um nivel" , n , i );
		all += n;
	}
	printf( "do 1 ao 30: %d petiscos em gemas\n" , all );
	is( "nivel cheio nao pede petisco" , sinPet_Treats( 10 , sinPet_Need( 10 ) , 10 ) , 0 );
	puts( bad ? "com erros" : "tudo certo" );
	return bad!=0;
}
