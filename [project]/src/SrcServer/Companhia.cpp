// Companhia.cpp - the Companhia: two adventurers the Fog made the world forget, who hunt with a beginner. Bento holds the
// monsters, Serena cures. They are not players and say so in the name. Each player who joins the group takes the place of
// one, and past the level in Companhia.txt they say goodbye. See companhia.md. The sums are in CompanhiaConta.h.
//
//   DataServer\Companhia\<nn>\<character>.txt	"quer N": which ones he called (bits)
//
// They are made as the crystals' monsters are (lpMasterPlayInfo, Brood smCHAR_MONSTER_USER), so the game already follows the
// owner with them, gives him the kill and keeps the other systems from counting them. Only whom they fight is decided here.
//
// To the site's page (companhia.js):
//   #PTDAILY|CIA|S|on;last level;called (bits);state of Bento;life or seconds;state of Serena;life or seconds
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
#include "CompanhiaConta.h"

extern int SendQuickMessage2( rsPLAYINFO *lpPlayInfo , char *szMessage );
extern rsPLAYINFO *rsPlayInfo;
extern STG_AREA *FindStageField( int x, int z );		// OnSever.cpp
smCHAR *OpenMonsterFromName( char *szName , int x, int y, int z , rsPLAYINFO *lpPlayInfo );	// OnSever.cpp
int rsKS_CanHit( rsPLAYINFO *lpPlayInfo , smCHAR *lpChar );									// Svr_Damge.cpp
int Classes_IsBoss( smCHAR *c );															// Classes.cpp
int Pvp_IsField( int field );																// Pvp.cpp
int Pvp_InDuel( rsPLAYINFO *p );
int Masmorras_Running( rsPLAYINFO *p );														// Masmorras.cpp

// the sheet whose body each one wears: the fallen heroes of the Templo dos Caidos. Names in the game's own letters (cp1252)
static const struct { char *sheet; const char *name, *hello, *bye, *fell; } Who[CIA_COUNT] = {
	{ (char *)"Fallen Knight" , "Bento (Companhia)" , "Voc\xEA me v\xEA? Ent\xE3o eu ainda existo! Eu seguro os monstros, voc\xEA ataca." ,
		"Voc\xEA n\xE3o precisa mais de mim na frente. Foi uma honra." , "Bento" } ,
	{ (char *)"Fallen Priestess" , "Serena (Companhia)" , "O mundo esqueceu o meu nome. Das suas feridas, eu n\xE3o esque\xE7o." ,
		"Lembre do nosso nome. E procure um cl\xE3: ningu\xE9m deve andar s\xF3." , "Serena" } };

struct sCIA_CFG { int on, last, life, damage, damageHealer, taunt, below, heal, every, back, idle; };
static sCIA_CFG Cfg;
static int CfgLoaded = 0;
static DWORD dwCfg = 0;

struct sCIA_ONE { smCHAR *c; DWORD serial, tBack, tBye; int why; };
struct sCIA_ME {
	char name[32]; DWORD serial; int want;
	sCIA_ONE one[CIA_COUNT];
	DWORD tHeal, tTaunt, tMoved, tSent, tRest;
	int said;				// whom he already met since he came in (bits): the greeting is not for every gate
	int x, z;
	char sent[80];
};
static sCIA_ME Me[CONNECTMAX];

