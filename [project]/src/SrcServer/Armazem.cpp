// Armazem.cpp - the warehouse's three tabs, and when the warehouse is written. See armazem.md.
//
// Tab 1 is the warehouse every account always had: same file (DataServer\warehouse), same format.
// Tabs 2 and 3 are files of the same format in DataServer\warehouse2 and DataServer\warehouse3, items only
// (gold stays in tab 1). Who may put items in them: Vip_AbaLiberada (Vip.cpp). Taking out is always allowed.
//
// The client sends the whole tab when its window closes, and the character right after it. The tab used to
// be written at once: a connection that dropped between the two lost what had been taken out. Now the tab
// waits here (lpWarePend) until the character arrives, and both are written together. If the character
// never arrives, neither changes. A server crash between the two files is repaired at the next start from
// DataServer\ArmazemDiario.
//
// Packet (TRANS_WAREHOUSE), fields that were always 0:
//   dwTemp[0]  the tab, 1 to 3 (0 = 1, a client from before the tabs)
//   dwTemp[1]  server only: bit 0 this server has tabs, bits 1-3 tab 1-3 takes deposits
//   dwTemp[2]  server only: when tab 2 closes for deposits (Vip_AbaVence, -1 = never)
//   dwTemp[3]  server only: the same for tab 3
//   dwTemp[4]  server only: the server's clock, to count the days left
// They are 0 in the files.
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
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "..\\netplay.h"
#include "onserver.h"

#define ARM_ITEMS			100
#define ARM_EMPTY_MONEY		2023			// what an empty warehouse holds (sinTrade.cpp hides the gold this way)
#define ARM_WINDOW_MS		(60*60*1000)	// a tab opened while it took deposits still takes them this long
#define ARM_HEAD			offsetof( TRANS_WAREHOUSE , Data )
#define ARM_REC_HEAD		44				// RECORD_ITEM_INFO_HEAD_SIZE (record.cpp)

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
int Vip_AbaLiberada( rsPLAYINFO *p , int n );		// Vip.cpp
__int64 Vip_AbaVence( rsPLAYINFO *p , int n );
int	rsFindInvenItem( rsPLAYINFO *lpPlayInfo , DWORD dwCode , DWORD dwHead , DWORD dwChkSum );

struct sARM_JOURNAL {
	DWORD	dwMagic;
	DWORD	dwCharSum;			// ArmCharSum of the character written with this tab
	int		Tab;
	char	szID[64];
	char	szName[64];
};
#define ARM_MAGIC	0x4A4D5241

// The packet and the warehouse have 79 KB each: not on the server's 1 MB stack.
template <class T> struct sARM_BIG {
	T *p;
	sARM_BIG() { p = (T *)new char[sizeof(T)]; ZeroMemory( p , sizeof(T) ); }
	~sARM_BIG() { delete [] (char *)p; }
};
#define ARM_BIG( type , name )	sARM_BIG<type> name##_big; type &name = *name##_big.p

static void ArmLog( rsPLAYINFO *p , int tab , const char *szWhat )
{
	SYSTEMTIME st;
	FILE *fp = fopen( "LogDebug\\Armazem.log" , "ab" );
	if ( !fp ) return;
	GetLocalTime( &st );
	fprintf( fp , "%04d-%02d-%02d %02d:%02d:%02d conta=%s personagem=%s aba=%d %s\r\n" , st.wYear , st.wMonth , st.wDay ,
		st.wHour , st.wMinute , st.wSecond , p ? p->szID : "-" , p ? p->szName : "-" , tab , szWhat );
	fclose( fp );
}

