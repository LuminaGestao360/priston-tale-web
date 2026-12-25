// The open bag for a finger (site mobile.js): what lies under it, larger page buttons and "Usar" / "Equipar".
// Included at the end of sinInvenTory.cpp after sinBagSort.h, browser client only. See celular.md.
//
//   PtWeb_BagInfo()		FALSE while the bag is closed; else Module.ptBagInfo = { page 1..2, set 1..2 (weapon set),
//							shop 0/1 (only an NPC's shop is open and the pointer neither sells nor repairs: the right button sells),
//							costume 0/1 (costume view), hand 0/1 (an item is on the pointer), locked 0/1 (table, trade,
//							shop...), arrows: the game's own little buttons, [x,y] of the middle of each }
//   PtWeb_BagItem(x,y,near)	the item under that point of the 800x600 design, or the nearest within "near" of it.
//							Returns its number (1..) or 0; Module.ptBagItem = { id, code, name, count, x, y (its middle),
//							w, h, use 0/1 (the right button does something with it), worn 0/1,
//							slot: [x,y] where it goes when worn or 0, busy 0/1 (something is there already),
//							view 1 when the costume/gear page has to be turned first, potion 0/1, sell 0/1 (the shop buys it), home: [x,y] a free place in the bag or 0 }
//
// They only read. The page does the rest with the same mouse events a click makes, so every rule of the game's own
// clicks (levels, weight, two hands, the server's checks) keeps working.

static int TouchBagUsable( sITEM *pItem )		// cINVENTORY::RButtonDown and UsePotion have something to do with it
{
	switch ( pItem->CODE & sinITEM_MASK2 ) {
	case sinPL1: case sinPM1: case sinPS1: case sinFO1: case sinEC1: case sinSP1: case sinGP1: case sinGP2:
	case sinBC1: case sinBI1: case sinBI2: case sinPZ1: case sinPZ2:
		return TRUE;
	}
	return FALSE;
}

static int TouchBagFits( int Slot , sITEM *pItem )
{
	if ( Slot>=INVENTORY_POS_SLOT_PRING && Slot<INVENTORY_POS_SLOT_PRING+2 )
		return ( pItem->Class & ITEM_CLASS_RING ) && ( pItem->CODE & sinITEM_MASK2 )==sinOR2;
	if ( !( sInven[Slot].Position & pItem->Class ) ) return FALSE;
	return Slot!=INVENTORY_POS_SLOT_COSTUME || sinCostumeFits( pItem->CODE , sinChar->JOB_CODE );
}

// Where it goes when worn: a free place first (rings, belt), else the first one that takes it. -1: nowhere
static int TouchBagSlot( sITEM *pItem )
{
	int First = -1;
	if ( pItem->sItemInfo.NotUseFlag ) return -1;
	for ( int i=0; i<INVENTORY_MAX_POS; i++ ) {
		if ( !TouchBagFits( i , pItem ) ) continue;
		if ( !sInven[i].ItemIndex ) return i;
		if ( pItem->Class==ITEM_CLASS_POTION && cInvenTory.InvenItem[ sInven[i].ItemIndex-1 ].CODE==pItem->CODE ) return i;
		if ( First<0 ) First = i;
	}
	return First;
}

