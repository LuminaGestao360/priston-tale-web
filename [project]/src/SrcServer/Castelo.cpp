// Castelo.cpp - the Guerra do Castelo (Bless Castle): the day and the hour, the castle's tax that goes to the clan that owns
// it, the owner's table, and what the page shows. The battle itself is the game's own (OnSever.cpp, rsMain_CombatCastle).
// See castelo.md.
//
//   Castelo.txt						the numbers (read every 5 minutes): duracao, imposto, guardas, cristal
//   DataServer\Castelo\agenda.txt	"on day hour minute" (day 0 = Sunday), written by the GM's /castelo_marcar; without it, no war
//   DataServer\Castelo\estado.txt	the last war that was over, the day the tax last changed, what the castle collected
//
// To the site's page (castelo.js), names in UTF-8:
//   #PTDAILY|CAS|O|on;day;hour;minute;minutes of war;seconds to the next (0: it is now);war now;clan that owns the castle;tax
//   #PTDAILY|CAS|S|mode;seconds left;gate %;crystals;tower %;guards;owner;my points;my kills;mine is the owner clan;all points
//   #PTDAILY|CAS|R|place;points;it is my clan;clan					one for each clan, up to five
//   #PTDAILY|CAS|F|end;my side won;points;kills;% of the clan's points that were mine;rehearsal;clan
//					end: 1 the castle was taken, 2 the owner held it, 3 nobody took it
//   #PTDAILY|CAS|D|may change;tax;tax from tomorrow;blessing;guard A;B;C;tower 1..6;gold of the clan;collected;
//					price A;B;C;tower;most tax;most guards;war now;clan
//   #PTDAILY|CAS|M|code;number										the answer of the table: see castelo.js
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "..\\smwsock.h"
#include "..\\smlib3d\\smd3d.h"
#include "..\\character.h"
#include "..\\fileread.h"
#include "..\\playmain.h"
#include "..\\field.h"
#include "..\\sinbaram\\sinlinkheader.h"
#include "..\\record.h"
#include "..\\ClanInGame.h"
#include "onserver.h"
#include "Guarda.h"
#include "Castelo.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
extern int rsSetNoticeMessage( char *szMessage );
extern int rsStart_CombatCastle();
extern int rsEnd_CombatCastle( int DefenceFlag );
extern int rsSaveCastleInfo();
extern POINT CastleMasterPos[];
int rsSendMoneyToUser( rsPLAYINFO *lpPlayInfo , int Money );
int Pvp_IsField( int field );
STG_AREA *FindStageField( int x, int z );
void Conversa_Utf8( const char *in , char *out , int size );

#define GUARDS_MOST		20			// MERCENARY_SOLDER_MAX
#define TAX_HOUR		4			// Brasilia: the new tax and the clan's blessing start to count

struct sCAS_CFG { int minutes, tax, guard[3], tower; };
static sCAS_CFG Cfg = { 120 , 10 , { 50000 , 100000 , 300000 } , 500000 };

static int On = 0, Day = 0, Hour = 0, Minute = 0;			// the appointment
static __int64 Over = 0;									// the start of the last war that is done with
static int TaxDay = 0;										// the last day the tax changed
static int Collected = 0, CollectedOf = 0;					// gold of the tax, and the clan it was for
static int Pending = 0;										// not yet in the clan's gold
static int Loaded = 0, Dirty = 0;

static int OldMode = 0, Test = 0, Warned = 0;
static __int64 Started = 0;
static DWORD OwnerBefore = 0;
static smTRANS_BLESSCASTLE SetupBefore;
static struct { DWORD serial; int points, kills; } Mine[CONNECTMAX];

static __int64 Now() { return (__int64)time( NULL )-10800; }		// Brasilia
static int ClanOf( DWORD code ) { return (int)( code%1000000 ); }
static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }
static int Gm( rsPLAYINFO *p ) { return p->AdminMode>=2 || ( p->AdminMode>=1 && ( rsServerConfig.GmAccountCount>0 || rsServerConfig.GmCheats ) ); }
static int OwnerSide( rsPLAYINFO *p ) { return p->dwClanCode && p->dwClanCode==rsBlessCastle.dwMasterClan; }