// The packet's contents. FALSE: cut, damaged or not a warehouse.
static int ArmDecode( TRANS_WAREHOUSE *t , sWAREHOUSE *w )
{
	BYTE *src = t->Data , *dst = (BYTE *)w;
	int in = 4 , out = 0 , size = t->DataSize , cnt;
	if ( size<=4 || size>(int)sizeof(t->Data) || ((int *)src)[0]!=size ) return FALSE;
	while ( in<size ) {
		int c = src[in++] , len = c&0x7F;
		if ( out+len>(int)sizeof(sWAREHOUSE) ) return FALSE;
		if ( c&0x80 ) ZeroMemory( dst+out , len );
		else {
			if ( in+len>size ) return FALSE;
			memcpy( dst+out , src+in , len );
			in += len;
		}
		out += len;
	}
	if ( out!=sizeof(sWAREHOUSE) ) return FALSE;
	DWORD sum = 0;
	char *s = (char *)w;
	for ( cnt=0; cnt<(int)sizeof(sWAREHOUSE); cnt++ ) sum += s[cnt]*(cnt+1);
	return sum==t->dwChkSum;
}

// Everything of a tab file, through a second name: a crash never leaves half a file.
int Armazem_WriteFile( const char *szFile , const void *a , int alen , const void *b , int blen )
{
	char szTmp[160];
#ifdef __EMSCRIPTEN__
	lstrcpy( szTmp , szFile );
#else
	wsprintf( szTmp , "%s.new" , szFile );
#endif
	FILE *fp = fopen( szTmp , "wb" );
	if ( !fp ) return FALSE;
	int ok = ( !alen || fwrite( a , alen , 1 , fp )==1 ) && ( !blen || fwrite( b , blen , 1 , fp )==1 );
	if ( fclose( fp ) ) ok = FALSE;
#ifndef __EMSCRIPTEN__
	if ( ok ) ok = MoveFileExA( szTmp , szFile , MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH );
	if ( !ok ) DeleteFile( szTmp );
#endif
	return ok;
}

static int ArmReadFile( char *szID , int tab , TRANS_WAREHOUSE *t )
{
	char szFile[160];
	rsWareHouseFile( szID , tab , szFile );
	FILE *fp = fopen( szFile , "rb" );
	if ( !fp ) return FALSE;
	ZeroMemory( t , sizeof(TRANS_WAREHOUSE) );
	int len = (int)fread( t , 1 , sizeof(TRANS_WAREHOUSE) , fp );
	fclose( fp );
	return len>(int)ARM_HEAD;
}

// What the player sees in a tab now: what waits for the character, else the file. 0 = empty, -1 = damaged.
static int ArmContents( rsPLAYINFO *p , int tab , sWAREHOUSE *w )
{
	ARM_BIG( TRANS_WAREHOUSE , t );
	if ( p->lpWarePend[tab-1] ) {
		TRANS_WAREHOUSE *q = (TRANS_WAREHOUSE *)p->lpWarePend[tab-1];
		ZeroMemory( &t , sizeof(t) );
		memcpy( &t , q , q->size );
	}
	else if ( !ArmReadFile( p->szID , tab , &t ) || !t.DataSize ) { ZeroMemory( w , sizeof(sWAREHOUSE) ); w->Money = ARM_EMPTY_MONEY; return 0; }
	return ArmDecode( &t , w ) ? 1 : -1;
}

// Potions and the gold item have no serial of their own: the server cannot follow them.
static int ArmNoSerial( DWORD dwCode ) { return (dwCode&sinITEM_MASK1)==(sinPM1&sinITEM_MASK1) || dwCode==(sinGG1|sin01); }

static int ArmSame( sITEMINFO *a , sITEMINFO *b )
{
	return a->CODE==b->CODE && a->ItemHeader.Head==b->ItemHeader.Head && a->ItemHeader.dwChkSum==b->ItemHeader.dwChkSum;
}

static int ArmHas( sWAREHOUSE *w , sITEMINFO *it )
{
	int n = 0;
	for ( int i=0; i<ARM_ITEMS; i++ ) if ( w->WareHouseItem[i].Flag && ArmSame( &w->WareHouseItem[i].sItemInfo , it ) ) n++;
	return n;
}

