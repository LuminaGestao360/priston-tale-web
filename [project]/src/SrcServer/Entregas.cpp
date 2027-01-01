// Entregas.cpp - what the server has handed over and the player's save does not show yet. See entregas.md.
//
// The character that goes to disk is the one the client sent last. Whatever the server gave after that (an item
// from the Item Distributor, a purchase, a trade, gold) was in the server's own list but in no file: when the
// connection dropped, it was gone, and what had been paid for it too. Here the server keeps the whole item until a
// save has it, and puts what is missing in the character when the session ends (rsRecordMemoryBuff_CheckInvenItem).
//
// A save that arrives after something was handed over may have left the client before it got there. The second one
// has not: packets come in order. So what is in neither of two saves is no longer waited for.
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
#include "..\\netplay.h"
#include "onserver.h"

#define ENT_ITEMS		32				// a trade has 20
#define ENT_SENT		16
#define ENT_REC_HEAD	44				// RECORD_ITEM_INFO_HEAD_SIZE (record.cpp)
#define ENT_BAG_X		23				// top left of the bag (sinInvenTory.cpp StartX, StartY)
#define ENT_BAG_Y		436
#define ENT_BAG_INDEX	80				// from here on the second bag holds worn items
#define ENT_TRADE_MS	15000			// how long one side of a trade waits for the other

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern sDEF_ITEMINFO *DefaultItems;
extern int DefaultItemCount;
int rsFindInvenItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );
int	rsTradeInvenItem( rsPLAYINFO *lpPlayInfo , rsPLAYINFO *lpPlayInfo2 , TRANS_TRADE_ITEMKEY *lpTransTradeItemKey );
int rsPostBoxFree( rsPLAYINFO *lpPlayInfo );
int	rsSavePostBox( rsPLAYINFO *lpPlayInfo );

struct sENT_ITEM {
	int			Used;
	int			Saves;					// saves that came without it
	int			Firm;					// the client lost it: only a save that has it ends the wait
	sITEMINFO	Item;
};

struct sENTREGAS {
	sENT_ITEM	Item[ENT_ITEMS];
	sENT_ITEM	Sent[ENT_SENT];			// on the way: the client has not confirmed it (smTRANSCODE_GETITEM)
	int			SentNext;
	sITEMINFO	Taken;					// the last one confirmed
	int			GoldNew , GoldOld;		// received since the last save, and since the one before
	int			GoldFirm;
	int			GoldBase;				// gold the client already lacked before that
	int			ExpNew;
	int			PotNew[12] , PotOld[12];
	int			Told;
	int			HeldFlag;				// this player's side of a trade, waiting for the other's
	DWORD		dwHeldTo , dwHeldTime;
	TRANS_TRADE_ITEMKEY Held;
};

static sENTREGAS *Ent( rsPLAYINFO *p )
{
	if ( !p->lpEntregas ) {
		p->lpEntregas = new char[sizeof(sENTREGAS)];
		ZeroMemory( p->lpEntregas , sizeof(sENTREGAS) );
	}
	return (sENTREGAS *)p->lpEntregas;
}

// A new connection in this slot
void Entregas_Reset( rsPLAYINFO *p )
{
	static const char *volatile szMark = "ENTREGAS-1"; (void)szMark;		// mark in server.exe (tools/cidades/arquivos.txt)
	if ( p->lpEntregas ) delete [] p->lpEntregas;
	p->lpEntregas = 0;
}

static void EntLog( rsPLAYINFO *p , const char *szWhat , DWORD a , DWORD b , DWORD c )
{
	SYSTEMTIME st;
	FILE *fp = fopen( "LogDebug\\Entregas.log" , "ab" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%04d-%02d-%02d %02d:%02d:%02d conta=%s personagem=%s %s %x %x %x\r\n" , st.wYear , st.wMonth , st.wDay ,
		st.wHour , st.wMinute , st.wSecond , p->szID , p->szName , szWhat , a , b , c );
	fclose( fp );
}

static int EntIsPotion( DWORD dwCode ) { return (dwCode&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1); }

// Row and column of rsPLAYINFO::ServerPotion in one number, -1 = a potion the server does not count
static int EntPotion( DWORD dwCode )
{
	int row , col = (int)( (dwCode&sinITEM_MASK3)>>8 )-1;
	switch ( dwCode&sinITEM_MASK2 ) {
		case sinPL1: row = 0; break;
		case sinPM1: row = 1; break;
		case sinPS1: row = 2; break;
		default: return -1;
	}
	return col>=0 && col<4 ? row*4+col : -1;
}

