// The level 150..200 sets (Solaris .. Eternal, tools/conjuntos): their own aging and mixing rules.
// Included by sinTrade.cpp only. Balance and recipe list: tools/conjuntos/aging-mix.md

// aging sheltoms: the usual table moved up by 2, 3 or 4, never above the pair's own stone
static const int Gear200Shift[4] = { 0, 2, 3, 4 };		// 150/160, 170/180, 190/200

// sheltom number (1..18, Lucidy..Louver) -> item code; there is no 0x1200
static const DWORD Gear200SheltomCode[MAX_SHELTOM] = {
	sin01,sin02,sin03,sin04,sin05,sin06,sin07,sin08,sin09,sin10,sin11,sin12,sin13,sin14,
	sin15,sin16,sin17,sin19 };

// 1..6 (Solaris .. Eternal), 0 for every other item
int sinGear200Tier( DWORD CODE )
{
	static const DWORD Kinds[] = { sinWA1,sinWC1,sinWD1,sinWH1,sinWM1,sinWN1,sinWP1,sinWS1,sinWS2,sinWT1,sinWV1,
		sinDA1,sinDA2,sinDS1,sinDB1,sinDG1,sinOA1,sinOA2,sinOR1,sinOM1,0 };
	int Num = (int)((CODE & sinITEM_MASK3)>>8)-0x49;
	if ( sinDivino_Is( CODE ) ) return 6;		// the divine items grow as the Eternal ones (divinos.md)
	if ( Num<1 || Num>6 ) return 0;
	for ( int i=0; Kinds[i]; i++ )
		if ( (CODE & sinITEM_MASK2)==Kinds[i] ) return Num;
	return 0;
}

// the n-th (0..11) sheltom that takes the item from +Aging to +Aging+1, 0 = none
int sinAgingSheltom( sITEMINFO *pItem , int n )
{
	int Aging = pItem->ItemAgingNum[0];
	if ( Aging<0 || Aging>=MAX_AGING ) return 0;		// +25 on the table asks for nothing
	int Sheltom = AgingLevelSheltom[Aging][n];
	int Shift = Gear200Shift[ (sinGear200Tier( pItem->CODE )+1)/2 ];
	return Sheltom ? Sheltom+Shift : 0;
}

// weapon damage added by +Aging in all: x1.5 (150/160), x2 (170/180), x2.5 (190/200) of what other weapons get
int sinGear200Damage( int Tier , int Aging )
{
	int Sum = Aging;
	if ( Aging>9 ) Sum += Aging-9;
	if ( Aging>19 ) Sum += Aging-19;
	return Sum*( 2+(Tier+1)/2 )/2;
}

/////////////////////////// mixing: recipes only for these sets, with the sheltoms from Mirage (10) to Louver (18)

#define GEAR200_CRAFT_FIRST		200		// rows of sCraftItem_Info the headers leave empty

#define G200_WEAPON1	{sinWA1,sinWC1,sinWH1,sinWM1,sinWP1,sinWS1,sinWS2,sinWT1}
#define G200_WEAPON2	{sinWD1,sinWN1,sinWV1}
#define G200_ARMOR		{sinDA1,sinDA2}
#define G200_SMALL		{sinDB1,sinDG1,sinOA2}
//										 1..9 none     Mir Inf Eni Bel Ord Gem Pur Ver Lou
#define G200_STONES(a,b,c,d,e,f,g,h,i)	{0,0,0,0,0,0,0,0,0,a,b,c,d,e,f,g,h,i}
#define G200_PC		SIN_ADD_PERCENT
#define G200_N		SIN_ADD_NUM