static void ArmDropPending( rsPLAYINFO *p , int tab )
{
	if ( p->lpWarePend[tab-1] ) delete [] p->lpWarePend[tab-1];
	p->lpWarePend[tab-1] = 0;
	p->WarePendSaves[tab-1] = 0;
}

// A new connection in this slot. A tab still waiting belongs to a character that never arrived: forgotten.
void Armazem_Reset( rsPLAYINFO *p )
{
	for ( int tab=1; tab<=3; tab++ ) ArmDropPending( p , tab );
	p->WareTabInfoFlag[0] = p->WareTabInfoFlag[1] = 0;
	p->WareTabError = 0;
	p->WareTabNow = 0;
	p->WareTabGrant = 0;
	p->dwWareTabTime = 0;
}

//////////////////////////// the server's list of the items in tabs 2 and 3 ////////////////////////////

// Is the item in the list of tab 2 or 3? (head and sum 0 = any item with the code.) Take: also strike it off.
int Armazem_FindInfo( rsPLAYINFO *p , DWORD dwCode , DWORD dwHead , DWORD dwChkSum , int Take )
{
	int found = 0;
	for ( int t=0; t<2; t++ ) {
		if ( !p->WareTabInfoFlag[t] ) continue;
		for ( int i=0; i<ARM_ITEMS; i++ ) {
			sTHROW_ITEM_INFO *q = &p->WareTabItemInfo[t][i];
			if ( !q->dwCode || q->dwCode!=dwCode ) continue;
			if ( ( dwHead || dwChkSum ) && ( q->dwKey!=dwHead || q->dwSum!=dwChkSum ) ) continue;
			found++;
			if ( Take ) q->dwCode = 0;
		}
	}
	return found;
}

static int ArmTakeAll( rsPLAYINFO *p , int Ware1 , sITEMINFO *it )
{
	int i , found = 0;
	for ( i=0; i<INVEN_ITEM_INFO_MAX+100; i++ ) {
		sTHROW_ITEM_INFO *q = i<INVEN_ITEM_INFO_MAX ? &p->InvenItemInfo[i] : &p->WareHouseItemInfo[i-INVEN_ITEM_INFO_MAX];
		if ( i>=INVEN_ITEM_INFO_MAX && !Ware1 ) break;
		if ( q->dwCode && q->dwCode==it->CODE && q->dwKey==it->ItemHeader.Head && q->dwSum==it->ItemHeader.dwChkSum ) { q->dwCode = 0; found++; }
	}
	return found + Armazem_FindInfo( p , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum , TRUE );
}

// The end of the session (rsRecordMemoryBuff_CheckInvenItem): what is in tabs 2 and 3 and no longer
// belongs to the player (sold or traded meanwhile, copied) goes, as it always did in tab 1.
int Armazem_CheckTabs( rsPLAYINFO *p , int Ware1 , int Mode )
{
	ARM_BIG( sWAREHOUSE , w );
	ARM_BIG( TRANS_WAREHOUSE , t );
	char msg[200];
	for ( int tab=2; tab<=3; tab++ ) {
		if ( !p->WareTabInfoFlag[tab-2] || (p->WareTabError&(1<<tab)) ) continue;
		if ( !ArmReadFile( p->szID , tab , &t ) || !t.DataSize || !ArmDecode( &t , &w ) ) continue;
		int fix = 0;
		for ( int i=0; i<ARM_ITEMS; i++ ) {
			if ( !w.WareHouseItem[i].Flag ) continue;
			sITEMINFO *it = &w.WareHouseItem[i].sItemInfo;
			if ( ArmTakeAll( p , Ware1 , it ) ) continue;
			wsprintf( msg , "item que nao e mais do jogador retirado: codigo=%x serie=%x %x" , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum );
			ArmLog( p , tab , msg );
			w.WareHouseItem[i].Flag = 0;
			fix++;
		}
		if ( fix && !Mode && SaveWareHouse( &w , &t )==TRUE ) rsSaveWareHouseData( p->szID , &t , tab );
	}
	return TRUE;
}

