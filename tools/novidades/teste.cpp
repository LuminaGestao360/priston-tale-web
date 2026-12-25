// Checks the queue of the novelties (SrcServer/NovidadesFila.h) with the real letters of Cartas.txt, playing a character that
// reaches level 40 fast:
//   g++ -I"[project]/src/SrcServer" tools/novidades/teste.cpp -o /tmp/fila && /tmp/fila "[project]/dist/server/Cartas.txt"
#include <stdio.h>
#include <string.h>
#include "NovidadesFila.h"

int main( int argc , char **argv )
{
	static sNVITEM it[NV_MAX]; int count = 0, got[NV_MAX], n = 0, bad = 0, id, lv; char line[2000];
	FILE *fp = fopen( argc>1 ? argv[1] : "Cartas.txt" , "r" );
	if ( !fp ) { puts( "sem Cartas.txt" ); return 1; }
	while ( fgets( line , sizeof(line) , fp ) ) {
		if ( sscanf( line , "carta %d | %d" , &id , &lv )==2 ) { it[count].id = id; it[count].level = lv; it[count++].front = 0; }
		else if ( sscanf( line , "frente %d" , &id )==1 ) for ( int i=0; i<count; i++ ) if ( it[i].id==id ) it[i].front = 1;
	}
	fclose( fp );
	// one level a minute and a half to 40, fighting 25 of every 30 seconds
	int last = -1, before = -1, order80 = 0, level80 = 0;
	for ( int t=0; t<6*3600; t+=2 ) {
		int level = 1+t/90, in = t%30, calm = in<25 ? 0 : in-25;
		if ( level>40 ) level = 40;
		int k = Novidades_Next( it , count , got , n , level );
		if ( k<0 || !Novidades_Time( t , last , calm , level ) ) continue;
		if ( before>=0 && t-before<Novidades_Gap( level ) ) { bad++; printf( "ERRO: duas em %d s\n" , t-before ); }
		if ( calm<NV_CALM && last>=0 && t-last<Novidades_Gap( level )+NV_PATIENCE ) { bad++; puts( "ERRO: no meio da luta" ); }
		got[n++] = it[k].id; last = before = t;
		if ( it[k].id==80 ) { order80 = n; level80 = level; }
		printf( "%3d min  nivel %2d  carta %d (do nivel %d)\n" , t/60 , level , it[k].id , it[k].level );
	}
	int due = 0; for ( int i=0; i<count; i++ ) if ( it[i].level<=40 ) due++;
	if ( n!=due ) { bad++; printf( "ERRO: vieram %d de %d\n" , n , due ); }
	if ( order80<2 || got[order80-1]!=80 || level80>24 ) { bad++; puts( "ERRO: o teste de classe esperou demais" ); }
	// somebody who never stops fighting still gets them
	if ( Novidades_Time( 1000 , 0 , 0 , 80 )!=1 || Novidades_Time( 700 , 0 , 0 , 80 )!=0 || Novidades_Time( 700 , 0 , 0 , 30 )!=1 ) { bad++; puts( "ERRO: a caca automatica" ); }
	puts( bad ? "com erros" : "tudo certo" );
	return bad!=0;
}
