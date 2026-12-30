// Cacadas.cpp - "Grandes Cacadas": a few times a day, for half an hour, one strong boss appears on a map of each
// level range (beginner, middle, advanced), and everybody who helps to bring it down gets the prize, not only the
// killer. It gives players below 140 a reason to meet on the map. See cacadas.md. Server side; the page's window and
// banner are cacadas.js in the site.
//
// Cacadas.txt (UTF-8, beside server.exe, read again every 5 minutes):
//   horas 12 16 19 22            full hours at which a hunt opens
//   duracao 30                   minutes it stays open
//   volta 8                      minutes after a fall until the boss comes back (0 = it does not), for who came late
//   lembrancas 20                for each one who took part, once per hunt and account
//   premio FAIXA CODIGO[:QTD]    items too (FAIXA 1/2/3), to the Item Distributor
//   primeira CODIGO[:QTD]        and these in the account's first hunt of the day
//   faixa N | NIVEL MIN | NIVEL MAX     who may take part; over the maximum the boss takes no damage
//   cacada N | mapa[,outro] | NOME DO MAPA | CHEFE (*Name of the .inf) | NOME NA TELA | HISTORIA
//
// Page lines (few '|' fields, so that an older missions window ignores them):
//   #PTDAILY|H|S|state;minutes;next hour;length;lembrancas;your level;prize taken       state 0 = closed (next hour), 1 = opens within 10 minutes, 2 = open
//   #PTDAILY|H|H|range;min;max;field;x;z;boss;life;map;name      boss 0 = still to appear, 1 = alive (life in %), 2 = defeated (life = minutes until it comes back, 0 = it does not)
//   #PTDAILY|H|T|range;story        #PTDAILY|H|Z                 end: the window draws
//   #PTDAILY|H|A|name;map                               the boss of this player's range has appeared
//   #PTDAILY|H|W|name;lembrancas;first of the day                this player's prize
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "onserver.h"
#include "Guarda.h"

#define CA_BANDS	3
#define CA_HUNTS	24
#define CA_HOURS	12
#define CA_ITEMS	16
#define CA_WARN		10		// minutes of notice
#define CA_SHARE	2		// percent of the boss's life a player must take to have taken part...
#define CA_HITS		10		// ...or hits that count as much (a beginner beside strong players, a crowd)
#define CA_MAXHIT	15		// one hit takes at most this much of its life (per thousand)
#define CA_CROWD	60		// percent of life that each hunter after the first is worth

struct sCA_BAND { int min, max; };
struct sCA_HUNT { int band; char keys[96]; char map[48]; char boss[32]; char name[48]; char text[200]; };
struct sCA_ITEM { int band; char code[16]; int qty; };		// band 0 = first hunt of the day
static struct {
	int hours[CA_HOURS], hourCount, length, lemb, back;
	sCA_BAND band[CA_BANDS+1];
	sCA_HUNT hunt[CA_HUNTS]; int huntCount;
	sCA_ITEM item[CA_ITEMS]; int itemCount;
} Cfg;
static DWORD dwLoaded = 0;

// the hunt that is open now
struct sCA_RUN {
	int hunt;				// index in Cfg.hunt, -1 = none
	int x, z;				// where the boss appears (map units)
	smCHAR *boss; DWORD serial;
	int down; DWORD fell;	// defeated, and when
	int hunters;			// players on its map who have hit it
};
static sCA_RUN Run[CA_BANDS+1];
static int RunSlot = 0;			// yyyymmddhh of the open hunt, 0 = none
static int TestStart = -1;		// a GM's rehearsal: minute of the day it began

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
void Chefes_Grand( smCHAR *c );			// Chefes.cpp: as big as a boss of the whole map
void Chefes_World( const char *name , const char *map );		// Chefes.cpp: tells everybody (Latin-1)
extern smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );	// OnSever.cpp
int rsSetNoticeMessage( char *szMessage );
int rsAddPostBoxItem( rsPLAYINFO *lpPlayInfo , char *szItemCode , char *szDoc );		// record.cpp
int rsRecordCharDamage( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar , int Damage );		// Svr_Damge.cpp
int Segredos_Damage( smCHAR *c , int damage );		// Segredos.cpp: a rare creature
void Chefes_Send( rsPLAYINFO *p );		// Chefes.cpp: the bosses of the map
void Oferenda_AddLemb( const char *szID , int add );	// Oferenda.cpp

