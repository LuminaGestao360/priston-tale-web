// Lojinha.cpp - a player's personal shop that stays open while its owner is offline. See lojinha.md.
//
// The shop itself lives in the seller's client: the server only relays it. When the shop opens, the client
// also sends its list to the server (smTRANSCODE_MYSHOP_ITEM with dwRecver 0; an old server ignores it).
// If the seller leaves a town with the shop open, the server puts a "stand" in the same place: the same
// look, balloon and list, for 3 days (VIP: 4 to 7). The buyer's client can't tell it from a player.
//
// Who owns what: the goods never leave the seller's character file until they are sold. The items shown
// are read from that file (the client's list only says which ones and the price). A sale is written to both
// character files together, once the buyer's client has saved with the item in its bag. If that save never
// comes, nothing changed on either side.
//
// The stand closes when its owner logs in with that character (before the file is read), when everything
// is sold, when the time is up or when the character is deleted. What was sold is told to the owner at login.
//
//   DataServer\Lojinhas\<character>.dat      one per stand; also the report, until the owner reads it
//   LogFile\Lojinha.log                      every opening, sale and closing
//
// To the page (Module.ptDaily):
//   #PTDAILY|LJ|A|days                                    the shop has just opened and will stay that long
//   #PTDAILY|LJ|S|reason;items sold;gold;items left       reason 1 owner is back, 2 all sold, 3 time is up
//   #PTDAILY|LJ|I|icon;price;name                            each item sold
//   #PTDAILY|LJ|Z|                                        end
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include <time.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\playsub.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "..\\netplay.h"
#include "onserver.h"

int Vip_LojinhaDias( rsPLAYINFO *p );		// Vip.cpp: 3 days, more with VIP
#define LOJ_MAX				300				// stands at the same time
#define LOJ_ITEMS			30
#define LOJ_VIEW			24				// stands a player receives, the nearest ones
#define LOJ_SEND_MS			2000			// how often (the client forgets who is silent for 7 s)
#define LOJ_SAVE_MS			45000			// how long the buyer's save may take
#define LOJ_PEND			64
#define LOJ_MONEY_MAX		100000000
#define LOJ_PLAY			512
#define LOJ_REC_HEAD		44				// RECORD_ITEM_INFO_HEAD_SIZE (record.cpp)
#define LOJ_FILE_MIN		16384			// srRECORD_DEFAULT_SIZE (record.cpp)
#define TRANS_VIEW_LIMIT	(64*64)			// OnSever.cpp
#define LOJ_MAGIC			0x314A4F4C

enum { LOJ_FREE = 0 , LOJ_SALE , LOJ_HELD , LOJ_SOLD };
enum { LOJ_OPEN = 0 , LOJ_BACK , LOJ_ALLSOLD , LOJ_TIMEUP };

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int	rsFindInvenItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );
int	rsAddInvenItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );
int	rsDeleteInvenItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );
DWORD GetNewObjectSerial();

struct sLOJ_ITEM {
	int			State;
	int			Price;
	short		Posi[2];
	sITEMINFO	Item;
};

// also the file
struct sLOJ {
	DWORD		dwMagic;
	int			Size;
	int			State;
	int			Sold , SoldMoney;
	int			Money;						// the owner's gold in the character file
	__int64		tEnd;
	char		szID[64];
	char		szName[64];
	char		szMsg[128];
	DWORD		dwMsgCode;
	DWORD		dwSerial;					// new at every start
	DWORD		Area;
	int			x , y , z;
	smCHAR_INFO	Info;
	char		Play[LOJ_PLAY];				// smTRANS_PLAYDATA: what the owner's client was sending, standing still
	sLOJ_ITEM	Item[LOJ_ITEMS];
};

// what the client said it is selling
struct sLOJ_LIST {
	DWORD	dwSerial;
	int		Count , Told;
	struct { DWORD dwCode , dwHead , dwSum; int Price; short Posi[2]; } Item[LOJ_ITEMS];
};

struct sLOJ_PEND {
	rsPLAYINFO	*p;
	DWORD		dwSerial;
	sLOJ		*g;
	int			n;
	DWORD		dwTime;
};

static sLOJ			*Loj[LOJ_MAX];
static int			LojCount = 0;
static sLOJ_LIST	*LojList[CONNECTMAX];
static DWORD		LojSent[CONNECTMAX];
static sLOJ_PEND	Pend[LOJ_PEND];
static int			PendCount = 0;
static TRANS_RECORD_DATA	LojRec;			// the character file being read or changed

static int LojPotion( DWORD dwCode )
{
	return (dwCode&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1) || dwCode==(sinGG1|sin01);
}

static void LojLog( const char *szWhat , sLOJ *g , rsPLAYINFO *p , sLOJ_ITEM *it )
{
	SYSTEMTIME st;
	FILE *fp = fopen( "LogFile\\Lojinha.log" , "ab" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%04d-%02d-%02d %02d:%02d:%02d %s dono=%s/%s" , st.wYear , st.wMonth , st.wDay , st.wHour , st.wMinute , st.wSecond ,
		szWhat , g->szID , g->szName );
	if ( p ) fprintf( fp , " comprador=%s/%s" , p->szID , p->szName );
	if ( it ) fprintf( fp , " item=%s %08X %u %u preco=%d" , it->Item.ItemName , it->Item.CODE , it->Item.ItemHeader.Head , it->Item.ItemHeader.dwChkSum , it->Price );
	fprintf( fp , "\r\n" );
	fclose( fp );
}