static void Config()
{
	static DWORD last = 0; static int read = 0; char line[160], word[40]; FILE *fp;
	if ( read && GetTickCount()-last<300000 ) return;
	read = 1; last = GetTickCount();
	fp = fopen( "Castelo.txt" , "r" );
	if ( !fp ) return;
	while ( fgets( line , sizeof(line) , fp ) ) {
		int v[3] = { 0 }, n;
		if ( line[0]=='/' || ( n = sscanf( line , "%39s %d %d %d" , word , &v[0] , &v[1] , &v[2] )-1 )<1 ) continue;
		if ( !lstrcmpi( word , "duracao" ) && v[0]>=10 && v[0]<=300 ) Cfg.minutes = v[0];
		else if ( !lstrcmpi( word , "imposto" ) && v[0]>=0 && v[0]<=10 ) Cfg.tax = v[0];
		else if ( !lstrcmpi( word , "guardas" ) && n==3 && v[0]>=0 && v[1]>=0 && v[2]>=0 && v[0]<=5000000 && v[1]<=5000000 && v[2]<=5000000 )
			{ Cfg.guard[0] = v[0]; Cfg.guard[1] = v[1]; Cfg.guard[2] = v[2]; }
		else if ( !lstrcmpi( word , "cristal" ) && v[0]>=0 && v[0]<=50000000 ) Cfg.tower = v[0];
	}
	fclose( fp );
}

static void Load()
{
	FILE *fp; double over = 0;
	if ( Loaded ) return;
	Loaded = 1;
	fp = fopen( "DataServer\\Castelo\\agenda.txt" , "r" );
	if ( fp ) {
		if ( fscanf( fp , "%d %d %d %d" , &On , &Day , &Hour , &Minute )!=4 || Day<0 || Day>6 || Hour<0 || Hour>23 || Minute<0 || Minute>59 ) On = 0;
		fclose( fp );
	}
	fp = fopen( "DataServer\\Castelo\\estado.txt" , "r" );
	if ( fp ) {
		if ( fscanf( fp , "%lf %d %d %d" , &over , &TaxDay , &CollectedOf , &Collected )==4 ) Over = (__int64)over;
		fclose( fp );
	}
}

static int SaveAgenda()
{
	const char *f = "DataServer\\Castelo\\agenda.txt"; FILE *fp;
	CreateDirectory( "DataServer\\Castelo" , NULL );
	fp = Guarda_Abrir( f );
	if ( !fp ) return FALSE;
	fprintf( fp , "%d %d %d %d\n" , On , Day , Hour , Minute );
	return Guarda_Fechar( fp , f );
}

static void SaveState()
{
	const char *f = "DataServer\\Castelo\\estado.txt"; FILE *fp;
	CreateDirectory( "DataServer\\Castelo" , NULL );
	fp = Guarda_Abrir( f );
	if ( !fp ) return;
	fprintf( fp , "%.0f %d %d %d\n" , (double)Over , TaxDay , CollectedOf , Collected );
	if ( Guarda_Fechar( fp , f ) ) Dirty = 0;
}

// The start of the appointment: the last one until "at", or the first one after it
static __int64 Occasion( __int64 at , int next )
{
	__int64 day = at/86400, t;
	int wday = (int)( ( day+4 )%7 );			// 1970-01-01 was a Thursday
	t = ( day-( wday-Day+7 )%7 )*86400 + Hour*3600 + Minute*60;
	if ( t>at ) t -= 7*86400;
	return next ? t+7*86400 : t;
}

int Castelo_Minutes() { Config(); return Cfg.minutes; }