static char *Trim( char *s )
{
	while ( *s==' ' || *s=='\t' ) s++;
	int n = lstrlen( s );
	while ( n>0 && ( s[n-1]==' ' || s[n-1]=='\t' || s[n-1]=='\r' || s[n-1]=='\n' ) ) s[--n] = 0;
	return s;
}

static void AddItem( int band , char *s )
{
	if ( Cfg.itemCount>=CA_ITEMS || band<0 || band>CA_BANDS ) return;
	sCA_ITEM *it = &Cfg.item[Cfg.itemCount];
	char *colon = strchr( s , ':' );
	it->qty = colon ? atoi( colon+1 ) : 1;
	if ( colon ) *colon = 0;
	if ( it->qty<1 || it->qty>20 || !s[0] ) return;
	it->band = band;
	lstrcpyn( it->code , s , sizeof(it->code) );
	Cfg.itemCount++;
}

static void Load()
{
	FILE *fp; char line[600];
	if ( dwLoaded && ( RunSlot || (GetTickCount()-dwLoaded)<300000 ) ) return;		// never under an open hunt
	dwLoaded = GetTickCount();
	if ( !dwLoaded ) dwLoaded = 1;
	ZeroMemory( &Cfg , sizeof(Cfg) );
	Cfg.length = 30; Cfg.back = 8;
	fp = fopen( "Cacadas.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		char *s = Trim( line ), word[32], code[32]; int a, b, c;
		if ( (unsigned char)s[0]==0xEF ) s += 3;		// UTF-8 mark
		if ( !s[0] || s[0]=='/' || s[0]=='#' ) continue;
		if ( sscanf( s , "%31s" , word )!=1 ) continue;
		if ( !lstrcmpi( word , "horas" ) ) {
			for ( char *t=strtok( s+5 , " \t" ); t; t=strtok( NULL , " \t" ) ) {
				a = atoi( t );
				if ( a>=0 && a<=23 && Cfg.hourCount<CA_HOURS ) Cfg.hours[Cfg.hourCount++] = a;
			}
		}
		else if ( sscanf( s , "duracao %d" , &a )==1 ) { if ( a>=5 && a<=50 ) Cfg.length = a; }
		else if ( sscanf( s , "volta %d" , &a )==1 ) { if ( a>=0 && a<=50 ) Cfg.back = a; }
		else if ( sscanf( s , "lembrancas %d" , &a )==1 ) { if ( a>=0 && a<=500 ) Cfg.lemb = a; }
		else if ( sscanf( s , "premio %d %31s" , &a , code )==2 ) { if ( a>0 ) AddItem( a , code ); }
		else if ( sscanf( s , "primeira %31s" , code )==1 ) AddItem( 0 , code );
		else if ( sscanf( s , "faixa %d | %d | %d" , &a , &b , &c )==3 ) {
			if ( a>=1 && a<=CA_BANDS ) { Cfg.band[a].min = b; Cfg.band[a].max = c; }
		}
		else if ( !lstrcmpi( word , "cacada" ) && Cfg.huntCount<CA_HUNTS ) {
			char *part[6]; int n = 0;
			for ( char *q=s+6; n<6; ) {
				char *bar = strchr( q , '|' );
				part[n++] = q;
				if ( !bar ) break;
				*bar = 0; q = bar+1;
			}
			if ( n<6 ) continue;
			for ( a=0; a<6; a++ ) { part[a] = Trim( part[a] ); for ( char *q=part[a]; *q; q++ ) if ( *q==';' ) *q = ','; }
			sCA_HUNT *h = &Cfg.hunt[Cfg.huntCount];
			h->band = atoi( part[0] );
			if ( h->band<1 || h->band>CA_BANDS ) continue;
			lstrcpyn( h->keys , part[1] , sizeof(h->keys) );
			lstrcpyn( h->map , part[2] , sizeof(h->map) );
			lstrcpyn( h->boss , part[3] , sizeof(h->boss) );
			lstrcpyn( h->name , part[4] , sizeof(h->name) );
			lstrcpyn( h->text , part[5] , sizeof(h->text) );
			Cfg.huntCount++;
		}
	}
	fclose( fp );
}