static DWORD EntPotionCode( int n )
{
	DWORD dwFam[3] = { sinPL1 , sinPM1 , sinPS1 };
	return dwFam[n/4]|( (DWORD)( n%4+1 )<<8 );
}

// Quest items have a bag of their own, and gold and potions are counted: none of them is kept as an item
static int EntKeeps( const sITEMINFO *it )
{
	DWORD m2 = it->CODE&sinITEM_MASK2;
	return it->CODE && it->ItemHeader.Head && it->ItemHeader.dwChkSum && !EntIsPotion( it->CODE ) && m2!=sinGG1 && m2!=sinQT1 && m2!=sinSD2 &&
		it->CODE!=(sinGF1|sin01) && it->ItemKindCode!=ITEM_KIND_QUEST_WEAPON;
}

static int EntSame( const sITEMINFO *it , DWORD dwCode , DWORD dwHead , DWORD dwSum )
{
	return it->CODE==dwCode && it->ItemHeader.Head==dwHead && it->ItemHeader.dwChkSum==dwSum;
}

static int EntInList( sTHROW_ITEM_INFO *q , int n , const sITEMINFO *it )
{
	for ( int i=0; i<n; i++ ) if ( q[i].dwCode && EntSame( it , q[i].dwCode , q[i].dwKey , q[i].dwSum ) ) return i;
	return -1;
}

/////////////////////////////////////////// handing over ///////////////////////////////////////////

// The server made this item for the player and put it in his list (rsAddInvenItem)
void Entrega_Item( rsPLAYINFO *p , const sITEMINFO *it )
{
	if ( !p || !EntKeeps( it ) ) return;
	sENTREGAS *e = Ent( p );
	int n = -1;
	for ( int i=0; i<ENT_ITEMS; i++ ) {
		if ( e->Item[i].Used && EntSame( &e->Item[i].Item , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum ) ) { n = i; break; }
		if ( n<0 && !e->Item[i].Used ) n = i;
	}
	if ( n<0 ) {						// the one that waited longest makes room, never one the client lost
		for ( int i=0; i<ENT_ITEMS; i++ ) if ( !e->Item[i].Firm && ( n<0 || e->Item[i].Saves>e->Item[n].Saves ) ) n = i;
		if ( n<0 ) n = 0;
		EntLog( p , "sem lugar na lista, deixou de esperar" , e->Item[n].Item.CODE , e->Item[n].Item.ItemHeader.Head , e->Item[n].Item.ItemHeader.dwChkSum );
	}
	e->Item[n].Used = TRUE;
	e->Item[n].Saves = 0;
	e->Item[n].Firm = FALSE;
	memcpy( &e->Item[n].Item , it , sizeof(sITEMINFO) );
}

static BYTE *EntNext( TRANS_RECORD_DATA *r , BYTE *q , int i )		// the record i, NULL at the end
{
	int used = (int)( q-r->Data );
	if ( i>=r->ItemCount || i>=RECORD_ITEM_MAX || used+4>r->DataSize ) return NULL;
	int size = ((int *)q)[0];
	return size>4 && used+size<=r->DataSize ? q : NULL;
}

static TRANS_RECORD_DATA *EntRecord( rsPLAYINFO *p )
{
	TRANS_RECORD_DATA *r = (TRANS_RECORD_DATA *)p->lpRecordDataBuff;
	return r && r->size>0 ? r : NULL;
}

// The whole item, from what he received or from his last save
static int EntWhole( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwSum , sITEMINFO *out )
{
	if ( p->lpEntregas ) {
		sENTREGAS *e = Ent( p );
		for ( int i=0; i<ENT_ITEMS; i++ )
			if ( e->Item[i].Used && EntSame( &e->Item[i].Item , dwCode , dwHead , dwSum ) ) { memcpy( out , &e->Item[i].Item , sizeof(sITEMINFO) ); return TRUE; }
	}
	TRANS_RECORD_DATA *r = EntRecord( p );
	if ( !r ) return FALSE;
	BYTE *q = r->Data;
	sRECORD_ITEM b;
	for ( int i=0; (q = EntNext( r , q , i ))!=NULL; i++ , q += ((int *)q)[0] ) {
		ZeroMemory( &b , sizeof(b) );
		DecodeCompress( q , (BYTE *)&b , ENT_REC_HEAD );
		if ( !EntSame( &b.sItemInfo , dwCode , dwHead , dwSum ) ) continue;
		DecodeCompress( q , (BYTE *)&b , sizeof(b) );
		memcpy( out , &b.sItemInfo , sizeof(sITEMINFO) );
		return TRUE;
	}
	return FALSE;
}

