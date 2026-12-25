// Checks the sums of the Forca do Mundo (SrcServer/ForcaConta.h) against the table of forca.md, without the server:
//   g++ -D__int64="long long" -I"[project]/src/SrcServer" tools/forca/teste.cpp -o /tmp/forca && /tmp/forca
#include <stdio.h>
#include "ForcaConta.h"

static int bad = 0;
static void is( const char *what , int got , int want )
{
	if ( got!=want ) { bad++; printf( "ERRO %s: %d, devia ser %d\n" , what , got , want ); }
}

int main()
{
	sFORCA_CFG c = Forca_Default();
	is( "sem asa" , Forca_Wing( c , 0 , 5 ) , 0 );
	is( "so asa de conquista" , Forca_Wing( c , 1<<4 , 5 ) , 0 );
	is( "Folha" , Forca_Wing( c , 1<<1 , 0 ) , 20 );
	is( "Folha, Andorinha e Cristal" , Forca_Wing( c , 2|4|8 , 0 ) , 60 );
	is( "Dragao com brilho 5" , Forca_Wing( c , 2|4|8|(1<<12) , 5 ) , 170 );
	is( "Ataque, dano" , Forca_Pet( c , 11 , 0 , FM_DANO ) , 150 );
	is( "Ataque, vida" , Forca_Pet( c , 11 , 0 , FM_VIDA ) , 50 );
	is( "Defesa, dano" , Forca_Pet( c , 11 , 1 , FM_DANO ) , 50 );
	is( "Defesa, vida" , Forca_Pet( c , 11 , 1 , FM_VIDA ) , 150 );
	is( "Cura" , Forca_Pet( c , 11 , -1 , FM_VIDA ) , 100 );
	is( "sem pet" , Forca_Pet( c , 0 , 0 , FM_DANO ) , 0 );
	for ( int n=1; n<=11; n++ ) if ( Forca_Pet( c , n , 0 , FM_DANO )<n*10 ) is( "Ataque nunca pior que antes" , n , 0 );
	is( "album 6" , Forca_Album( c , 6 ) , 0 );
	is( "album 56" , Forca_Album( c , 56 ) , 80 );
	is( "marcos 7" , Forca_Marks( c , 7 ) , 0 );
	is( "marcos 8" , Forca_Marks( c , 8 ) , 5 );
	is( "marcos 64" , Forca_Marks( c , 64 ) , 40 );
	is( "marcos demais" , Forca_Marks( c , 80 ) , 40 );
	int next = -1;
	is( "cla sem semana" , Forca_Clan( c , 0 , &next ) , 0 );
	is( "a primeira pede 2" , next , 2 );
	is( "2 semanas" , Forca_Clan( c , 2 , &next ) , 10 );
	is( "e a seguinte 6" , next , 6 );
	is( "23 semanas" , Forca_Clan( c , 23 , &next ) , 30 );
	is( "24 semanas" , Forca_Clan( c , 24 , &next ) , 40 );
	is( "nao ha mais" , next , 0 );
	is( "nunca passa de 4%" , Forca_Clan( c , 500 , NULL ) , 40 );
	int p[FM_KINDS][2] = { {170,170} , {120,120} , {100,100} , {100,100} , {100,100} , {80,80} , {50,50} , {40,40} , {40,40} };
	is( "tudo feito" , Forca_Sum( c , p , FM_DANO ) , 800 );
	p[FM_PET][FM_DANO] = 150;
	is( "o teto segura" , Forca_Sum( c , p , FM_DANO ) , 800 );
	int m = 0; for ( int i=0; i<FM_KINDS; i++ ) m += c.max[i];
	is( "os maximos somam o teto" , m , c.top );
	c.on = 0;
	is( "desligada" , Forca_Sum( c , p , FM_DANO ) , 0 );
	is( "golpe" , (int)Forca_Apply( 1000 , 800 ) , 1800 );
	is( "golpe grande" , (int)( Forca_Apply( 2000000000 , 800 )/1000000 ) , 3600 );
	puts( bad ? "com erros" : "tudo certo" );
	return bad!=0;
}
