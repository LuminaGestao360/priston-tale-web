// Saving while items lie on a crafting table (aging, mix, smelting, making, mix reset). See mesa-save.md.
// Included at the end of sinTrade.cpp.
//
// Such an item is in no bag, so a save made meanwhile left it out: when the browser tab closed, it was gone.
// The save now writes it in a free place of the bag. Only the copy that is saved changes: in the game the item stays
// on the table, and the bags are not touched.

extern int MixItemNoCopyFlag;
extern int StartX , StartY;		// top left of the bag

static int TableSaveCollect( sITEM **ppList )
{
	int Count = 0 , i;
	if ( cAging.OpenFlag )
		for ( i=0; i<15; i++ ) if ( sAgingItem.AgingItem[i].Flag ) ppList[Count++] = &sAgingItem.AgingItem[i];
	if ( cCraftItem.OpenFlag )
		for ( i=0; i<15; i++ ) if ( sCraftItem.CraftItem[i].Flag ) ppList[Count++] = &sCraftItem.CraftItem[i];
	if ( SmeltingItem.OpenFlag )
		for ( i=0; i<5; i++ ) if ( S_smeltingItem.SmeltingItem[i].Flag ) ppList[Count++] = &S_smeltingItem.SmeltingItem[i];
	if ( ManufactureItem.m_OpenFlag )
		for ( i=0; i<4; i++ ) if ( g_sManufactureItem.ManufactureItem[i].Flag ) ppList[Count++] = &g_sManufactureItem.ManufactureItem[i];
	if ( cMixtureReset.OpenFlag )
		for ( i=0; i<2; i++ ) if ( sMixtureResetItem.MixtureResetItem[i].Flag ) ppList[Count++] = &sMixtureResetItem.MixtureResetItem[i];
	return Count;
}

static int TableSaveSize( int Size )
{
	return Size>0 ? Size : INVENTORY_BOX_SIZE;
}

// Puts a copy of the item in a free place of this bag. Indexes 0..79 only: from 80 on the second bag holds worn items.
static int TableSavePut( sITEM *pBag , const sITEM *pItem )
{
	int w = TableSaveSize( pItem->w ) , h = TableSaveSize( pItem->h );
	int Free , i , x , y;
	for ( Free=0; Free<80; Free++ ) if ( !pBag[Free].Flag ) break;
	if ( Free==80 ) return FALSE;
	for ( x=StartX; x+w<=StartX+INVENTORY_BOX_SIZE*INVENTORY_BOX_ROW; x+=INVENTORY_BOX_SIZE )
		for ( y=StartY; y+h<=StartY+INVENTORY_BOX_SIZE*INVENTORY_BOX_COL; y+=INVENTORY_BOX_SIZE ) {
			for ( i=0; i<INVENTORY_MAXITEM; i++ ) {
				const sITEM *p = &pBag[i];
				if ( p->Flag && !p->ItemPosition && x<p->x+TableSaveSize( p->w ) && x+w>p->x && y<p->y+TableSaveSize( p->h ) && y+h>p->y ) break;
			}
			if ( i<INVENTORY_MAXITEM ) continue;
			memcpy( &pBag[Free] , pItem , sizeof(sITEM) );
			pBag[Free].x = x;
			pBag[Free].y = y;
			pBag[Free].ItemPosition = 0;
			return TRUE;
		}
	return FALSE;
}

// The two bags to save. FALSE = do not save now:
//  - the table was sent and the server has not answered: it may have used the items. The save before this one, with
//    the server's own list of used items, is the right one until the answer comes, and the answer saves by itself.
//  - an item has no place in either bag: the last save still has it.
int TableSaveBags( sITEM **ppBag , sITEM **ppBag2 )
{
	static sITEM Bag[INVENTORY_MAXITEM] , Bag2[INVENTORY_MAXITEM];
	sITEM *pList[15+15+5+4+2];
	int Count = TableSaveCollect( pList );

	*ppBag = cInvenTory.InvenItem;
	*ppBag2 = cInvenTory.InvenItemTemp;
	if ( !Count ) return TRUE;
	if ( MixItemNoCopyFlag ) return FALSE;

	memcpy( Bag , cInvenTory.InvenItem , sizeof(Bag) );
	memcpy( Bag2 , cInvenTory.InvenItemTemp , sizeof(Bag2) );
	for ( int i=0; i<Count; i++ )
		if ( !TableSavePut( Bag , pList[i] ) && !TableSavePut( Bag2 , pList[i] ) ) return FALSE;
	*ppBag = Bag;
	*ppBag2 = Bag2;
	return TRUE;
}