static void LojFile( char *szName , char *szFile )
{
	wsprintf( szFile , "DataServer\\Lojinhas\\%s.dat" , szName );
}

static int LojSave( sLOJ *g )
{
	char szFile[256];
	CreateDirectory( "DataServer\\Lojinhas" , NULL );
	LojFile( g->szName , szFile );
	return Armazem_WriteFile( szFile , g , sizeof(sLOJ) , NULL , 0 );
}

static int LojLoad( const char *szFile , sLOJ *g )
{
	FILE *fp = fopen( szFile , "rb" );
	if ( !fp ) return FALSE;
	int len = (int)fread( g , 1 , sizeof(sLOJ) , fp );
	fclose( fp );
	if ( len!=(int)sizeof(sLOJ) || g->dwMagic!=LOJ_MAGIC || g->Size!=(int)sizeof(sLOJ) ) return FALSE;
	g->szID[63] = 0; g->szName[63] = 0; g->szMsg[127] = 0;
	return g->szName[0]!=0;
}

static sLOJ *LojByName( char *szName )
{
	for ( int i=0; i<LojCount; i++ ) if ( !lstrcmpi( Loj[i]->szName , szName ) ) return Loj[i];
	return NULL;
}

static sLOJ *LojBySerial( DWORD dwSerial )
{
	for ( int i=0; i<LojCount; i++ ) if ( Loj[i]->dwSerial==dwSerial ) return Loj[i];
	return NULL;
}

static void LojDrop( sLOJ *g )
{
	for ( int i=0; i<LojCount; i++ ) {
		if ( Loj[i]!=g ) continue;
		Loj[i] = Loj[--LojCount];
		delete g;
		return;
	}
}

//////////////////////////////////// the owner's character file ////////////////////////////////////

static int RecRead( char *szName )
{
	char szFile[256];
	GetUserDataFile( szName , szFile );
	FILE *fp = fopen( szFile , "rb" );
	if ( !fp ) return FALSE;
	ZeroMemory( &LojRec , sizeof(LojRec) );
	fread( &LojRec , 1 , sizeof(LojRec) , fp );
	fclose( fp );
	if ( !LojRec.code || LojRec.size<=0 || LojRec.DataSize<=0 || LojRec.DataSize>(int)sizeof(LojRec.Data) ) return FALSE;
	LojRec.smCharInfo.szName[31] = 0;
	return !lstrcmpi( LojRec.smCharInfo.szName , szName );
}

static int RecMoney()
{
	return LojRec.GameSaveInfo.LastMoeny>0 ? LojRec.GameSaveInfo.LastMoeny-1 : LojRec.smCharInfo.Money;
}

// Where the item is in LojRec.Data, -1 = not there. Only the bag: not worn, not held by the mouse, and not
// among those the server refused to that character (they vanish at the next login).
static int RecFind( DWORD dwCode , DWORD dwHead , DWORD dwSum , int *lpIndex , sRECORD_ITEM *lpItem )
{
	int pos = 0 , i;
	for ( i=0; i<LojRec.ThrowItemCount && i<THROW_ITEM_INFO_MAX; i++ )
		if ( LojRec.ThrowItemInfo[i].dwCode==dwCode && LojRec.ThrowItemInfo[i].dwKey==dwHead && LojRec.ThrowItemInfo[i].dwSum==dwSum ) return -1;
	for ( i=0; i<LojRec.ItemCount; i++ ) {
		sRECORD_ITEM it;
		if ( pos+4>LojRec.DataSize ) return -1;
		int size = ((int *)(LojRec.Data+pos))[0];
		if ( size<=4 || pos+size>LojRec.DataSize ) return -1;
		ZeroMemory( &it , sizeof(it) );
		DecodeCompress( LojRec.Data+pos , (BYTE *)&it , sizeof(it) );
		if ( it.sItemInfo.CODE==dwCode && it.sItemInfo.ItemHeader.Head==dwHead && it.sItemInfo.ItemHeader.dwChkSum==dwSum && it.ItemPosition==0 ) {
			if ( lpIndex ) *lpIndex = i;
			if ( lpItem ) memcpy( lpItem , &it , sizeof(it) );
			return pos;
		}
		pos += size;
	}
	return -1;
}

// The sale, in the owner's file: the item out, the gold in.
static int RecSell( sLOJ *g , sLOJ_ITEM *it )
{
	int index = 0;
	char szFile[256];
	if ( !RecRead( g->szName ) ) return FALSE;
	int pos = RecFind( it->Item.CODE , it->Item.ItemHeader.Head , it->Item.ItemHeader.dwChkSum , &index , NULL );
	if ( pos<0 || (__int64)RecMoney()+it->Price>LOJ_MONEY_MAX ) return FALSE;
	int size = ((int *)(LojRec.Data+pos))[0];
	memmove( LojRec.Data+pos , LojRec.Data+pos+size , LojRec.DataSize-pos-size );
	LojRec.DataSize -= size;
	ZeroMemory( LojRec.Data+LojRec.DataSize , size );
	LojRec.ItemCount--;
	if ( index<LojRec.ItemSubStart ) LojRec.ItemSubStart--;
	LojRec.size = (int)offsetof( TRANS_RECORD_DATA , Data )+LojRec.DataSize;
	LojRec.smCharInfo.Money += it->Price;
	if ( LojRec.GameSaveInfo.LastMoeny>0 ) LojRec.GameSaveInfo.LastMoeny += it->Price;
	GetUserDataFile( g->szName , szFile );
	int len = LojRec.size;
	if ( len<LOJ_FILE_MIN ) len = LOJ_FILE_MIN;
	if ( !Armazem_WriteFile( szFile , &LojRec , len , NULL , 0 ) ) return FALSE;
	g->Money = RecMoney();
	return TRUE;
}

