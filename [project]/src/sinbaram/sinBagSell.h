// Sells many items of the bag at once in an NPC's shop (site vender.js). See venda.md.
// Included at the end of sinInvenTory.cpp after sinTouchBag.h, browser client only.
//
//   PtWeb_SellList()	-1 when only an NPC's shop is not what is open; else how many, and
//						Module.ptSell = [{ code, icon ("WA101"), name, count, price (of all), level, plus (aging), kind (BagGroup of sinBagSort.h),
//						junk 0/1, ids: [[head, chk]...] }], equal items together, from both pages of the bag
//   PtWeb_SellAdd(code, head, chk)	puts one in the queue; PtWeb_SellGo() starts it, PtWeb_SellStop() ends it
//   Module.ptSellStep( sold , total , gold , end )	after each one; end: 0 goes on, 1 all done, 2 stopped by the player,
//						3 the shop closed or something opened over it, 4 the purse is full, 5 the server did not answer
//
// Each one is sold by the same function of a click (cShop.SellItemToShop), and the next waits for the server to pay for
// the one before: the message carries the gold of now, which the server compares, and a lost answer costs one item at most.
// The list leaves out what a click may still sell one by one: worn, costumes, timed, quest and event items, cash items.
#define BAG_SELL_WAIT	6000		// ms for the server to pay

struct BAGSELL { DWORD Code , Head , Chk; };
static BAGSELL BagSellQueue[INVENTORY_MAXITEM*2];
static int BagSellCount = 0 , BagSellAt = 0 , BagSellOn = 0 , BagSellSold = 0 , BagSellGold = 0;
static int BagSellWaiting = 0 , BagSellAsked = 0;
static DWORD dwBagSellTime = 0;

static int BagSellReady()
{
	return cInvenTory.OpenFlag && OnlyShopOpen() && !MouseItem.Flag && !SetDelayFlag && !SpecialItemShowFlag && !sinMessageBoxShowFlag;
}

static int BagSellable( sITEM *pItem )
{
	DWORD Kind = pItem->CODE & sinITEM_MASK2;
	if ( !pItem->Flag || !pItem->CODE || ShopBuys( pItem )!=1 || !pItem->sItemInfo.ItemHeader.dwChkSum ) return FALSE;
	if ( pItem->sItemInfo.SpecialItemFlag[0] || pItem->sItemInfo.SpecialItemFlag[1] || pItem->sItemInfo.Price<=0 ) return FALSE;
	switch ( pItem->sItemInfo.ItemKindCode ) {
	case ITEM_KIND_QUEST: case ITEM_KIND_EVENT: case ITEM_KIND_QUEST_WEAPON: case ITEM_KIND_SPECIAL: return FALSE;
	}
	if ( pItem->Class==ITEM_CLASS_COSTUME ) return FALSE;
	if ( BagGroup( pItem )<5 || Kind==sinOS1 ) return TRUE;
	return Kind==sinPR1 || Kind==sinPR2 || Kind==sinPR3 || Kind==sinPR4 || Kind==sinFO1 || Kind==sinSE1;
}

// Gear nobody would miss: plain, and well under the level of the character
static int BagJunk( sITEM *pItem )
{
	int Level = pItem->sItemInfo.Level , Mine = sinChar->Level;
	if ( BagGroup( pItem )>=4 || pItem->sItemInfo.ItemKindCode!=ITEM_KIND_NORMAL || pItem->sItemInfo.ItemAgingNum[0] || pItem->sItemInfo.UniqueItem ) return FALSE;
	return ( Level<=40 && Level<=Mine-10 ) || Level<=Mine-20;
}

static sITEM *BagSellFind( const BAGSELL *p )
{
	for ( int n=0; n<2; n++ ) for ( int i=0; i<( n ? 80 : INVENTORY_MAXITEM ); i++ ) {
		sITEM *pItem = n ? &cInvenTory.InvenItemTemp[i] : &cInvenTory.InvenItem[i];
		if ( pItem->Flag && pItem->sItemInfo.CODE==p->Code && pItem->sItemInfo.ItemHeader.Head==p->Head && pItem->sItemInfo.ItemHeader.dwChkSum==p->Chk ) return pItem;
	}
	return 0;
}

static const char *BagSellIcon( DWORD Code )		// the item's name in the pictures
{
	for ( int i=0; i<MAX_ITEM; i++ ) if ( sItem[i].CODE==Code ) return sItem[i].LastCategory;
	return "";
}

static void BagSellTell( int End )
{
	if ( End ) BagSellOn = BagSellCount = BagSellWaiting = 0;
	EM_ASM( { var f = Module['ptSellStep']; if ( f ) try { f( $0 , $1 , $2 , $3 ); } catch ( e ) {} } , BagSellSold , BagSellAsked , BagSellGold , End );
}