// An item goes from one player to another (trade, personal shop)
void Entrega_DeOutro( rsPLAYINFO *p , rsPLAYINFO *from , DWORD dwCode , DWORD dwHead , DWORD dwSum )
{
	sITEMINFO it;
	if ( EntIsPotion( dwCode ) || !dwHead ) return;
	if ( EntWhole( from , dwCode , dwHead , dwSum , &it ) ) Entrega_Item( p , &it );
	else EntLog( p , "recebido de outro jogador, sem os dados completos" , dwCode , dwHead , dwSum );
}

void Entrega_Pocao( rsPLAYINFO *p , DWORD dwCode , int Count )
{
	int n = EntPotion( dwCode );
	if ( p && n>=0 && Count>0 ) Ent( p )->PotNew[n] += Count;
}

void Entrega_Exp( rsPLAYINFO *p , int Exp )
{
	if ( Exp>0 ) Ent( p )->ExpNew += Exp;
}

// rsPLAYINFO::AddServerMoney
void Entrega_Ouro( rsPLAYINFO *p , int Money , int Where )
{
	if ( Money>0 && Where!=WHERE_OPEN_WAREHOUES && p->szName[0] ) Ent( p )->GoldNew += Money;
}

// Something leaves for the client, that confirms it before it counts as his (rsRegist_ItemSecCode)
void Entrega_Enviada( rsPLAYINFO *p , const sITEMINFO *it )
{
	if ( !p->szName[0] || ( !EntKeeps( it ) && EntPotion( it->CODE )<0 && it->CODE!=(sinGG1|sin01) ) ) return;
	sENTREGAS *e = Ent( p );
	sENT_ITEM *s = &e->Sent[ e->SentNext++%ENT_SENT ];
	s->Used = TRUE;
	s->Saves = s->Firm = 0;
	memcpy( &s->Item , it , sizeof(sITEMINFO) );
}

// The client confirmed it, or used it for something else (rsCheck_ItemSecCode)
void Entrega_Conferida( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwSum )
{
	if ( !p->lpEntregas ) return;
	sENTREGAS *e = Ent( p );
	ZeroMemory( &e->Taken , sizeof(e->Taken) );
	for ( int i=0; i<ENT_SENT; i++ ) {
		if ( !e->Sent[i].Used || !EntSame( &e->Sent[i].Item , dwCode , dwHead , dwSum ) ) continue;
		memcpy( &e->Taken , &e->Sent[i].Item , sizeof(sITEMINFO) );
		e->Sent[i].Used = FALSE;
		return;
	}
}

// ... and it is in his list now (smTRANSCODE_GETITEM)
void Entrega_Confirmada( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwSum )
{
	if ( p->lpEntregas && EntSame( &Ent( p )->Taken , dwCode , dwHead , dwSum ) ) Entrega_Item( p , &Ent( p )->Taken );
}

// Added to his list (rsAddInvenItem). Had it left him since the last save (thrown away, traded), that save has it:
// it must not be left out when he comes back.
void Entrega_Voltou( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwSum )
{
	for ( int i=0; i<p->ThrowItemCount; i++ ) {
		sTHROW_ITEM_INFO *q = &p->ThrowItemInfo[i];
		if ( q->dwCode==dwCode && q->dwKey==dwHead && q->dwSum==dwSum ) { *q = p->ThrowItemInfo[ --p->ThrowItemCount ]; i--; }
	}
}

/////////////////////////////////////////// a trade ///////////////////////////////////////////

// The formula of rsTradeInvenItem: the client sends its side again after a moment
static DWORD EntTradeSum( rsPLAYINFO *p , rsPLAYINFO *p2 , TRANS_TRADE_ITEMKEY *k )
{
	DWORD dw = (DWORD)( k->Money*p->dwObjectSerial+p2->dwObjectSerial );
	for ( int i=0; i<MAX_TRADE_ITEM; i++ ) if ( k->dwItemCode[i] ) dw += ( k->dwItemCode[i]+k->dwItemKey[i]+k->dwItemSum[i] )*( i+2 );
	return dw;
}