// Cacadas.txt is UTF-8, the game's chat is Latin-1
static void Latin( const char *in , char *out , int size )
{
	int n = 0;
	for ( const unsigned char *p=(const unsigned char *)in; *p && n<size-1; p++ ) {
		if ( (*p==0xC2 || *p==0xC3) && (p[1]&0xC0)==0x80 ) { out[n++] = (char)( ((*p&3)<<6) | (p[1]&63) ); p++; }
		else out[n++] = (char)*p;
	}
	out[n] = 0;
}

// "fore-1,fore-2" has the map file "forest\fore-1.ase"
static int KeyMatches( const char *keys , const char *szName )
{
	char key[48], buf[96]; const char *b = szName, *p; int n = 0;
	for ( p=szName; *p; p++ ) if ( *p=='\\' || *p=='/' ) b = p+1;
	while ( b[n] && b[n]!='.' && n<47 ) { key[n] = b[n]; n++; }
	key[n] = 0;
	lstrcpyn( buf , keys , sizeof(buf) );
	for ( char *t=strtok( buf , "," ); t; t=strtok( NULL , "," ) ) if ( !lstrcmpi( Trim( t ) , key ) ) return TRUE;
	return FALSE;
}

static STG_AREA *HuntArea( sCA_HUNT *h )
{
	for ( int i=0; i<STAGE_AREA_MAX; i++ )
		if ( StageArea[i].lpStage && StageArea[i].lpField && KeyMatches( h->keys , StageArea[i].lpField->szName ) ) return &StageArea[i];
	return NULL;
}

static int DayNumber( SYSTEMTIME *st )
{
	int y = st->wYear, m = st->wMonth;
	if ( m<=2 ) { y--; m += 12; }
	return 365*y + y/4 - y/100 + y/400 + (153*(m-3)+2)/5 + st->wDay;
}

// The hunt of a range at the n-th hour of a day: they take turns, and not in the same order every day.
static int PickHunt( int band , int day , int n )
{
	int count = 0;
	for ( int i=0; i<Cfg.huntCount; i++ ) if ( Cfg.hunt[i].band==band ) count++;
	if ( !count ) return -1;
	int pick = ( day*( Cfg.hourCount+1 ) + n ) % count;
	for ( int i=0; i<Cfg.huntCount; i++ ) if ( Cfg.hunt[i].band==band && !pick-- ) return i;
	return -1;
}

// 0 closed, 1 opens soon, 2 open. minutes = to the start / left. slot, hour index and day of the hunt that is open or comes next.
static int HuntState( int *minutes , int *slot , int *hour , int *index , int *day )
{
	SYSTEMTIME st; int now, best = -1;
	GetLocalTime( &st );
	now = st.wHour*60 + st.wMinute;
	*minutes = 0; *slot = 0; *hour = 0; *index = 0; *day = DayNumber( &st );
	if ( TestStart>=0 ) {
		int gone = ( now-TestStart+1440 )%1440;
		if ( gone<Cfg.length ) {
			*minutes = Cfg.length-gone; *hour = TestStart/60; *index = TestStart%60;
			*slot = ( st.wYear*10000+st.wMonth*100+st.wDay )*100 + 30 + TestStart%60;		// not an hour: never the slot of a real hunt
			return 2;
		}
		TestStart = -1;
	}
	if ( !Cfg.hourCount || !Cfg.huntCount ) return 0;
	for ( int i=0; i<Cfg.hourCount; i++ ) {
		int start = Cfg.hours[i]*60;
		if ( now>=start && now<start+Cfg.length ) {
			*minutes = start+Cfg.length-now; *hour = Cfg.hours[i]; *index = i;
			*slot = ( st.wYear*10000+st.wMonth*100+st.wDay )*100 + Cfg.hours[i];
			return 2;
		}
		int wait = ( start-now+1440 )%1440;
		if ( best<0 || wait<best ) { best = wait; *hour = Cfg.hours[i]; *index = i; }
	}
	if ( *hour*60<now ) (*day)++;		// tomorrow's first
	*minutes = best;
	return best<=CA_WARN ? 1 : 0;
}