// Gold in tab 1 as it is on disk, -1 = it cannot be read
int Armazem_Ouro( rsPLAYINFO *p )
{
	ARM_BIG( sWAREHOUSE , w );
	ARM_BIG( TRANS_WAREHOUSE , t );
	if ( !ArmReadFile( p->szID , 1 , &t ) ) return 0;
	if ( !t.DataSize ) return 0;
	if ( !ArmDecode( &t , &w ) ) return -1;
	return w.Money>ARM_EMPTY_MONEY ? w.Money-ARM_EMPTY_MONEY : 0;
}

//////////////////////////////////////////// opening a tab ////////////////////////////////////////////

// The packet that opens the window: which tab, and what the account may do in each.
void Armazem_FillOpen( rsPLAYINFO *p , int tab , TRANS_WAREHOUSE *t )
{
	int grant = 0;
	for ( int n=1; n<=3; n++ ) if ( Vip_AbaLiberada( p , n ) ) grant |= 1<<n;
	t->dwTemp[0] = tab;
	t->dwTemp[1] = 1|grant;
	t->dwTemp[2] = (DWORD)Vip_AbaVence( p , 2 );
	t->dwTemp[3] = (DWORD)Vip_AbaVence( p , 3 );
	t->dwTemp[4] = (DWORD)time( NULL );
	p->WareTabNow = tab;
	p->WareTabGrant = ( grant>>tab )&1;
	p->dwWareTabTime = dwPlayServTime;
}

// The tab as it waits for the character, when it does (the player opened it again at once).
int Armazem_GetPending( rsPLAYINFO *p , int tab , TRANS_WAREHOUSE *t )
{
	TRANS_WAREHOUSE *q = (TRANS_WAREHOUSE *)p->lpWarePend[tab-1];
	if ( !q ) return FALSE;
	memcpy( t , q , q->size );
	return TRUE;
}

// Tab 2 or 3 opens. 1 = sent, 0 = could not be opened, -1 = it holds an item the player also carries.
int Armazem_Open( rsPLAYINFO *p , int tab )
{
	ARM_BIG( TRANS_WAREHOUSE , t );
	ARM_BIG( sWAREHOUSE , w );
	char msg[200];
	int i , n;
	if ( tab<2 || tab>3 ) return 0;
	if ( p->WareTabError&(1<<tab) ) { SendQuickMessage2( p , "> Armazem: esta aba esta com defeito. Avise um GM." ); return 0; }

	if ( !Armazem_GetPending( p , tab , &t ) && !ArmReadFile( p->szID , tab , &t ) ) {
		ZeroMemory( &t , sizeof(t) );
		t.code = smTRANSCODE_WAREHOUSE;
		t.size = sizeof(TRANS_WAREHOUSE)-sizeof(sWAREHOUSE);
		t.wVersion[0] = Version_WareHouse;
	}
	t.WareHouseMoney = 0;
	t.UserMoney = 0;
	if ( t.DataSize && !ArmDecode( &t , &w ) ) {
		p->WareTabError |= 1<<tab;
		ArmLog( p , tab , "arquivo com defeito, a aba nao abriu" );
		SendQuickMessage2( p , "> Armazem: esta aba esta com defeito. Avise um GM." );
		return 0;
	}
	if ( t.size<(int)ARM_HEAD || t.size>smSOCKBUFF_SIZE ) t.size = smSOCKBUFF_SIZE;

	if ( !p->WareTabInfoFlag[tab-2] ) {
		// first time in this session: its items join the list of what the player owns
		sTHROW_ITEM_INFO *list = p->WareTabItemInfo[tab-2];
		int copied = 0;
		ZeroMemory( list , sizeof(sTHROW_ITEM_INFO)*ARM_ITEMS );
		if ( t.DataSize ) for ( i=0; i<ARM_ITEMS; i++ ) {
			if ( !w.WareHouseItem[i].Flag ) continue;
			sITEMINFO *it = &w.WareHouseItem[i].sItemInfo;
			n = Armazem_FindInfo( p , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum , FALSE );
			for ( int k=0; k<INVEN_ITEM_INFO_MAX+100; k++ ) {
				sTHROW_ITEM_INFO *q = k<INVEN_ITEM_INFO_MAX ? &p->InvenItemInfo[k] : &p->WareHouseItemInfo[k-INVEN_ITEM_INFO_MAX];
				if ( k>=INVEN_ITEM_INFO_MAX && !p->OpenWarehouseInfoFlag ) break;
				if ( q->dwCode && q->dwCode==it->CODE && q->dwKey==it->ItemHeader.Head && q->dwSum==it->ItemHeader.dwChkSum ) n++;
			}
			if ( n ) {
				wsprintf( msg , "item copiado, o jogador ja tem outro igual: codigo=%x serie=%x %x" , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum );
				ArmLog( p , tab , msg );
				copied++;
				continue;
			}
			list[i].dwCode = it->CODE;
			list[i].dwKey = it->ItemHeader.Head;
			list[i].dwSum = it->ItemHeader.dwChkSum;
		}
		p->WareTabInfoFlag[tab-2] = TRUE;
		if ( copied ) return -1;
	}

	Armazem_FillOpen( p , tab , &t );
	if ( p->lpsmSock ) p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	return 1;
}

