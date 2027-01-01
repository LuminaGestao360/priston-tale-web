// Beta.cpp - the beta event: on until a GM ends it. See beta.md. Server side only.
// While it is on: EXP and drop times three, more maximum HP and MP, HP and MP that come back by themselves, and the
// Item Shop's Presa de Vampiro and Recarga de Mana for everybody. Each account gets gold and gems once.
//
// Beta.txt (server folder, reread every minute):
//   ligado 1           the state before any GM command
//   exp 300            percent of the normal EXP (300 = three times)
//   drop 300           the same for the items and gold monsters drop
//   ouro 10000000      once per account, one bag in the Item Distributor
//   gemas_conta 30000  what each account gets in all, straight to the balance: raising it gives the difference to who
//                      already got less
//   vida 100 5         extra maximum HP: 100 + 5 for each level
//   mana 100 5         the same for MP
//   restaura 3 6       3% of the HP and of the MP, every 6 seconds
//
// Files:
//   BetaEstado.txt                      1 on, 0 ended: written by the GM commands, wins over "ligado". It is outside
//                                       DataServer, so wiping the accounts at the end of the beta does not turn it on again
//   BetaTesters.txt                     account;date;character of who played the beta: also outside DataServer, for the
//                                       beta tester's gift
//   DataServer\Beta\<nn>\<conta>.ouro   the account got the gold (.gemas: how many gems it got, one line per gift;
//                                       "1" is from when the gift was 10000)
// Chat: /beta (anybody: is it on?), /beta_ligar and /beta_encerrar (accounts of *GM_ACCOUNT only).
// Page: #PTDAILY|BETA|on|exp|drop with the missions request (/diarias_dados) and when it is turned on or off.
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int rsSetNoticeMessage( char *szMessage );
int rsBeginnerBuff_Send( rsPLAYINFO *lpPlayInfo );		// OnSever.cpp: calls Beta_Buff
int Aura_IsGm( rsPLAYINFO *p );							// Aura.cpp: an account of *GM_ACCOUNT
int Loja_AddGems( const char *szID , int amount );		// Loja.cpp
int BetaAberto_On();									// BetaAberto.cpp: who plays the open beta is a tester too

struct sBETA_CFG { int on, exp, drop, gold, gems, hp, hpLevel, mp, mpLevel, back, backSecs; };
static sBETA_CFG Cfg;
static int Loaded = 0, State = -1;		// State: BetaEstado.txt, -1 no file
static DWORD dwLoaded = 0;

struct sBETA_SLOT { char name[32]; DWORD dwSeen; DWORD dwSent; int level; int on; int listed; };
static sBETA_SLOT Slot[CONNECTMAX];

static int Beta_Limit( int v , int lo , int hi ) { return v<lo ? lo : ( v>hi ? hi : v ); }

static void Load()
{
	FILE *fp; char line[120], k[24]; int a, b;
	if ( Loaded && GetTickCount()-dwLoaded<60000 ) return;
	if ( !Loaded ) {
		State = -1;
		fp = fopen( "BetaEstado.txt" , "r" );
		if ( fp ) { if ( fscanf( fp , "%d" , &a )==1 ) State = a ? 1 : 0; fclose( fp ); }
	}
	Loaded = 1; dwLoaded = GetTickCount();
	ZeroMemory( &Cfg , sizeof(Cfg) );		// without Beta.txt there is no event
	Cfg.exp = Cfg.drop = 100; Cfg.backSecs = 6;
	fp = fopen( "Beta.txt" , "r" );
	if ( !fp ) { Cfg.on = -1; return; }
	while ( fgets( line , sizeof(line) , fp ) ) {
		a = b = 0;
		if ( line[0]=='/' || line[0]=='#' || sscanf( line , "%23s %d %d" , k , &a , &b )<2 ) continue;
		if ( !lstrcmpi( k , "ligado" ) ) Cfg.on = a ? 1 : 0;
		else if ( !lstrcmpi( k , "exp" ) ) Cfg.exp = Beta_Limit( a , 100 , 500 );
		else if ( !lstrcmpi( k , "drop" ) ) Cfg.drop = Beta_Limit( a , 100 , 500 );
		else if ( !lstrcmpi( k , "ouro" ) ) Cfg.gold = Beta_Limit( a , 0 , 100000000 );
		else if ( !lstrcmpi( k , "gemas_conta" ) ) Cfg.gems = Beta_Limit( a , 0 , 100000 );
		else if ( !lstrcmpi( k , "vida" ) ) { Cfg.hp = Beta_Limit( a , 0 , 2000 ); Cfg.hpLevel = Beta_Limit( b , 0 , 20 ); }
		else if ( !lstrcmpi( k , "mana" ) ) { Cfg.mp = Beta_Limit( a , 0 , 2000 ); Cfg.mpLevel = Beta_Limit( b , 0 , 20 ); }
		else if ( !lstrcmpi( k , "restaura" ) ) { Cfg.back = Beta_Limit( a , 0 , 20 ); Cfg.backSecs = Beta_Limit( b , 2 , 60 ); }
	}
	fclose( fp );
}