static int BossAlive( sCA_RUN *r )
{
	return r->boss && r->boss->Flag && r->boss->dwObjectSerial==r->serial && r->boss->smCharInfo.Life[0]>0;
}

static void RunClose()
{
	for ( int b=1; b<=CA_BANDS; b++ ) {
		sCA_RUN *r = &Run[b];
		if ( r->hunt>=0 && BossAlive( r ) ) {		// nobody brought it down: it goes back to the mist, with no prize
			r->boss->lpExt2 = 0;
			r->boss->smCharInfo.Life[0] = 0;
			r->boss->SetMotionFromCode( CHRMOTION_STATE_DEAD );
		}
		ZeroMemory( r , sizeof(sCA_RUN) );
		r->hunt = -1;
	}
	RunSlot = 0;
}

static void RunOpen( int slot , int day , int index )
{
	RunClose();
	RunSlot = slot;
	for ( int b=1; b<=CA_BANDS; b++ ) {
		int h = PickHunt( b , day , index ), count = 0, pick;
		STG_AREA *a = h>=0 ? HuntArea( &Cfg.hunt[h] ) : NULL;
		if ( !a ) continue;
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state ) count++;
		if ( !count ) continue;
		pick = rand()%count;
		for ( int i=0; i<STG_START_POINT_MAX; i++ ) if ( a->StartPoint[i].state && !pick-- ) { Run[b].x = a->StartPoint[i].x; Run[b].z = a->StartPoint[i].z; break; }
		Run[b].hunt = h;
	}
}

// The boss comes when the first player is on its map (a map without players stands still on the server).
static void CallBoss( int b )
{
	sCA_RUN *r = &Run[b]; sCA_HUNT *h = &Cfg.hunt[r->hunt]; int here = FALSE;
	STG_AREA *a = HuntArea( h );
	if ( !a ) return;
	for ( int i=0; i<CONNECTMAX && !here; i++ )
		if ( rsPlayInfo[i].lpsmSock && rsPlayInfo[i].dwObjectSerial && rsPlayInfo[i].Position.Area==a->lpField->FieldCode ) here = TRUE;
	if ( !here ) return;
	int x = r->x<<FLOATNS, z = r->z<<FLOATNS;
	smCHAR *c = OpenMonsterFromName( h->boss , x , a->lpStage->GetHeight( x , z ) , z , NULL );
	if ( !c ) return;
	r->boss = c; r->serial = c->dwObjectSerial; r->hunters = 0;
	Chefes_Grand( c );
	c->dwUpdateCharInfoTime = 0; c->ReopenCount = 1000;
	if ( !c->lpAttackDamageList ) {		// the server keeps who hit it and how much (rsRecordCharDamage)
		c->lpAttackDamageList = new ATTACK_DAMAGE_LIST[ ATTACK_DAMAGE_LIST_MAX ];
		if ( c->lpAttackDamageList ) ZeroMemory( c->lpAttackDamageList , sizeof(ATTACK_DAMAGE_LIST)*ATTACK_DAMAGE_LIST_MAX );
	}
	char msg[160], name[48], map[48];
	Latin( h->name , name , sizeof(name) );
	Latin( h->map , map , sizeof(map) );
	Chefes_World( name , map );
	wsprintf( msg , "#PTDAILY|H|A|%s;%s" , h->name , h->map );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( p->lpsmSock && p->dwObjectSerial && p->smCharInfo.Level>=Cfg.band[b].min && p->smCharInfo.Level<=Cfg.band[b].max ) SendQuickMessage2( p , msg );
	}
}