static void Config()
{
	char line[160], word[40]; FILE *fp;
	if ( CfgLoaded && GetTickCount()-dwCfg<300000 ) return;
	CfgLoaded = 1; dwCfg = GetTickCount();
	sCIA_CFG c = { 1 , 40 , 150 , 25 , 10 , 3 , 75 , 6 , 6 , 60 , 10 };
	fp = fopen( "Companhia.txt" , "r" );
	if ( fp ) {
		while ( fgets( line , sizeof(line) , fp ) ) {
			int a = 0, b = 0, d = 0, n;
			if ( line[0]=='/' || ( n = sscanf( line , "%39s %d %d %d" , word , &a , &b , &d ) )<2 ) continue;
			if ( !lstrcmpi( word , "ligada" ) ) c.on = a;
			else if ( !lstrcmpi( word , "ate" ) && a>=1 && a<=200 ) c.last = a;
			else if ( !lstrcmpi( word , "vida" ) && a>=20 && a<=500 ) c.life = a;
			else if ( !lstrcmpi( word , "dano" ) && n>2 && a>=0 && a<=100 && b>=0 && b<=100 ) { c.damage = a; c.damageHealer = b; }
			else if ( !lstrcmpi( word , "segura" ) && a>=0 && a<=8 ) c.taunt = a;
			else if ( !lstrcmpi( word , "cura" ) && n>3 && a>=0 && a<=100 && b>=1 && b<=50 && d>=2 && d<=120 ) { c.below = a; c.heal = b; c.every = d; }
			else if ( !lstrcmpi( word , "volta" ) && a>=5 && a<=3600 ) c.back = a;
			else if ( !lstrcmpi( word , "parado" ) && a>=1 && a<=600 ) c.idle = a;
		}
		fclose( fp );
	}
	Cfg = c;
}

static int Ready( rsPLAYINFO *p ) { return p && p->lpsmSock && p->dwObjectSerial && p->TransInfoFlag && p->szID[0] && p->smCharInfo.szName[0]; }

// ---- whom he called ----
static int File( const char *szName , char *szFile )
{
	unsigned h = 0; char name[40]; int n = 0;
	for ( const char *q=szName; *q && n<33; q++ ) {
		unsigned char c = (unsigned char)*q;
		h = h*31 + (unsigned char)tolower( c );
		name[n++] = ( isalnum( c ) || c=='-' || c=='_' ) ? (char)c : '_';
	}
	name[n] = 0;
	CreateDirectory( "DataServer\\Companhia" , NULL );
	wsprintf( szFile , "DataServer\\Companhia\\%02d" , h%100 );
	CreateDirectory( szFile , NULL );
	wsprintf( szFile , "DataServer\\Companhia\\%02d\\%s.txt" , h%100 , name );
	return n;
}

static int Load( const char *szName )
{
	char file[160]; int want = 0;
	if ( !File( szName , file ) ) return 0;
	FILE *fp = fopen( file , "r" );
	if ( !fp ) return 0;
	if ( fscanf( fp , "quer %d" , &want )!=1 ) want = 0;
	fclose( fp );
	return want&3;
}

static void Save( sCIA_ME *w )
{
	char file[160];
	if ( !File( w->name , file ) ) return;
	FILE *fp = Guarda_Abrir( file );
	if ( !fp ) return;
	fprintf( fp , "quer %d\n" , w->want );
	Guarda_Fechar( fp , file );
}

// ---- the two in the world ----
static int Alive( smCHAR *c )
{
	return c && c->Flag && c->smCharInfo.State==smCHAR_STATE_ENEMY && c->MotionInfo && c->MotionInfo->State!=CHRMOTION_STATE_DEAD && c->smCharInfo.Life[0]>0;
}
static int Mine( sCIA_ONE *o ) { return o->c && o->c->Flag && o->serial && o->c->dwObjectSerial==o->serial; }	// the place may be of another monster by now

int Companhia_Is( smCHAR *c )
{
	if ( !c || !c->lpMasterPlayInfo || c->HoSkillCode ) return FALSE;
	int i = (int)( (rsPLAYINFO *)c->lpMasterPlayInfo-rsPlayInfo );
	if ( i<0 || i>=CONNECTMAX ) return FALSE;
	for ( int k=0; k<CIA_COUNT; k++ ) if ( Me[i].one[k].c==c && Me[i].one[k].serial==c->dwObjectSerial ) return k+1;
	return FALSE;
}

static void Gone( smCHAR *c )		// nobody keeps fighting a place that will be of another monster
{
	for ( int i=0; i<AUTOPLAYER_MAX; i++ ) if ( chrAutoPlayer[i].Flag && chrAutoPlayer[i].lpTargetChar==c ) chrAutoPlayer[i].lpTargetChar = 0;
	for ( int i=0; i<CONNECTMAX; i++ ) if ( rsPlayInfo[i].lpChrTarget==c ) rsPlayInfo[i].lpChrTarget = 0;
}

