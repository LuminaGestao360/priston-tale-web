// The bag organizer (site organizar.js): sorts both pages of the bag and joins equal potions.
// Included at the end of sinInvenTory.cpp, browser client only. See organizar.md.
//
//   PtWeb_BagState()	0 bag closed, 1 open, 2 open but locked (table, trade, shop, warehouse, item on the mouse)
//						Module.ptBagView = [ WinSizeX , WinSizeY ]
//   PtWeb_BagSort()	leaves the order; the game does it in its own frame (BagSortMain) and answers
//						Module.ptBagSorted( result , moved , joined ); result 1 sorted, 0 did not fit, -1 locked
//
// Sorting only changes where an item is drawn in the bag (x, y), each on the page it is on. No item is copied, no array
// place changes, worn items and the belt are never touched, and puzzle pieces stay where the player put them. The new
// places are worked out and checked on the side first: a page where one item does not fit does not change.
//
// Many arrangements are tried and the best one is kept (BagScore): the same items together, the same kinds together,
// and the free places in one large piece, so that an armour still fits. The same bag always gives the same arrangement.
#include <emscripten.h>

extern int sinCraftItemStartFlag , sinCraftItemStartFlag2 , StartInterEffectAging2 , MixItemNoCopyFlag;

static int BagSortAsk = 0;

#define BAG_TRIES	1500		// arrangements tried for each page: a few milliseconds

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

// Each in order in a free place; FALSE when one does not fit. Ways to choose the place:
enum { BAG_COLUMNS ,	// the first from the top, column after column
	   BAG_ROWS ,		// the first from the left, row after row
	   BAG_TOUCH ,		// where it touches the most sides of the bag and of things of its own kind
	   BAG_WAYS };

static int BagPut( BAGPLACE *pPlace , int Count , const char (*pFixed)[INVENTORY_BOX_COL] , int Way , short (*pUsed)[INVENTORY_BOX_COL] )
{
	int i , cx , cy , x , y;
	for ( x=0; x<INVENTORY_BOX_ROW; x++ ) for ( y=0; y<INVENTORY_BOX_COL; y++ ) pUsed[x][y] = pFixed[x][y] ? -1 : 0;
	for ( i=0; i<Count; i++ ) {
		BAGPLACE *p = &pPlace[i];
		int Best = -1;
		for ( cx=0; cx+p->w<=INVENTORY_BOX_ROW; cx++ ) for ( cy=0; cy+p->h<=INVENTORY_BOX_COL; cy++ ) {
			int Hit = FALSE , Worth;
			for ( x=0; x<p->w && !Hit; x++ ) for ( y=0; y<p->h; y++ ) if ( pUsed[cx+x][cy+y] ) { Hit = TRUE; break; }
			if ( Hit ) continue;
			if ( Way==BAG_COLUMNS ) Worth = 1000-cx*INVENTORY_BOX_COL-cy;
			else if ( Way==BAG_ROWS ) Worth = 1000-cy*INVENTORY_BOX_ROW-cx;
			else {
				Worth = 1000-cx;
				for ( x=-1; x<=p->w; x++ ) for ( y=-1; y<=p->h; y++ ) {
					int Side = ( x<0 || x==p->w )+( y<0 || y==p->h ) , ax = cx+x , ay = cy+y , Who;
					if ( Side!=1 ) continue;
					if ( ax<0 || ay<0 || ax>=INVENTORY_BOX_ROW || ay>=INVENTORY_BOX_COL ) { Worth += 8; continue; }
					Who = pUsed[ax][ay];
					if ( !Who ) continue;
					Worth += Who>0 && pPlace[Who-1].pItem->CODE==p->pItem->CODE ? 24 : Who>0 && pPlace[Who-1].Group==p->Group ? 14 : 8;
				}
			}
			if ( Worth>Best ) { Best = Worth; p->cx = cx; p->cy = cy; }
		}
		if ( Best<0 ) return FALSE;
		for ( x=0; x<p->w; x++ ) for ( y=0; y<p->h; y++ ) pUsed[p->cx+x][p->cy+y] = (short)( i+1 );
	}
	return TRUE;
}

