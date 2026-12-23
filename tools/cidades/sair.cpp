// sair.exe: pede ao server.exe para fechar pelo menu Quit, que grava todos os personagens e sai (atualizar.sh, na VPS).
// Compilar: x86_64-w64-mingw32-g++ -O2 -s -static -o sair.exe sair.cpp -luser32
// Saida: 0 = pedido entregue, 1 = janela do servidor nao achada.
#include <windows.h>
#define ID_QUIT 40004			// resource.h do servidor
static int Found = 0;
static BOOL CALLBACK Each( HWND h , LPARAM )
{
	char title[256] = "";
	GetWindowTextA( h , title , sizeof(title) );
	if ( !strstr( title , "GameServer" ) || !GetMenu( h ) ) return TRUE;
	if ( PostMessageA( h , WM_COMMAND , ID_QUIT , 0 ) ) Found++;
	return TRUE;
}
int main() { EnumWindows( Each , 0 ); return Found ? 0 : 1; }