static ATTACK_DAMAGE_LIST *HitsOf( smCHAR *lpChar , rsPLAYINFO *p )
{
	ATTACK_DAMAGE_LIST *list = lpChar->lpAttackDamageList;
	if ( !list || !p->lpsmSock || !p->dwObjectSerial ) return NULL;
	for ( int k=0; k<ATTACK_DAMAGE_LIST_MAX; k++ ) if ( list[k].dwUserCode==p->dwObjectSerial ) return &list[k];
	return NULL;
}

static void CountHunters( sCA_RUN *r )
{
	int field = r->boss->lpExt1 ? ((STG_AREA *)r->boss->lpExt1)->lpField->FieldCode : -1;
	r->hunters = 0;
	for ( int i=0; i<CONNECTMAX; i++ )
		if ( rsPlayInfo[i].Position.Area==field && HitsOf( r->boss , &rsPlayInfo[i] ) ) r->hunters++;
}

// Minutes until a fallen boss comes back for who came late; 0 = not in this hunt (it needs 5 minutes to be fought).
static int BackIn( sCA_RUN *r , int minutesLeft )
{
	if ( !r->down || !Cfg.back ) return 0;
	int gone = (int)( (dwPlayServTime-r->fell)/60000 ), wait = gone<Cfg.back ? Cfg.back-gone : 1;
	return minutesLeft-wait>=5 ? wait : 0;
}

// Once per timer tick, from OnSever.cpp beside Mare_Tick.
void Cacadas_Tick()
{
	static DWORD dwLast = 0;
	static int warned = -1;
	int minutes, slot, hour, index, day, state;
	if ( (dwPlayServTime-dwLast)<2000 ) return;
	dwLast = dwPlayServTime;
	Load();
	state = HuntState( &minutes , &slot , &hour , &index , &day );
	if ( RunSlot && slot!=RunSlot ) {
		int left = 0;
		for ( int b=1; b<=CA_BANDS; b++ ) if ( Run[b].hunt>=0 && !Run[b].down ) left++;
		RunClose();
		if ( left ) rsSetNoticeMessage( "A Grande Cacada terminou. O chefe que ficou de pe voltou para a nevoa." );
	}
	if ( state==1 && warned!=hour ) {
		char msg[120];
		warned = hour;
		wsprintf( msg , "Grande Cacada em %d minutos! Um chefe para cada faixa de nivel, premio para todos que ajudarem." , minutes );
		rsSetNoticeMessage( msg );
	}
	if ( state!=2 ) return;
	warned = -1;
	if ( !RunSlot ) {
		RunOpen( slot , day , index );
		rsSetNoticeMessage( "A Grande Cacada comecou! Abra Cacadas no menu e va ate o chefe do seu nivel." );
	}
	for ( int b=1; b<=CA_BANDS; b++ ) {
		sCA_RUN *r = &Run[b];
		if ( r->hunt<0 ) continue;
		if ( r->down && BackIn( r , minutes ) && (dwPlayServTime-r->fell)>=(DWORD)Cfg.back*60000 ) r->down = FALSE;
		if ( r->down ) continue;
		if ( BossAlive( r ) ) {
			r->boss->ReopenCount = 1000;		// (else the server removes a monster with nobody near, and it came back whole)
			CountHunters( r );
		}
		else CallBoss( b );
	}
}

static sCA_RUN *RunOf( smCHAR *lpChar , int *band )
{
	if ( !RunSlot || !lpChar ) return NULL;
	for ( int b=1; b<=CA_BANDS; b++ )
		if ( Run[b].hunt>=0 && !Run[b].down && Run[b].boss==lpChar && Run[b].serial==lpChar->dwObjectSerial ) { *band = b; return &Run[b]; }
	return NULL;
}

