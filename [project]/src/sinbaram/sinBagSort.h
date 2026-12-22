// The bag organizer (site organizar.js): sorts the bag page that is open and joins equal potions.
// Included at the end of sinInvenTory.cpp, browser client only. See organizar.md.
//
//   PtWeb_BagState()	0 bag closed, 1 open, 2 open but locked (table, trade, shop, warehouse, item on the mouse)
//						Module.ptBagView = [ WinSizeX , WinSizeY ]
//   PtWeb_BagSort()	leaves the order; the game does it in its own frame (BagSortMain) and answers
//						Module.ptBagSorted( result , moved , joined ); result 1 sorted, 0 did not fit, -1 locked
//
// Sorting only changes where an item is drawn in the bag (x, y). No item is copied, no array place changes, worn items
// and the belt are never touched, and puzzle pieces stay where the player put them. The new places are worked out and
// checked on the side first: if one item does not fit, nothing at all changes.
#include <emscripten.h>

extern int sinCraftItemStartFlag , sinCraftItemStartFlag2 , StartInterEffectAging2 , MixItemNoCopyFlag;

static int BagSortAsk = 0;

struct BAGPLACE { sITEM *pItem; int Group; int w , h; int cx , cy; };

static int BagLocked()
{
	if ( MouseItem.Flag || SpecialItemShowFlag || SetDelayFlag || sinMessageBoxShowFlag || bGiftBoxDelay ) return TRUE;
	if ( cTrade.OpenFlag || cWareHouse.OpenFlag || cWareHouse.TabWaiting() || cShop.OpenFlag || cMyShop.OpenFlag || cCharShop.OpenFlag || MyShopSendButton ) return TRUE;
	if ( cCraftItem.OpenFlag || cAging.OpenFlag || SmeltingItem.OpenFlag || ManufactureItem.m_OpenFlag || cMixtureReset.OpenFlag ) return TRUE;
	if ( sinCraftItemStartFlag || sinCraftItemStartFlag2 || StartInterEffectAging2 || MixItemNoCopyFlag ) return TRUE;
	for ( int i=0; i<SIN_MAX_HELP_NUMBER; i++ )
		if ( sSinHelp[i].KindFlag==SIN_HELP_KIND_TELEPORT_SCROLL ) return TRUE;
	return FALSE;
}

// weapons, shields and orbs, armour, small gear, jewels, everything else, sheltoms, potions
static int BagGroup( sITEM *pItem )
{
	DWORD Kind = pItem->CODE & sinITEM_MASK2;
	switch ( Kind ) {
	case sinWA1: case sinWC1: case sinWD1: case sinWH1: case sinWM1: case sinWN1: case sinWP1: case sinWS1: case sinWS2: case sinWT1: case sinWV1:
		return 0;
	case sinDS1: case sinOM1:	return 1;
	case sinDA1: case sinDA2:	return 2;
	case sinDB1: case sinDG1: case sinOA2:	return 3;
	case sinOA1: case sinOR1: case sinOR2:	return 4;
	case sinOS1:	return 6;
	case sinPL1: case sinPM1: case sinPS1:	return 7;
	}
	return 5;
}

static int BagBefore( const BAGPLACE *a , const BAGPLACE *b , int BySize )
{
	if ( BySize && a->w*a->h!=b->w*b->h ) return a->w*a->h > b->w*b->h;
	if ( a->Group!=b->Group ) return a->Group<b->Group;
	if ( a->h!=b->h ) return a->h>b->h;
	if ( a->w!=b->w ) return a->w>b->w;
	if ( a->pItem->CODE!=b->pItem->CODE ) return a->pItem->CODE<b->pItem->CODE;
	if ( a->pItem->sItemInfo.ItemAgingNum[0]!=b->pItem->sItemInfo.ItemAgingNum[0] )
		return a->pItem->sItemInfo.ItemAgingNum[0] > b->pItem->sItemInfo.ItemAgingNum[0];
	return a->pItem<b->pItem;
}

// First free place for each, in order; FALSE when one does not fit. Three ways, the tidiest first:
enum { BAG_COLUMNS ,	// the small things in columns of their own, after the gear
	   BAG_GAPS ,		// the small things also in the gaps between the gear
	   BAG_BY_SIZE };	// the largest first, whatever they are: for a bag that is nearly full

static int BagFit( BAGPLACE *pPlace , int Count , const char (*pFixed)[INVENTORY_BOX_COL] , int Way )
{
	int GearEnd = 0;
	char Used[INVENTORY_BOX_ROW][INVENTORY_BOX_COL];
	int i , j , cx , cy , x , y;
	memcpy( Used , pFixed , sizeof(Used) );
	for ( i=1; i<Count; i++ )
		for ( j=i; j>0 && BagBefore( &pPlace[j] , &pPlace[j-1] , Way==BAG_BY_SIZE ); j-- ) {
			BAGPLACE Temp = pPlace[j]; pPlace[j] = pPlace[j-1]; pPlace[j-1] = Temp;
		}
	for ( i=0; i<Count; i++ ) {
		BAGPLACE *p = &pPlace[i];
		int Found = FALSE , Small = p->Group>=4;
		for ( cx=Way==BAG_COLUMNS && Small ? GearEnd : 0; cx+p->w<=INVENTORY_BOX_ROW && !Found; cx++ )
			for ( cy=0; cy+p->h<=INVENTORY_BOX_COL && !Found; cy++ ) {
				int Hit = FALSE;
				for ( x=0; x<p->w; x++ ) for ( y=0; y<p->h; y++ ) if ( Used[cx+x][cy+y] ) Hit = TRUE;
				if ( Hit ) continue;
				for ( x=0; x<p->w; x++ ) for ( y=0; y<p->h; y++ ) Used[cx+x][cy+y] = 1;
				p->cx = cx; p->cy = cy; Found = TRUE;
				if ( !Small && cx+p->w>GearEnd ) GearEnd = cx+p->w;
			}
		if ( !Found ) return FALSE;
	}
	return TRUE;
}