////////////////////////////////////////// a window that closed //////////////////////////////////////////

// Something no honest client sends. The character must not be saved either (it no longer has what the tab
// was to receive): nothing more is saved and the connection ends, back to the last save of both.
static int ArmRefuse( rsPLAYINFO *p , int tab , const char *szWhy )
{
	ArmLog( p , tab , szWhy );
	for ( int n=1; n<=3; n++ ) ArmDropPending( p , n );
	p->WareTabNow = 0;
	SendQuickMessage2( p , "> Armazem: troca recusada pelo servidor. Entre de novo no jogo." );
	if ( !p->dwHopeDisconnectTime ) p->dwHopeDisconnectTime = dwPlayServTime+3000;
	return FALSE;
}

// The client closed a tab with changes. Checks it and keeps it until the character arrives.
int Armazem_Receive( rsPLAYINFO *p , TRANS_WAREHOUSE *t )
{
	ARM_BIG( sWAREHOUSE , w );
	ARM_BIG( sWAREHOUSE , old );
	int tab = t->dwTemp[0] ? (int)t->dwTemp[0] : 1;
	int i , n;

	if ( !p->szID[0] || p->dwHopeDisconnectTime ) return FALSE;
	if ( p->WareTabNow<0 ) return FALSE;							// a GM looking at another account's warehouse
	if ( tab<1 || tab>3 ) return ArmRefuse( p , 0 , "recusado: aba que nao existe" );
	if ( tab==1 && !p->OpenWarehouseInfoFlag ) return FALSE;
	if ( tab>1 && ( p->WareTabNow!=tab || !p->WareTabInfoFlag[tab-2] ) ) return ArmRefuse( p , tab , "recusado: a aba nao foi aberta" );
	if ( t->size<=(int)ARM_HEAD || t->size>smSOCKBUFF_SIZE || t->DataSize<=0 || t->DataSize>t->size-(int)ARM_HEAD ||
		!ArmDecode( t , &w ) ) return ArmRefuse( p , tab , "recusado: dados com defeito" );

	// an item cannot be in two tabs, nor twice in one
	for ( n=1; n<=3; n++ ) {
		if ( n==tab ? tab==1 : ArmContents( p , n , &old )<=0 ) continue;		// (tab 1 repeating itself: the client cleans that, as always)
		for ( i=0; i<ARM_ITEMS; i++ ) {
			if ( !w.WareHouseItem[i].Flag || ArmNoSerial( w.WareHouseItem[i].sItemInfo.CODE ) ) continue;
			if ( ArmHas( n==tab ? &w : &old , &w.WareHouseItem[i].sItemInfo ) > ( n==tab ? 1 : 0 ) )
				return ArmRefuse( p , tab , n==tab ? "recusado: item repetido na aba" : "recusado: item ja guardado em outra aba" );
		}
	}

	if ( tab>1 ) {
		if ( w.Money!=ARM_EMPTY_MONEY ) return ArmRefuse( p , tab , "recusado: ouro so na aba 1" );
		int grant = Vip_AbaLiberada( p , tab ) || ( p->WareTabGrant && dwPlayServTime-p->dwWareTabTime<ARM_WINDOW_MS );
		if ( ArmContents( p , tab , &old )<0 ) return ArmRefuse( p , tab , "recusado: arquivo com defeito" );
		for ( i=0; i<ARM_ITEMS; i++ ) {
			if ( !w.WareHouseItem[i].Flag ) continue;
			sITEMINFO *it = &w.WareHouseItem[i].sItemInfo;
			if ( ArmNoSerial( it->CODE ) ) return ArmRefuse( p , tab , "recusado: pocao ou ouro na aba" );
			if ( ArmHas( &old , it ) ) continue;
			if ( !grant ) return ArmRefuse( p , tab , "recusado: deposito em aba nao liberada" );
			if ( p->AdminMode<3 && rsFindInvenItem( p , it->CODE , it->ItemHeader.Head , it->ItemHeader.dwChkSum )<0 )
				return ArmRefuse( p , tab , "recusado: item que nao e do jogador" );
		}
	}
	p->WareTabNow = 0;

	ArmDropPending( p , tab );
	p->lpWarePend[tab-1] = new char[t->size];
	memcpy( p->lpWarePend[tab-1] , t , t->size );
	ZeroMemory( ((TRANS_WAREHOUSE *)p->lpWarePend[tab-1])->dwTemp , sizeof(t->dwTemp) );
	return TRUE;
}

