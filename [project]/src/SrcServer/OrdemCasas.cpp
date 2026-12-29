// OrdemCasas.cpp - the Orders in the world: the 11 houses with their Masters, the Salao das Onze (field 47) with a ring
// of statues, and the Espelho do mes, the best member of each Order in a month. See ordem.md.
// The NPCs are opened here while the server runs, so no map file (.spc) changes and a house can be moved in Ordem.txt:
//   casa CLASSE CAMPO X Z ANGULO            the Master of that class (GameServer\NPC\sede-<classe>.npc)
//   estatua CLASSE CAMPO X Z ANGULO         the Espelho's statue beside him
//   morador CAMPO X Z ANGULO ARQUIVO        anyone else (warehouse, store)
//   mes MINIMO LEMB-ESPELHO LEMB-DEZ LEMB-TODOS
//   bau_espelho CODIGO QTD / bau_dez CODIGO QTD      items for the Espelho and for the ten best of each Order
// A statue is the character itself, standing: the body (armour or costume) and the face it wore when it was last seen.
// Until the first month closes the Salao shows the 11 founders.
// Month: DataServer\Ordem\mes.txt: "month", then "class points login name". At the turn (Brasilia) the best of each
// Order goes to espelho.txt, with what it wears read from its save, and the prizes to bau.txt, which empties as each
// winner enters the game.
//   #PTDAILY|R|H|class;field;x;z                       the houses
//   #PTDAILY|R|E|class;month;points;level;post;wing;wing level;pet species;pet power;name      the Espelhos
//   #PTDAILY|R|X|class;I;place;aging;code;name         what it wears     |X|class;K;point 1;...;point 20    |X|class;Z
//   #PTDAILY|R|L|0;seconds left;minimum;my points;my place      then |L|place;points;name, the ten best of my Order
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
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
#include "Ordem.h"

int Asa_Of( rsPLAYINFO *p , int *lpWingLevel , int *lpAuraLevel );		// Asas.cpp
int Pets_Walking( rsPLAYINFO *p );										// Pets.cpp

#define HOUSE_NEAR	500			// this near the Master one is at the house
#define HOUSE_CLEAR	600			// no monster is born nearer than this to anyone of a house
#define FOLK_MAX	40
#define SHUT_MAX	96
#define MONTH_MAX	8000
#define CHEST_MAX	512
#define CHEST_ITEMS	8
#define MIRROR_ITEMS 16

static const char *ClassFile[ORD_CLASSES+1] = { "" , "lutador" , "mecanico" , "arqueira" , "pikeman" , "atalanta" , "cavaleiro" , "mago" , "sacerdotisa" , "assassina" , "xama" , "artista-marcial" };
static const char *Where[ORD_CLASSES+1] = { "" , "Ricarten, ao lado do portao" , "Navisko, na oficina" , "Floresta de Bambu, no alto da colina" , "Terra Amaldicoada, na saida para o deserto" ,
	"Pillai, no alto da colina" , "Castelo dos Perdidos, diante da porta" , "Refugio dos Ancioes, entre as ruinas" , "Vale da Tranquilidade, no campo aberto" ,
	"Vila Ruinen, ao lado das lojas" , "Floresta Acacia, sobre a ponte de pedra" , "Eura, na praca de gelo" };

struct sPLACE { int cls, field, x, z, angle; char file[40]; DWORD serial; };		// file "" = the statue of the Espelho of cls
static sPLACE House[ORD_CLASSES+1], Statue[ORD_CLASSES+1], Hall[ORD_CLASSES+1], Folk[FOLK_MAX];
static int FolkCount = 0;
static struct { int area, point, state; } Shut[SHUT_MAX];
static int ShutCount = 0, ShutDone = 0;

struct sCHESTITEM { char code[16]; int qty; };
static sCHESTITEM ChestMirror[CHEST_ITEMS], ChestTen[CHEST_ITEMS];
static int ChestMirrors = 0, ChestTens = 0;
static int MonthMin = 1000, LembMirror = 500, LembTen = 200, LembAll = 50;

struct sMONTH { char name[32], id[32]; int cls, pts; };
static sMONTH Month[MONTH_MAX];
static int MonthCount = 0, MonthNow = 0, MonthLoaded = 0, MonthDirty = 0;
static DWORD dwMonthSaved = 0;