// BlessCastle.dat is the whole structure as it was in the memory: a war that was ending and its clock do not come back with
// it (with them the next war never began), and no pointer does.
void Castelo_OnLoad()
{
	rsBlessCastle.CastleMode = 0;
	rsBlessCastle.DefenceLevel = 0;
	rsBlessCastle.dwStartTime = rsBlessCastle.dwBattleOverTime = rsBlessCastle.dwScoreLogTime = 0;
	rsBlessCastle.TimeSec[0] = rsBlessCastle.TimeSec[1] = 0;
	rsBlessCastle.lpAttackDamageList = 0;
	rsBlessCastle.lpChar_ValhallaTower = 0;
	rsBlessCastle.dwSoulFountainTime = rsBlessCastle.dwSoulFountainTime2 = 0;
	ZeroMemory( &rsBlessCastle.ClanTop10 , sizeof(rsBlessCastle.ClanTop10) );
	if ( rsBlessCastle.Tax<0 || rsBlessCastle.Tax>10 ) rsBlessCastle.Tax = 0;
	if ( rsBlessCastle.NextTax<0 || rsBlessCastle.NextTax>10 ) rsBlessCastle.NextTax = 0;
}

static void ClanName( DWORD code , char *out , int size )
{
	char name[40] = { 0 };
	if ( !code || !rsClan_Info( ClanOf( code ) , name , NULL , NULL , NULL , NULL , NULL ) ) name[0] = 0;
	Conversa_Utf8( name , out , size );
}

// ---- the tax ----
static void Credit( int gold )
{
	if ( gold<=0 || !rsBlessCastle.dwMasterClan ) return;
	if ( Pending>1000000000 ) return;
	Pending += gold; Dirty = 1;
}

// The player paid "price" at a shop, for an item made or aged: the game already showed him the price with the tax, and the
// tax leaves his gold here and goes to the clan of the castle.
void Castelo_Tax( rsPLAYINFO *p , int price , int where )
{
	int tax = rsBlessCastle.Tax>0 && price>0 ? (int)( (__int64)price*rsBlessCastle.Tax/100 ) : 0;
	if ( tax<=0 || !p ) return;
	if ( tax>p->ServerMoney ) tax = p->ServerMoney;
	if ( tax<=0 ) return;
	p->SubServerMoney( tax , where );
	Credit( tax );
}

// He paid "total", which already had the tax in it (skills, Warp Gate, teleport)
void Castelo_TaxIn( int total )
{
	if ( rsBlessCastle.Tax>0 && total>0 ) Credit( (int)( (__int64)total*rsBlessCastle.Tax/( 100+rsBlessCastle.Tax ) ) );
}

static void Flush()
{
	int clan = ClanOf( rsBlessCastle.dwMasterClan );
	if ( Pending>0 && clan && rsClan_AddMoney( clan , Pending )>=0 ) {
		if ( CollectedOf!=clan ) { CollectedOf = clan; Collected = 0; }
		if ( Collected<2000000000-Pending ) Collected += Pending;
	}
	Pending = 0;
}

static void TellTax()				// every game works out the prices with the tax it knows
{
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.code = smTRANSCODE_BLESSCASTLE_TAX; t.size = sizeof(t);
	t.LParam = rsBlessCastle.dwMasterClan;
	t.SParam = rsBlessCastle.Tax;
	for ( int i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) ) rsPlayInfo[i].lpsmSock->Send2( (char *)&t , t.size , TRUE );
}

// ---- what the page shows ----
static void SendOpen( rsPLAYINFO *p )
{
	char msg[200], name[70]; __int64 now = Now(), left = 0;
	int war = rsBlessCastle.CastleMode==1;
	ClanName( rsBlessCastle.dwMasterClan , name , sizeof(name) );
	if ( On && !war ) left = Occasion( now , 1 )-now;
	wsprintf( msg , "#PTDAILY|CAS|O|%d;%d;%d;%d;%d;%d;%d;%s;%d" , On || war , Day , Hour , Minute , Cfg.minutes , (int)left , war , name , rsBlessCastle.Tax );
	SendQuickMessage2( p , msg );
}

static void SendOpenAll() { for ( int i=0; i<CONNECTMAX; i++ ) if ( Ready( &rsPlayInfo[i] ) ) SendOpen( &rsPlayInfo[i] ); }