//////////////////////////////////// writing the tab and the character ////////////////////////////////////

struct sARM_REC { DWORD dwCode , dwHead , dwSum; };

static int ArmRecItems( TRANS_RECORD_DATA *r , sARM_REC *list , int max )
{
	BYTE *q = (BYTE *)&r->Data; int n = 0 , used = 0;
	sRECORD_ITEM it;
	for ( int i=0; i<r->ItemCount && i<INVENTORY_MAXITEM*2 && n<max; i++ ) {
		int size = ((int *)q)[0];
		if ( size<=4 || used+size>(int)sizeof(r->Data) ) break;
		ZeroMemory( &it , sizeof(it) );
		DecodeCompress( q , (BYTE *)&it , ARM_REC_HEAD );
		if ( it.sItemInfo.CODE ) {
			list[n].dwCode = it.sItemInfo.CODE; list[n].dwHead = it.sItemInfo.ItemHeader.Head; list[n].dwSum = it.sItemInfo.ItemHeader.dwChkSum; n++;
		}
		q += size; used += size;
	}
	return n;
}

static int ArmInRec( sARM_REC *list , int n , sITEMINFO *it )
{
	for ( int i=0; i<n; i++ )
		if ( list[i].dwCode==it->CODE && list[i].dwHead==it->ItemHeader.Head && list[i].dwSum==it->ItemHeader.dwChkSum ) return TRUE;
	return FALSE;
}