struct sMIRROR {
	int cls, month, pts, level, post, wing, wingLevel, pet, petLevel;		// month: year*12+month-1, 0 = none yet
	char name[32], body[64], head[64];
	int points[20], items;
	struct { int place, aging; char code[16], name[32]; } item[MIRROR_ITEMS];
	int shownLook;					// the statues show the look of now
	DWORD announced, dwAnnounce;	// the connection already announced, and when
};
static sMIRROR Mirror[ORD_CLASSES+1];

struct sCHEST { int kind; char id[32], name[32]; };		// kind 1 Espelho, 2 ten best
static sCHEST Chest[CHEST_MAX];
static int ChestCount = 0;

// ---- the config --------------------------------------------------------------------------------
void Casas_ConfigStart()		// the houses already read stay: a file half written must not send the Masters away
{
	FolkCount = ChestMirrors = ChestTens = 0;
	for ( int k=1; k<=ORD_CLASSES; k++ ) {			// the ring of the Salao: the Lutador at the north, clockwise, facing the middle
		double a = 1.5707963-( k-1 )*6.2831853/ORD_CLASSES;
		Hall[k].cls = k; Hall[k].field = ORD_SEDE;
		Hall[k].x = -130080+(int)( 600*cos( a ) ); Hall[k].z = -83550+(int)( 600*sin( a ) );
		Hall[k].angle = (int)( atan2( -130080.0-Hall[k].x , -83550.0-Hall[k].z )*4096/6.2831853 )&ANGCLIP;
	}
}

static void SetPlace( sPLACE *s , int cls , int field , int x , int z , int angle , const char *file )
{
	if ( s->field==field && s->x==x && s->z==z && s->angle==angle && !lstrcmpi( s->file , file ) ) return;
	if ( s->serial ) {			// moved in the file while the server runs
		smCHAR *c = srFindCharFromSerial( s->serial );
		if ( c && c->smCharInfo.State==smCHAR_STATE_NPC ) c->Close();
	}
	s->cls = cls; s->field = field; s->x = x; s->z = z; s->angle = angle & ANGCLIP; s->serial = 0;
	lstrcpyn( s->file , file , sizeof(s->file) );
	ShutDone = 0;
}

void Casas_Config( const char *line )
{
	int a, b, c, d, e; char s[40];
	if ( sscanf( line , "casa %d %d %d %d %d" , &a , &b , &c , &d , &e )==5 && a>=1 && a<=ORD_CLASSES ) {
		wsprintf( s , "sede-%s" , ClassFile[a] );
		SetPlace( &House[a] , a , b , c , d , e , s );
	}
	else if ( sscanf( line , "estatua %d %d %d %d %d" , &a , &b , &c , &d , &e )==5 && a>=1 && a<=ORD_CLASSES ) SetPlace( &Statue[a] , a , b , c , d , e , "" );
	else if ( sscanf( line , "morador %d %d %d %d %31s" , &a , &b , &c , &d , s )==5 && FolkCount<FOLK_MAX ) SetPlace( &Folk[FolkCount++] , 0 , a , b , c , d , s );
	else if ( sscanf( line , "mes %d %d %d %d" , &a , &b , &c , &d )==4 ) { MonthMin = a; LembMirror = b; LembTen = c; LembAll = d; }
	else if ( sscanf( line , "bau_espelho %15s %d" , s , &a )==2 && ChestMirrors<CHEST_ITEMS ) { lstrcpy( ChestMirror[ChestMirrors].code , s ); ChestMirror[ChestMirrors++].qty = a; }
	else if ( sscanf( line , "bau_dez %15s %d" , s , &a )==2 && ChestTens<CHEST_ITEMS ) { lstrcpy( ChestTen[ChestTens].code , s ); ChestTen[ChestTens++].qty = a; }
}

const char *Casas_Where( int cls ) { return cls>=1 && cls<=ORD_CLASSES ? Where[cls] : ""; }

int Casas_At( rsPLAYINFO *p , int cls )
{
	if ( cls<1 || cls>ORD_CLASSES || !House[cls].field && !House[cls].x || (int)p->Position.Area!=House[cls].field ) return FALSE;
	int dx = ( p->Position.x>>FLOATNS )-House[cls].x, dz = ( p->Position.z>>FLOATNS )-House[cls].z;
	return abs( dx )<=HOUSE_NEAR && abs( dz )<=HOUSE_NEAR && dx*dx+dz*dz<=HOUSE_NEAR*HOUSE_NEAR;
}