//////////////////////////////////// a purchase ////////////////////////////////////

static void PendDrop( int i ) { Pend[i] = Pend[--PendCount]; }

static int PendAlive( sLOJ_PEND *q )
{
	return q->p->lpsmSock && q->p->dwObjectSerial==q->dwSerial;
}

// The buyer's save never came: the item goes back on sale and the gold back to the buyer. The buyer's
// client already shows the item, so it has to come in again (its last save is from before the purchase).
static void PendUndo( int i , int kick )
{
	sLOJ_PEND q = Pend[i];
	sLOJ_ITEM *it = &q.g->Item[q.n];
	PendDrop( i );
	it->State = LOJ_SALE;
	LojLog( "compra desfeita" , q.g , PendAlive( &q ) ? q.p : NULL , it );
	if ( !PendAlive( &q ) ) return;
	rsDeleteInvenItem( q.p , it->Item.CODE , it->Item.ItemHeader.Head , it->Item.ItemHeader.dwChkSum );
	q.p->AddServerMoney( it->Price , WHERE_PERSONAL_SHOP );
	if ( kick ) q.p->dwHopeDisconnectTime = dwPlayServTime+1;
}

static void LojClose( sLOJ *g , int why )
{
	g->State = why;
	LojSave( g );
	LojLog( why==LOJ_ALLSOLD ? "fechou: vendeu tudo" : why==LOJ_TIMEUP ? "fechou: acabou o prazo" : "fechou: o dono voltou" , g , NULL , NULL );
	LojDrop( g );
}

static void PendCommit( int i )
{
	sLOJ_PEND q = Pend[i];
	sLOJ *g = q.g;
	sLOJ_ITEM *it = &g->Item[q.n];
	int n , left = 0;
	if ( !RecSell( g , it ) ) { PendUndo( i , TRUE ); return; }
	PendDrop( i );
	if ( PendAlive( &q ) && q.p->lpRecordDataBuff && ((TRANS_RECORD_DATA *)q.p->lpRecordDataBuff)->size>0 )
		rsRecordMemoryBuffToFile( q.p , q.p->szName , q.p->lpRecordDataBuff );
	it->State = LOJ_SOLD;
	g->Sold++;
	g->SoldMoney += it->Price;
	LojLog( "vendeu" , g , q.p , it );
	for ( n=0; n<LOJ_ITEMS; n++ ) if ( g->Item[n].State==LOJ_SALE || g->Item[n].State==LOJ_HELD ) left++;
	if ( !left ) LojClose( g , LOJ_ALLSOLD );
	else LojSave( g );
}

// A character of this player was accepted by the server. Is the item in it?
int Lojinha_BuyerSaved( rsPLAYINFO *p )
{
	if ( !PendCount ) return FALSE;
	for ( int i=0; i<PendCount; i++ ) {
		if ( Pend[i].p!=p || Pend[i].dwSerial!=p->dwObjectSerial ) continue;
		sITEMINFO *it = &Pend[i].g->Item[Pend[i].n].Item;
		TRANS_RECORD_DATA *r = (TRANS_RECORD_DATA *)p->lpRecordDataBuff;
		if ( !r || r->size<=0 ) r = p->lpRecordBase ? &p->lpRecordBase->TransRecordData : NULL;
		if ( !r ) return FALSE;
		int found = rsFindInvenItem( p , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum )<0;		// already passed on
		int pos = 0;
		for ( int n=0; n<r->ItemCount && !found && pos+4<=r->DataSize; n++ ) {
			sRECORD_ITEM b;
			int size = ((int *)(r->Data+pos))[0];
			if ( size<=4 || pos+size>r->DataSize ) break;
			ZeroMemory( &b , sizeof(b) );
			DecodeCompress( r->Data+pos , (BYTE *)&b , LOJ_REC_HEAD );
			if ( b.sItemInfo.CODE==it->CODE && b.sItemInfo.ItemHeader.Head==it->ItemHeader.Head && b.sItemInfo.ItemHeader.dwChkSum==it->ItemHeader.dwChkSum ) found = TRUE;
			pos += size;
		}
		if ( found ) PendCommit( i );
		return found;
	}
	return FALSE;
}

static void LojReply( rsPLAYINFO *p , sLOJ *g , smTRANS_COMMAND_BUFF *b , int flag )
{
	sMYSHOP_ITEM_SERVER *q = (sMYSHOP_ITEM_SERVER *)b->Buff;
	smTRANS_COMMAND_BUFF out;
	ZeroMemory( &out , sizeof(out) );
	out.smTransCommand.size = sizeof(smTRANS_COMMAND)+sizeof(sMYSHOP_ITEM_SERVER);
	out.smTransCommand.code = smTRANSCODE_MYSHOP_TRADE;
	out.smTransCommand.LParam = p->dwObjectSerial;
	out.smTransCommand.SParam = g ? g->dwSerial : b->smTransCommand.LParam;
	memcpy( out.Buff , q , sizeof(sMYSHOP_ITEM_SERVER) );
	((sMYSHOP_ITEM_SERVER *)out.Buff)->SendFlag = flag;
	p->lpsmSock->Send2( (char *)&out , out.smTransCommand.size , TRUE );
}