static int LifeOf( smCHAR *c )		// percent, with the lives the object keeps beside the one of the bar
{
	double one = c->smCharInfo.Life[1]>0 ? c->smCharInfo.Life[1] : 1, all = one*( c->sObject_VirtualLife[1]+1 );
	double v = ( one*c->sObject_VirtualLife[0]+c->smCharInfo.Life[0] )*100/all;
	return v<1 ? 1 : v>100 ? 100 : (int)v;
}

static int Total( rsUSER_LIST_TOP10 *t )
{
	double all = 0;
	for ( int n=0; n<10; n++ ) if ( t->dwUserCode[n] ) all += t->Damage[n];
	return all>2000000000 ? 2000000000 : (int)all;
}

static void SendWar()
{
	STG_AREA *a = &StageArea[rsCASTLE_FIELD]; rsUSER_LIST_TOP10 *t = &rsBlessCastle.ClanTop10;
	int gate = 0, tower = 0, crystals = 0, guards = 0, left, all = Total( t ); char msg[240], owner[70], name[70];
	static struct { char line[130]; DWORD code; int points; } row[5];
	for ( int n=0; n<STG_MONSTER_MAX; n++ ) {
		smCHAR *c = a->lpCharMonster[n];
		if ( !c || c->smCharInfo.Life[0]<=0 ) continue;
		switch ( c->smCharInfo.dwCharSoundCode ) {
			case snCHAR_SOUND_CASTLE_DOOR: gate = LifeOf( c ); break;
			case snCHAR_SOUND_CASTLE_TOWER_B: tower = LifeOf( c ); break;
			case snCHAR_SOUND_CASTLE_CRYSTAL_R: case snCHAR_SOUND_CASTLE_CRYSTAL_G:
			case snCHAR_SOUND_CASTLE_CRYSTAL_B: case snCHAR_SOUND_CASTLE_CRYSTAL_N: crystals++; break;
			case snCHAR_SOUND_CASTLE_SOLDER_A: case snCHAR_SOUND_CASTLE_SOLDER_B: case snCHAR_SOUND_CASTLE_SOLDER_C:
				if ( c->smCharInfo.Next_Exp ) guards++;
				break;
		}
	}
	left = (int)( rsBlessCastle.dwBattleOverTime-dwPlayServTime )/1000;
	if ( left<0 || rsBlessCastle.CastleMode!=1 ) left = 0;
	ClanName( rsBlessCastle.dwMasterClan , owner , sizeof(owner) );
	for ( int n=0; n<5; n++ ) {
		row[n].code = t->dwUserCode[n] ? GetClanCode( t->dwUserCode[n] ) : 0; row[n].points = t->Damage[n];
		if ( row[n].code ) ClanName( row[n].code , name , sizeof(name) ); else name[0] = 0;
		lstrcpyn( row[n].line , name , sizeof(row[n].line) );
	}
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( !Ready( p ) || p->Position.Area!=rsCASTLE_FIELD ) continue;
		if ( Mine[i].serial!=p->dwObjectSerial ) { Mine[i].serial = p->dwObjectSerial; Mine[i].points = Mine[i].kills = 0; }
		wsprintf( msg , "#PTDAILY|CAS|S|%d;%d;%d;%d;%d;%d;%s;%d;%d;%d;%d" , rsBlessCastle.CastleMode , left , gate , crystals , tower , guards ,
			owner , Mine[i].points , Mine[i].kills , OwnerSide( p ) , all );
		SendQuickMessage2( p , msg );
		for ( int n=0; n<5; n++ ) if ( row[n].code ) {
			wsprintf( msg , "#PTDAILY|CAS|R|%d;%d;%d;%s" , n+1 , row[n].points , p->dwClanCode==row[n].code , row[n].line );
			SendQuickMessage2( p , msg );
		}
	}
}