// Is this character from after the window closed? What went into the tab left it, what came out is in it.
static int ArmMatches( rsPLAYINFO *p , int tab , sARM_REC *rec , int recs )
{
	ARM_BIG( sWAREHOUSE , now );
	ARM_BIG( sWAREHOUSE , old );
	ARM_BIG( sWAREHOUSE , other );
	ARM_BIG( TRANS_WAREHOUSE , t );
	int i;
	if ( ArmContents( p , tab , &now )<=0 ) return FALSE;
	if ( !ArmReadFile( p->szID , tab , &t ) || !ArmDecode( &t , &old ) ) ZeroMemory( &old , sizeof(old) );
	for ( i=0; i<ARM_ITEMS; i++ ) {
		sITEMINFO *a = &now.WareHouseItem[i].sItemInfo , *b = &old.WareHouseItem[i].sItemInfo;
		if ( now.WareHouseItem[i].Flag && !ArmNoSerial( a->CODE ) && !ArmHas( &old , a ) && ArmInRec( rec , recs , a ) ) return FALSE;
		if ( old.WareHouseItem[i].Flag && !ArmNoSerial( b->CODE ) && !ArmHas( &now , b ) && !ArmInRec( rec , recs , b ) ) {
			int moved = FALSE;
			for ( int n=1; n<=3; n++ ) if ( n!=tab && ArmContents( p , n , &other )>0 && ArmHas( &other , b ) ) moved = TRUE;
			if ( !moved && rsFindInvenItem( p , b->CODE , b->ItemHeader.Head , b->ItemHeader.dwChkSum )>=0 ) return FALSE;
		}
	}
	return TRUE;
}

// The character's own data and items (not GameSaveInfo: the file's copy gets the potions of the moment).
static DWORD ArmCharSum( TRANS_RECORD_DATA *r )
{
	DWORD sum = 0x811C9DC5;
	BYTE *q = (BYTE *)&r->smCharInfo;
	int cnt , size = r->DataSize;
	for ( cnt=0; cnt<(int)sizeof(r->smCharInfo); cnt++ ) sum = ( sum^q[cnt] )*16777619;
	if ( size<0 || size>(int)sizeof(r->Data) ) size = sizeof(r->Data);
	q = (BYTE *)&r->Data;
	for ( cnt=0; cnt<size; cnt++ ) sum = ( sum^q[cnt] )*16777619;
	return sum;
}

static void ArmJournalFile( char *szID , int tab , char *szFile )
{
	wsprintf( szFile , "DataServer\\ArmazemDiario\\%s_%d.dat" , szID , tab );
}

// A character arrived whole and was accepted. The tabs that wait for it are written with it.
int Armazem_Commit( rsPLAYINFO *p )
{
	TRANS_RECORD_DATA *r = (TRANS_RECORD_DATA *)p->lpRecordDataBuff;
	sARM_REC rec[INVENTORY_MAXITEM*2];
	char szFile[160];
	int tab , go[4] = { 0 } , any = 0;

	if ( !p->lpWarePend[0] && !p->lpWarePend[1] && !p->lpWarePend[2] ) return FALSE;
	int inMemory = r && r->size>0;
	if ( !inMemory ) {												// no *SERVER_RECORD_MEM: its file was just written
		if ( !p->lpRecordBase ) return FALSE;
		r = &p->lpRecordBase->TransRecordData;
	}
	int recs = ArmRecItems( r , rec , INVENTORY_MAXITEM*2 );
	for ( tab=1; tab<=3; tab++ ) {
		if ( !p->lpWarePend[tab-1] ) continue;
		// packets come in order, so the first character after the tab is the right one; the check is a
		// second lock, and the second character settles it (an item may have been used in between)
		if ( ArmMatches( p , tab , rec , recs ) || ++p->WarePendSaves[tab-1]>=2 ) { go[tab] = TRUE; any++; }
		else ArmLog( p , tab , "o personagem salvo ainda e de antes da troca, espera o proximo" );
	}
	if ( !any ) return FALSE;

	if ( inMemory ) {
		CreateDirectory( "DataServer\\ArmazemDiario" , NULL );
		for ( tab=1; tab<=3; tab++ ) {
			if ( !go[tab] ) continue;
			TRANS_WAREHOUSE *t = (TRANS_WAREHOUSE *)p->lpWarePend[tab-1];
			sARM_JOURNAL j;
			ZeroMemory( &j , sizeof(j) );
			j.dwMagic = ARM_MAGIC; j.Tab = tab;
			j.dwCharSum = ArmCharSum( r );
			lstrcpyn( j.szID , p->szID , sizeof(j.szID) );
			lstrcpyn( j.szName , r->smCharInfo.szName , sizeof(j.szName) );
			ArmJournalFile( p->szID , tab , szFile );
			Armazem_WriteFile( szFile , &j , sizeof(j) , t , t->size );
		}
		if ( rsRecordMemoryBuffToFile( p , r->smCharInfo.szName , p->lpRecordDataBuff )!=TRUE ) {
			ArmLog( p , 0 , "nao consegui gravar o personagem, a aba espera o proximo" );
			for ( tab=1; tab<=3; tab++ ) if ( go[tab] ) { ArmJournalFile( p->szID , tab , szFile ); DeleteFile( szFile ); }
			return FALSE;
		}
	}
	for ( tab=1; tab<=3; tab++ ) {
		if ( !go[tab] ) continue;
		if ( !rsSaveWareHouseData( p->szID , (TRANS_WAREHOUSE *)p->lpWarePend[tab-1] , tab ) ) {
			ArmLog( p , tab , "nao consegui gravar a aba, tento de novo no proximo salvamento" );
			continue;												// the journal stays for the next start
		}
		ArmDropPending( p , tab );
		if ( inMemory ) { ArmJournalFile( p->szID , tab , szFile ); DeleteFile( szFile ); }
	}
	return TRUE;
}