static int TouchBagHome( sITEM *pItem , int *px , int *py )
{
	RECT rect;
	for ( int cx=0; cx<INVENTORY_BOX_ROW; cx++ )
		for ( int cy=0; cy<INVENTORY_BOX_COL; cy++ ) {
			int x = StartX+cx*INVENTORY_BOX_SIZE , y = StartY+cy*INVENTORY_BOX_SIZE;
			if ( x+pItem->w>StartX+INVENTORY_BOX_ROW*INVENTORY_BOX_SIZE || y+pItem->h>StartY+INVENTORY_BOX_COL*INVENTORY_BOX_SIZE ) continue;
			rect.left = x; rect.top = y; rect.right = pItem->w; rect.bottom = pItem->h;		// CrashInvenItem wants the size here
			if ( cInvenTory.CrashInvenItem( rect ) ) continue;
			*px = x+pItem->w/2; *py = y+pItem->h/2;
			return TRUE;
		}
	return FALSE;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_BagInfo()
{
	if ( !cInvenTory.OpenFlag || !sinChar ) return FALSE;
	int Hand = MouseItem.Flag ? 1 : 0;
	int Locked = SpecialItemShowFlag || sinMessageBoxShowFlag || cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag ||
		cMyShop.OpenFlag || cCharShop.OpenFlag || MyShopSendButton || cCraftItem.OpenFlag || cAging.OpenFlag || SmeltingItem.OpenFlag ||
		ManufactureItem.m_OpenFlag || cMixtureReset.OpenFlag ? 1 : 0;
	EM_ASM( {
		var a = Array( 10 );
		for ( var i = 0; i<10; i++ ) a[i] = Array( ( HEAP32[($5>>2)+i*4]+HEAP32[($5>>2)+i*4+2] )/2 , ( HEAP32[($5>>2)+i*4+1]+HEAP32[($5>>2)+i*4+3] )/2 );
		var o = {}; o.shop = $6; o.page = $0; o.set = $1; o.costume = $2; o.hand = $3; o.locked = $4; o.arrows = a;
		Module['ptBagInfo'] = o;
	} , sinChar->ArrowPosi[0]==2 ? 2 : 1 , sinChar->ArrowPosi[1]==4 ? 2 : 1 , sinCostumeView ? 1 : 0 , Hand , Locked , ArrowPosi ,
		OnlyShopOpen() && !SpecialItemShowFlag && !sinMessageBoxShowFlag && CursorClass!=SIN_CURSOR_SELL && CursorClass!=SIN_CURSOR_REPAIR ? 1 : 0 );
	return TRUE;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_BagItem( int x , int y , int Near )
{
	int Best = 0 , BestDist = Near*Near+1;
	if ( !cInvenTory.OpenFlag ) return 0;
	for ( int i=0; i<INVENTORY_MAXITEM; i++ ) {
		sITEM *pItem = &cInvenTory.InvenItem[i];
		if ( !pItem->Flag || !pItem->CODE || InvenItemHidden( pItem ) ) continue;
		int dx = x<pItem->x ? pItem->x-x : x>pItem->x+pItem->w ? x-pItem->x-pItem->w : 0;
		int dy = y<pItem->y ? pItem->y-y : y>pItem->y+pItem->h ? y-pItem->y-pItem->h : 0;
		if ( dx*dx+dy*dy<BestDist ) { BestDist = dx*dx+dy*dy; Best = i+1; }
	}
	if ( !Best ) return 0;

	sITEM *pItem = &cInvenTory.InvenItem[Best-1];
	int Slot = pItem->ItemPosition ? -1 : TouchBagSlot( pItem );
	int sx = 0 , sy = 0 , hx = 0 , hy = 0;
	if ( Slot>=0 ) { sx = ( sInven[Slot].Rect.left+sInven[Slot].Rect.right )/2; sy = ( sInven[Slot].Rect.top+sInven[Slot].Rect.bottom )/2; }
	TouchBagHome( pItem , &hx , &hy );
	int Potion = pItem->Class==ITEM_CLASS_POTION;
	EM_ASM( {
		var o = {}; var s = ''; var c;
		for ( var i = $2; i<$2+63 && ( c = HEAPU8[i] ); i++ ) s += String.fromCharCode( c );		// names are Windows-1252
		o.id = $0; o.code = $1>>>0; o.name = s; o.count = $3; o.x = $4; o.y = $5; o.w = $6; o.h = $7;
		o.use = $8; o.worn = $9&1; o.slot = $10 ? Array( $10 , $11 ) : 0; o.busy = $12; o.view = $13; o.home = $14 ? Array( $14 , $15 ) : 0; o.potion = ( $9>>1 )&1; o.sell = $9>>2;
		Module['ptBagItem'] = o;
	} , Best , pItem->CODE , NomeItemPt( pItem->sItemInfo.ItemName ) , Potion ? pItem->sItemInfo.PotionCount : 1 ,
		pItem->x+pItem->w/2 , pItem->y+pItem->h/2 , pItem->w , pItem->h ,
		TouchBagUsable( pItem ) , ( pItem->ItemPosition ? 1 : 0 )+( Potion ? 2 : 0 )+( ShopBuys( pItem )==1 ? 4 : 0 ) , sx , sy ,
		Slot>=0 && sInven[Slot].ItemIndex ? 1 : 0 , Slot>=0 && InvenSlotHidden( Slot ) ? 1 : 0 , hx , hy );
	return Best;
}

// Throws an item of the bag on the ground: PtWeb_BagDrop( id , code ) of PtWeb_BagItem. The page asks "are you sure"
// first. Done in the next step by the click's own functions (PickUpInvenItem, ThrowInvenItemToField), so an item that may
// not be thrown away stays; potions ask how many. Module.ptBagDrop: 1 done or asked, 0 not allowed. An item that is worn
// has to be taken off first.
static int BagDropId = 0;
static DWORD BagDropCode = 0;

static int TouchBagDropOk( sITEM *pItem )
{
	if ( !cInvenTory.OpenFlag || !sinChar || MouseItem.Flag || SetDelayFlag || sinItemPickUpDelayFlag ) return FALSE;
	if ( SpecialItemShowFlag || sinMessageBoxShowFlag || cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag ||
		cMyShop.OpenFlag || cCharShop.OpenFlag || MyShopSendButton || cCraftItem.OpenFlag || cAging.OpenFlag || SmeltingItem.OpenFlag ||
		ManufactureItem.m_OpenFlag || cMixtureReset.OpenFlag || sSinWarpGate.ShowFlag ) return FALSE;
	return pItem->Flag && pItem->CODE==BagDropCode && !pItem->ItemPosition && !InvenItemHidden( pItem );
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_BagDrop( int id , int code )
{
	if ( id<1 || id>INVENTORY_MAXITEM || !code || BagDropId ) return FALSE;
	BagDropCode = (DWORD)code;
	if ( !TouchBagDropOk( &cInvenTory.InvenItem[id-1] ) ) return FALSE;
	BagDropId = id;
	return TRUE;
}

extern int PtTouchCursor;			// sinSubMain.cpp: a finger plays

void TouchBag_Frame()
{
	// The bag was closed with an item on the pointer: back into it. A finger does not see it there, and with it no other
	// item is picked up and the camera does not turn.
	if ( PtTouchCursor && MouseItem.Flag && !cInvenTory.OpenFlag && !SetDelayFlag && !SpecialItemShowFlag && !sinMessageBoxShowFlag &&
		!cTrade.OpenFlag && !cWareHouse.OpenFlag && !cShop.OpenFlag && !cMyShop.OpenFlag && !cCharShop.OpenFlag && !MyShopSendButton &&
		!cCraftItem.OpenFlag && !cAging.OpenFlag && !SmeltingItem.OpenFlag && !ManufactureItem.m_OpenFlag && !cMixtureReset.OpenFlag ) {
		static DWORD dwNext = 0;
		if ( (int)( dwPlayTime-dwNext )>=0 ) {		// a full bag: again in a while
			dwNext = dwPlayTime+3000;
			cInvenTory.ResetMouseItem();
			if ( !MouseItem.Flag ) { cInvenTory.CheckWeight(); ResetInvenItemCode(); SaveGameData(); }
		}
	}
	if ( !BagDropId ) return;
	sITEM *pItem = &cInvenTory.InvenItem[BagDropId-1];
	BagDropId = 0;
	int Done = 0;
	int State = lpCurPlayer->MotionInfo->State;
	if ( TouchBagDropOk( pItem ) && State!=CHRMOTION_STATE_ATTACK && State!=CHRMOTION_STATE_SKILL ) {
		int Cursor = CursorClass;
		CursorClass = 1;							// not selling, not repairing
		pMessageItem = 0;
		cInvenTory.CheckInvenItemForm();
		cInvenTory.PickUpInvenItem( pItem->x+pItem->w/2 , pItem->y+pItem->h/2 , 1 );
		if ( MouseItem.Flag && !pItem->Flag && MouseItem.CODE==pItem->CODE ) {
			int x = MouseItem.x , y = MouseItem.y;
			MouseItem.y = 0;						// above the bag: that is what "on the ground" means there
			cInvenTory.ThrowInvenItemToField( &MouseItem );
			// how many: starts at all of them, the box's little arrows are too small for a finger
			if ( sMessageBox2[MESSAGE_THROW_ITEM].Flag && pMessageItem ) sMessageBox2[MESSAGE_THROW_ITEM].Count = pMessageItem->sItemInfo.PotionCount;
			if ( MouseItem.Flag ) {					// it may not be thrown: back to its place
				MouseItem.x = x; MouseItem.y = y;
				memcpy( pItem , &MouseItem , sizeof(sITEM) );
				MouseItem.Flag = 0;
			}
			else Done = 1;
			cInvenTory.ReFormInvenItem();
			cInvenTory.CheckWeight();
			cInvenTory.ReFormPotionNum();
			ResetInvenItemCode();
		}
		CursorClass = Cursor;
	}
	EM_ASM( { Module['ptBagDrop'] = $0; } , Done );
}