// What the player did since the last time (OnSever.cpp sends it to his game and forgets it)
void Castelo_Count( rsPLAYINFO *p , int points , int kills )
{
	int i = (int)( p-rsPlayInfo );
	if ( i<0 || i>=CONNECTMAX || rsBlessCastle.CastleMode!=1 ) return;
	if ( Mine[i].serial!=p->dwObjectSerial ) { Mine[i].serial = p->dwObjectSerial; Mine[i].points = Mine[i].kills = 0; }
	Mine[i].points += points; Mine[i].kills += kills;
}

static void Ended()				// the tower fell or the time is over
{
	rsUSER_LIST_TOP10 *t = &rsBlessCastle.ClanTop10; char msg[240], name[70], plain[40] = { 0 };
	DWORD owner = rsBlessCastle.dwMasterClan;
	int end = !owner ? 3 : owner!=OwnerBefore ? 1 : 2;
	ClanName( owner , name , sizeof(name) );
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i]; int all = 0;
		if ( !Ready( p ) || p->Position.Area!=rsCASTLE_FIELD ) continue;
		if ( Mine[i].serial!=p->dwObjectSerial ) { Mine[i].points = Mine[i].kills = 0; }
		for ( int n=0; n<10; n++ ) if ( t->dwUserCode[n] && p->dwClanCode && GetClanCode( t->dwUserCode[n] )==p->dwClanCode ) all = t->Damage[n];
		int share = all>0 ? (int)( (double)Mine[i].points*100/all ) : 0;
		wsprintf( msg , "#PTDAILY|CAS|F|%d;%d;%d;%d;%d;%d;%s" , end , OwnerSide( p ) , Mine[i].points , Mine[i].kills , share>100 ? 100 : share , Test , name );
		SendQuickMessage2( p , msg );
	}
	if ( owner ) rsClan_Info( ClanOf( owner ) , plain , NULL , NULL , NULL , NULL , NULL );
	if ( end==1 ) wsprintf( msg , "Guerra do Castelo> O cl\343 %s conquistou o castelo!" , plain );
	else if ( end==2 ) wsprintf( msg , "Guerra do Castelo> O cl\343 %s defendeu o castelo!" , plain );
	else wsprintf( msg , "Guerra do Castelo> O tempo acabou e ningu\351m conquistou o castelo." );
	rsSetNoticeMessage( msg );
	if ( Started ) { Over = Started; Started = 0; }
	if ( end==1 && !Test ) {					// the new owner finds no tax of the old one, and its own table to set
		rsBlessCastle.Tax = rsBlessCastle.NextTax = 0;
		rsBlessCastle.SelectedSkill = rsBlessCastle.BlessCastleSetup.ClanSkill = 0;
		rsBlessCastle.BlessCastleSetup.TaxRate = 0;
		Collected = 0; CollectedOf = ClanOf( owner );
		TellTax();
	}
	SaveState();
}

static void Begin( int test )
{
	Flush();								// what was collected until now is of who had the castle
	if ( rsBlessCastle.dwMasterClan && !rsClan_Info( ClanOf( rsBlessCastle.dwMasterClan ) , NULL , NULL , NULL , NULL , NULL , NULL ) ) rsBlessCastle.dwMasterClan = 0;
	Test = test;
	OwnerBefore = rsBlessCastle.dwMasterClan;
	memcpy( &SetupBefore , &rsBlessCastle.BlessCastleSetup , sizeof(SetupBefore) );
	ZeroMemory( Mine , sizeof(Mine) );
	rsStart_CombatCastle();
}

static void Warn( __int64 left )		// seconds to the next one
{
	static const int at[4] = { 60 , 30 , 10 , 5 }; char msg[160]; int n = -1;
	for ( int i=0; i<4; i++ ) if ( left<=at[i]*60 && left>at[i]*60-60 ) n = i;
	if ( n<0 ) { Warned = 0; return; }
	if ( Warned==n+1 ) return;
	Warned = n+1;
	if ( at[n]==60 ) lstrcpy( msg , "Guerra do Castelo> Come\347a em 1 hora. Re\372na o seu cl\343!" );
	else wsprintf( msg , "Guerra do Castelo> Come\347a em %d minutos. Re\372na o seu cl\343!" , at[n] );
	rsSetNoticeMessage( msg );
	SendOpenAll();
}