// Does he still have everything he offers?
static int EntTradeOwns( rsPLAYINFO *p , TRANS_TRADE_ITEMKEY *k )
{
	int pot[12] = { 0 };
	if ( k->Money && ( k->Money<193 || k->Money-193>p->ServerMoney ) ) return FALSE;
	for ( int i=0; i<MAX_TRADE_ITEM; i++ ) {
		if ( !k->dwItemCode[i] ) continue;
		if ( EntIsPotion( k->dwItemCode[i] ) ) {
			int n = EntPotion( k->dwItemCode[i] );
			if ( n<0 ) return FALSE;
			pot[n] += ( 0x5cbc^(k->dwItemSum[i]>>16)^k->dwItemSum[i] )&0xFFFF;
			if ( rsServerConfig.PotionMonitor && pot[n]>p->ServerPotion[n/4][n%4] ) return FALSE;
		}
		else {
			if ( rsFindInvenItem( p , k->dwItemCode[i] , k->dwItemKey[i] , k->dwItemSum[i] )<0 ) return FALSE;
			for ( int j=0; j<i; j++ )
				if ( k->dwItemCode[j]==k->dwItemCode[i] && k->dwItemKey[j]==k->dwItemKey[i] && k->dwItemSum[j]==k->dwItemSum[i] ) return FALSE;
		}
	}
	return TRUE;
}

// One side of a trade came and waits. The next save may come without these items: they are kept whole from now on.
static void EntTradeHold( sENTREGAS *e , rsPLAYINFO *p , rsPLAYINFO *p2 , TRANS_TRADE_ITEMKEY *k )
{
	sITEMINFO it;
	memcpy( &e->Held , k , sizeof(e->Held) );
	if ( !e->HeldFlag ) e->dwHeldTime = dwPlayServTime;
	e->HeldFlag = TRUE;
	e->dwHeldTo = p2->dwObjectSerial;
	for ( int i=0; i<MAX_TRADE_ITEM; i++ )
		if ( k->dwItemCode[i] && !EntIsPotion( k->dwItemCode[i] ) && EntWhole( p , k->dwItemCode[i] , k->dwItemKey[i] , k->dwItemSum[i] , &it ) ) Entrega_Item( p , &it );
}

// The other side never came. Nothing changed hands, but this client has already put its side away.
static void EntTradeOff( rsPLAYINFO *p )
{
	sENTREGAS *e = Ent( p );
	sITEMINFO it;
	int n = 0;
	if ( !e->HeldFlag ) return;
	e->HeldFlag = FALSE;
	for ( int i=0; i<MAX_TRADE_ITEM; i++ ) {
		DWORD c = e->Held.dwItemCode[i] , h = e->Held.dwItemKey[i] , s = e->Held.dwItemSum[i];
		if ( !c ) continue;
		n++;
		if ( EntIsPotion( c ) ) { Entrega_Pocao( p , c , ( 0x5cbc^(s>>16)^s )&0xFFFF ); continue; }
		if ( !EntWhole( p , c , h , s , &it ) ) { EntLog( p , "troca desfeita, item sem os dados completos" , c , h , s ); continue; }
		Entrega_Item( p , &it );
		for ( int j=0; j<ENT_ITEMS; j++ ) if ( e->Item[j].Used && EntSame( &e->Item[j].Item , c , h , s ) ) e->Item[j].Firm = TRUE;
	}
	if ( e->Held.Money>193 ) { e->GoldFirm += e->Held.Money-193; n++; }
	EntLog( p , "troca desfeita, o outro lado nao chegou: itens / ouro" , n , e->GoldFirm , 0 );
	if ( n && p->lpsmSock ) SendQuickMessage2( p , (char *)"> A troca nao foi concluida. O que voce ofereceu volta para a mochila quando voce entrar de novo no jogo." );
}

// smTRANSCODE_TRADE_ITEMKEY: each client sends its own side. Both change hands together, or neither.
void Entrega_Troca( rsPLAYINFO *p , rsPLAYINFO *p2 , TRANS_TRADE_ITEMKEY *k )
{
	if ( !p2 || !p2->lpsmSock || !p->lpsmSock || p==p2 || k->size!=sizeof(TRANS_TRADE_ITEMKEY) ) return;
	if ( dwPlayServTime-p->dwLastTradeTime<8000 && p->dwLastTradeChksum==EntTradeSum( p , p2 , k ) ) {		// already done, sent again
		if ( rsTradeInvenItem( p , p2 , k )==TRUE ) p2->lpsmSock->Send2( (char *)k , k->size , TRUE );
		return;
	}
	sENTREGAS *e = Ent( p ) , *e2 = Ent( p2 );
	if ( !e2->HeldFlag || e2->dwHeldTo!=p->dwObjectSerial || dwPlayServTime-e2->dwHeldTime>ENT_TRADE_MS ) {
		EntTradeHold( e , p , p2 , k );
		return;
	}
	if ( !EntTradeOwns( p , k ) || !EntTradeOwns( p2 , &e2->Held ) ) {
		EntLog( p , "troca recusada: alguem nao tem o que ofereceu" , p2->dwObjectSerial , 0 , 0 );
		if ( !e->HeldFlag ) EntTradeHold( e , p , p2 , k );
		EntTradeOff( p );
		EntTradeOff( p2 );
		return;
	}
	TRANS_TRADE_ITEMKEY k2;
	memcpy( &k2 , &e2->Held , sizeof(k2) );
	e->HeldFlag = e2->HeldFlag = FALSE;
	if ( rsTradeInvenItem( p2 , p , &k2 )==TRUE ) p->lpsmSock->Send2( (char *)&k2 , k2.size , TRUE );
	if ( rsTradeInvenItem( p , p2 , k )==TRUE ) p2->lpsmSock->Send2( (char *)k , k->size , TRUE );
}