static void Leave( sCIA_ONE *o )
{
	if ( Mine( o ) ) {
		STG_AREA *a = (STG_AREA *)o->c->lpExt1;
		Gone( o->c );
		o->c->Close();
		if ( a ) { a->MonsterCount--; a->DeleteMonTable( o->c ); }
	}
	o->c = NULL; o->serial = 0; o->tBye = 0;
}

static void Say( rsPLAYINFO *p , smCHAR *c , const char *text )
{
	TRANS_CHATMESSAGE m;
	ZeroMemory( &m , sizeof(m) );
	m.code = smTRANSCODE_WHISPERMESSAGE;
	m.dwObjectSerial = c->dwObjectSerial;
	lstrcpyn( m.szMessage , text , sizeof(m.szMessage) );
	m.size = 32+lstrlen( m.szMessage );
	p->lpsmSock->Send( (char *)&m , m.size , TRUE );
}

static void Strength( rsPLAYINFO *p , smCHAR *c , int k )		// again as the owner grows and changes his things
{
	smCHAR_INFO *a = &c->smCharInfo, *o = &p->smCharInfo;
	int life = Cia_Life( o->Life[1] , k==CIA_DEFENDER ? Cfg.life : 100 ), pct = k==CIA_DEFENDER ? Cfg.damage : Cfg.damageHealer;
	if ( a->Life[1]!=life ) {
		a->Life[0] = (short)( a->Life[1]>0 ? (__int64)a->Life[0]*life/a->Life[1] : life );
		if ( a->Life[0]<1 ) a->Life[0] = 1;
		a->Life[1] = (short)life;
	}
	a->Level = o->Level;
	a->Attack_Damage[0] = Cia_Damage( o->Attack_Damage[0] , o->Level , pct );
	a->Attack_Damage[1] = Cia_Damage( o->Attack_Damage[1] , o->Level , pct );
	if ( a->Attack_Damage[1]<a->Attack_Damage[0] ) a->Attack_Damage[1] = a->Attack_Damage[0];
	a->Attack_Rating = o->Attack_Rating>o->Level*12+60 ? o->Attack_Rating : o->Level*12+60;
	a->Defence = o->Defence;
	a->Absorption = k==CIA_DEFENDER ? 20 : 5;
}

static int Dist2( int x , int z , int x2 , int z2 )
{
	int a = ( x-x2 )>>FLOATNS, b = ( z-z2 )>>FLOATNS;
	if ( abs( a )>10000 || abs( b )>10000 ) return 200000000;
	return a*a+b*b;
}

static void Beside( rsPLAYINFO *p , smCHAR *c , int k )		// each at a side of the owner, not inside him: made or brought by the game at his feet
{
	STG_AREA *a = (STG_AREA *)c->lpExt1;
	if ( !a || !a->lpStage ) return;
	for ( int i=0; i<4; i++ ) {			// the first side with the owner's floor
		static const int way[4][2] = { { 1 , 0 } , { 0 , 1 } , { -1 , 0 } , { 0 , -1 } };
		int s = ( i+k*2 )&3, x = p->Position.x+way[s][0]*( 45<<FLOATNS ), z = p->Position.z+way[s][1]*( 45<<FLOATNS );
		int y = a->lpStage->GetFloorHeight( x , p->Position.y , z , 32*fONE );
		if ( y<=CLIP_OUT || abs( y-p->Position.y )>24*fONE ) continue;
		c->pX = x; c->pY = y; c->pZ = z;
		return;
	}
}