// smTRANSCODE_MYSHOP_TRADE to somebody who is not a connected player.
int Lojinha_Trade( rsPLAYINFO *p , smTRANS_COMMAND_BUFF *b )
{
	sMYSHOP_ITEM_SERVER *q = (sMYSHOP_ITEM_SERVER *)b->Buff;
	int i , n = -1;
	if ( q->SendFlag!=1 || !p->TransInfoFlag || p->dwHopeDisconnectTime ) return FALSE;
	sLOJ *g = LojBySerial( b->smTransCommand.LParam );
	if ( !g ) { LojReply( p , NULL , b , 5 ); return FALSE; }						// the seller is not there
	if ( p->dwMyShopTradeTime>dwPlayServTime ) return FALSE;
	p->dwMyShopTradeTime = dwPlayServTime+500;
	for ( i=0; i<PendCount; i++ ) if ( Pend[i].p==p && Pend[i].dwSerial==p->dwObjectSerial ) break;
	if ( i<PendCount || PendCount>=LOJ_PEND ) {
		SendQuickMessage2( p , (char *)"> Lojinha: a compra anterior ainda esta sendo gravada, tente de novo em instantes." );
		return FALSE;
	}
	for ( i=0; i<LOJ_ITEMS; i++ ) {
		sLOJ_ITEM *it = &g->Item[i];
		if ( it->State==LOJ_SALE && it->Item.CODE==q->CODE && it->Item.ItemHeader.Head==q->Head && it->Item.ItemHeader.dwChkSum==q->CkSum ) { n = i; break; }
	}
	if ( n<0 ) { LojReply( p , g , b , 3 ); return FALSE; }							// already sold
	sLOJ_ITEM *it = &g->Item[n];
	if ( q->Price!=(DWORD)it->Price ) { q->Price = it->Price; LojReply( p , g , b , 7 ); return FALSE; }
	if ( p->ServerMoney<it->Price ) {
		SendQuickMessage2( p , (char *)"> Lojinha: voce nao tem ouro suficiente." );
		return FALSE;
	}
	if ( (__int64)g->Money+it->Price>LOJ_MONEY_MAX ) {
		SendQuickMessage2( p , (char *)"> Lojinha: o dono desta loja ja esta com o limite de ouro e nao pode vender agora." );
		return FALSE;
	}
	if ( rsAddInvenItem( p , it->Item.CODE , it->Item.ItemHeader.Head , it->Item.ItemHeader.dwChkSum )<0 ) return FALSE;
	p->SubServerMoney( it->Price , WHERE_PERSONAL_SHOP );
	it->State = LOJ_HELD;
	Pend[PendCount].p = p;
	Pend[PendCount].dwSerial = p->dwObjectSerial;
	Pend[PendCount].g = g;
	Pend[PendCount].n = n;
	Pend[PendCount].dwTime = dwPlayServTime;
	PendCount++;
	LojReply( p , g , b , 2 );
	return TRUE;
}

//////////////////////////////////// what the others see ////////////////////////////////////

int Lojinha_Call( rsPLAYINFO *p , DWORD dwSerial )
{
	static sMYSHOP shop;
	static BYTE buff[sizeof(sMYSHOP)*2+256];
	TRANS_TRADEITEMS t;
	sLOJ *g = LojBySerial( dwSerial );
	if ( !g ) return FALSE;
	ZeroMemory( &shop , sizeof(shop) );
	shop.CHAR_CODE = g->dwSerial;
	for ( int i=0; i<LOJ_ITEMS; i++ ) {
		if ( g->Item[i].State!=LOJ_SALE ) continue;
		shop.sMyShopItem[i].Price = g->Item[i].Price;
		shop.sMyShopItem[i].Posi[0] = g->Item[i].Posi[0];
		shop.sMyShopItem[i].Posi[1] = g->Item[i].Posi[1];
		memcpy( &shop.sMyShopItem[i].sItem , &g->Item[i].Item , sizeof(sITEMINFO) );
	}
	int len = EecodeCompress( (BYTE *)&shop , buff , sizeof(sMYSHOP) );
	if ( len>TRANS_TRADE_BUFF_SIZE ) return FALSE;									// the owner could not have opened it
	ZeroMemory( &t , sizeof(t) );
	memcpy( t.TradeBuff , buff , len );
	t.code = smTRANSCODE_MYSHOP_ITEM;
	t.size = len+48;
	t.dwSender = g->dwSerial;
	t.dwRecver = p->dwObjectSerial;
	return p->lpsmSock->Send( (char *)&t , t.size , TRUE );
}

int Lojinha_Message( rsPLAYINFO *p , DWORD dwSerial , DWORD dwCode )
{
	TRANS_CHATMESSAGE m;
	sLOJ *g = LojBySerial( dwSerial );
	if ( !g || g->dwMsgCode!=dwCode ) return FALSE;
	lstrcpy( m.szMessage , g->szMsg );
	m.code = smTRANSCODE_MYSHOP_MESSAGE;
	m.dwIP = 0;
	m.dwObjectSerial = dwSerial;
	m.size = 32+lstrlen( m.szMessage );
	return p->lpsmSock->Send( (char *)&m , m.size , TRUE );
}

