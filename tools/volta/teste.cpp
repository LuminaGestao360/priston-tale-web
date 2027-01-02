// g++ -o /tmp/volta tools/volta/teste.cpp && /tmp/volta    as contas da recepcao de quem volta (VoltaConta.h)
#include <cstdio>
#define __int64 long long
#include "../../[project]/src/SrcServer/VoltaConta.h"
static int bad = 0;
static void ok( int c , const char *s ) { if ( !c ) { bad++; printf( "ERRO: %s\n" , s ); } }
int main()
{
	sVT_CFG c = { 1 , 7 , 50 , 72 }; const long long H = 3600, T = 1800000000;
	sVT v = {};
	ok( !Volta_Came( &v , &c , 0 , 100 , T ) && v.last==100 , "personagem e conta novos nao ganham" );
	ok( !Volta_Came( &v , &c , 50 , 106 , T ) , "trocar para um personagem parado nao e voltar: vale a conta" );
	ok( Volta_Came( &v , &c , 106 , 113 , T ) && v.away==7 , "7 dias fora" );
	ok( Volta_Left( &v , &c , T )==72*H && Volta_Left( &v , &c , T+72*H-1 )==1 && !Volta_Left( &v , &c , T+72*H ) , "dura 72 horas" );
	v.seen = 1;
	ok( !Volta_Came( &v , &c , 113 , 113 , T+H ) && v.seen && Volta_Left( &v , &c , T+H )==71*H , "entrar de novo nao recomeca nem mostra outra vez" );
	ok( Volta_Came( &v , &c , 113 , 133 , T+500*H ) && v.away==20 && !v.seen , "outra volta, outra recepcao" );
	sVT o = {}; ok( Volta_Came( &o , &c , 90 , 100 , T ) && o.away==10 , "conta ainda sem ficha: vale o personagem" );
	ok( Volta_Left( &o , &c , T-999*H )==72*H , "relogio que voltou nao estica o bonus" );
	sVT_CFG off = { 0 , 7 , 50 , 72 }; sVT p = { 10 , 0 , 0 , 0 };
	ok( !Volta_Came( &p , &off , 10 , 90 , T ) && p.last==90 && !Volta_Left( &o , &off , T ) , "desligada" );
	puts( bad ? "FALHOU" : "tudo certo" ); return bad;
}