int Casas_Place( int cls , int *field , int *x , int *z )		// two steps in front of the Master
{
	if ( cls<1 || cls>ORD_CLASSES || !House[cls].x ) return FALSE;
	sPLACE *h = &House[cls];
	*field = h->field;
	*x = h->x+(int)( 130*sin( h->angle*6.2831853/4096 ) );
	*z = h->z+(int)( 130*cos( h->angle*6.2831853/4096 ) );
	return TRUE;
}

// ---- who stands there --------------------------------------------------------------------------
static int AreaOf( int field )
{
	for ( int a=0; a<STAGE_AREA_MAX; a++ ) if ( StageArea[a].lpStage && StageArea[a].lpField && StageArea[a].lpField->FieldCode==field ) return a;
	return -1;
}

static int Standing( sPLACE *s )
{
	smCHAR *c = s->serial ? srFindCharFromSerial( s->serial ) : NULL;
	return c && c->smCharInfo.State==smCHAR_STATE_NPC;
}

static smCHAR *Stand( sPLACE *s , const char *file )
{
	static smTRNAS_PLAYERINFO t; int area = AreaOf( s->field );
	s->serial = 0;
	if ( area<0 ) return NULL;
	STG_AREA *a = &StageArea[area];
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t); t.code = smTRANSCODE_PLAYERINFO;
	t.smCharInfo.State = smCHAR_STATE_NPC;
	t.smCharInfo.Life[0] = t.smCharInfo.Life[1] = 100;		// with no life the game takes it for dead and nobody can talk to it
	wsprintf( t.smCharInfo.szModelName2 , "GameServer\\NPC\\%s.npc" , file );
	if ( GetFileAttributes( t.smCharInfo.szModelName2 )==INVALID_FILE_ATTRIBUTES ) return NULL;
	t.x = s->x<<FLOATNS; t.z = s->z<<FLOATNS;
	t.y = a->lpStage->GetHeight( t.x , t.z );
	t.ay = s->angle;
	if ( !a->OpenNpc( &t ) ) return NULL;
	s->serial = t.dwObjectSerial;
	return srFindCharFromSerial( s->serial );
}

static void StandStatue( sPLACE *s )			// the Espelho; before there is one, the founder in the Salao and nobody at the house
{
	char file[40]; sMIRROR *m = &Mirror[s->cls];
	if ( !m->month && s->field!=ORD_SEDE ) return;
	wsprintf( file , "salao-%s" , ClassFile[s->cls] );
	smCHAR *c = Stand( s , file );
	if ( !c || !m->month ) return;
	wsprintf( c->smCharInfo.szName , "Espelho: %.22s" , m->name );
	if ( !m->body[0] || !m->head[0] ) return;
	char was[64]; lstrcpy( was , c->smCharInfo.szModelName );
	c->SetLoadPattern( m->body );					// the server's own copy, so that the pose it sends is one of this body
	if ( !c->smMotionInfo ) { c->SetLoadPattern( was ); return; }
	c->SetMotionFromCode( CHRMOTION_STATE_STAND );
	lstrcpy( c->smCharInfo.szModelName , m->body );
	lstrcpy( c->smCharInfo.szModelName2 , m->head );
}

static void Leave( sPLACE *s )
{
	smCHAR *c = s->serial ? srFindCharFromSerial( s->serial ) : NULL;
	if ( c && c->smCharInfo.State==smCHAR_STATE_NPC ) c->Close();
	s->serial = 0;
}

// No monster is born on top of a house. The birth places come back before anyone saves the map's file (OnSever.cpp).
void Ordem_PointsReopen()
{
	for ( int i=0; i<ShutCount; i++ ) {
		STG_START_POINT *s = &StageArea[Shut[i].area].StartPoint[Shut[i].point];
		if ( !s->state ) s->state = Shut[i].state;
	}
	ShutCount = ShutDone = 0;
}

static void PointsShut( sPLACE *h )
{
	int area = AreaOf( h->field );
	if ( area<0 ) return;
	for ( int i=0; i<STG_START_POINT_MAX && ShutCount<SHUT_MAX; i++ ) {
		STG_START_POINT *s = &StageArea[area].StartPoint[i];
		int dx = s->x-h->x, dz = s->z-h->z;
		if ( !s->state || abs( dx )>HOUSE_CLEAR || abs( dz )>HOUSE_CLEAR || dx*dx+dz*dz>HOUSE_CLEAR*HOUSE_CLEAR ) continue;
		Shut[ShutCount].area = area; Shut[ShutCount].point = i; Shut[ShutCount].state = s->state; ShutCount++;
		s->state = 0;
	}
}