int Lojinha_PlayerInfo( rsPLAYINFO *p , DWORD dwSerial )
{
	smTRNAS_PLAYERINFO t;
	sLOJ *g = LojBySerial( dwSerial );
	if ( !g || !p || !p->lpsmSock ) return FALSE;
	ZeroMemory( &t , sizeof(t) );
	memcpy( &t.smCharInfo , &g->Info , sizeof(smCHAR_INFO) );
	t.smCharInfo.dwObjectSerial = g->dwSerial;
	t.size = sizeof(t);
	t.code = smTRANSCODE_PLAYERINFO;
	t.dwObjectSerial = g->dwSerial;
	t.x = g->x; t.y = g->y; t.z = g->z;
	return p->lpsmSock->Send( (char *)&t , t.size , TRUE );
}

static void LojSendGroup( rsPLAYINFO *p , char *buff , char *end , int count )
{
	smPLAYDATA_GROUP *h = (smPLAYDATA_GROUP *)buff;
	h->code = smTRANSCODE_PLAYDATAGROUP;
	h->dwSendCode = p->SendPlayGroupCount&0x00FFFFFF;
	h->PlayDataCnt = count;
	ZeroMemory( end , sizeof(smTRANS_COMMAND) );									// the client looks for a command after the last one
	h->size = (int)( end-buff )+sizeof(smTRANS_COMMAND);
	p->lpsmSock->Send( buff , h->size , TRUE );
}

// Called with the other players' positions (srTransPlayUserData).
static void Lojinha_Welcome( rsPLAYINFO *p );

// Characters that have just been read from disk: once in the world, each is told what its shop sold.
#define LOJ_GREET			64
#define LOJ_GREET_MS		3000			// the page and the chat need a moment after the map appears
static struct { char szName[64]; DWORD dwSeen; } Greet[LOJ_GREET];
static int GreetLeft = 0 , GreetNext = 0;

static void GreetAdd( const char *szName )
{
	for ( int i=0; i<LOJ_GREET; i++ ) if ( Greet[i].szName[0] && !lstrcmpi( Greet[i].szName , szName ) ) { Greet[i].dwSeen = 0; return; }
	if ( !Greet[GreetNext].szName[0] ) GreetLeft++;
	lstrcpyn( Greet[GreetNext].szName , szName , sizeof(Greet[0].szName) );
	Greet[GreetNext].dwSeen = 0;
	GreetNext = ( GreetNext+1 )%LOJ_GREET;
}

static void GreetCheck( rsPLAYINFO *p )
{
	for ( int i=0; i<LOJ_GREET; i++ ) {
		if ( !Greet[i].szName[0] || lstrcmpi( Greet[i].szName , p->szName ) ) continue;
		if ( !Greet[i].dwSeen ) { Greet[i].dwSeen = dwPlayServTime ? dwPlayServTime : 1; return; }
		if ( dwPlayServTime-Greet[i].dwSeen<LOJ_GREET_MS ) return;
		Greet[i].szName[0] = 0;
		GreetLeft--;
		Lojinha_Welcome( p );
		return;
	}
}

void Lojinha_SendNear( rsPLAYINFO *p )
{
	if ( GreetLeft>0 && p->lpsmSock && p->TransInfoFlag && p->szName[0] ) GreetCheck( p );
	char buff[TRANS_BUFF_SIZE];
	sLOJ *near_[LOJ_VIEW];
	int dists[LOJ_VIEW] , n = 0 , i , k;
	int slot = (int)( p-rsPlayInfo );
	if ( !LojCount || slot<0 || slot>=CONNECTMAX || !p->lpsmSock || !p->TransInfoFlag ) return;
	if ( LojSent[slot] && dwPlayServTime-LojSent[slot]<LOJ_SEND_MS ) return;
	LojSent[slot] = dwPlayServTime;
	for ( i=0; i<LojCount; i++ ) {
		int x = ( Loj[i]->x-p->Position.x )>>FLOATNS , z = ( Loj[i]->z-p->Position.z )>>FLOATNS;
		if ( abs( x )>=TRANS_VIEW_LIMIT || abs( z )>=TRANS_VIEW_LIMIT ) continue;
		int d = x*x+z*z;
		if ( d>=DIST_TRANSLEVEL_HIGH ) continue;
		if ( n==LOJ_VIEW && d>=dists[n-1] ) continue;
		for ( k = n<LOJ_VIEW ? n++ : n-1; k>0 && dists[k-1]>d; k-- ) { dists[k] = dists[k-1]; near_[k] = near_[k-1]; }
		dists[k] = d; near_[k] = Loj[i];
	}
	char *q = buff+sizeof(smPLAYDATA_GROUP);
	int count = 0;
	for ( i=0; i<n; i++ ) {
		smTRANS_PLAYDATA *d = (smTRANS_PLAYDATA *)near_[i]->Play;
		if ( q+d->size+sizeof(smTRANS_COMMAND)>=buff+TRANS_BUFF_SIZE || count>=8 ) {
			LojSendGroup( p , buff , q , count );
			q = buff+sizeof(smPLAYDATA_GROUP); count = 0;
		}
		memcpy( q , d , d->size );
		((smTRANS_PLAYDATA *)q)->dwObjectSerial = near_[i]->dwSerial;
		q += d->size;
		count++;
	}
	if ( count ) LojSendGroup( p , buff , q , count );
}