int Beta_On()
{
	Load();
	if ( Cfg.on<0 ) return FALSE;
	return State>=0 ? State : Cfg.on;
}

int Beta_ExpPercent() { return Beta_On() ? Cfg.exp-100 : 0; }		// what is added to the other events' percent
int Beta_DropTimes() { return Beta_On() ? Cfg.drop : 100; }			// percent of the normal chance

// How many rolls a monster gives, at most 20 more so a boss does not flood the map
int Beta_DropRolls( int rolls )
{
	int more = rolls*( Beta_DropTimes()-100 );
	if ( rolls<1 || more<1 ) return rolls;
	more = more/100 + ( rand()%100<more%100 ? 1 : 0 );
	return rolls + ( more<20 ? more : 20 );
}

// The event's HP and MP travel in the helper NPCs' blessing, which every game already understands. With a blessing on,
// both add up. It lasts an hour and is sent again before that, so it ends by itself if the server goes away.
void Beta_Buff( rsPLAYINFO *p , smTRANS_COMMAND *t )
{
	if ( !Beta_On() ) return;
	int level = p->smCharInfo.Level;
	DWORD info = (DWORD)t->LParam, hpmp = (DWORD)t->SParam;
	if ( t->WParam<=0 ) { info = 3|( 1<<8 ); hpmp = 0; t->EParam = 0; }
	int exp = Beta_Limit( (int)( ( info>>16 )&0xFF )+Cfg.exp-100 , 0 , 255 );
	int drop = Beta_Limit( (int)( ( info>>24 )&0xFF )+Cfg.drop-100 , 0 , 255 );
	int hp = Beta_Limit( (int)( hpmp&0xFFFF )+Cfg.hp+Cfg.hpLevel*level , 0 , 8000 );
	int mp = Beta_Limit( (int)( hpmp>>16 )+Cfg.mp+Cfg.mpLevel*level , 0 , 8000 );
	t->WParam = 3600;
	t->LParam = (int)( ( info&0xFFFF )|( (DWORD)exp<<16 )|( (DWORD)drop<<24 ) );
	t->SParam = (int)( (DWORD)hp|( (DWORD)mp<<16 ) );
	t->EParam = ( t->EParam&0xFFFF )|( 60<<16 );
}

// ---- once per account -------------------------------------------------------------------------
static void SafeId( const char *szID , char *id , unsigned *hash )
{
	unsigned h = 0; int n = 0;
	for ( const char *q=szID; *q && n<72; q++ ) {		// two different IDs never share a mark
		unsigned char c = (unsigned char)tolower( (unsigned char)*q );
		h = h*31 + c;
		if ( isalnum( c ) && c<128 ) id[n++] = (char)c;
		else { wsprintf( id+n , "_%02x" , (int)c ); n += 3; }
	}
	id[n] = 0; *hash = h;
}

static void MarkFile( rsPLAYINFO *p , const char *kind , char *file )
{
	char id[80]; unsigned h;
	SafeId( p->szID , id , &h );
	CreateDirectory( "DataServer\\Beta" , NULL );
	wsprintf( file , "DataServer\\Beta\\%02d" , (int)( h%100 ) );
	CreateDirectory( file , NULL );
	wsprintf( file , "DataServer\\Beta\\%02d\\%s.%s" , (int)( h%100 ) , id , kind );
}

// TRUE the first time only. The mark is written before the prize: a server that falls in between must not give it twice.
static int MarkOnce( rsPLAYINFO *p , const char *kind )
{
	char file[160]; FILE *fp;
	MarkFile( p , kind , file );
	fp = fopen( file , "r" );
	if ( fp ) { fclose( fp ); return FALSE; }
	fp = fopen( file , "w" );
	if ( !fp ) return FALSE;
	int ok = fprintf( fp , "1\n" )>0;
	if ( fclose( fp ) ) ok = FALSE;
	return ok;
}

