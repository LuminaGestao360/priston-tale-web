// The mix's recipes on the page (site mesa.js): reads the live table and the player's sheltoms, moves nothing.
// Included at the end of sinTrade.cpp, browser client only. See receitas.md.
//
//   PtWeb_MixBook()	Module.ptMixBook  = [ { n , t:["WA",..] , s:[18 amounts] , e:[[code,value,percent],..] , g } , .. ]
//						every row of sCraftItem_Info, the same table the server's MixingItem() compares; g = 150..200 sets only
//   PtWeb_MixState()	0 when the mix window is closed; else 1, and
//						Module.ptMixState = { busy , w , h , item , table , bag , other }
//						item = null or { c:"WA108" , t:"WA" , g , name }; the others are [18 amounts], Lucidy .. Louver
#include <emscripten.h>
#include <string>

// 1..18 (Lucidy .. Louver), 0 for anything else (the magic sheltoms too: nothing takes them)
static int SheltomNumber( DWORD CODE )
{
	if ( (CODE & sinITEM_MASK2)!=sinOS1 ) return 0;
	for ( int i=0; i<MAX_SHELTOM; i++ )
		if ( (CODE & sinITEM_MASK3)==Gear200SheltomCode[i] ) return i+1;
	return 0;
}

static void JsonNumber( std::string &s , double v )
{
	char szBuff[32];
	sprintf( szBuff , "%g" , v );
	s += szBuff;
}

static void JsonSheltoms( std::string &s , const char *szName , sITEM *pItems , int Max )
{
	int Count[MAX_SHELTOM+1] = { 0 };
	for ( int i=0; i<Max; i++ )
		if ( pItems[i].Flag && !pItems[i].ItemPosition ) Count[ SheltomNumber( pItems[i].CODE ) ]++;
	s += std::string( ",\"" ) + szName + "\":[";
	for ( int i=1; i<=MAX_SHELTOM; i++ ) { if ( i>1 ) s += ","; JsonNumber( s , Count[i] ); }
	s += "]";
}

// the names in the game's data are Windows-1252
static void JsonText( std::string &s , const char *szText )
{
	s += "\"";
	for ( const unsigned char *p=(const unsigned char *)szText; *p; p++ ) {
		if ( *p<32 ) continue;
		if ( *p=='"' || *p=='\\' ) s += '\\';
		if ( *p<128 ) s += (char)*p;
		else { s += (char)(0xC0|(*p>>6)); s += (char)(0x80|(*p&0x3F)); }
	}
	s += "\"";
}

static const struct { DWORD Code; const char *Name; } MixKind[] = {
	{sinWA1,"WA"},{sinWC1,"WC"},{sinWD1,"WD"},{sinWH1,"WH"},{sinWM1,"WM"},{sinWN1,"WN"},{sinWP1,"WP"},{sinWS1,"WS1"},
	{sinWS2,"WS2"},{sinWT1,"WT"},{sinWV1,"WV"},{sinDA1,"DA1"},{sinDA2,"DA2"},{sinDS1,"DS"},{sinDB1,"DB"},{sinDG1,"DG"},
	{sinOA1,"OA1"},{sinOA2,"OA2"},{sinOR1,"OR"},{sinOM1,"OM"} };

static const char *MixKindName( DWORD CODE )
{
	for ( int i=0; i<(int)(sizeof(MixKind)/sizeof(MixKind[0])); i++ )
		if ( (CODE & sinITEM_MASK2)==MixKind[i].Code ) return MixKind[i].Name;
	return "";
}

extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_MixBook()
{
	std::string s = "[";
	Gear200FillCrafts();
	for ( int i=0; i<MAX_CRAFTITEM_INFO; i++ ) {
		sCRAFTITEM_INFO *pInfo = &sCraftItem_Info[i];
		if ( !pInfo->MainItemCode[0] ) continue;
		int n;
		if ( s.size()>1 ) s += ",";
		s += "{\"n\":"; JsonNumber( s , i );
		s += ",\"g\":"; JsonNumber( s , i>=GEAR200_CRAFT_FIRST );
		s += ",\"t\":[";
		for ( n=0; n<8 && pInfo->MainItemCode[n]; n++ ) { if ( n ) s += ","; JsonText( s , MixKindName( pInfo->MainItemCode[n] ) ); }
		s += "],\"s\":[";
		for ( n=0; n<MAX_SHELTOM; n++ ) { if ( n ) s += ","; JsonNumber( s , pInfo->AddItem[n] ); }
		s += "],\"e\":[";
		for ( n=0; n<8 && pInfo->PlusElementCode[n]; n++ ) {
			s += n ? ",[" : "[";
			JsonNumber( s , pInfo->PlusElementCode[n] ); s += ",";
			JsonNumber( s , pInfo->AddElement[n] ); s += ",";
			JsonNumber( s , pInfo->ElementKind[n]==SIN_ADD_PERCENT ); s += "]";
		}
		s += "]}";
	}
	s += "]";
	EM_ASM( { Module['ptMixBook'] = JSON.parse( UTF8ToString( $0 ) ); } , s.c_str() );
}

// the server is working on the table (or about to): its items must not be touched
static int CraftTableBusy()
{
	return MixItemNoCopyFlag || CheckMixItemCopyFlag || MixCancelButtonDelayFlag ||
		sinCraftItemStartFlag || sinCraftItemStartFlag2 || StartInterEffectAging2;
}

extern "C" EMSCRIPTEN_KEEPALIVE int PtWeb_MixState()
{
	if ( !cCraftItem.OpenFlag || cCraftItem.ForceFlag ) return 0;
	sITEM *pItem = &sCraftItem.CraftItem[0];
	std::string s = "{\"busy\":";
	JsonNumber( s , CraftTableBusy()!=0 );
	s += ",\"w\":"; JsonNumber( s , WinSizeX );
	s += ",\"h\":"; JsonNumber( s , WinSizeY );
	s += ",\"item\":";
	if ( pItem->Flag ) {
		s += "{\"c\":"; JsonText( s , pItem->LastCategory );
		s += ",\"t\":"; JsonText( s , MixKindName( pItem->sItemInfo.CODE ) );
		s += ",\"g\":"; JsonNumber( s , sinGear200Tier( pItem->sItemInfo.CODE )!=0 );
		s += ",\"name\":"; JsonText( s , NomeItemPt( pItem->sItemInfo.ItemName ) );
		s += "}";
	}
	else s += "null";
	JsonSheltoms( s , "table" , &sCraftItem.CraftItem[1] , 14 );
	JsonSheltoms( s , "bag" , cInvenTory.InvenItem , INVENTORY_MAXITEM );
	JsonSheltoms( s , "other" , cInvenTory.InvenItemTemp , 80 );
	s += "}";
	EM_ASM( { Module['ptMixState'] = JSON.parse( UTF8ToString( $0 ) ); } , s.c_str() );
	return 1;
}