//////////////////////////////////// opening a stand ////////////////////////////////////

// The seller's client sends its list when the shop opens and after every sale.
int Lojinha_List( rsPLAYINFO *p , TRANS_TRADEITEMS *t )
{
	static sMYSHOP shop;
	static BYTE buff[TRANS_TRADE_BUFF_SIZE+256];
	int slot = (int)( p-rsPlayInfo ) , len = t->size-48 , i;
	if ( slot<0 || slot>=CONNECTMAX || len<=4 || len>TRANS_TRADE_BUFF_SIZE ) return FALSE;
	ZeroMemory( &shop , sizeof(shop) );
	ZeroMemory( buff , sizeof(buff) );
	memcpy( buff , t->TradeBuff , len );
	if ( ((int *)buff)[0]!=len ) return FALSE;
	DecodeCompress( buff , (BYTE *)&shop , sizeof(shop) );
	sLOJ_LIST *l = LojList[slot];
	if ( !l ) { l = LojList[slot] = new sLOJ_LIST; ZeroMemory( l , sizeof(sLOJ_LIST) ); }
	int told = l->dwSerial==p->dwObjectSerial && l->Told;
	ZeroMemory( l , sizeof(sLOJ_LIST) );
	l->dwSerial = p->dwObjectSerial;
	for ( i=0; i<LOJ_ITEMS; i++ ) {
		sMYSHOP_ITEM *s = &shop.sMyShopItem[i];
		int price = (int)s->Price;
		if ( !s->sItem.CODE || LojPotion( s->sItem.CODE ) || price<=0 || price>LOJ_MONEY_MAX ) continue;
		l->Item[l->Count].dwCode = s->sItem.CODE;
		l->Item[l->Count].dwHead = s->sItem.ItemHeader.Head;
		l->Item[l->Count].dwSum = s->sItem.ItemHeader.dwChkSum;
		l->Item[l->Count].Price = price;
		l->Item[l->Count].Posi[0] = (short)s->Posi[0];
		l->Item[l->Count].Posi[1] = (short)s->Posi[1];
		l->Count++;
	}
	l->Told = told;
	if ( !told && l->Count ) {
		l->Told = TRUE;
		char msg[160];
		wsprintf( msg , "> Lojinha: se voce sair do jogo com a loja aberta, ela continua vendendo por ate %d dias (pocoes ficam de fora)." , Vip_LojinhaDias( p ) );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|LJ|A|%d" , Vip_LojinhaDias( p ) );
		SendQuickMessage2( p , msg );
	}
	return TRUE;
}

// The look of the owner, still: the last thing the client told the others.
static int LojLook( rsPLAYINFO *p , sLOJ *g )
{
	int cnt = p->PlayBuffSleep ? srPLAYBUFF_MAX : (int)( ( p->srRecvPlayBuffCnt-1 )&(srPLAYBUFF_MAX-1) );
	char *src = p->srPlayBuff[cnt];
	smTRANS_PLAYDATA *s = (smTRANS_PLAYDATA *)src , *d = (smTRANS_PLAYDATA *)g->Play;
	int size = p->srPlayBuffSize[cnt] , i , effect = FALSE;
	if ( size<(int)( sizeof(smTRANS_PLAYDATA)+sizeof(smTRANS_PLAYBUFF) ) || size>TRANS_BUFF_SIZE || s->code!=smTRANSCODE_TRANSPLAYDATA ) return FALSE;
	int bufs = s->PlayBuffCnt<1 ? 1 : s->PlayBuffCnt;
	char *q = src+sizeof(smTRANS_PLAYDATA)+bufs*sizeof(smTRANS_PLAYBUFF);
	if ( q>src+size ) return FALSE;
	memcpy( d , s , sizeof(smTRANS_PLAYDATA) );
	g->Info.bUpdateInfo[0] = s->bUpdateInfo[0];			// different ones make the client ask for the look again and again
	char *o = g->Play+sizeof(smTRANS_PLAYDATA);
	memcpy( o , q-sizeof(smTRANS_PLAYBUFF) , sizeof(smTRANS_PLAYBUFF) );
	smTRANS_PLAYBUFF *b = (smTRANS_PLAYBUFF *)o;
	b->PlayBuff.dwTargetSerial = 0;
	g->x = b->PlayBuff.x; g->y = b->PlayBuff.y; g->z = b->PlayBuff.z;
	o += sizeof(smTRANS_PLAYBUFF);
	d->PlayBuffCnt = 1;
	d->StartPosi = 0;
	d->dwTarget = 0;
	int kept = 0;
	for ( i=0; i<s->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] && q+(int)sizeof(smEFFECT_ITEM)<=src+size; i++ ) {
		smEFFECT_ITEM *e = (smEFFECT_ITEM *)q;
		if ( e->size<8 || q+e->size>src+size ) break;
		if ( ( e->code==smTRANSCODE_EFFECT_ITEM || e->code==smTRANSCODE_EFFECT_WEAPON || e->code==smTRANSCODE_EFFECT_PERSHOP ) &&
			o+e->size+sizeof(smEFFECT_ITEM)<=g->Play+LOJ_PLAY ) {
			memcpy( o , q , e->size );
			if ( e->code==smTRANSCODE_EFFECT_PERSHOP ) { ((smEFFECT_ITEM *)o)->dwItemCode = g->dwMsgCode; effect = TRUE; }
			o += e->size; kept++;
		}
		q += e->size;
	}
	if ( !effect ) {
		smEFFECT_ITEM *e = (smEFFECT_ITEM *)o;
		ZeroMemory( e , sizeof(smEFFECT_ITEM) );
		e->size = sizeof(smEFFECT_ITEM);
		e->code = smTRANSCODE_EFFECT_PERSHOP;
		e->dwItemCode = g->dwMsgCode;
		o += sizeof(smEFFECT_ITEM); kept++;
	}
	d->bEventInfo[TRANS_PLAYDATA_EVENT_EXT] = (BYTE)kept;
	d->size = (int)( o-g->Play );
	return TRUE;
}