static int Come( rsPLAYINFO *p , sCIA_ME *w , int k )
{
	sCIA_ONE *o = &w->one[k];
	smCHAR *c = OpenMonsterFromName( Who[k].sheet , p->Position.x , p->Position.y , p->Position.z , p );
	if ( !c ) return FALSE;				// the map is full, or the sheet is not in MonsterLoad.txt: tries again
	lstrcpyn( c->smCharInfo.szName , Who[k].name , sizeof(c->smCharInfo.szName) );
	c->smCharInfo.ClassClan = 0;
	c->smCharInfo.wPlayClass[0] = 0;
	c->smCharInfo.wPlayClass[1] = k==CIA_DEFENDER ? 296 : 280;		// as tall as a player (256ths; the sheets are half of that)
	c->Clan_CastleMasterFlag = TRUE;	// and the crystals of other players leave them alone
	c->smMonsterInfo.SkillDamage[0] = c->smMonsterInfo.SkillDamage[1] = 0;
	c->smMonsterInfo.SkillRating = 0;
	c->smMonsterInfo.SkillCurse = 0;
	c->smMonsterInfo.SkillRange = 0;
	c->smMonsterInfo.PotionCount = 0;
	c->smMonsterInfo.GetExp = 0;
	c->smMonsterInfo.dwEvnetItem = 0;
	c->smMonsterInfo.EventCode = 0;
	c->smCharInfo.Life[0] = c->smCharInfo.Life[1] = 100;
	Strength( p , c , k );
	c->smCharInfo.Life[0] = c->smCharInfo.Life[1];
	Beside( p , c , k );
	o->c = c; o->serial = c->dwObjectSerial; o->tBye = 0;
	if ( !( w->said&( 1<<k ) ) ) Say( p , c , Who[k].hello );
	w->said |= 1<<k;
	return TRUE;
}

// ---- whom they fight (srAutoCharMain, OnSever.cpp) ----
static int Fair( rsPLAYINFO *p , smCHAR *c )		// one that p could hit himself, near him
{
	if ( !Alive( c ) || c->lpMasterPlayInfo || c->smCharInfo.Brood==smCHAR_MONSTER_USER ) return FALSE;
	if ( c->dwLinkObjectCode && c->dwLinkObjectCode!=p->dwObjectSerial ) return FALSE;
	return Dist2( c->pX , c->pZ , p->Position.x , p->Position.z )<450*450;
}

smCHAR *Companhia_Target( smCHAR *c )
{
	rsPLAYINFO *p = (rsPLAYINFO *)c->lpMasterPlayInfo; STG_AREA *a = (STG_AREA *)c->lpExt1; smCHAR *best = NULL; int near2 = 0;
	if ( !a || !Ready( p ) || p->smCharInfo.Life[0]<=0 ) return NULL;
	// the one the owner is fighting; then whoever attacks him or them. They never start a fight on their own
	smCHAR *t = p->lpChrTarget;
	if ( t && t->lpExt1==c->lpExt1 && t->dwObjectSerial==p->dwTarObjSerial && Fair( p , t ) && rsKS_CanHit( p , t ) ) return t;
	for ( int i=0; i<a->MonsterLastPoint; i++ ) {
		t = a->lpCharMonster[i];
		if ( !t || t==c || !Fair( p , t ) ) continue;
		if ( t->lpTargetPlayInfo!=p && !( t->lpTargetChar && t->lpTargetChar->lpMasterPlayInfo==p && Companhia_Is( t->lpTargetChar ) ) ) continue;
		if ( t->lpTargetPlayInfo==p && !t->AttackUserFlag && Dist2( t->pX , t->pZ , p->Position.x , p->Position.z )>120*120 ) continue;		// only looks at him from far
		int d = Dist2( t->pX , t->pZ , c->pX , c->pZ );
		if ( ( !best || d<near2 ) && rsKS_CanHit( p , t ) ) { best = t; near2 = d; }
	}
	return best;
}