// What he offers changed, or another trade begins: the side that waited belongs to one that is over
void Entrega_TrocaNova( rsPLAYINFO *p )
{
	if ( p->lpEntregas ) EntTradeOff( p );
}

/////////////////////////////////////////// a save ///////////////////////////////////////////

static int EntMin( int a , int b ) { return a<b ? a : b; }

static int EntMoney( TRANS_RECORD_DATA *r ) { return r->GameSaveInfo.LastMoeny>0 ? r->GameSaveInfo.LastMoeny-1 : r->smCharInfo.Money; }

static void EntFile( rsPLAYINFO *p , char *szFile )
{
	wsprintf( szFile , "DataServer\\Entregas\\%s.dat" , p->szName );
}

// A character arrived whole and was accepted (after Armazem_Commit)
void Entrega_Salvo( rsPLAYINFO *p )
{
	if ( !p->lpEntregas || p->AdminMode>=3 ) return;
	sENTREGAS *e = Ent( p );
	TRANS_RECORD_DATA *r = EntRecord( p );
	int pot[12] = { 0 } , seen[ENT_ITEMS] = { 0 } , i , k , n;
	sRECORD_ITEM b;
	if ( !r ) return;
	if ( e->HeldFlag ) EntTradeOff( p );				// no client saves with the trade open: it gave up

	BYTE *q = r->Data;
	for ( i=0; (q = EntNext( r , q , i ))!=NULL; i++ , q += ((int *)q)[0] ) {
		ZeroMemory( &b , sizeof(b) );
		DecodeCompress( q , (BYTE *)&b , ENT_REC_HEAD );
		if ( (n = EntPotion( b.sItemInfo.CODE ))>=0 ) {
			DecodeCompress( q , (BYTE *)&b , sizeof(b) );
			pot[n] += b.sItemInfo.PotionCount>0 ? b.sItemInfo.PotionCount : 1;
			continue;
		}
		for ( k=0; k<ENT_ITEMS; k++ )
			if ( e->Item[k].Used && EntSame( &e->Item[k].Item , b.sItemInfo.CODE , b.sItemInfo.ItemHeader.Head , b.sItemInfo.ItemHeader.dwChkSum ) ) seen[k] = TRUE;
	}
	for ( k=0; k<ENT_ITEMS; k++ ) {
		if ( !e->Item[k].Used ) continue;
		if ( seen[k] || EntInList( p->InvenItemInfo , INVEN_ITEM_INFO_MAX , &e->Item[k].Item )<0 ) e->Item[k].Used = FALSE;
		else if ( ++e->Item[k].Saves>=2 && !e->Item[k].Firm ) e->Item[k].Used = FALSE;
	}
	for ( k=0; k<ENT_SENT; k++ ) if ( e->Sent[k].Used && ++e->Sent[k].Saves>=2 ) e->Sent[k].Used = FALSE;

	for ( k=0; k<12; k++ ) {
		int lack = p->ServerPotion[k/4][k%4]-pot[k];
		e->PotOld[k] = lack>0 ? EntMin( e->PotNew[k] , lack ) : 0;
		e->PotNew[k] = 0;
	}
	e->ExpNew = 0;

	int ware = 0;
	if ( p->lpWarePend[0] || ( p->OpenWarehouseInfoFlag && (ware = Armazem_Ouro( p ))<0 ) ) return;		// gold in between: next time
	int lack = p->ServerMoney-ware-EntMoney( r );
	if ( lack<0 ) lack = 0;
	if ( !e->GoldNew && !e->GoldOld && !e->GoldFirm ) e->GoldBase = lack;
	else e->GoldBase = EntMin( e->GoldBase , lack );
	e->GoldOld = EntMin( e->GoldNew , lack-e->GoldBase );
	e->GoldNew = 0;

	if ( !e->Told ) {
		char szFile[160];
		e->Told = TRUE;
		EntFile( p , szFile );
		FILE *fp = fopen( szFile , "rb" );
		if ( fp ) {
			fclose( fp );
			SendQuickMessage2( p , (char *)"> Ha itens seus guardados por falta de espaco na mochila. Libere espaco e entre de novo no jogo." );
		}
	}
}