// ---- the Espelho -------------------------------------------------------------------------------
static int MonthId()		// year*12+month, Brasilia
{
	time_t t = time( NULL )-3*3600; struct tm *g = gmtime( &t );
	return g ? ( g->tm_year+1900 )*12+g->tm_mon : 0;
}

static int MonthLeft()
{
	time_t t = time( NULL )-3*3600; struct tm g = *gmtime( &t );
	int days, y = g.tm_year+1900; static const int len[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
	days = len[g.tm_mon] + ( g.tm_mon==1 && ( y%4==0 && y%100!=0 || y%400==0 ) );
	return ( days-g.tm_mday )*86400+86400-( g.tm_hour*3600+g.tm_min*60+g.tm_sec );
}

static void Plain( const char *from , char *out , int size )		// no separator of the page's lines
{
	int n = 0;
	for ( ; *from && n<size-1; from++ ) out[n++] = *from==';' || *from=='|' || *from=='\t' || (unsigned char)*from<32 ? ' ' : *from;
	out[n] = 0;
	if ( !n ) lstrcpy( out , "-" );
}

static void MirrorSave()
{
	FILE *fp = Guarda_Abrir( "DataServer\\Ordem\\espelho.txt" );
	if ( !fp ) return;
	for ( int k=1; k<=ORD_CLASSES; k++ ) if ( Mirror[k].month ) {
		sMIRROR *m = &Mirror[k];
		fprintf( fp , "E\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%s\t%s\t%s\n" , k , m->month , m->pts , m->level , m->post , m->wing , m->wingLevel , m->pet , m->petLevel ,
			m->name , m->body[0] ? m->body : "-" , m->head[0] ? m->head : "-" );
		fprintf( fp , "K\t%d" , k );
		for ( int i=0; i<20; i++ ) fprintf( fp , "\t%d" , m->points[i] );
		fprintf( fp , "\n" );
		for ( int i=0; i<m->items; i++ ) fprintf( fp , "I\t%d\t%d\t%d\t%s\t%s\n" , k , m->item[i].place , m->item[i].aging , m->item[i].code , m->item[i].name );
	}
	Guarda_Fechar( fp , "DataServer\\Ordem\\espelho.txt" );
}

static void MirrorLoad()
{
	char line[320]; FILE *fp = fopen( "DataServer\\Ordem\\espelho.txt" , "r" );
	if ( !fp ) fp = fopen( "DataServer\\Ordem\\espelho.novo" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int k = 0; sMIRROR t;
		ZeroMemory( &t , sizeof(t) );
		if ( sscanf( line , "E %d %d %d %d %d %d %d %d %d %31[^\t] %63[^\t] %63[^\t\r\n]" , &k , &t.month , &t.pts , &t.level , &t.post , &t.wing , &t.wingLevel , &t.pet , &t.petLevel , t.name , t.body , t.head )==12 ) {
			if ( k<1 || k>ORD_CLASSES ) continue;
			t.cls = k;
			if ( t.body[0]=='-' ) t.body[0] = 0;
			if ( t.head[0]=='-' ) t.head[0] = 0;
			Mirror[k] = t;
		}
		else if ( line[0]=='K' ) {
			char *s = strchr( line , '\t' );
			k = s ? atoi( s+1 ) : 0;
			if ( k<1 || k>ORD_CLASSES ) continue;
			s = strchr( s+1 , '\t' );
			for ( int i=0; i<20 && s; i++ ) { Mirror[k].points[i] = atoi( s+1 ); s = strchr( s+1 , '\t' ); }
		}
		else if ( line[0]=='I' ) {
			int place, aging; char code[16], name[32];
			if ( sscanf( line , "I %d %d %d %15s %31[^\t\r\n]" , &k , &place , &aging , code , name )!=5 || k<1 || k>ORD_CLASSES || Mirror[k].items>=MIRROR_ITEMS ) continue;
			sMIRROR *m = &Mirror[k];
			m->item[m->items].place = place; m->item[m->items].aging = aging;
			lstrcpy( m->item[m->items].code , code ); lstrcpy( m->item[m->items].name , name ); m->items++;
		}
	}
	fclose( fp );
}

// What it wears and its skill points, from its save on the server: so nobody needs to be playing at the turn of the month.
static int MirrorRead( sMIRROR *m )
{
	static TRANS_RECORD_DATA r; char szFile[256]; int pos = 0;
	GetUserDataFile( m->name , szFile );
	FILE *fp = fopen( szFile , "rb" );
	if ( !fp ) return FALSE;
	ZeroMemory( &r , sizeof(r) );
	fread( &r , 1 , sizeof(r) , fp );
	fclose( fp );
	r.smCharInfo.szName[31] = 0;
	if ( !r.code || r.DataSize<=0 || r.DataSize>(int)sizeof(r.Data) || lstrcmpi( r.smCharInfo.szName , m->name ) ) return FALSE;
	r.smCharInfo.szModelName[63] = r.smCharInfo.szModelName2[63] = 0;
	m->level = r.smCharInfo.Level;
	m->post = Ordem_Named( m->name )->rank+1;
	lstrcpy( m->body , r.smCharInfo.szModelName ); lstrcpy( m->head , r.smCharInfo.szModelName2 );
	for ( int i=0; i<16; i++ ) m->points[i] = r.GameSaveInfo.SkillInfo.bSkillPoint[i];
	for ( int i=0; i<RECORD_SKILL5_MAX && i<4; i++ ) m->points[16+i] = r.GameSaveInfo.Skill5Info.bSkillPoint[i];
	m->items = 0;
	for ( int i=0; i<r.ItemCount && i<INVENTORY_MAXITEM && i<r.ItemSubStart; i++ ) {			// the main set, not the second one
		static sRECORD_ITEM it;
		if ( pos+4>r.DataSize ) break;
		int size = ((int *)( r.Data+pos ))[0];
		if ( size<=4 || pos+size>r.DataSize ) break;
		ZeroMemory( &it , sizeof(it) );
		DecodeCompress( r.Data+pos , (BYTE *)&it , sizeof(it) );
		pos += size;
		if ( it.ItemPosition<1 || ( it.ItemPosition>=11 && it.ItemPosition<=13 ) || !it.sItemInfo.CODE || m->items>=MIRROR_ITEMS ) continue;		// 11 to 13: potions
		m->item[m->items].place = it.ItemPosition;
		m->item[m->items].aging = it.sItemInfo.ItemAgingNum[0];
		lstrcpy( m->item[m->items].code , "-" );
		for ( int k=0; k<MAX_ITEM; k++ ) if ( sItem[k].CODE==it.sItemInfo.CODE ) { lstrcpyn( m->item[m->items].code , sItem[k].LastCategory , 16 ); break; }
		it.sItemInfo.ItemName[31] = 0;
		Plain( it.sItemInfo.ItemName , m->item[m->items].name , 32 );
		if ( lstrlen( m->item[m->items].name )>1 ) m->items++;			// the empty hand of a two-handed weapon is an item called "-"
	}
	return TRUE;
}

// ---- the month ---------------------------------------------------------------------------------
static void MonthSave()
{
	FILE *fp;
	CreateDirectory( "DataServer\\Ordem" , NULL );
	fp = fopen( "DataServer\\Ordem\\mes.novo" , "w" );
	if ( !fp ) return;
	fprintf( fp , "%d\n" , MonthNow );
	for ( int i=0; i<MonthCount; i++ ) fprintf( fp , "%d %d %s %s\n" , Month[i].cls , Month[i].pts , Month[i].id , Month[i].name );
	if ( fclose( fp ) || !Guarda_Trocar( "DataServer\\Ordem\\mes.novo" , "DataServer\\Ordem\\mes.txt" ) ) return;
	MonthDirty = 0; dwMonthSaved = GetTickCount();
}

static void ChestSave()
{
	FILE *fp = Guarda_Abrir( "DataServer\\Ordem\\bau.txt" );
	if ( !fp ) return;
	for ( int i=0; i<ChestCount; i++ ) fprintf( fp , "%d %s %s\n" , Chest[i].kind , Chest[i].id , Chest[i].name );
	Guarda_Fechar( fp , "DataServer\\Ordem\\bau.txt" );
}

static void ChestAdd( int kind , sMONTH *m )
{
	if ( ChestCount>=CHEST_MAX ) return;
	Chest[ChestCount].kind = kind;
	lstrcpy( Chest[ChestCount].id , m->id ); lstrcpy( Chest[ChestCount].name , m->name );
	ChestCount++;
}

static int __cdecl ByPoints( const void *a , const void *b ) { return ( (const sMONTH *)b )->pts-( (const sMONTH *)a )->pts; }

static void MonthClose()
{
	static sMONTH last[MONTH_MAX]; int count = MonthCount, was = MonthNow, place[ORD_CLASSES+1], any = 0;
	memcpy( last , Month , sizeof(sMONTH)*count );
	MonthCount = 0; MonthNow = MonthId(); MonthSave();		// first the new month, then the prizes: a crash here never pays twice
	qsort( last , count , sizeof(sMONTH) , ByPoints );
	ZeroMemory( place , sizeof(place) );
	for ( int i=0; i<count; i++ ) {
		sMONTH *m = &last[i];
		if ( m->pts<MonthMin ) break;
		int n = ++place[m->cls];
		Oferenda_AddLemb( m->id , n==1 ? LembMirror : n<=10 ? LembTen : LembAll );
		if ( n==1 ) {
			sMIRROR *e = &Mirror[m->cls];
			ZeroMemory( e , sizeof(sMIRROR) );
			e->cls = m->cls; e->month = was; e->pts = m->pts;
			lstrcpy( e->name , m->name );
			MirrorRead( e );
			ChestAdd( 1 , m );
			any = 1;
		}
		else if ( n<=10 ) ChestAdd( 2 , m );
	}
	ChestSave();
	if ( !any ) return;
	MirrorSave();
	for ( int k=1; k<=ORD_CLASSES; k++ ) { Leave( &Statue[k] ); Leave( &Hall[k] ); }		// they stand again with the new look
	rsSetNoticeMessage( "O mes virou! As 11 Ordens tem os seus novos Espelhos. Visite o Salao das Onze." );
}

static void MonthCheck()
{
	char line[160]; FILE *fp;
	if ( !MonthLoaded ) {
		MonthLoaded = 1; MonthNow = MonthId();
		MirrorLoad();
		fp = fopen( "DataServer\\Ordem\\bau.txt" , "r" );
		if ( fp ) {
			while ( ChestCount<CHEST_MAX && fgets( line , sizeof(line) , fp ) )
				if ( sscanf( line , "%d %31s %31[^\r\n]" , &Chest[ChestCount].kind , Chest[ChestCount].id , Chest[ChestCount].name )==3 ) ChestCount++;
			fclose( fp );
		}
		fp = fopen( "DataServer\\Ordem\\mes.txt" , "r" );
		if ( !fp ) fp = fopen( "DataServer\\Ordem\\mes.novo" , "r" );
		if ( fp ) {
			if ( fgets( line , sizeof(line) , fp ) ) MonthNow = atoi( line );
			while ( MonthCount<MONTH_MAX && fgets( line , sizeof(line) , fp ) ) {
				sMONTH *m = &Month[MonthCount];
				ZeroMemory( m , sizeof(sMONTH) );
				if ( sscanf( line , "%d %d %31s %31[^\r\n]" , &m->cls , &m->pts , m->id , m->name )==4 && m->cls>=1 && m->cls<=ORD_CLASSES ) MonthCount++;
			}
			fclose( fp );
		}
	}
	if ( MonthNow!=MonthId() ) MonthClose();
	else if ( MonthDirty && GetTickCount()-dwMonthSaved>60000 ) MonthSave();
}

// Guarda.cpp: the character was deleted, and the month's points are found by the name
void Mes_Forget( const char *szName )
{
	MonthCheck();
	for ( int i=MonthCount-1; i>=0; i-- ) if ( !lstrcmpi( Month[i].name , szName ) ) { Month[i] = Month[--MonthCount]; MonthDirty = 1; }
}

static sMONTH *MonthOf( sORDCHAR *c , int make )
{
	if ( c->month>=0 && c->month<MonthCount && !lstrcmpi( Month[c->month].name , c->name ) ) return &Month[c->month];
	for ( int i=0; i<MonthCount; i++ ) if ( !lstrcmpi( Month[i].name , c->name ) ) { c->month = i; return &Month[i]; }
	if ( !make || MonthCount>=MONTH_MAX ) return NULL;
	sMONTH *m = &Month[MonthCount]; c->month = MonthCount++;
	ZeroMemory( m , sizeof(sMONTH) );
	lstrcpyn( m->name , c->name , sizeof(m->name) );
	return m;
}

void Mes_Add( rsPLAYINFO *p , sORDCHAR *c , int pts )
{
	MonthCheck();
	sMONTH *m = MonthOf( c , TRUE );
	if ( !m ) return;
	lstrcpyn( m->id , p->szID , sizeof(m->id) );
	m->cls = c->cls; m->pts += pts;
	MonthDirty = 1;
}

void Mes_Send( rsPLAYINFO *p , sORDCHAR *c )
{
	char msg[120]; int best[10], n = 0, place = 0, cls = Ordem_Class( p , c );
	MonthCheck();
	sMONTH *mine = MonthOf( c , FALSE );
	for ( int i=0; i<MonthCount; i++ ) {
		if ( Month[i].cls!=cls ) continue;
		if ( mine && Month[i].pts>mine->pts ) place++;
		int at = n<10 ? n++ : 10;
		while ( at>0 && Month[best[at-1]].pts<Month[i].pts ) { if ( at<10 ) best[at] = best[at-1]; at--; }
		if ( at<10 ) best[at] = i;
	}
	wsprintf( msg , "#PTDAILY|R|L|0;%d;%d;%d;%d" , MonthLeft() , MonthMin , mine ? mine->pts : 0 , mine ? place+1 : 0 );
	SendQuickMessage2( p , msg );
	for ( int i=0; i<n; i++ ) {
		wsprintf( msg , "#PTDAILY|R|L|%d;%d;%s" , i+1 , Month[best[i]].pts , Month[best[i]].name );
		SendQuickMessage2( p , msg );
	}
}

// ---- the page ----------------------------------------------------------------------------------
void Casas_Send( rsPLAYINFO *p )
{
	char msg[200];
	MonthCheck();
	for ( int k=1; k<=ORD_CLASSES; k++ ) {
		int f, x, z; sMIRROR *m = &Mirror[k];
		if ( Casas_Place( k , &f , &x , &z ) ) {
			wsprintf( msg , "#PTDAILY|R|H|%d;%d;%d;%d" , k , f , x , z );
			SendQuickMessage2( p , msg );
		}
		wsprintf( msg , "#PTDAILY|R|E|%d;%d;%d;%d;%d;%d;%d;%d;%d;%s" , k , m->month , m->pts , m->level , m->post , m->wing , m->wingLevel , m->pet , m->petLevel , m->name );
		SendQuickMessage2( p , msg );
	}
}

int Casas_SendMirror( rsPLAYINFO *p , int cls )
{
	char msg[200];
	if ( cls<1 || cls>ORD_CLASSES ) return TRUE;
	sMIRROR *m = &Mirror[cls];
	for ( int i=0; i<m->items; i++ ) {
		wsprintf( msg , "#PTDAILY|R|X|%d;I;%d;%d;%s;%s" , cls , m->item[i].place , m->item[i].aging , m->item[i].code , m->item[i].name );
		SendQuickMessage2( p , msg );
	}
	wsprintf( msg , "#PTDAILY|R|X|%d;K" , cls );
	for ( int i=0; i<20; i++ ) wsprintf( msg+lstrlen( msg ) , ";%d" , m->points[i] );
	SendQuickMessage2( p , msg );
	wsprintf( msg , "#PTDAILY|R|X|%d;Z" , cls );
	SendQuickMessage2( p , msg );
	return TRUE;
}

int Mes_ChatCommand( rsPLAYINFO *p , char *s )
{
	if ( !_strnicmp( s , "espelho " , 8 ) ) return Casas_SendMirror( p , atoi( s+8 ) );
	// to see it before the month ends, for the GM: /ordem_gm espelho = this character is the Espelho of its class now
	// (without prizes, until the server or the month turns), /ordem_gm casa N = to the house of class N
	if ( _strnicmp( s , "gm " , 3 ) || !( p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) ) ) ) return FALSE;
	int cls = Ordem_Class( p , Ordem_Get( p ) );
	if ( !lstrcmpi( s+3 , "espelho" ) && cls ) {
		sMIRROR *m = &Mirror[cls];
		ZeroMemory( m , sizeof(sMIRROR) );
		m->cls = cls; m->month = MonthId();
		lstrcpyn( m->name , p->smCharInfo.szName , sizeof(m->name) );
		int ok = MirrorRead( m );
		Leave( &Statue[cls] ); Leave( &Hall[cls] );
		SendQuickMessage2( p , (char *)( ok ? "> Ordem: voce e o Espelho de teste da sua classe." : "> Ordem: a ficha salva deste personagem nao foi lida." ) );
		return TRUE;
	}
	if ( !_strnicmp( s+3 , "casa " , 5 ) ) {
		smTRANS_COMMAND t; int f, x, z;
		if ( !Casas_Place( atoi( s+8 ) , &f , &x , &z ) ) return TRUE;
		ZeroMemory( &t , sizeof(t) );
		t.code = smTRANSCODE_WARPFIELD; t.size = sizeof(t); t.WParam = f; t.SParam = x*fONE; t.LParam = z*fONE;
		p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
		return TRUE;
	}
	SendQuickMessage2( p , "> /ordem_gm espelho, /ordem_gm casa N" );
	return TRUE;
}