// Once, before the first login: the server fell between writing a character and its tab.
int Armazem_Recover()
{
	WIN32_FIND_DATA fd;
	HANDLE h = FindFirstFile( "DataServer\\ArmazemDiario\\*.dat" , &fd );
	int n = 0;
	if ( h==INVALID_HANDLE_VALUE ) return 0;
	do {
		char szFile[320] , szChar[256] , msg[300];
		sARM_JOURNAL j;
		ARM_BIG( TRANS_WAREHOUSE , t );
		static TRANS_RECORD_DATA r;
		ARM_BIG( sWAREHOUSE , w );
		ZeroMemory( &j , sizeof(j) );
		ZeroMemory( &r , sizeof(r) );
		wsprintf( szFile , "DataServer\\ArmazemDiario\\%s" , fd.cFileName );
		FILE *fp = fopen( szFile , "rb" );
		if ( !fp ) continue;
		int ok = fread( &j , sizeof(j) , 1 , fp )==1 && fread( &t , 1 , sizeof(t) , fp )>ARM_HEAD;
		fclose( fp );
		j.szID[63] = j.szName[63] = 0;
		ok = ok && j.dwMagic==ARM_MAGIC && j.Tab>=1 && j.Tab<=3 && j.szID[0] && j.szName[0] && t.size>(int)ARM_HEAD && t.size<=(int)sizeof(t) && ArmDecode( &t , &w );
		if ( ok ) {
			GetUserDataFile( j.szName , szChar );
			fp = fopen( szChar , "rb" );
			if ( fp ) { fread( &r , 1 , sizeof(r) , fp ); fclose( fp ); }
			// the character on disk is the one of this change: the tab follows it. Else neither was written.
			if ( r.size>0 && ArmCharSum( &r )==j.dwCharSum ) {
				if ( !rsSaveWareHouseData( j.szID , &t , j.Tab ) ) continue;		// try again at the next start
				n++;
				wsprintf( msg , "recuperado depois de queda do servidor: conta=%s personagem=%s aba=%d" , j.szID , j.szName , j.Tab );
			}
			else wsprintf( msg , "queda antes de gravar o personagem, troca desfeita: conta=%s personagem=%s aba=%d" , j.szID , j.szName , j.Tab );
			ArmLog( 0 , j.Tab , msg );
		}
		DeleteFile( szFile );
	} while ( FindNextFile( h , &fd ) );
	FindClose( h );
	return n;
}