void Castelo_Tick()		// WM_TIMER, OnSever.cpp
{
	static DWORD last = 0, war = 0, save = 0; DWORD now = GetTickCount(); __int64 t; int mode, day;
	if ( now-last<500 || !StageArea[rsCASTLE_FIELD].dwActiveMode ) return;
	last = now;
	Config(); Load();
	t = Now(); mode = rsBlessCastle.CastleMode;

	if ( mode==3 && OldMode==1 ) { SendWar(); Ended(); }
	if ( mode==1 && OldMode==0 ) {
		if ( !OwnerBefore ) OwnerBefore = rsBlessCastle.dwMasterClan;		// (the GM's old command started it)
		SendOpenAll();
	}
	if ( mode==0 && OldMode!=0 ) {
		if ( Test ) {						// a rehearsal: everything as it was
			rsBlessCastle.dwMasterClan = OwnerBefore;
			memcpy( &rsBlessCastle.BlessCastleSetup , &SetupBefore , sizeof(SetupBefore) );
			TellTax();
		}
		rsSaveCastleInfo();
		Test = 0; OwnerBefore = 0;
		SendOpenAll();
	}
	OldMode = mode;

	if ( On && mode==0 ) {
		__int64 s = Occasion( t , 0 ), left = s+(__int64)Cfg.minutes*60-t;
		rsServerConfig.BlessCastleMode = 1;
		if ( s!=Over && left>=300 ) {		// its hour (or the server went down in the middle of it: what is left of it)
			Begin( 0 );
			Started = s;
			rsBlessCastle.dwBattleOverTime = dwPlayServTime+(DWORD)left*1000;
			return;
		}
		Warn( Occasion( t , 1 )-t );
	}
	if ( mode==1 && now-war>=2000 ) { war = now; SendWar(); }

	day = (int)( ( t-TAX_HOUR*3600 )/86400 );
	if ( day!=TaxDay && mode==0 ) {
		int was = rsBlessCastle.Tax;
		TaxDay = day; Dirty = 1;
		rsBlessCastle.Tax = rsBlessCastle.dwMasterClan ? rsBlessCastle.NextTax : 0;
		rsBlessCastle.SelectedSkill = rsBlessCastle.BlessCastleSetup.ClanSkill;
		if ( was!=rsBlessCastle.Tax ) { rsSaveCastleInfo(); TellTax(); }
	}
	if ( Dirty && now-save>=60000 ) { save = now; Flush(); SaveState(); }
}

// ---- the owner's table ----
static int Leader( rsPLAYINFO *p )
{
	int rank = -1, clan = rsClan_OfChar( p->smCharInfo.szName , &rank );
	return clan && clan==ClanOf( rsBlessCastle.dwMasterClan ) && rank==2;
}

static void Answer( rsPLAYINFO *p , int code , int n )
{
	char msg[60];
	wsprintf( msg , "#PTDAILY|CAS|M|%d;%d" , code , n );
	SendQuickMessage2( p , msg );
}

void Castelo_Desk( rsPLAYINFO *p )
{
	smTRANS_BLESSCASTLE *s = &rsBlessCastle.BlessCastleSetup; char msg[250], name[70]; int money = 0, clan = ClanOf( rsBlessCastle.dwMasterClan );
	if ( !Ready( p ) ) return;
	ClanName( rsBlessCastle.dwMasterClan , name , sizeof(name) );
	if ( !OwnerSide( p ) ) { SendOpen( p ); Answer( p , rsBlessCastle.dwMasterClan ? 1 : 2 , 0 ); return; }
	Flush();
	if ( Leader( p ) ) rsClan_Info( clan , NULL , NULL , NULL , NULL , &money , NULL ); else money = -1;
	wsprintf( msg , "#PTDAILY|CAS|D|%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%d;%s" , Leader( p ) , rsBlessCastle.Tax , rsBlessCastle.NextTax ,
		s->ClanSkill , s->MercenaryNum[0] , s->MercenaryNum[1] , s->MercenaryNum[2] , s->Tower[0] , s->Tower[1] , s->Tower[2] , s->Tower[3] , s->Tower[4] , s->Tower[5] ,
		money , CollectedOf==clan ? Collected : 0 , Cfg.guard[0] , Cfg.guard[1] , Cfg.guard[2] , Cfg.tower , Cfg.tax , GUARDS_MOST , rsBlessCastle.CastleMode!=0 , name );
	SendQuickMessage2( p , msg );
}