/////////////////////////////////////////// the end of the session ///////////////////////////////////////////

struct sENT_BAG { char Cell[2][INVENTORY_BOX_ROW][INVENTORY_BOX_COL]; char Index[2][INVENTORY_MAXITEM]; };

static void EntSize( DWORD dwCode , int *w , int *h )
{
	*w = *h = 1;
	for ( int i=0; i<MAX_ITEM; i++ ) if ( sItem[i].CODE==dwCode ) {
		*w = ( sItem[i].w+INVENTORY_BOX_SIZE-1 )/INVENTORY_BOX_SIZE;
		*h = ( sItem[i].h+INVENTORY_BOX_SIZE-1 )/INVENTORY_BOX_SIZE;
		if ( *w<1 ) *w = 1;
		if ( *h<1 ) *h = 1;
		return;
	}
}

static void EntFill( TRANS_RECORD_DATA *r , sENT_BAG *g )
{
	sRECORD_ITEM b;
	BYTE *q = r->Data;
	int w , h;
	ZeroMemory( g , sizeof(sENT_BAG) );
	for ( int i=0; (q = EntNext( r , q , i ))!=NULL; i++ , q += ((int *)q)[0] ) {
		ZeroMemory( &b , sizeof(b) );
		DecodeCompress( q , (BYTE *)&b , ENT_REC_HEAD );
		if ( EntInList( r->ThrowItemInfo , r->ThrowItemCount , &b.sItemInfo )>=0 ) continue;		// it is not loaded again
		int bag = i>=r->ItemSubStart;
		if ( b.ItemPosition==-1 ) { bag = 1; b.ItemCount = INVENTORY_MAXITEM-1; }
		if ( b.ItemCount>=0 && b.ItemCount<INVENTORY_MAXITEM ) g->Index[bag][b.ItemCount] = 1;
		if ( b.ItemPosition ) continue;
		EntSize( b.sItemInfo.CODE , &w , &h );
		int x = ( b.x-ENT_BAG_X )/INVENTORY_BOX_SIZE , y = ( b.y-ENT_BAG_Y )/INVENTORY_BOX_SIZE;
		for ( int cx=x; cx<x+w; cx++ ) for ( int cy=y; cy<y+h; cy++ )
			if ( cx>=0 && cx<INVENTORY_BOX_ROW && cy>=0 && cy<INVENTORY_BOX_COL ) g->Cell[bag][cx][cy] = 1;
	}
}