// May this player hurt this monster? (rsKS_CanHit, Svr_Damge.cpp.) The boss is for the players of its range.
int Cacadas_CanHit( rsPLAYINFO *p , smCHAR *lpChar )
{
	static DWORD dwSaid = 0; int b;
	if ( !p || !RunOf( lpChar , &b ) || !Cfg.band[b].max || p->smCharInfo.Level<=Cfg.band[b].max ) return TRUE;
	if ( (dwPlayServTime-dwSaid)>4000 ) {
		char msg[120];
		dwSaid = dwPlayServTime;
		wsprintf( msg , "> Este chefe e da cacada dos niveis %d a %d. O seu golpe nao o fere." , Cfg.band[b].min , Cfg.band[b].max );
		SendQuickMessage2( p , msg );
	}
	return FALSE;
}

int Pvp_IsBoss( smCHAR *lpChar );		// Pvp.cpp
int Masmorras_CanHit( rsPLAYINFO *p , smCHAR *lpChar );		// Masmorras.cpp
int Masmorras_Damage( smCHAR *lpChar , int damage );

// The damage a hit really does (Aura_Damage, Aura.cpp, and Svr_Damge.cpp). Life is a short, so a boss for a crowd can not
// simply have more of it: each hunter after the first makes the hits weaker, and no single hit takes much, so that the
// strongest of the range does not end the hunt before the others get there.
int Cacadas_Damage( smCHAR *lpChar , int damage )
{
	int b, most; sCA_RUN *r = RunOf( lpChar , &b );
	if ( !r && damage>0 && Pvp_IsBoss( lpChar ) ) {		// the boss of the Zona de Guerra: no single hit takes much (Pvp.cpp)
		most = lpChar->smCharInfo.Life[1]*CA_MAXHIT/1000;
		return damage>most ? most : damage;
	}
	if ( !r || damage<=0 ) return Masmorras_Damage( lpChar , Segredos_Damage( lpChar , damage ) );
	most = lpChar->smCharInfo.Life[1]*CA_MAXHIT/1000;
	if ( damage>most ) damage = most;
	if ( r->hunters>1 ) damage = damage*100/( 100+CA_CROWD*( r->hunters-1 ) );
	return damage>0 ? damage : 1;
}

// A summon or crystal hits a monster (character.cpp, rsSkillDamage_AroundMonster): on a boss it counts for its owner.
int Cacadas_PetDamage( smCHAR *lpPet , smCHAR *lpChar , int damage )
{
	int b; rsPLAYINFO *p = lpPet->lpMasterPlayInfo;
	if ( !Masmorras_CanHit( p , lpChar ) ) return 0;
	if ( damage<=0 || !RunOf( lpChar , &b ) ) return Masmorras_Damage( lpChar , Segredos_Damage( lpChar , damage ) );
	if ( !p || !p->lpsmSock || !Cacadas_CanHit( p , lpChar ) ) return 0;
	damage = Cacadas_Damage( lpChar , damage );
	rsRecordCharDamage( p , lpChar , damage );
	return damage;
}

int Cacadas_IsBoss( smCHAR *lpChar )
{
	int b;
	return RunOf( lpChar , &b )!=NULL;
}

// The same, also after it fell (TrajesDrop.cpp asks when the monster drops its items).
int Cacadas_WasBoss( smCHAR *lpChar )
{
	for ( int b=1; b<=CA_BANDS; b++ )
		if ( Run[b].hunt>=0 && Run[b].boss==lpChar && Run[b].serial==lpChar->dwObjectSerial ) return TRUE;
	return FALSE;
}

// the account's last prize: DataServer\Cacadas\<nn>\<account>.txt = slot, day of the first prize, hunts won
static void AccFile( rsPLAYINFO *p , char *szFile )
{
	unsigned h = 0;
	for ( char *q=p->szID; *q; q++ ) h = h*31 + (unsigned char)tolower( (unsigned char)*q );
	CreateDirectory( "DataServer\\Cacadas" , NULL );
	wsprintf( szFile , "DataServer\\Cacadas\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Cacadas\\%02d\\%s.txt" , h%100 , p->szID );
}

static int GiveItems( rsPLAYINFO *p , int band )
{
	int given = 0;
	for ( int i=0; i<Cfg.itemCount; i++ ) if ( Cfg.item[i].band==band )
		for ( int q=0; q<Cfg.item[i].qty; q++ ) if ( Premio_Dar( p , Cfg.item[i].code , "Grande Cacada" ) ) given++;
	return given;
}