// The leader's choices. What is new is paid with the clan's gold, and nothing bought is taken back.
int Castelo_Setup( rsPLAYINFO *p , int tax , int skill , const int *guard , const int *tower )
{
	smTRANS_BLESSCASTLE *s = &rsBlessCastle.BlessCastleSetup; __int64 cost = 0; int i, n[3], money = 0, clan = ClanOf( rsBlessCastle.dwMasterClan );
	if ( !Ready( p ) || !Leader( p ) ) return 3;
	if ( rsBlessCastle.CastleMode ) return 4;
	if ( tax<0 || tax>Cfg.tax || skill<0 || skill>3 ) return 5;
	for ( i=0; i<3; i++ ) {
		n[i] = guard[i]<s->MercenaryNum[i] ? s->MercenaryNum[i] : guard[i];
		if ( n[i]>GUARDS_MOST ) return 5;
		cost += (__int64)( n[i]-s->MercenaryNum[i] )*Cfg.guard[i];
	}
	for ( i=0; i<6; i++ ) {
		if ( tower[i]<0 || tower[i]>3 || ( !tower[i] && s->Tower[i] ) ) return 5;
		if ( tower[i] && !s->Tower[i] ) cost += Cfg.tower;
	}
	Flush();
	rsClan_Info( clan , NULL , NULL , NULL , NULL , &money , NULL );
	if ( cost>money ) return 6;
	if ( cost>0 && rsClan_AddMoney( clan , -(int)cost )<0 ) return 6;
	for ( i=0; i<3; i++ ) s->MercenaryNum[i] = (unsigned char)n[i];
	for ( i=0; i<6; i++ ) s->Tower[i] = (short)tower[i];
	s->TaxRate = rsBlessCastle.NextTax = tax;
	s->ClanSkill = skill;
	rsSaveCastleInfo();
	return 0;
}

static int Out( rsPLAYINFO *p , int gold )		// gold of the clan to its leader
{
	int clan = ClanOf( rsBlessCastle.dwMasterClan );
	if ( !Leader( p ) ) return 3;
	if ( gold<=0 || gold>50000000 ) return 5;
	if ( (__int64)p->ServerMoney+gold>100000000 ) return 7;		// his bag holds no more
	Flush();
	if ( rsClan_AddMoney( clan , -gold )<0 ) return 6;
	rsSendMoneyToUser( p , gold );
	return 0;
}

static void Go( rsPLAYINFO *p )
{
	STG_AREA *at = FindStageField( p->Position.x , p->Position.z ), *a = &StageArea[rsCASTLE_FIELD]; int code = 0, x, z;
	if ( rsBlessCastle.CastleMode!=1 || !a->lpField ) code = 8;
	else if ( p->smCharInfo.Life[0]<=0 ) code = 9;
	else if ( p->Position.Area==rsCASTLE_FIELD ) code = 10;
	else if ( p->EventMode || SalaDe( p ) || Pvp_IsField( (int)p->Position.Area ) ||
		( at && at->lpField && ( at->lpField->FieldCode==QUEST_ARENA_FIELD || rsIsSodField( at->lpField->FieldCode ) ) ) ) code = 11;
	if ( code ) { Answer( p , code , 0 ); return; }
	if ( OwnerSide( p ) ) { int n = rand()%4; x = CastleMasterPos[n].x; z = CastleMasterPos[n].y; }		// the owner wakes inside
	else { int n = a->lpField->StartPointCnt>0 ? rand()%a->lpField->StartPointCnt : 0; x = a->lpField->StartPoint[n].x; z = a->lpField->StartPoint[n].y; }
	smTRANS_COMMAND t;
	ZeroMemory( &t , sizeof(t) );
	t.code = smTRANSCODE_WARPFIELD; t.size = sizeof(t);
	t.WParam = rsCASTLE_FIELD;
	t.SParam = ( x+rand()%40-20 )*fONE;
	t.LParam = ( z+rand()%40-20 )*fONE;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	p->Position.x = t.SParam;
	p->Position.z = t.LParam;
}