// Puts the item in the character. FALSE: no room in the bags or in the file.
static int EntPut( TRANS_RECORD_DATA *r , sITEMINFO *it )
{
	sENT_BAG g;
	sRECORD_ITEM b;
	BYTE buff[sizeof(sRECORD_ITEM)*2];
	BYTE *q;
	int bag , idx , x , y , cx , cy , w , h , i , size , at;

	q = r->Data;
	for ( i=0; (q = EntNext( r , q , i ))!=NULL; i++ , q += ((int *)q)[0] ) {			// it is there: it must only not be left out
		if ( EntIsPotion( it->CODE ) ) break;
		ZeroMemory( &b , sizeof(b) );
		DecodeCompress( q , (BYTE *)&b , ENT_REC_HEAD );
		if ( !EntSame( &b.sItemInfo , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum ) ) continue;
		while ( (x = EntInList( r->ThrowItemInfo , r->ThrowItemCount , it ))>=0 ) r->ThrowItemInfo[x] = r->ThrowItemInfo[ --r->ThrowItemCount ];
		return TRUE;
	}

	EntFill( r , &g );
	EntSize( it->CODE , &w , &h );
	for ( bag=0; bag<2; bag++ ) {
		for ( idx=0; idx<ENT_BAG_INDEX && g.Index[bag][idx]; idx++ );
		if ( idx==ENT_BAG_INDEX ) continue;
		for ( x=0; x+w<=INVENTORY_BOX_ROW; x++ ) for ( y=0; y+h<=INVENTORY_BOX_COL; y++ ) {
			int busy = 0;
			for ( cx=x; cx<x+w; cx++ ) for ( cy=y; cy<y+h; cy++ ) busy |= g.Cell[bag][cx][cy];
			if ( !busy ) goto found;
		}
	}
	return FALSE;

found:
	ZeroMemory( &b , sizeof(b) );
	b.ItemCount = idx;
	b.x = ENT_BAG_X+x*INVENTORY_BOX_SIZE;
	b.y = ENT_BAG_Y+y*INVENTORY_BOX_SIZE;
	memcpy( &b.sItemInfo , it , sizeof(sITEMINFO) );
	size = EecodeCompress( (BYTE *)&b , buff , sizeof(b) );
	if ( r->ItemCount>=RECORD_ITEM_MAX || r->size+size>srRECORD_MEMORY_SIZE ) return FALSE;

	q = r->Data;														// the first bag's records come first
	for ( i=0; i<( bag ? r->ItemCount : r->ItemSubStart ); i++ ) {
		if ( !EntNext( r , q , i ) ) return FALSE;
		q += ((int *)q)[0];
	}
	at = (int)( q-r->Data );
	if ( at>r->DataSize ) return FALSE;
	memmove( q+size , q , r->DataSize-at );
	memcpy( q , buff , size );
	r->DataSize += size;
	r->size += size;
	r->ItemCount++;
	if ( !bag ) r->ItemSubStart++;
	while ( (x = EntInList( r->ThrowItemInfo , r->ThrowItemCount , it ))>=0 ) r->ThrowItemInfo[x] = r->ThrowItemInfo[ --r->ThrowItemCount ];
	return TRUE;
}

static int EntPutPotion( TRANS_RECORD_DATA *r , int n , int Count )
{
	DWORD dwCode = EntPotionCode( n );
	for ( int i=0; i<DefaultItemCount; i++ ) {
		if ( DefaultItems[i].Item.CODE!=dwCode || DefaultItems[i].Item.UniqueItem ) continue;
		sITEMINFO it;
		CreateDefItem( &it , &DefaultItems[i] , 0 , 1 );
		it.PotionCount = Count;
		return EntPut( r , &it );
	}
	return FALSE;
}