static void Hold( rsPLAYINFO *p , smCHAR *c , smCHAR *healer )		// Bento calls to himself who attacks the owner or Serena
{
	STG_AREA *a = (STG_AREA *)c->lpExt1; int n = 0;
	if ( !a ) return;
	for ( int i=0; i<a->MonsterLastPoint; i++ ) if ( a->lpCharMonster[i] && Alive( a->lpCharMonster[i] ) && a->lpCharMonster[i]->lpTargetChar==c ) n++;
	for ( int i=0; i<a->MonsterLastPoint && n<Cfg.taunt; i++ ) {
		smCHAR *t = a->lpCharMonster[i];
		if ( !t || !( t->lpTargetChar ? healer && t->lpTargetChar==healer : t->lpTargetPlayInfo==p ) || !Fair( p , t ) || Classes_IsBoss( t ) || t->smMonsterInfo.SkillCurse || t->dwCompulsionTime ) continue;
		if ( Dist2( t->pX , t->pZ , c->pX , c->pZ )>220*220 ) continue;
		t->lpTargetPlayInfo = 0;
		t->lpTargetChar = c;
		n++;
	}
}

static void Cure( rsPLAYINFO *p , sCIA_ME *w , smCHAR *c , DWORD now )
{
	smTRANS_COMMAND t; sCIA_ONE *b = &w->one[CIA_DEFENDER];
	if ( w->tHeal && now-w->tHeal<(DWORD)Cfg.every*1000 ) return;
	int n = Dist2( c->pX , c->pZ , p->Position.x , p->Position.z )<400*400 ? Cia_Heal( p->smCharInfo.Life[0] , p->smCharInfo.Life[1] , Cfg.below , Cfg.heal ) : 0;
	DWORD to = p->dwObjectSerial; int x = p->Position.x, z = p->Position.z;
	if ( !n && Mine( b ) && Alive( b->c ) && ( n = Cia_Heal( b->c->smCharInfo.Life[0] , b->c->smCharInfo.Life[1] , Cfg.below , Cfg.heal ) )>0 ) {
		b->c->smCharInfo.Life[0] += (short)n;
		to = b->serial; x = b->c->pX; z = b->c->pZ;
	}
	if ( !n && ( n = Cia_Heal( c->smCharInfo.Life[0] , c->smCharInfo.Life[1] , Cfg.below , Cfg.heal ) )>0 ) {		// herself last
		c->smCharInfo.Life[0] += (short)n;
		to = c->dwObjectSerial;
	}
	if ( !n ) return;
	w->tHeal = now;
	ZeroMemory( &t , sizeof(t) );
	t.size = sizeof(t);
	if ( to==p->dwObjectSerial ) {			// the life of a player is kept by his own game
		t.code = smTRANSCODE_HEALING;
		t.WParam = n; t.SParam = to; t.EParam = c->dwObjectSerial;
		p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	}
	t.code = smTRANSCODE_PROCESS_SKILL;		// the light of the cure
	t.WParam = SKILL_PLAY_HEALING; t.LParam = to; t.SParam = 0; t.EParam = 0;
	p->lpsmSock->Send2( (char *)&t , t.size , TRUE );
	if ( c->MotionInfo->State<0x100 ) {
		if ( to!=c->dwObjectSerial ) c->Angle.y = GetRadian2D( c->pX , c->pZ , x , z );
		c->SetMotionFromCode( CHRMOTION_STATE_SKILL );
	}
}

// ---- who may be in the world now ----
static int Why( rsPLAYINFO *p , sCIA_ME *w , int k , DWORD now )
{
	int area = (int)p->Position.Area;
	if ( !Cfg.on ) return CIA_OFF;
	if ( p->smCharInfo.Level>Cfg.last ) return CIA_GROWN;
	if ( !( w->want&( 1<<k ) ) ) return CIA_OFF;
	if ( p->EventMode || area==rsCASTLE_FIELD || area==QUEST_ARENA_FIELD || Pvp_IsField( area ) || Pvp_InDuel( p ) || Masmorras_Running( p ) ) return CIA_AWAY;
	STG_AREA *a = FindStageField( p->Position.x , p->Position.z );
	if ( !a || !a->lpField || a->lpField->State==FIELD_STATE_VILLAGE ) return CIA_TOWN;
	if ( p->dwPartyInfo && p->lpPartyMaster && p->lpPartyMaster->PartyUserCount>1 ) {
		int priestess = 0;
		for ( int i=0; i<PARTY_PLAYER_MAX; i++ ) {
			rsPLAYINFO *o = p->lpPartyMaster->lpPartyPlayers[i];
			if ( o && o!=p && o->smCharInfo.JOB_CODE==JOBCODE_PRIESTESS ) priestess = 1;
		}
		if ( !( Cia_Stay( p->lpPartyMaster->PartyUserCount , p->lpPartyMaster==p , priestess )&( 1<<k ) ) ) return CIA_GROUP;
	}
	if ( w->tRest ) return CIA_RESTING;
	if ( w->one[k].tBack && (int)( w->one[k].tBack-now )>0 ) return CIA_FALLEN;
	return CIA_HERE;
}