// netplay.cpp: the server paid for an item
void BagSell_Paid( DWORD Code , DWORD Head , DWORD Chk , int Gold )
{
	BAGSELL *p = &BagSellQueue[BagSellAt];
	if ( !BagSellOn || !BagSellWaiting || p->Code!=Code || p->Head!=Head || p->Chk!=Chk ) return;
	BagSellWaiting = 0;
	BagSellAt++; BagSellSold++; BagSellGold += Gold;
	BagSellTell( BagSellAt>=BagSellCount ? 1 : BagSellOn==2 ? 2 : 0 );
}

// from cINVENTORY::Main(), once per game frame
static void BagSellMain()
{
	if ( !BagSellOn ) return;
	if ( BagSellWaiting ) {
		if ( dwPlayTime-dwBagSellTime>BAG_SELL_WAIT ) BagSellTell( 5 );
		return;
	}
	if ( BagSellOn==2 ) { BagSellTell( 2 ); return; }
	if ( !BagSellReady() ) { BagSellTell( 3 ); return; }
	sITEM *pItem = 0;
	for ( ; BagSellAt<BagSellCount; BagSellAt++ ) {		// one that left the bag meanwhile is passed over
		pItem = BagSellFind( &BagSellQueue[BagSellAt] );
		if ( pItem && BagSellable( pItem ) && CheckItemForm( &pItem->sItemInfo ) ) break;
		pItem = 0;
	}
	if ( !pItem ) { BagSellTell( 1 ); return; }
	cInvenTory.CheckInvenItemForm();
	pItem->SellPrice = cInvenTory.GetInvenItemPrice( pItem ).SellPrice;
	if ( !cInvenTory.CheckMoneyLimit( pItem->SellPrice ) ) { BagSellTell( 4 ); return; }
	BagSellWaiting = 1; dwBagSellTime = dwPlayTime;		// before the sale: the answer of the offline server comes at once
	if ( !cShop.SellItemToShop( pItem ) ) { BagSellTell( 4 ); return; }
	SelectInvenItemIndex = 0;
	cInvenTory.ReFormInvenItem();
	cInvenTory.CheckWeight();
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_SellList()
{
	if ( !sinChar || !cInvenTory.OpenFlag || !OnlyShopOpen() ) return -1;
	int Count = 0;
	EM_ASM( { Module['ptSell'] = Array(); } );
	for ( int n=0; n<2; n++ ) for ( int i=0; i<( n ? 80 : INVENTORY_MAXITEM ); i++ ) {
		sITEM *pItem = n ? &cInvenTory.InvenItemTemp[i] : &cInvenTory.InvenItem[i];
		if ( !BagSellable( pItem ) ) continue;
		Count++;
		EM_ASM( {
			var l = Module['ptSell']; var o = null; var s = ''; var c; var i;
			for ( i = 0; i<l.length; i++ ) if ( l[i].code===( $0>>>0 ) && l[i].plus===$4 && l[i].junk===$6 && l[i].made===$7 ) o = l[i];
			if ( !o ) {
				for ( i = $1; i<$1+63 && ( c = HEAPU8[i] ); i++ ) s += String.fromCharCode( c );
				o = {}; o.code = $0>>>0; o.name = s; o.count = 0; o.price = 0; o.level = $3; o.plus = $4; o.kind = $5; o.junk = $6; o.made = $7; o.icon = UTF8ToString( $10 ); o.ids = Array();
				l.push( o );
			}
			o.count++; o.price += $2; o.ids.push( Array( $8 , $9 ) );
		} , pItem->sItemInfo.CODE , NomeItemPt( pItem->sItemInfo.ItemName ) , cInvenTory.GetInvenItemPrice( pItem ).SellPrice , pItem->sItemInfo.Level ,
			(int)pItem->sItemInfo.ItemAgingNum[0] , BagGroup( pItem ) , BagJunk( pItem ) , pItem->sItemInfo.ItemKindCode==ITEM_KIND_CRAFT ? 1 : 0 ,
			pItem->sItemInfo.ItemHeader.Head , pItem->sItemInfo.ItemHeader.dwChkSum , BagSellIcon( pItem->sItemInfo.CODE ) );
	}
	return Count;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_SellAdd( int code , int head , int chk )
{
	if ( BagSellOn || BagSellCount>=INVENTORY_MAXITEM*2 ) return FALSE;
	BAGSELL *p = &BagSellQueue[BagSellCount];
	p->Code = (DWORD)code; p->Head = (DWORD)head; p->Chk = (DWORD)chk;
	if ( !BagSellFind( p ) ) return FALSE;
	BagSellCount++;
	return TRUE;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_SellGo()
{
	if ( BagSellOn || !BagSellCount ) return FALSE;
	if ( !BagSellReady() ) { BagSellCount = 0; return FALSE; }
	BagSellAsked = BagSellCount; BagSellAt = BagSellSold = BagSellGold = BagSellWaiting = 0; BagSellOn = 1;
	return BagSellCount;
}

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_SellStop()
{
	if ( BagSellOn ) BagSellOn = 2;
	else BagSellCount = 0;
}