#define G200_WEAPON(kinds) \
	{ kinds, G200_STONES(2,2,1,0,0,0,0,0,0), {SIN_ADD_DAMAGE_MIN,SIN_ADD_DAMAGE_MAX}, {8,8}, {G200_PC,G200_PC}, \
		"Minimum Attack Power +8%\rMaximum Attack Power +8%\r" }, \
	{ kinds, G200_STONES(0,2,3,1,0,0,0,0,0), {SIN_ADD_CRITICAL,SIN_ADD_ATTACK_RATE}, {4,20}, {G200_N,G200_PC}, \
		"Critical +4%\rAttack Rating +20%\r" }, \
	{ kinds, G200_STONES(0,0,2,2,2,0,0,0,0), {SIN_ADD_DAMAGE_MIN,SIN_ADD_DAMAGE_MAX,SIN_ADD_ATTACK_RATE}, {11,11,15}, {G200_PC,G200_PC,G200_PC}, \
		"Minimum Attack Power +11%\rMaximum Attack Power +11%\rAttack Rating +15%\r" }, \
	{ kinds, G200_STONES(0,0,0,2,3,2,1,0,0), {SIN_ADD_DAMAGE_MIN,SIN_ADD_DAMAGE_MAX,SIN_ADD_CRITICAL}, {14,14,3}, {G200_PC,G200_PC,G200_N}, \
		"Minimum Attack Power +14%\rMaximum Attack Power +14%\rCritical +3%\r" }, \
	{ kinds, G200_STONES(0,0,0,0,2,3,3,2,0), {SIN_ADD_DAMAGE_MIN,SIN_ADD_DAMAGE_MAX,SIN_ADD_CRITICAL,SIN_ADD_ATTACK_RATE}, {16,16,4,20}, {G200_PC,G200_PC,G200_N,G200_PC}, \
		"Minimum Attack Power +16%\rMaximum Attack Power +16%\rCritical +4%\rAttack Rating +20%\r" }, \
	{ kinds, G200_STONES(0,0,0,0,0,3,3,3,3), {SIN_ADD_DAMAGE_MIN,SIN_ADD_DAMAGE_MAX,SIN_ADD_CRITICAL,SIN_ADD_ATTACK_RATE}, {20,20,5,25}, {G200_PC,G200_PC,G200_N,G200_PC}, \
		"Minimum Attack Power +20%\rMaximum Attack Power +20%\rCritical +5%\rAttack Rating +25%\r" }