static void Send( rsPLAYINFO *p , sCIA_ME *w , DWORD now , int always )
{
	char msg[120]; int v[CIA_COUNT][2];
	for ( int k=0; k<CIA_COUNT; k++ ) {
		sCIA_ONE *o = &w->one[k];
		v[k][0] = Why( p , w , k , now );
		v[k][1] = v[k][0]==CIA_FALLEN ? (int)( ( o->tBack-now )/1000 )+1 : Mine( o ) && o->c->smCharInfo.Life[1]>0 ? o->c->smCharInfo.Life[0]*100/o->c->smCharInfo.Life[1] : 0;
	}
	wsprintf( msg , "#PTDAILY|CIA|S|%d;%d;%d;%d;%d;%d;%d" , Cfg.on ? 1 : 0 , Cfg.last , w->want , v[0][0] , v[0][1] , v[1][0] , v[1][1] );
	if ( !always && ( !lstrcmp( msg , w->sent ) || now-w->tSent<2000 ) ) return;
	lstrcpyn( w->sent , msg , sizeof(w->sent) );
	w->tSent = now;
	SendQuickMessage2( p , msg );
}

static sCIA_ME *Get( rsPLAYINFO *p )
{
	int i = (int)( p-rsPlayInfo );
	sCIA_ME *w = &Me[i];
	if ( w->serial==p->dwObjectSerial && !lstrcmpi( w->name , p->smCharInfo.szName ) ) return w;
	for ( int k=0; k<CIA_COUNT; k++ ) Leave( &w->one[k] );
	ZeroMemory( w , sizeof(*w) );
	w->serial = p->dwObjectSerial;
	lstrcpyn( w->name , p->smCharInfo.szName , sizeof(w->name) );
	w->want = Load( w->name );
	w->tMoved = dwPlayServTime;
	return w;
}

