// The belt (keys 1, 2 and 3) drinks from the bag too (site: the phone's potion buttons; cinto.md).
// Included at the end of sinInvenTory.cpp, browser client only.
//
// A place of the belt holds few potions (sinChar->Potion_Space, two without armour), and once it was empty its key did
// nothing, with hundreds of potions in the bag. Now each potion drunk from the belt is put back from the bag, and the key
// of an empty place fills it first. Nothing is created: the count leaves the bag as it enters the belt, as with SHIFT+1,
// 2, 3 over a potion. Both pages of the bag count. The potion of that place comes first, then the nearest in strength
// of the same kind.

static DWORD BeltLast[3];		// what each place held last

// A place that never held anything: life, mana and stamina in this order, leaving out the kinds the belt already has
static DWORD BeltKind( int Slot )
{
	static const DWORD Kinds[3] = { sinPL1 , sinPM1 , sinPS1 };
	int i , k , n = 0;
	if ( BeltLast[Slot] ) return BeltLast[Slot] & sinITEM_MASK2;
	for ( k=0; k<3; k++ ) {
		int Has = 0;
		for ( i=0; i<3; i++ ) {
			DWORD Code = sInven[i+10].ItemIndex ? cInvenTory.InvenItem[sInven[i+10].ItemIndex-1].CODE : BeltLast[i];
			if ( i!=Slot && Code && ( Code & sinITEM_MASK2 )==Kinds[k] ) Has = 1;
		}
		if ( Has ) continue;
		// the empty places before this one take the first kinds
		int Before = 0;
		for ( i=0; i<Slot; i++ ) if ( !sInven[i+10].ItemIndex && !BeltLast[i] ) Before++;
		if ( n++==Before ) return Kinds[k];
	}
	return 0;
}

// The pile of the bag to drink from: this very potion (Code), else the nearest in strength of its kind
static sITEM *BagPotion( DWORD Kind , DWORD Code )
{
	sITEM *pBest = 0;
	int n , i , Best = 0;
	for ( n=0; n<2; n++ )
		for ( i=0; i<( n ? 80 : INVENTORY_MAXITEM ); i++ ) {
			sITEM *pItem = n ? &cInvenTory.InvenItemTemp[i] : &cInvenTory.InvenItem[i];
			if ( !pItem->Flag || pItem->ItemPosition || pItem->Class!=ITEM_CLASS_POTION || pItem->sItemInfo.PotionCount<=0 ) continue;
			if ( ( pItem->CODE & sinITEM_MASK2 )!=Kind ) continue;
			int Far = Code ? abs( (int)( pItem->CODE & sinITEM_MASK3 )-(int)( Code & sinITEM_MASK3 ) ) : 0;
			if ( !pBest || Far<Best ) { pBest = pItem; Best = Far; }
		}
	return pBest;
}

// An item in the hand, or a window that counts or shows the items of the bag
static int BeltLocked()
{
	return MouseItem.Flag || cTrade.OpenFlag || cWareHouse.OpenFlag || cWareHouse.TabWaiting() || cCraftItem.OpenFlag || cAging.OpenFlag || cShop.OpenFlag ||
		cMyShop.OpenFlag || MyShopSendButton || cCharShop.OpenFlag || cMixtureReset.OpenFlag || SmeltingItem.OpenFlag || ManufactureItem.m_OpenFlag;
}

// Fills a place of the belt (0 to 2) from the bag. TRUE when there is a potion in it.
int sinBeltFill( int Slot )
{
	if ( Slot<0 || Slot>2 ) return FALSE;
	int Index = sInven[Slot+10].ItemIndex , Moved = 0;
	sITEM *pBelt = Index ? &cInvenTory.InvenItem[Index-1] : 0;
	if ( pBelt && ( !pBelt->Flag || pBelt->Class!=ITEM_CLASS_POTION ) ) return FALSE;
	if ( pBelt ) BeltLast[Slot] = pBelt->CODE;
	if ( BeltLocked() ) return pBelt!=0;

	if ( !pBelt ) {
		sITEM *pBag = BagPotion( BeltKind( Slot ) , BeltLast[Slot] );
		if ( !pBag || !pBag->w || !pBag->h ) return FALSE;		// w, h: its picture is not loaded yet
		static sITEM New;
		int Count = pBag->sItemInfo.PotionCount;
		if ( Count>sinChar->Potion_Space ) Count = sinChar->Potion_Space;
		if ( Count<=0 ) return FALSE;
		memcpy( &New , pBag , sizeof(sITEM) );
		New.sItemInfo.PotionCount = Count;
		New.SetX = sInven[Slot+10].Rect.left+( ( sInven[Slot+10].Rect.right-sInven[Slot+10].Rect.left )-pBag->w )/2;
		New.SetY = sInven[Slot+10].Rect.top+( ( sInven[Slot+10].Rect.bottom-sInven[Slot+10].Rect.top )-pBag->h )/2;
		New.ItemPosition = Slot+10+1;
		pBag->sItemInfo.PotionCount -= Count;
		if ( !cInvenTory.LastSetInvenItem( &New , 1 ) ) { pBag->sItemInfo.PotionCount += Count; return FALSE; }
		if ( pBag->sItemInfo.PotionCount<=0 ) pBag->Flag = 0;
		Moved = Count;
		pBelt = &cInvenTory.InvenItem[sInven[Slot+10].ItemIndex-1];
		BeltLast[Slot] = pBelt->CODE;
	}
	while ( pBelt->sItemInfo.PotionCount<sinChar->Potion_Space ) {		// the bag may have it in more than one pile
		sITEM *pBag = BagPotion( pBelt->CODE & sinITEM_MASK2 , pBelt->CODE );
		if ( !pBag || pBag->CODE!=pBelt->CODE ) break;
		int Count = sinChar->Potion_Space-pBelt->sItemInfo.PotionCount;
		if ( Count>pBag->sItemInfo.PotionCount ) Count = pBag->sItemInfo.PotionCount;
		pBag->sItemInfo.PotionCount -= Count;
		pBelt->sItemInfo.PotionCount += Count;
		if ( pBag->sItemInfo.PotionCount<=0 ) pBag->Flag = 0;
		Moved += Count;
	}
	if ( Moved ) {
		cInvenTory.ReFormInvenItem();
		ReformCharForm();
		cInvenTory.ReFormPotionNum();
		cInvenTory.CheckWeight();
	}
	return TRUE;
}

// One was drunk from it (sinUsePotion): the bag puts it back
void sinBeltDrank( int Slot , DWORD Code )
{
	BeltLast[Slot] = Code;
	sinBeltFill( Slot );
}

// What the key of an empty place would drink, for the page's buttons: the pile's code, 0 none
DWORD sinBeltWould( int Slot , int *lpCount )
{
	sITEM *pBag = BagPotion( BeltKind( Slot ) , BeltLast[Slot] );
	*lpCount = pBag ? pBag->sItemInfo.PotionCount : 0;
	return pBag ? pBag->CODE : 0;
}

// The auto hunt: a potion of this kind from the bag when the belt has none
sITEM *sinBagPotion( DWORD Kind ) { return BagPotion( Kind , 0 ); }

// Another character came in: its belt is its own
void sinBeltForget() { BeltLast[0] = BeltLast[1] = BeltLast[2] = 0; }