static int BagScore( const BAGPLACE *pPlace , const short (*pUsed)[INVENTORY_BOX_COL] )
{
	int Score = 0 , Large = 0 , x , y , k , d;
	int Tall[INVENTORY_BOX_ROW][INVENTORY_BOX_COL];		// free places from here down
	for ( x=0; x<INVENTORY_BOX_ROW; x++ ) for ( y=INVENTORY_BOX_COL-1; y>=0; y-- )
		Tall[x][y] = pUsed[x][y] ? 0 : 1+( y+1<INVENTORY_BOX_COL ? Tall[x][y+1] : 0 );
	for ( x=0; x<INVENTORY_BOX_ROW; x++ ) for ( y=0; y<INVENTORY_BOX_COL; y++ ) {
		int Low = Tall[x][y];
		for ( k=x; k<INVENTORY_BOX_ROW && Low; k++ ) {
			if ( Tall[k][y]<Low ) Low = Tall[k][y];
			if ( Low*( k-x+1 )>Large ) Large = Low*( k-x+1 );
		}
		for ( d=0; d<2; d++ ) {			// the neighbour on the right and the one below
			int nx = x+!d , ny = y+d , a , b;
			if ( nx>=INVENTORY_BOX_ROW || ny>=INVENTORY_BOX_COL ) continue;
			a = pUsed[x][y]; b = pUsed[nx][ny];
			if ( a==b ) continue;
			if ( !a || !b ) { Score -= 3; continue; }		// an edge between things and free places: ragged
			if ( a<0 || b<0 ) continue;
			if ( pPlace[a-1].pItem->CODE==pPlace[b-1].pItem->CODE )
				Score += pPlace[a-1].cx==pPlace[b-1].cx || pPlace[a-1].cy==pPlace[b-1].cy ? 14 : 3;		// in line
			else if ( pPlace[a-1].Group==pPlace[b-1].Group ) Score += 2;
			else Score -= 2;
		}
		if ( pUsed[x][y]>0 ) Score -= x/3;		// filled from the left
	}
	return Score+Large*4;
}

static int BagFit( BAGPLACE *pPlace , int Count , const char (*pFixed)[INVENTORY_BOX_COL] )
{
	static BAGPLACE Order[2][INVENTORY_MAXITEM] , Top[INVENTORY_MAXITEM] , Try[INVENTORY_MAXITEM];
	short Used[INVENTORY_BOX_ROW][INVENTORY_BOX_COL];
	int BestScore = 0 , Found = FALSE , TopWay = BAG_COLUMNS , i , j , n;
	unsigned Rnd = 12345;			// always the same: pressing the button again changes nothing
	if ( Count<1 ) return TRUE;
	for ( n=0; n<2; n++ ) {
		memcpy( Order[n] , pPlace , sizeof(BAGPLACE)*Count );
		for ( i=1; i<Count; i++ )
			for ( j=i; j>0 && BagBefore( &Order[n][j] , &Order[n][j-1] , n ); j-- ) {
				BAGPLACE Temp = Order[n][j]; Order[n][j] = Order[n][j-1]; Order[n][j-1] = Temp;
			}
	}
	memcpy( Top , Order[1] , sizeof(BAGPLACE)*Count );
	for ( n=0; n<BAG_TRIES; n++ ) {
		int Way , Score;
		if ( n<2*BAG_WAYS ) {
			memcpy( Try , Order[n/BAG_WAYS] , sizeof(BAGPLACE)*Count );
			Way = n%BAG_WAYS;
		} else {			// the best one so far with one or two things in another turn
			memcpy( Try , Top , sizeof(BAGPLACE)*Count );
			for ( i=0; i<1+n%2; i++ ) {
				int From , To;
				BAGPLACE Temp;
				Rnd = Rnd*1103515245+12345; From = ( Rnd>>16 )%Count;
				Rnd = Rnd*1103515245+12345; To = ( Rnd>>16 )%Count;
				Temp = Try[From];
				if ( From<To ) memmove( &Try[From] , &Try[From+1] , sizeof(BAGPLACE)*( To-From ) );
				else memmove( &Try[To+1] , &Try[To] , sizeof(BAGPLACE)*( From-To ) );
				Try[To] = Temp;
			}
			Way = n%4==3 ? n/4%BAG_WAYS : TopWay;
		}
		if ( !BagPut( Try , Count , pFixed , Way , Used ) ) continue;
		Score = BagScore( Try , Used );
		if ( Found && Score<=BestScore ) continue;
		Found = TRUE; BestScore = Score; TopWay = Way;
		memcpy( Top , Try , sizeof(BAGPLACE)*Count );
	}
	if ( Found ) memcpy( pPlace , Top , sizeof(BAGPLACE)*Count );
	return Found;
}

