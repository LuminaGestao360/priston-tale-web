// Aging with one click (site mesa.js): puts every sheltom the item asks for on the table, or takes them all back.
// Included at the end of sinTrade.cpp after sinMixBook.h, browser client only. See aging-um-clique.md.
//
//   PtWeb_AgingState()		0 when the aging window is closed; else 1, and
//							Module.ptAgingState = { busy , w , h , item , need , placed , table , bag , other , ready }
//							need = 12 sheltom numbers (0 = place not used), placed = 12 times 0/1
//   PtWeb_AgingAsk( op )	op 1 = put, 2 = take back. Only leaves the order: the game does it in its own frame
//							(AgingAskMain) and answers Module.ptAgingDone( op , moved , left )
//
// Every move is the one the mouse makes: out of the bag as cINVENTORY::PickUpInvenItem does it, on the table with
// cCRAFTITEM::LastSetCraftItem + cAGING::CheckItem, back with cINVENTORY::InvenEmptyAearCheck. An item leaves one
// place only after the other has it; nothing is ever thrown on the ground, and the server checks the aging as always.
static int AgingAskOp = 0;

// the table, the mouse or another window has the items: hands off
static int CraftHandsOff()
{
	if ( CraftTableBusy() || MouseItem.Flag || SpecialItemShowFlag ) return TRUE;
	// Already sent to the server: the effect puts the sheltoms at x 10000 (SetInterEffectAging2). The game drops its own
	// locks after a while without an answer, but the server may have used them: they must not come back to the bag.
	for ( int t=1; t<15; t++ ) if ( sAgingItem.AgingItem[t].Flag && sAgingItem.AgingItem[t].x>=10000 ) return TRUE;
	if ( cTrade.OpenFlag || cWareHouse.OpenFlag || cShop.OpenFlag || cMyShop.OpenFlag || cCharShop.OpenFlag || MyShopSendButton ) return TRUE;
	for ( int i=0; i<SIN_MAX_HELP_NUMBER; i++ )
		if ( sSinHelp[i].KindFlag==SIN_HELP_KIND_TELEPORT_SCROLL ) return TRUE;
	return FALSE;
}

// index on the table of the sheltom lying on place n (0..11), 0 = none
static int AgingPlaceItem( int n )
{
	POINT *pPos = &AgingLevelSheltomXY[n/3][n%3];
	for ( int i=1; i<15; i++ )
		if ( sAgingItem.AgingItem[i].Flag && SheltomNumber( sAgingItem.AgingItem[i].CODE ) &&
			 sAgingItem.AgingItem[i].x==pPos->x && sAgingItem.AgingItem[i].y==pPos->y ) return i;
	return 0;
}

static int AgingPutAll( int *pLeft )
{
	int Moved = 0;
	*pLeft = 0;
	if ( !sAgingItem.AgingItem[0].Flag ) return 0;
	for ( int n=0; n<12; n++ ) {
		int Need = AgingLevelSheltomIndex[n/3][n%3];
		if ( !Need || AgingPlaceItem( n ) ) continue;

		int i;
		for ( i=0; i<INVENTORY_MAXITEM; i++ ) {
			sITEM *pItem = &cInvenTory.InvenItem[i];
			if ( pItem->Flag && !pItem->ItemPosition && pItem->lpItem && SheltomNumber( pItem->CODE )==Need ) break;
		}
		int Free = 0;
		for ( int t=1; t<=12; t++ ) if ( !sAgingItem.AgingItem[t].Flag ) { Free = t; break; }	// sinSendAgingItem sends 1..12
		if ( i==INVENTORY_MAXITEM || !Free ) { (*pLeft)++; continue; }

		sITEM Item;
		cInvenTory.CheckInvenItemForm();
		memcpy( &Item , &cInvenTory.InvenItem[i] , sizeof(sITEM) );
		Item.SetX = AgingLevelSheltomXY[n/3][n%3].x;
		Item.SetY = AgingLevelSheltomXY[n/3][n%3].y;
		cInvenTory.InvenItem[i].Flag = 0;
		cCraftItem.LastSetCraftItem( &Item , 1 );
		if ( Item.Flag ) {						// the table did not take it: it never left the bag
			cInvenTory.InvenItem[i].Flag = 1;
			cInvenTory.ReFormInvenItem();
			(*pLeft)++;
			continue;
		}
		cInvenTory.ReFormInvenItem();
		cAging.CheckItem( &Item );				// counts it and lights the button when all are there
		Moved++;
	}
	cInvenTory.CheckWeight();
	return Moved;
}