// The end of rsRecordMemoryBuff_CheckInvenItem: what was found in the character and in the warehouse has left the
// player's list. What is still there and was handed over is in no file.
void Entregas_Completar( rsPLAYINFO *p )
{
	TRANS_RECORD_DATA *r = EntRecord( p );
	char szFile[160];
	sITEMINFO *left = NULL;
	int lefts = 0 , room = ENT_ITEMS+ENT_SENT+400 , i , n , had = FALSE , changed = FALSE;
	FILE *fp;

	if ( !r || !p->szName[0] || p->AdminMode>=3 || lstrcmpi( r->smCharInfo.szName , p->szName ) ) return;
	left = (sITEMINFO *)new char[sizeof(sITEMINFO)*room];

	// from another time, when the bags were full
	EntFile( p , szFile );
	fp = fopen( szFile , "rb" );
	if ( fp ) {
		sITEMINFO it;
		had = TRUE;
		while ( lefts<400 && fread( &it , sizeof(it) , 1 , fp )==1 ) {
			if ( CheckItemForm( &it )==FALSE ) continue;
			if ( EntPut( r , &it ) ) { EntLog( p , "guardado antes, voltou para a mochila" , it.CODE , it.ItemHeader.Head , it.ItemHeader.dwChkSum ); changed = TRUE; }
			else memcpy( &left[lefts++] , &it , sizeof(it) );
		}
		fclose( fp );
	}

	if ( p->lpEntregas ) {
		sENTREGAS *e = Ent( p );
		int pot[12] = { 0 } , traded[12] = { 0 };
		EntTradeOff( p );
		for ( i=0; i<ENT_ITEMS+ENT_SENT; i++ ) {
			sENT_ITEM *s = i<ENT_ITEMS ? &e->Item[i] : &e->Sent[i-ENT_ITEMS];
			if ( !s->Used ) continue;
			s->Used = FALSE;
			if ( i<ENT_ITEMS ) {
				n = EntInList( p->InvenItemInfo , INVEN_ITEM_INFO_MAX , &s->Item );
				if ( n<0 ) continue;
				p->InvenItemInfo[n].dwCode = 0;
			}
			else if ( s->Item.CODE==(sinGG1|sin01) ) {			// on the way: not counted yet
				if ( s->Item.Money>0 ) p->AddServerMoney( s->Item.Money , WHERE_GET_ITEM );
				continue;
			}
			else if ( (n = EntPotion( s->Item.CODE ))>=0 ) {
				int c = s->Item.PotionCount>0 ? s->Item.PotionCount : 1;
				p->ServerPotion[n/4][n%4] += c;
				e->PotNew[n] += c;
				continue;
			}
			if ( EntPut( r , &s->Item ) ) EntLog( p , "nao estava salvo, voltou para a mochila" , s->Item.CODE , s->Item.ItemHeader.Head , s->Item.ItemHeader.dwChkSum );
			else {
				EntLog( p , "nao estava salvo e a mochila esta cheia, guardado" , s->Item.CODE , s->Item.ItemHeader.Head , s->Item.ItemHeader.dwChkSum );
				memcpy( &left[lefts++] , &s->Item , sizeof(sITEMINFO) );
			}
			changed = TRUE;
		}

		// potions: what the server counts, up to what was handed over
		sRECORD_ITEM b;
		BYTE *q = r->Data;
		for ( i=0; (q = EntNext( r , q , i ))!=NULL; i++ , q += ((int *)q)[0] ) {
			ZeroMemory( &b , sizeof(b) );
			DecodeCompress( q , (BYTE *)&b , ENT_REC_HEAD );
			if ( (n = EntPotion( b.sItemInfo.CODE ))<0 || EntInList( r->ThrowItemInfo , r->ThrowItemCount , &b.sItemInfo )>=0 ) continue;
			DecodeCompress( q , (BYTE *)&b , sizeof(b) );
			pot[n] += b.sItemInfo.PotionCount>0 ? b.sItemInfo.PotionCount : 1;
		}
		for ( i=0; i<p->TradePotionInfoCount && i<16; i++ ) if ( (n = EntPotion( p->dwTradePotionInfo[i] ))>=0 ) traded[n] = TRUE;
		for ( n=0; n<12; n++ ) {
			int c = p->ServerPotion[n/4][n%4]-pot[n];
			if ( !traded[n] ) c = EntMin( c , e->PotNew[n]+e->PotOld[n] );		// traded: all of that kind were left out above
			e->PotNew[n] = e->PotOld[n] = 0;
			if ( c<=0 || p->AdminOperMode ) continue;
			changed = TRUE;
			EntLog( p , EntPutPotion( r , n , c ) ? "pocoes que nao estavam salvas" : "pocoes sem lugar na mochila" , EntPotionCode( n ) , c , 0 );
		}

		// gold, up to what was handed over and never above what the server counts
		int ware = p->OpenWarehouseInfoFlag ? Armazem_Ouro( p ) : 0;
		int have = EntMoney( r );
		if ( ware>=0 && have>=0 ) {
			int c = EntMin( e->GoldNew+e->GoldOld+e->GoldFirm , p->ServerMoney-ware-have-e->GoldBase );
			if ( c>0 ) {
				r->GameSaveInfo.LastMoeny = have+c+1;
				EntLog( p , "ouro que nao estava salvo: valor / total" , c , have+c , 0 );
				changed = TRUE;
			}
		}
		e->GoldNew = e->GoldOld = e->GoldFirm = e->GoldBase = 0;

		// experience goes back to the Item Distributor
		if ( e->ExpNew>0 && rsPostBoxFree( p )>=1 ) {
			_POST_BOX_ITEM *b = &p->lpPostBoxItem->PostItem[ p->lpPostBoxItem->ItemCounter ];
			ZeroMemory( b , sizeof(_POST_BOX_ITEM) );
			lstrcpy( b->szCharName , "*" );
			lstrcpy( b->szItemCode , "EXP" );
			lstrcpy( b->szDoc , "Devolvido: a conexao caiu" );
			wsprintf( b->szSpeJob , "%d" , e->ExpNew );
			b->dwItemCode = sinGG1|sin02;
			b->dwJobCode = e->ExpNew;
			b->Flag = 1;
			p->lpPostBoxItem->ItemCounter++;
			rsSavePostBox( p );
			EntLog( p , "experiencia devolvida ao Distribuidor" , e->ExpNew , 0 , 0 );
		}
		e->ExpNew = 0;
	}

	if ( lefts ) {
		CreateDirectory( "DataServer\\Entregas" , NULL );
		Armazem_WriteFile( szFile , left , sizeof(sITEMINFO)*lefts , NULL , 0 );
	}
	else if ( had ) DeleteFile( szFile );
	delete [] (char *)left;
	if ( changed ) EntLog( p , "personagem completado: itens / guardados" , r->ItemCount , lefts , 0 );
}