// How many gems are still owed to the account, already written down as given
static int GemsDue( rsPLAYINFO *p )
{
	char file[160], line[32]; FILE *fp; int got = 0, n;
	if ( Cfg.gems<1 ) return 0;
	MarkFile( p , "gemas" , file );
	fp = fopen( file , "r" );
	if ( fp ) {
		got = 10000;		// "1", or a mark cut short by a crash
		while ( fgets( line , sizeof(line) , fp ) ) if ( sscanf( line , "%d" , &n )==1 && n>got ) got = n;
		fclose( fp );
	}
	if ( got>=Cfg.gems ) return 0;
	fp = fopen( file , "a" );		// never emptied: what was written before stays
	if ( !fp ) return 0;
	int ok = fprintf( fp , "%d\n" , Cfg.gems )>0;
	if ( fclose( fp ) ) ok = FALSE;
	return ok ? Cfg.gems-got : 0;
}

static void Gifts( rsPLAYINFO *p )
{
	char msg[160]; int gems = GemsDue( p );
	if ( gems>0 ) {
		Loja_AddGems( p->szID , gems );
		wsprintf( msg , "> Evento do beta: +%d gemas para testar a Loja. Ja estao no seu saldo!" , gems );
		SendQuickMessage2( p , msg );
	}
	// from level 20 on: before that it does not fit in the bag and only got in the way of the beginner's first items
	if ( Cfg.gold>0 && (int)p->smCharInfo.Level>=20 && rsPostBoxFree( p )>0 && MarkOnce( p , "ouro" ) ) {
		rsAddPostBoxMoney( p , Cfg.gold , "Evento do beta" );
		wsprintf( msg , "> Evento do beta: %d de ouro no Distribuidor de Itens." , Cfg.gold );
		SendQuickMessage2( p , msg );
	}
}

// BetaTesters.txt: one line per account, the first time it is seen with the event on
static void ListTester( rsPLAYINFO *p )
{
	char line[160]; FILE *fp; int n = lstrlen( p->szID ); SYSTEMTIME st;
	fp = fopen( "BetaTesters.txt" , "r" );
	if ( fp ) {
		int found = 0;
		while ( !found && fgets( line , sizeof(line) , fp ) ) found = !_strnicmp( line , p->szID , n ) && line[n]==';';
		fclose( fp );
		if ( found ) return;
	}
	fp = fopen( "BetaTesters.txt" , "a" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%s;%04d-%02d-%02d;%s\n" , p->szID , st.wYear , st.wMonth , st.wDay , p->smCharInfo.szName );
	fclose( fp );
}

void Efeitos_SendState( rsPLAYINFO *p );		// Efeitos.cpp: this server can end an effect

static void SendState( rsPLAYINFO *p )
{
	char msg[80]; int on = Beta_On();
	wsprintf( msg , "#PTDAILY|BETA|%d|%d|%d" , on , Cfg.exp , Cfg.drop );
	SendQuickMessage2( p , msg );
}

static int InWorld( rsPLAYINFO *p ) { return p->lpsmSock && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

static void SendBuff( rsPLAYINFO *p , sBETA_SLOT *s )
{
	s->dwSent = GetTickCount(); s->level = p->smCharInfo.Level; s->on = Beta_On();
	rsBeginnerBuff_Send( p );
}

static void Restore( rsPLAYINFO *p , int code , int amount )
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t); t.code = code; t.WParam = amount; t.EParam = p->dwObjectSerial;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
}

// Once per timer tick (0.1 s)
void Beta_Tick()
{
	static DWORD dwLast = 0; static int second = 0;
	DWORD now = GetTickCount(); int on;
	if ( now-dwLast<1000 ) return;
	dwLast = now; second++;
	on = Beta_On();
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i]; sBETA_SLOT *s = &Slot[i];
		if ( !InWorld( p ) ) { s->name[0] = 0; continue; }
		if ( lstrcmp( s->name , p->smCharInfo.szName ) ) {
			ZeroMemory( s , sizeof(*s) );
			lstrcpyn( s->name , p->smCharInfo.szName , sizeof(s->name) );
			s->dwSeen = now;
		}
		if ( now-s->dwSeen<8000 ) continue;		// the game is still reading the character: it would drop the blessing
		int helperOver = on && p->dwBeginnerBuff_Time && p->dwBeginnerBuff_Time<=(DWORD)tServerTime;
		if ( helperOver ) p->dwBeginnerBuff_Time = 0;		// its HP and MP leave the sum
		if ( s->on!=on || ( on && ( !s->dwSent || s->level!=(int)p->smCharInfo.Level || helperOver || now-s->dwSent>1800000 ) ) ) SendBuff( p , s );
		// not in the castle, where the shop's own potions do not work either (Svr_Damge.cpp), nor for the dead
		if ( !on || !Cfg.back || p->Position.Area==rsCASTLE_FIELD || p->smCharInfo.Life[0]<=0 || ( second+i )%Cfg.backSecs ) continue;
		int life = p->smCharInfo.Life[1], mana = p->smCharInfo.Mana[1];
		if ( p->smCharInfo.Life[0]<life ) Restore( p , smTRANSCODE_VAMPRIC_CUSPID , 1+life*Cfg.back/100 );
		if ( mana<100+(int)p->smCharInfo.Level*10 ) mana = 100+p->smCharInfo.Level*10;		// the server's copy is the one of the login
		Restore( p , smTRANSCODE_MANA_RECHARGING , 1+mana*Cfg.back/100 );
	}
}