// ---- the clock ---------------------------------------------------------------------------------
static void Seen()			// an Espelho or a winner of the month is playing
{
	char text[180], doc[60];
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ordem_Playing( p ) ) continue;
		for ( int k=1; k<=ORD_CLASSES; k++ ) {
			sMIRROR *m = &Mirror[k]; int aura = 0;
			if ( !m->month || lstrcmpi( m->name , p->smCharInfo.szName ) ) continue;
			m->wing = Asa_Of( p , &m->wingLevel , &aura );
			m->pet = Pets_Walking( p );
			m->post = Ordem_Get( p )->rank+1;
			m->level = p->smCharInfo.Level;
			if ( m->announced==p->dwObjectSerial ) continue;
			m->announced = p->dwObjectSerial;
			MirrorSave();
			if ( m->dwAnnounce && GetTickCount()-m->dwAnnounce<1800000 ) continue;		// not at every fall of the connection
			m->dwAnnounce = GetTickCount();
			wsprintf( text , "%s, o Espelho da Ordem %s, entrou no mundo!" , m->name , OrdemName[k] );
			rsSetNoticeMessage( text );
		}
		for ( int n=0; n<ChestCount; n++ ) {
			if ( lstrcmpi( Chest[n].name , p->smCharInfo.szName ) || lstrcmpi( Chest[n].id , p->szID ) || !p->lpPostBoxItem ) continue;
			int kind = Chest[n].kind;
			Chest[n] = Chest[--ChestCount];
			ChestSave();				// before the items: never twice
			sCHESTITEM *list = kind==1 ? ChestMirror : ChestTen; int count = kind==1 ? ChestMirrors : ChestTens;
			wsprintf( doc , "Ordem - %s" , kind==1 ? "Espelho do mes" : "Dez melhores do mes" );
			for ( int j=0; j<count; j++ ) {
				if ( !lstrcmpi( list[j].code , "LEMBRANCAS" ) ) Oferenda_AddLemb( p->szID , list[j].qty );
				else for ( int q=0; q<list[j].qty && q<50; q++ ) Premio_Dar( p , list[j].code , doc );
			}
			Ordem_Notice( p , kind==1 ? "Voce foi o Espelho do mes! O seu bau esta no Distribuidor de Itens." : "Voce ficou entre os dez melhores do mes! O seu bau esta no Distribuidor de Itens." );
			break;
		}
	}
}

void Casas_Tick( int second )
{
	if ( second%10 ) return;
	MonthCheck();
	for ( int k=1; k<=ORD_CLASSES; k++ ) {
		if ( House[k].x && !Standing( &House[k] ) ) Stand( &House[k] , House[k].file );
		if ( Statue[k].x && !Standing( &Statue[k] ) ) StandStatue( &Statue[k] );
		if ( Hall[k].x && !Standing( &Hall[k] ) ) StandStatue( &Hall[k] );
	}
	for ( int i=0; i<FolkCount; i++ ) if ( !Standing( &Folk[i] ) ) Stand( &Folk[i] , Folk[i].file );
	if ( !ShutDone ) {
		Ordem_PointsReopen();
		ShutDone = 1;
		for ( int k=1; k<=ORD_CLASSES; k++ ) if ( House[k].x ) PointsShut( &House[k] );
		for ( int i=0; i<FolkCount; i++ ) PointsShut( &Folk[i] );
	}
	Seen();
}