// First thing when a player goes: a purchase whose save did not come is undone (before the character is written).
void Lojinha_BeforeLeave( rsPLAYINFO *p )
{
	if ( !p ) return;
	for ( int i=PendCount-1; i>=0; i-- ) if ( Pend[i].p==p ) PendUndo( i , FALSE );
}

// The character file is written. Was the shop open?
void Lojinha_Leave( rsPLAYINFO *p )
{
	int slot = (int)( p-rsPlayInfo ) , i , n = 0;
	if ( slot<0 || slot>=CONNECTMAX ) return;
	sLOJ_LIST *l = LojList[slot];
	LojList[slot] = NULL;
	LojSent[slot] = 0;
	if ( !l ) return;
	sLOJ *g = NULL;
	DWORD area = p->Position.Area;
	if ( l->dwSerial!=p->dwObjectSerial || !l->Count || !p->dwObjectSerial || !p->TransInfoFlag || !p->dwTradeMsgCode || !p->szTradeMessage[0] ||
		!p->szName[0] || p->szServerID[0] || p->HideMode || rsServerConfig.DisableThrowItem || !rsServerConfig.ServerInventoryMode ||
		p->dwHopeDisconnectTime || p->dwTime_Disconnect || p->BadPlayer || p->CrackWarning || lstrlen( p->szName )>40 ||
		area>=STAGE_AREA_MAX || !StageArea[area].lpField || StageArea[area].lpField->State!=FIELD_STATE_VILLAGE ||
		LojCount>=LOJ_MAX || LojByName( p->szName ) || !RecRead( p->szName ) ) goto end;

	g = new sLOJ;
	ZeroMemory( g , sizeof(sLOJ) );
	g->dwMagic = LOJ_MAGIC;
	g->Size = sizeof(sLOJ);
	lstrcpyn( g->szID , p->szID , sizeof(g->szID) );
	lstrcpyn( g->szName , p->szName , sizeof(g->szName) );
	lstrcpyn( g->szMsg , p->szTradeMessage , sizeof(g->szMsg) );
	g->dwMsgCode = p->dwTradeMsgCode;
	g->Area = area;
	g->tEnd = (__int64)time( NULL )+(__int64)Vip_LojinhaDias( p )*24*60*60;
	memcpy( &g->Info , &p->smCharInfo , sizeof(smCHAR_INFO) );
	if ( g->Info.Life[0]<=0 || !LojLook( p , g ) ) { delete g; goto end; }
	g->Money = RecMoney();
	for ( i=0; i<l->Count; i++ ) {
		sRECORD_ITEM it;
		if ( RecFind( l->Item[i].dwCode , l->Item[i].dwHead , l->Item[i].dwSum , NULL , &it )<0 ) continue;
		g->Item[n].State = LOJ_SALE;
		g->Item[n].Price = l->Item[i].Price;
		g->Item[n].Posi[0] = l->Item[i].Posi[0];
		g->Item[n].Posi[1] = l->Item[i].Posi[1];
		memcpy( &g->Item[n].Item , &it.sItemInfo , sizeof(sITEMINFO) );
		n++;
	}
	if ( !n || !LojSave( g ) ) { delete g; goto end; }
	g->dwSerial = GetNewObjectSerial();
	Loj[LojCount++] = g;
	LojLog( "abriu" , g , NULL , NULL );
end:
	delete l;
}

//////////////////////////////////// closing it ////////////////////////////////////

// Before the character file is read for a login.
void Lojinha_OwnerIn( char *szName )
{
	if ( !szName[0] || lstrlen( szName )>40 ) return;
	sLOJ *g = LojByName( szName );
	if ( g ) {
		for ( int i=PendCount-1; i>=0; i-- ) if ( Pend[i].g==g ) PendUndo( i , TRUE );
		LojClose( g , LOJ_BACK );
	}
	char szFile[256];
	LojFile( szName , szFile );
	if ( GetFileAttributes( szFile )!=0xFFFFFFFF ) GreetAdd( szName );
}

void Lojinha_Delete( char *szName )
{
	char szFile[256];
	sLOJ *g = LojByName( szName );
	if ( g ) {
		for ( int i=PendCount-1; i>=0; i-- ) if ( Pend[i].g==g ) PendUndo( i , TRUE );
		LojLog( "fechou: personagem apagado" , g , NULL , NULL );
		LojDrop( g );
	}
	if ( !szName[0] ) return;
	LojFile( szName , szFile );
	DeleteFile( szFile );
}