static void Switch( rsPLAYINFO *gm , int on )
{
	char msg[200]; FILE *fp;
	Loaded = 0; Load();
	if ( Cfg.on<0 ) { SendQuickMessage2( gm , "#PTDAILY|GM|ERR|falta o arquivo Beta.txt no servidor." ); return; }
	int was = Beta_On();
	fp = fopen( "BetaEstado.txt" , "w" );
	int ok = fp && fprintf( fp , "%d\n" , on )>0;
	if ( fp && fclose( fp ) ) ok = 0;
	if ( !ok ) { SendQuickMessage2( gm , "#PTDAILY|GM|ERR|nao consegui gravar. O evento ficou como estava." ); return; }
	State = on;
	if ( was!=on ) {
		if ( on ) wsprintf( msg , "Evento do beta LIGADO: EXP %d%%, drop %d%%, mais HP e MP e recuperacao para todos!" , Cfg.exp , Cfg.drop );
		else lstrcpy( msg , "O evento do beta terminou. Obrigado por jogar!" );
		rsSetNoticeMessage( msg );
		for ( int i=0; i<CONNECTMAX; i++ ) if ( InWorld( &rsPlayInfo[i] ) ) {
			SendState( &rsPlayInfo[i] );
			if ( on ) { ListTester( &rsPlayInfo[i] ); Gifts( &rsPlayInfo[i] ); }
		}
	}
	wsprintf( msg , "> Evento do beta: %s." , on ? "ligado" : "encerrado" );
	SendQuickMessage2( gm , msg );
	wsprintf( msg , "#PTDAILY|GM|OK|evento do beta %s." , on ? "ligado" : "encerrado" );
	SendQuickMessage2( gm , msg );
}

// Returns TRUE when the message was a command of this file. /diarias_dados returns FALSE: the others answer it too.
int Beta_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	char msg[200];
	if ( !p || !p->szID[0] || !p->smCharInfo.szName[0] ) return FALSE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) {		// the page asks when the character is in the world
		int i = (int)( p-rsPlayInfo ), on = Beta_On();
		SendState( p );
		Efeitos_SendState( p );
		if ( ( on || BetaAberto_On() ) && i>=0 && i<CONNECTMAX && !Slot[i].listed ) { ListTester( p ); Slot[i].listed = 1; }
		if ( on ) {
			if ( i>=0 && i<CONNECTMAX ) {
				Slot[i].dwSent = 0;		// the blessing again: the first one may have come too early
			}
			Gifts( p );
		}
		return FALSE;
	}
	if ( lstrcmpi( szChatCommand , "/beta" )==0 ) {
		if ( Beta_On() ) wsprintf( msg , "> Evento do beta ligado: EXP %d%%, drop %d%%, +%d de HP e +%d de MP no seu nivel." , Cfg.exp , Cfg.drop ,
			Cfg.hp+Cfg.hpLevel*(int)p->smCharInfo.Level , Cfg.mp+Cfg.mpLevel*(int)p->smCharInfo.Level );
		else lstrcpy( msg , "> O evento do beta nao esta ligado." );
		SendQuickMessage2( p , msg );
		return TRUE;
	}
	int on = !lstrcmpi( szChatCommand , "/beta_ligar" ), off = !lstrcmpi( szChatCommand , "/beta_encerrar" );
	if ( !on && !off ) return FALSE;
	if ( !Aura_IsGm( p ) ) { SendQuickMessage2( p , "#PTDAILY|GM|ERR|so a conta de GM liga ou encerra o evento." ); return TRUE; }
	Switch( p , on );
	return TRUE;
}