static int AgingTakeAll( int *pLeft )
{
	int Moved = 0 , i;
	*pLeft = 0;
	for ( i=1; i<15; i++ ) {
		sITEM *pItem = &sAgingItem.AgingItem[i];
		if ( !pItem->Flag || !SheltomNumber( pItem->CODE ) ) continue;
		sITEM Item;
		memcpy( &Item , pItem , sizeof(sITEM) );
		// into the bag itself: AutoSetInvenItem would wear the first one in the empty sheltom place
		if ( !*pLeft && cInvenTory.CheckSetOk( &Item , 1 ) ) cInvenTory.InvenEmptyAearCheck( &Item );
		if ( Item.Flag ) {
			(*pLeft)++;							// no room (or too heavy): it stays on the table
			continue;
		}
		pItem->Flag = 0;
		if ( AgingSheltomCnt2 ) AgingSheltomCnt2--;
		AgingCheckSheltomFlag = 0;
		Moved++;
	}
	return Moved;
}

// from cTRADE::Main(), once per game frame
void AgingAskMain()
{
	int Op = AgingAskOp , Moved = 0 , Left = 0;
	if ( !Op ) return;
	AgingAskOp = 0;
	if ( !cAging.OpenFlag || CraftHandsOff() ) Moved = -1;
	else Moved = Op==1 ? AgingPutAll( &Left ) : AgingTakeAll( &Left );
	EM_ASM( { var f = Module['ptAgingDone']; if ( f ) try { f( $0 , $1 , $2 ); } catch ( e ) {} } , Op , Moved , Left );
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_AgingAsk( int Op )
{
	if ( !cAging.OpenFlag || CraftHandsOff() || ( Op!=1 && Op!=2 ) ) return 0;
	AgingAskOp = Op;
	return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_AgingState()
{
	if ( !cAging.OpenFlag ) return 0;
	sITEM *pItem = &sAgingItem.AgingItem[0];
	int n;
	std::string s = "{\"busy\":";
	JsonNumber( s , CraftHandsOff()!=0 );
	s += ",\"w\":"; JsonNumber( s , WinSizeX );
	s += ",\"h\":"; JsonNumber( s , WinSizeY );
	s += ",\"ready\":"; JsonNumber( s , AgingCheckSheltomFlag!=0 );
	s += ",\"item\":";
	if ( pItem->Flag ) {
		s += "{\"c\":"; JsonText( s , pItem->LastCategory );
		s += ",\"aging\":"; JsonNumber( s , pItem->sItemInfo.ItemAgingNum[0] );
		s += ",\"name\":"; JsonText( s , NomeItemPt( pItem->sItemInfo.ItemName ) );
		s += "}";
	}
	else s += "null";
	s += ",\"need\":[";
	for ( n=0; n<12; n++ ) { if ( n ) s += ","; JsonNumber( s , pItem->Flag ? AgingLevelSheltomIndex[n/3][n%3] : 0 ); }
	s += "],\"placed\":[";
	for ( n=0; n<12; n++ ) { if ( n ) s += ","; JsonNumber( s , AgingPlaceItem( n )!=0 ); }
	s += "]";
	JsonSheltoms( s , "table" , &sAgingItem.AgingItem[1] , 14 );
	JsonSheltoms( s , "bag" , cInvenTory.InvenItem , INVENTORY_MAXITEM );
	JsonSheltoms( s , "other" , cInvenTory.InvenItemTemp , 80 );
	s += "}";
	EM_ASM( { Module['ptAgingState'] = JSON.parse( UTF8ToString( $0 ) ); } , s.c_str() );
	return 1;
}