// Page 0: the one that is open (InvenItem). Page 1: the other one (InvenItemTemp, its first 80 places).
struct BAGPAGE { BAGPLACE Place[INVENTORY_MAXITEM]; int Count; int Known; char Fixed[INVENTORY_BOX_ROW][INVENTORY_BOX_COL]; };

static int BagSortNow( int *pMoved , int *pJoined )
{
	static BAGPAGE Pages[2];
	static sITEM *JoinTo[2][INVENTORY_MAXITEM];
	int i , j , n , x , y , Fit[2];
	memset( Pages , 0 , sizeof(Pages) );
	memset( JoinTo , 0 , sizeof(JoinTo) );

	for ( n=0; n<2; n++ ) {
		BAGPAGE *pPage = &Pages[n];
		pPage->Known = TRUE;
		for ( i=0; i<( n ? 80 : INVENTORY_MAXITEM ); i++ ) {
			sITEM *pItem = n ? &cInvenTory.InvenItemTemp[i] : &cInvenTory.InvenItem[i];
			if ( !pItem->Flag || pItem->ItemPosition || pItem->sItemInfo.SpecialItemFlag[1]==ITEM_KIND_SPECIAL ) continue;
			DWORD Kind = pItem->CODE & sinITEM_MASK2;
			int w = (pItem->w+INVENTORY_BOX_SIZE-1)/INVENTORY_BOX_SIZE , h = (pItem->h+INVENTORY_BOX_SIZE-1)/INVENTORY_BOX_SIZE;
			if ( w<1 || h<1 ) { pPage->Known = FALSE; break; }		// its picture is not loaded: size unknown

			if ( Kind==sinPZ1 || Kind==sinPZ2 ) {	// pieces of a puzzle stay where they are
				for ( x=0; x<INVENTORY_BOX_ROW; x++ ) for ( y=0; y<INVENTORY_BOX_COL; y++ ) {
					int px = StartX+x*INVENTORY_BOX_SIZE , py = StartY+y*INVENTORY_BOX_SIZE;
					if ( px<pItem->x+pItem->w && px+INVENTORY_BOX_SIZE>pItem->x && py<pItem->y+pItem->h && py+INVENTORY_BOX_SIZE>pItem->y ) pPage->Fixed[x][y] = 1;
				}
				continue;
			}
			if ( pItem->Class==ITEM_CLASS_POTION ) {	// equal potions share one place, as when one is dropped on the other
				for ( j=0; j<pPage->Count; j++ ) if ( pPage->Place[j].pItem->Class==ITEM_CLASS_POTION && pPage->Place[j].pItem->CODE==pItem->CODE ) break;
				if ( j<pPage->Count ) { JoinTo[n][i] = pPage->Place[j].pItem; continue; }
			}
			BAGPLACE *p = &pPage->Place[pPage->Count++];
			p->pItem = pItem; p->Group = BagGroup( pItem );
			p->w = w; p->h = h;
		}
		Fit[n] = pPage->Known && BagFit( pPage->Place , pPage->Count , pPage->Fixed );
	}
	if ( !Fit[0] && !Fit[1] ) return 0;

	cInvenTory.CheckInvenItemForm();
	for ( n=0; n<2; n++ ) {
		if ( !Fit[n] ) continue;
		for ( i=0; i<INVENTORY_MAXITEM; i++ ) {
			if ( !JoinTo[n][i] ) continue;
			sITEM *pItem = n ? &cInvenTory.InvenItemTemp[i] : &cInvenTory.InvenItem[i];
			JoinTo[n][i]->sItemInfo.PotionCount += pItem->sItemInfo.PotionCount;
			pItem->sItemInfo.PotionCount = 0;
			pItem->Flag = 0;
			(*pJoined)++;
		}
		for ( i=0; i<Pages[n].Count; i++ ) {
			BAGPLACE *p = &Pages[n].Place[i];
			int px = StartX+p->cx*INVENTORY_BOX_SIZE , py = StartY+p->cy*INVENTORY_BOX_SIZE;
			if ( p->pItem->x!=px || p->pItem->y!=py ) (*pMoved)++;
			p->pItem->x = p->pItem->SetX = px;
			p->pItem->y = p->pItem->SetY = py;
		}
	}
	cInvenTory.ReFormInvenItem();
	ReformCharForm();
	cInvenTory.ReFormPotionNum();
	cInvenTory.CheckWeight();
	if ( *pMoved || *pJoined ) sinPlaySound( SIN_SOUND_SHOW_INTER );
	return Fit[0] ? 1 : 0;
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