int Castelo_ChatCommand( rsPLAYINFO *p , char *s )
{
	static const char *volatile szMark = "CASTELO-1";		// lets the update script check that this server.exe has it
	int v[14] = { 0 }, n;
	if ( !szMark || !p || !p->szID[0] ) return FALSE;
	if ( !lstrcmpi( s , "/diarias_dados" ) ) { Config(); Load(); if ( Ready( p ) ) SendOpen( p ); return FALSE; }		// the others answer it too
	if ( _strnicmp( s , "/castelo_" , 9 ) ) return FALSE;
	Config(); Load();
	if ( !Ready( p ) ) return TRUE;
	s += 9;
	if ( !lstrcmpi( s , "dados" ) ) { SendOpen( p ); return TRUE; }
	if ( !lstrcmpi( s , "mesa" ) ) { Castelo_Desk( p ); return TRUE; }
	if ( !lstrcmpi( s , "ir" ) ) { Go( p ); return TRUE; }
	if ( !_strnicmp( s , "salvar " , 7 ) ) {
		n = sscanf( s+7 , "%d %d %d %d %d %d %d %d %d %d %d" , &v[0] , &v[1] , &v[2] , &v[3] , &v[4] , &v[5] , &v[6] , &v[7] , &v[8] , &v[9] , &v[10] );
		if ( n==11 ) { n = Castelo_Setup( p , v[0] , v[1] , &v[2] , &v[5] ); Answer( p , n ? n : 20 , 0 ); Castelo_Desk( p ); }
		return TRUE;
	}
	if ( !_strnicmp( s , "sacar " , 6 ) ) { n = Out( p , atoi( s+6 ) ); Answer( p , n ? n : 21 , atoi( s+6 ) ); Castelo_Desk( p ); return TRUE; }

	// the GM's
	if ( !Gm( p ) ) return TRUE;
	if ( !_strnicmp( s , "marcar " , 7 ) ) {
		n = sscanf( s+7 , "%d %d %d" , &v[0] , &v[1] , &v[2] );
		if ( n<2 || v[0]<0 || v[0]>6 || v[1]<0 || v[1]>23 || v[2]<0 || v[2]>59 ) { SendQuickMessage2( p , (char *)"> Castelo: use dia (0 domingo a 6 s\341bado), hora e minuto." ); return TRUE; }
		Day = v[0]; Hour = v[1]; Minute = v[2]; On = 1;
		Over = Occasion( Now() , 0 );			// it begins at the next one, also when today's hour has just gone by
		SaveAgenda(); SaveState(); SendOpenAll();
		SendQuickMessage2( p , (char *)"> Castelo: guerra marcada toda semana." );
	}
	else if ( !lstrcmpi( s , "desligar" ) ) { On = 0; rsServerConfig.BlessCastleMode = 0; SaveAgenda(); SendOpenAll(); SendQuickMessage2( p , (char *)"> Castelo: a guerra semanal foi desligada." ); }
	else if ( !_strnicmp( s , "ensaio" , 6 ) && !rsBlessCastle.CastleMode ) {
		n = atoi( s+6 );
		Begin( 1 );
		rsBlessCastle.dwBattleOverTime = dwPlayServTime+(DWORD)( n>=1 && n<=300 ? n : 30 )*60000;
	}
	else if ( !lstrcmpi( s , "parar" ) && rsBlessCastle.CastleMode==1 ) rsEnd_CombatCastle( 1 );
	return TRUE;
}