static int BagSortNow( int *pMoved , int *pJoined )
{
	static BAGPLACE Place[INVENTORY_MAXITEM];
	static sITEM *JoinTo[INVENTORY_MAXITEM];
	char Fixed[INVENTORY_BOX_ROW][INVENTORY_BOX_COL];
	int i , j , x , y , Count = 0;
	memset( Fixed , 0 , sizeof(Fixed) );
	memset( JoinTo , 0 , sizeof(JoinTo) );

	for ( i=0; i<INVENTORY_MAXITEM; i++ ) {
		sITEM *pItem = &cInvenTory.InvenItem[i];
		if ( !pItem->Flag || pItem->ItemPosition || pItem->sItemInfo.SpecialItemFlag[1]==ITEM_KIND_SPECIAL ) continue;
		DWORD Kind = pItem->CODE & sinITEM_MASK2;
		int w = (pItem->w+INVENTORY_BOX_SIZE-1)/INVENTORY_BOX_SIZE , h = (pItem->h+INVENTORY_BOX_SIZE-1)/INVENTORY_BOX_SIZE;
		if ( w<1 || h<1 ) return 0;				// its picture is not loaded: size unknown

		if ( Kind==sinPZ1 || Kind==sinPZ2 ) {	// pieces of a puzzle stay where they are
			for ( x=0; x<INVENTORY_BOX_ROW; x++ ) for ( y=0; y<INVENTORY_BOX_COL; y++ ) {
				int px = StartX+x*INVENTORY_BOX_SIZE , py = StartY+y*INVENTORY_BOX_SIZE;
				if ( px<pItem->x+pItem->w && px+INVENTORY_BOX_SIZE>pItem->x && py<pItem->y+pItem->h && py+INVENTORY_BOX_SIZE>pItem->y ) Fixed[x][y] = 1;
			}
			continue;
		}
		if ( pItem->Class==ITEM_CLASS_POTION ) {	// equal potions share one place, as when one is dropped on the other
			for ( j=0; j<Count; j++ ) if ( Place[j].pItem->Class==ITEM_CLASS_POTION && Place[j].pItem->CODE==pItem->CODE ) break;
			if ( j<Count ) { JoinTo[i] = Place[j].pItem; continue; }
		}
		Place[Count].pItem = pItem; Place[Count].Group = BagGroup( pItem );
		Place[Count].w = w; Place[Count].h = h;
		Count++;
	}
	if ( !BagFit( Place , Count , Fixed , BAG_COLUMNS ) && !BagFit( Place , Count , Fixed , BAG_GAPS ) &&
		 !BagFit( Place , Count , Fixed , BAG_BY_SIZE ) ) return 0;

	cInvenTory.CheckInvenItemForm();
	for ( i=0; i<INVENTORY_MAXITEM; i++ ) {
		if ( !JoinTo[i] ) continue;
		sITEM *pItem = &cInvenTory.InvenItem[i];
		JoinTo[i]->sItemInfo.PotionCount += pItem->sItemInfo.PotionCount;
		pItem->sItemInfo.PotionCount = 0;
		pItem->Flag = 0;
		(*pJoined)++;
	}
	for ( i=0; i<Count; i++ ) {
		int px = StartX+Place[i].cx*INVENTORY_BOX_SIZE , py = StartY+Place[i].cy*INVENTORY_BOX_SIZE;
		if ( Place[i].pItem->x!=px || Place[i].pItem->y!=py ) (*pMoved)++;
		Place[i].pItem->x = Place[i].pItem->SetX = px;
		Place[i].pItem->y = Place[i].pItem->SetY = py;
	}
	cInvenTory.ReFormInvenItem();
	ReformCharForm();
	cInvenTory.ReFormPotionNum();
	cInvenTory.CheckWeight();
	if ( *pMoved || *pJoined ) sinPlaySound( SIN_SOUND_SHOW_INTER );
	return 1;
}

// from cINVENTORY::Main(), once per game frame
static void BagSortMain()
{
	int Moved = 0 , Joined = 0 , Result;
	if ( !BagSortAsk ) return;
	BagSortAsk = 0;
	Result = ( !cInvenTory.OpenFlag || BagLocked() ) ? -1 : BagSortNow( &Moved , &Joined );
	EM_ASM( { var f = Module['ptBagSorted']; if ( f ) try { f( $0 , $1 , $2 ); } catch ( e ) {} } , Result , Moved , Joined );
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_BagSort()
{
	if ( !cInvenTory.OpenFlag || BagLocked() ) return 0;
	BagSortAsk = 1;
	return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_BagState()
{
	if ( !cInvenTory.OpenFlag ) return 0;
	EM_ASM( { Module['ptBagView'] = Array( $0 , $1 ); } , WinSizeX , WinSizeY );
	return BagLocked() ? 2 : 1;
}