static void Play( rsPLAYINFO *p , sCIA_ME *w , DWORD now )
{
	char msg[160];
	if ( Dist2( w->x , w->z , p->Position.x , p->Position.z )>40*40 || p->lpChrTarget ) {
		w->x = p->Position.x; w->z = p->Position.z; w->tMoved = now; w->tRest = 0;
	}
	else if ( !w->tRest && now-w->tMoved>(DWORD)Cfg.idle*60000 ) w->tRest = now|1;

	for ( int k=0; k<CIA_COUNT; k++ ) {
		sCIA_ONE *o = &w->one[k];
		if ( o->serial && ( !Mine( o ) || !Alive( o->c ) ) ) {		// fell, or the map closed it
			if ( Mine( o ) ) {										// the body stays until the game takes it away
				Gone( o->c );
				o->tBack = ( now+Cfg.back*1000 )|1;
				wsprintf( msg , "> %s caiu. Volta em %d segundos." , Who[k].fell , Cfg.back );
				SendQuickMessage2( p , msg );
			}
			o->c = NULL; o->serial = 0; o->tBye = 0;
		}
		int why = Why( p , w , k , now );
		if ( why==CIA_HERE ) {
			o->tBack = 0;
			if ( !o->serial ) { if ( p->smCharInfo.Life[0]>0 ) Come( p , w , k ); }
			else Strength( p , o->c , k );
		}
		else if ( why==CIA_GROWN ) {
			if ( o->serial && !o->tBye ) { Say( p , o->c , Who[k].bye ); o->tBye = now|1; }
			else if ( !o->serial || now-o->tBye>7000 ) Leave( o );
		}
		else if ( o->serial ) {
			if ( why==CIA_GROUP ) { wsprintf( msg , "> %s deu o lugar a quem entrou no grupo." , Who[k].fell ); SendQuickMessage2( p , msg ); }
			Leave( o );
		}
		if ( !o->serial ) continue;
		smCHAR *c = o->c;
		int far2 = Dist2( c->pX , c->pZ , p->Position.x , p->Position.z );
		if ( far2<12*12 && !c->lpTargetChar ) Beside( p , c , k );
		c->dwUpdateCharInfoTime = ( now+10*60*1000 )|1;		// no term, unlike a crystal's
		c->NearPlayCount = 256;
		c->sMoveStepCount[0] = 1;							// their walk is slower than any player's run
		c->sMoveStepCount[1] = far2>300*300 ? 4 : far2>120*120 ? 3 : 2;
		if ( !c->lpTargetChar && c->smCharInfo.Life[0]<c->smCharInfo.Life[1] ) {
			int n = c->smCharInfo.Life[0]+c->smCharInfo.Life[1]/50+1;
			c->smCharInfo.Life[0] = (short)( n>c->smCharInfo.Life[1] ? c->smCharInfo.Life[1] : n );
		}
		if ( k==CIA_DEFENDER && Cfg.taunt>0 && now-w->tTaunt>1500 ) { w->tTaunt = now; Hold( p , c , Mine( &w->one[CIA_HEALER] ) ? w->one[CIA_HEALER].c : NULL ); }
		if ( k==CIA_HEALER ) Cure( p , w , c , now );
	}
	if ( w->want ) Send( p , w , now , FALSE );
}

void Companhia_Tick()		// WM_TIMER, OnSever.cpp
{
	static const char *volatile szMark = "COMPANHIA-1";		// lets the update script check that this server.exe has it
	static DWORD last = 0; DWORD tick = GetTickCount();
	(void)szMark;
	if ( tick-last<500 ) return;
	last = tick;
	Config();
	for ( int i=0; i<CONNECTMAX; i++ ) {
		rsPLAYINFO *p = &rsPlayInfo[i];
		if ( Ready( p ) ) Play( p , Get( p ) , dwPlayServTime );
		else if ( Me[i].name[0] ) {
			for ( int k=0; k<CIA_COUNT; k++ ) Leave( &Me[i].one[k] );
			ZeroMemory( &Me[i] , sizeof(Me[i]) );
		}
	}
}

void Companhia_Forget( const char *szName )		// a deleted character (Guarda.cpp)
{
	for ( int i=0; i<CONNECTMAX; i++ ) if ( !lstrcmpi( Me[i].name , szName ) ) Me[i].want = 0;
}

// /companhia_dados; /companhia N 1 calls (1 Bento, 2 Serena, 3 both), /companhia N 0 sends to rest
int Companhia_ChatCommand( rsPLAYINFO *p , char *s )
{
	int data = !lstrcmpi( s , "/diarias_dados" ), who = 0, yes = 0;
	int order = !data && sscanf( s , "/companhia %d %d" , &who , &yes )==2;
	if ( !data && !order && lstrcmpi( s , "/companhia_dados" ) ) return FALSE;
	Config();
	if ( !Ready( p ) ) return !data;
	sCIA_ME *w = Get( p );
	if ( order && who>=1 && who<=3 && Cfg.on && ( !yes || p->smCharInfo.Level<=Cfg.last ) ) {
		int want = yes ? w->want|who : w->want&~who;
		if ( want!=w->want ) { w->want = want; Save( w ); }
		w->tRest = 0; w->tMoved = dwPlayServTime;
	}
	Send( p , w , dwPlayServTime , TRUE );
	return !data;		// the others answer /diarias_dados too
}