// The name as the page reads it (the game's tables are Latin-1).
static void LojName( char *d , const char *s , int max )
{
	int n = 0;
	for ( ; *s && n<max-2; s++ ) {
		unsigned char c = (unsigned char)*s;
		if ( c>=0xA0 ) { d[n++] = (char)( 0xC0|( c>>6 ) ); d[n++] = (char)( 0x80|( c&0x3F ) ); }
		else d[n++] = ( c==';' || c=='|' || c<' ' || c>=0x7F ) ? ' ' : (char)c;
	}
	d[n] = 0;
}

static const char *LojIcon( DWORD dwCode )
{
	for ( int i=0; i<MAX_ITEM; i++ ) if ( sItem[i].CODE==dwCode ) return sItem[i].LastCategory;
	return "";
}

static void LojLine( rsPLAYINFO *p , char *szText )
{
	for ( char *q=szText; *q; q++ ) if ( *q=='\r' || *q=='\n' ) *q = ' ';
	SendQuickMessage2( p , szText );
}

// The owner is in the game: what happened meanwhile, once.
static void Lojinha_Welcome( rsPLAYINFO *p )
{
	char szFile[256] , msg[256];
	int i , left = 0;
	if ( !p->szName[0] || lstrlen( p->szName )>40 ) return;
	LojFile( p->szName , szFile );
	sLOJ *g = new sLOJ;
	if ( LojLoad( szFile , g ) && g->State!=LOJ_OPEN && !lstrcmpi( g->szID , p->szID ) ) {
		DeleteFile( szFile );
		for ( i=0; i<LOJ_ITEMS; i++ ) if ( g->Item[i].State==LOJ_SALE || g->Item[i].State==LOJ_HELD ) left++;
		if ( g->Sold ) wsprintf( msg , "> Lojinha: enquanto voce esteve fora, vendeu %d item(ns) por %d de ouro. O ouro ja esta com voce." , g->Sold , g->SoldMoney );
		else wsprintf( msg , "> Lojinha: nada foi vendido enquanto voce esteve fora. Seus itens estao na mochila." );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|LJ|S|%d;%d;%d;%d" , g->State , g->Sold , g->SoldMoney , left );
		LojLine( p , msg );
		for ( i=0; i<LOJ_ITEMS; i++ ) {
			if ( g->Item[i].State!=LOJ_SOLD ) continue;
			char name[72];
			LojName( name , g->Item[i].Item.ItemName , sizeof(name) );
			wsprintf( msg , "#PTDAILY|LJ|I|%s;%d;%s" , LojIcon( g->Item[i].Item.CODE ) , g->Item[i].Price , name );
			LojLine( p , msg );
		}
		lstrcpy( msg , "#PTDAILY|LJ|Z|" );
		LojLine( p , msg );
	}
	delete g;
}

// Server timer.
void Lojinha_Tick()
{
	static DWORD dwNext = 0;
	int i , n;
	if ( dwPlayServTime-dwNext<1000 ) return;
	dwNext = dwPlayServTime;
	for ( i=PendCount-1; i>=0; i-- ) {
		if ( i>=PendCount ) continue;
		sITEMINFO *it = &Pend[i].g->Item[Pend[i].n].Item;
		if ( !PendAlive( &Pend[i] ) ) PendUndo( i , FALSE );
		else if ( dwPlayServTime-Pend[i].dwTime>LOJ_SAVE_MS ) {
			if ( rsFindInvenItem( Pend[i].p , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum )<0 ) PendCommit( i );
			else PendUndo( i , TRUE );
		}
	}
	__int64 now = (__int64)time( NULL );
	for ( i=LojCount-1; i>=0; i-- ) {
		if ( Loj[i]->tEnd>now ) continue;
		for ( n=0; n<PendCount; n++ ) if ( Pend[n].g==Loj[i] ) break;
		if ( n>=PendCount ) LojClose( Loj[i] , LOJ_TIMEUP );
	}
}

// Once, before the first login: the stands that were open when the server stopped.
void Lojinha_Load()
{
	WIN32_FIND_DATA fd;
	HANDLE h = FindFirstFile( "DataServer\\Lojinhas\\*.dat" , &fd );
	if ( h==INVALID_HANDLE_VALUE ) return;
	do {
		char szFile[320];
		int i , left = 0;
		wsprintf( szFile , "DataServer\\Lojinhas\\%s" , fd.cFileName );
		sLOJ *g = new sLOJ;
		if ( LojCount>=LOJ_MAX || !LojLoad( szFile , g ) || g->State!=LOJ_OPEN || LojByName( g->szName ) || !RecRead( g->szName ) ||
			((smTRANS_PLAYDATA *)g->Play)->size<=0 || ((smTRANS_PLAYDATA *)g->Play)->size>LOJ_PLAY ) { delete g; continue; }
		g->Money = RecMoney();
		for ( i=0; i<LOJ_ITEMS; i++ ) {
			sLOJ_ITEM *it = &g->Item[i];
			if ( it->State!=LOJ_SALE && it->State!=LOJ_HELD ) continue;
			it->State = RecFind( it->Item.CODE , it->Item.ItemHeader.Head , it->Item.ItemHeader.dwChkSum , NULL , NULL )>=0 ? LOJ_SALE : LOJ_FREE;
			if ( it->State==LOJ_SALE ) left++;
		}
		g->dwSerial = GetNewObjectSerial();
		Loj[LojCount++] = g;
		if ( !left ) LojClose( g , LOJ_ALLSOLD );
	} while ( FindNextFile( h , &fd ) );
	FindClose( h );
}