static const sCRAFTITEM_INFO Gear200Craft[] = {
	G200_WEAPON( G200_WEAPON1 ),
	G200_WEAPON( G200_WEAPON2 ),

	{ G200_ARMOR, G200_STONES(2,2,1,0,0,0,0,0,0), {SIN_ADD_DEFENCE,SIN_ADD_LIFE}, {8,40}, {G200_PC,G200_N},
		"Defense Rating +8%\rHP +40\r" },
	{ G200_ARMOR, G200_STONES(0,0,2,2,2,0,0,0,0), {SIN_ADD_ABSORB,SIN_ADD_LIFE}, {4,60}, {G200_N,G200_N},
		"Absorption Rating +4.0\rHP +60\r" },
	{ G200_ARMOR, G200_STONES(0,0,0,0,2,3,3,2,0), {SIN_ADD_DEFENCE,SIN_ADD_ABSORB,SIN_ADD_LIFE}, {15,6,80}, {G200_PC,G200_N,G200_N},
		"Defense Rating +15%\rAbsorption Rating +6.0\rHP +80\r" },
	{ G200_ARMOR, G200_STONES(0,0,0,0,0,3,3,3,3), {SIN_ADD_DEFENCE,SIN_ADD_ABSORB,SIN_ADD_LIFE}, {20,9,120}, {G200_PC,G200_N,G200_N},
		"Defense Rating +20%\rAbsorption Rating +9.0\rHP +120\r" },

	{ {sinDS1}, G200_STONES(2,2,1,0,0,0,0,0,0), {SIN_ADD_BLOCK_RATE,SIN_ADD_ABSORB}, {4,1}, {G200_N,G200_N},
		"Block Rating +4%\rAbsorption Rating +1.0\r" },
	{ {sinDS1}, G200_STONES(0,0,2,2,2,0,0,0,0), {SIN_ADD_BLOCK_RATE,SIN_ADD_LIFE}, {5,40}, {G200_N,G200_N},
		"Block Rating +5%\rHP +40\r" },
	{ {sinDS1}, G200_STONES(0,0,0,0,2,3,3,2,0), {SIN_ADD_BLOCK_RATE,SIN_ADD_ABSORB,SIN_ADD_LIFE}, {5,2,50}, {G200_N,G200_N,G200_N},
		"Block Rating +5%\rAbsorption Rating +2.0\rHP +50\r" },
	{ {sinDS1}, G200_STONES(0,0,0,0,0,3,3,3,3), {SIN_ADD_BLOCK_RATE,SIN_ADD_ABSORB,SIN_ADD_LIFE}, {6,3,70}, {G200_N,G200_N,G200_N},
		"Block Rating +6%\rAbsorption Rating +3.0\rHP +70\r" },

	{ {sinOM1}, G200_STONES(2,2,1,0,0,0,0,0,0), {SIN_ADD_DEFENCE,SIN_ADD_MANA}, {8,40}, {G200_PC,G200_N},
		"Defense Rating +8%\rMP +40\r" },
	{ {sinOM1}, G200_STONES(0,0,2,2,2,0,0,0,0), {SIN_ADD_ABSORB,SIN_ADD_MANAREGEN}, {2,1}, {G200_N,G200_N},
		"Absorption Rating +2.0\rMana Regen +1.0\r" },
	{ {sinOM1}, G200_STONES(0,0,0,0,2,3,3,2,0), {SIN_ADD_ABSORB,SIN_ADD_MANAREGEN,SIN_ADD_LIFE}, {3,1.2f,40}, {G200_N,G200_N,G200_N},
		"Absorption Rating +3.0\rMana Regen +1.2\rHP +40\r" },
	{ {sinOM1}, G200_STONES(0,0,0,0,0,3,3,3,3), {SIN_ADD_ABSORB,SIN_ADD_MANAREGEN,SIN_ADD_LIFE,SIN_ADD_MANA}, {4,1.5f,60,80}, {G200_N,G200_N,G200_N,G200_N},
		"Absorption Rating +4.0\rMana Regen +1.5\rHP +60\rMP +80\r" },

	{ G200_SMALL, G200_STONES(2,2,1,0,0,0,0,0,0), {SIN_ADD_DEFENCE}, {8}, {G200_PC},
		"Defense Rating +8%\r" },
	{ G200_SMALL, G200_STONES(0,0,2,2,2,0,0,0,0), {SIN_ADD_DEFENCE,SIN_ADD_LIFE}, {10,25}, {G200_PC,G200_N},
		"Defense Rating +10%\rHP +25\r" },
	{ G200_SMALL, G200_STONES(0,0,0,0,2,3,3,2,0), {SIN_ADD_DEFENCE,SIN_ADD_LIFE}, {15,35}, {G200_PC,G200_N},
		"Defense Rating +15%\rHP +35\r" },
	{ G200_SMALL, G200_STONES(0,0,0,0,0,3,3,3,3), {SIN_ADD_DEFENCE,SIN_ADD_LIFE}, {20,50}, {G200_PC,G200_N},
		"Defense Rating +20%\rHP +50\r" },
};

// puts the recipes in the live table (client: the texts; server: the mix). Called before each use, works once.
static void Gear200FillCrafts()
{
	const int Count = sizeof(Gear200Craft)/sizeof(Gear200Craft[0]);
	if ( !sCraftItem_Info[GEAR200_CRAFT_FIRST].MainItemCode[0] )
		memcpy( &sCraftItem_Info[GEAR200_CRAFT_FIRST] , Gear200Craft , sizeof(sCRAFTITEM_INFO)*Count );
}