static void AccRead( rsPLAYINFO *p , char *szFile , int *slot , int *day , int *won )
{
	*slot = *day = *won = 0;
	AccFile( p , szFile );
	FILE *fp = fopen( szFile , "r" );
	if ( fp ) { fscanf( fp , "%d %d %d" , slot , day , won ); fclose( fp ); }
}

void Asas_OnHunt( rsPLAYINFO *p , int level , int first );		// Asas.cpp

static int Reward( rsPLAYINFO *p , int band , const char *name )
{
	char file[128], msg[200]; int slot, day, won, today = RunSlot/100; FILE *fp;
	AccRead( p , file , &slot , &day , &won );
	if ( slot==RunSlot ) return FALSE;		// once per hunt, whatever the character
	int first = day!=today;
	fp = fopen( file , "w" );
	if ( !fp ) return FALSE;				// not written down: no prize, or it could be taken again
	fprintf( fp , "%d %d %d\n" , RunSlot , today , won+1 );
	fclose( fp );
	Oferenda_AddLemb( p->szID , Cfg.lemb );
	GiveItems( p , band );
	if ( first ) GiveItems( p , 0 );
	wsprintf( msg , "#PTDAILY|H|W|%s;%d;%d" , name , Cfg.lemb , first );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "> Grande Cacada: +%d Lembrancas e itens no Distribuidor de Itens." , Cfg.lemb );
	SendQuickMessage2( p , msg );
	Asas_OnHunt( p , Cfg.band[band].max , first );
	if ( first ) Aventura_Prize( p , AV_HUNT , Cfg.band[band].max , "Grande Cacada" );
	Cartas_On( p , "cacada" , 0 );
	return TRUE;
}

static int PartySize( rsPLAYINFO *p )
{
	return ( p->dwPartyInfo && p->lpPartyMaster ) ? p->lpPartyMaster->PartyUserCount : 0;
}

// A monster fell (OnSever.cpp, before the list of who hit it is thrown away).
void Cacadas_OnDeath( smCHAR *lpChar )
{
	int band, winners = 0, top = 0; char best[40] = "", msg[240];
	sCA_RUN *r = RunOf( lpChar , &band );
	if ( !r ) return;
	ATTACK_DAMAGE_LIST *list = lpChar->lpAttackDamageList;
	if ( !list || !list[0].dwUserCode ) { r->boss = 0; return; }		// it left without a fight: it comes back
	static char took[CONNECTMAX];
	int need = lpChar->smCharInfo.Life[1]*CA_SHARE/100, field = lpChar->lpExt1 ? ((STG_AREA *)lpChar->lpExt1)->lpField->FieldCode : -1;
	r->down = TRUE; r->fell = dwPlayServTime;
	ZeroMemory( took , sizeof(took) );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		ATTACK_DAMAGE_LIST *hits = HitsOf( lpChar , p );
		if ( !hits || p->Position.Area!=field ) continue;
		if ( hits->DamageCount>=need || hits->Count>=CA_HITS ) took[i] = 1;
		if ( hits->DamageCount>top ) { top = hits->DamageCount; lstrcpyn( best , p->smCharInfo.szName , sizeof(best) ); }
	}
	// whoever is in the party of one who took part helped too (the priestess who healed)
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( took[i] || !p->lpsmSock || !p->dwObjectSerial || p->Position.Area!=field || PartySize( p )<2 ) continue;
		for ( int k=0; k<CONNECTMAX; k++ )
			if ( took[k]==1 && PartySize( &rsPlayInfo[k] )>1 && rsPlayInfo[k].lpPartyMaster==p->lpPartyMaster ) { took[i] = 2; break; }
	}
	for ( int i=0; i<CONNECTMAX; i++ ) {
		int lv = rsPlayInfo[i].smCharInfo.Level;
		if ( took[i] && lv>=Cfg.band[band].min && lv<=Cfg.band[band].max && Reward( &rsPlayInfo[i] , band , Cfg.hunt[r->hunt].name ) ) winners++;
	}
	delete lpChar->lpAttackDamageList;		// (else the game sends its own list of the ten best to everyone near)
	lpChar->lpAttackDamageList = 0;
	wsprintf( msg , "Grande Cacada: %s caiu! Destaque: %s. Cacadores premiados: %d." , Cfg.hunt[r->hunt].boss , best , winners );
	rsSetNoticeMessage( msg );
	r->boss = 0;
}

static void SendData( rsPLAYINFO *p )
{
	char msg[260], file[128]; int minutes, slot, hour, index, day, state, last = 0, x1, x2;
	Load();
	Chefes_Send( p );
	if ( !Cfg.huntCount ) return;
	state = HuntState( &minutes , &slot , &hour , &index , &day );
	if ( state==2 ) AccRead( p , file , &last , &x1 , &x2 );
	wsprintf( msg , "#PTDAILY|H|S|%d;%d;%d;%d;%d;%d;%d" , state , minutes , hour , Cfg.length , Cfg.lemb , p->smCharInfo.Level , state==2 && last==slot );
	SendQuickMessage2( p , msg );
	for ( int b=1; b<=CA_BANDS; b++ ) {
		int open = state==2 && RunSlot==slot, i = open ? Run[b].hunt : PickHunt( b , day , index ), life = 100, boss = 0, x = 0, z = 0;
		if ( i<0 ) continue;
		sCA_HUNT *h = &Cfg.hunt[i];
		STG_AREA *a = HuntArea( h );
		if ( open ) {
			sCA_RUN *r = &Run[b];
			x = r->x; z = r->z;
			if ( r->down ) { boss = 2; life = BackIn( r , minutes ); }
			else if ( BossAlive( r ) ) {
				boss = 1; x = r->boss->pX>>FLOATNS; z = r->boss->pZ>>FLOATNS;
				life = r->boss->smCharInfo.Life[1]>0 ? r->boss->smCharInfo.Life[0]*100/r->boss->smCharInfo.Life[1] : 100;
				if ( life<1 ) life = 1;
			}
		}
		wsprintf( msg , "#PTDAILY|H|H|%d;%d;%d;%d;%d;%d;%d;%d;%s;%s" , b , Cfg.band[b].min , Cfg.band[b].max , a ? (int)( a->lpField-sField ) : -1 ,
			x , z , boss , life , h->map , h->name );
		SendQuickMessage2( p , msg );
		wsprintf( msg , "#PTDAILY|H|T|%d;%s" , b , h->text );
		SendQuickMessage2( p , msg );
	}
	SendQuickMessage2( p , "#PTDAILY|H|Z" );
}

int Chefes_ChatCommand( rsPLAYINFO *p , char *szChatCommand );		// Chefes.cpp
int Cacadas_ChatCommand( rsPLAYINFO *p , char *szChatCommand )
{
	if ( !p || !p->szID[0] ) return FALSE;
	if ( Chefes_ChatCommand( p , szChatCommand ) ) return TRUE;
	if ( lstrcmpi( szChatCommand , "/diarias_dados" )==0 ) { SendData( p ); return FALSE; }
	if ( lstrcmpi( szChatCommand , "/cacadas_dados" )==0 ) { SendData( p ); return TRUE; }
	// a rehearsal, for the GM (the same rule as the Torneio's commands)
	if ( lstrcmpi( szChatCommand , "/cacada_ensaio" )==0 || lstrcmpi( szChatCommand , "/cacada_parar" )==0 ) {
		if ( !( p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) ) ) ) return FALSE;
		SYSTEMTIME st;
		GetLocalTime( &st );
		TestStart = szChatCommand[8]=='e' ? st.wHour*60+st.wMinute : -1;
		SendQuickMessage2( p , (char *)( TestStart>=0 ? "> Grande Cacada: ensaio aberto." : "> Grande Cacada: ensaio encerrado." ) );
		return TRUE;
	}
	return FALSE;
}
