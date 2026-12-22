// auravisual.cpp - the auras seen in the game: who wears one on this map, and drawing the
// nearest of them (ptgfx\ptgfx_aura.cpp makes the shapes).
//
// The server decides (SrcServer\Aura.cpp, auras.md). The game asks "/auras_mapa" when the map
// changes and every 20 seconds, as for the titles (AutoHunt.cpp); the answer is "#PTAURA|-|"
// and a line "#PTAURA|name|number" per wearer. A server that does not answer
// is left alone for some minutes.

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "smlib3d\\smd3d.h"
#include "smwsock.h"
#include "character.h"
#include "playmain.h"
#include "field.h"
#include "Mount.h"
#include "auravisual.h"

#if defined(PT_WEB) && defined(PT_GFX_GL)
#include <emscripten.h>
#include "ptgfx\\ptgfx.h"

int PtAura_Setting = 2;

int SendChatMessageToServer( char *szChatMessage );				// netplay.cpp
extern void smRender_GetWeatherCamera( PtWeatherScene *s );		// smRend3d.cpp
extern int DispCharLimitMode;									// playmain.cpp: crowded, only the near ones are drawn

#define AURA_KINDS		7
#define AURA_MAX		64			// wearers known on the map
#define AURA_DRAWN		12			// the nearest, at most
#define AURA_FULL		4			// of those, how many with everything (the others: light)
#define AURA_FAR		1000.0f		// world units: not drawn from there on
#define AURA_ASK_MS		20000
#define AURA_WAIT_MS	25000		// no answer in this time: a server without auras, asked again
#define AURA_RETRY_MS	300000		// only this much later (it would show the question as chat)

struct WEARER {
	char	Name[32];
	int		Kind;
	int		Round;					// the answer it last came in
	float	Fade;					// 0..1, comes and goes softly
	// the ground round the feet, looked up again when he has walked a little
	int		HaveGround, GroundX, GroundY, GroundZ;
	float	Heights[PTAURA_GRID*PTAURA_GRID];
};
static WEARER	Wearer[AURA_MAX];
static int		nWearer = 0;
static int		Round = 0;
static DWORD	dwAsked = 0;
static int		Known = FALSE, Refused = FALSE;		// Known: this server has answered before

void PtAura_Line( const char *szLine )		// "#PTAURA|name|number"
{
	const char *p = szLine+8, *bar = strchr( p , '|' );
	char name[32];
	if ( !bar || bar==p || bar-p>=(int)sizeof(name) ) return;
	memcpy( name , p , bar-p ); name[bar-p] = 0;
	if ( name[0]=='-' && !name[1] ) { Known = TRUE; Round++; return; }
	int kind = atoi( bar+1 );
	if ( kind<1 || kind>AURA_KINDS ) return;
	for ( int i=0; i<nWearer; i++ )
		if ( !lstrcmpi( Wearer[i].Name , name ) ) {
			if ( Wearer[i].Kind!=kind ) { Wearer[i].Kind = kind; Wearer[i].Fade = 0; }
			Wearer[i].Round = Round;
			return;
		}
	if ( nWearer>=AURA_MAX ) return;
	WEARER *w = &Wearer[nWearer++];
	memset( w , 0 , sizeof(*w) );
	lstrcpy( w->Name , name );
	w->Kind = kind;
	w->Round = Round;
}

// The page's preview: the player sees this aura on himself (nobody else does). 0: the server's again
static int		Preview = 0;
extern "C" EMSCRIPTEN_KEEPALIVE void PtWeb_AuraPreview( int kind )
{
	Preview = kind>=1 && kind<=AURA_KINDS ? kind : 0;
}

void PtAura_Frame()
{
	static int lastField = -2;
	if ( !lpCurPlayer || GameMode!=2 ) { lastField = -2; nWearer = 0; Known = Refused = FALSE; return; }
	DWORD now = GetCurrentTime();
	if ( PtAura_Setting<=0 ) return;
	if ( lastField!=-2 && !Known ) {			// asked, and no answer yet
		if ( now-dwAsked<(DWORD)( Refused ? AURA_RETRY_MS : AURA_WAIT_MS ) ) return;
		Refused = !Refused;
		if ( Refused ) return;
	}
	if ( lpCurPlayer->OnStageField==lastField && now-dwAsked<AURA_ASK_MS ) return;
	char szBuff[32] = "/auras_mapa";
	lastField = lpCurPlayer->OnStageField;
	dwAsked = now;
	SendChatMessageToServer( szBuff );
}

// Heights of the ground round (x, y, z), relative to y; where it is much higher or lower (a wall, a
// roof overhead, a ledge) the drawing goes on flat
static void LookGround( float *out, smSTAGE3D *g0, smSTAGE3D *g1, int x, int y, int z, float half )
{
	const int G = PTAURA_GRID;
	for ( int iz=0; iz<G; iz++ )
		for ( int ix=0; ix<G; ix++ ) {
			int px = x + (int)( ( ix*2.0f/(G-1) - 1 )*half*fONE ), pz = z + (int)( ( iz*2.0f/(G-1) - 1 )*half*fONE );
			float best = 0, d = 16;
			for ( int k=0; k<2; k++ ) {
				smSTAGE3D *g = k ? g1 : g0;
				if ( !g ) continue;
				float h = (float)( g->GetHeight( px, pz ) - y )/fONE;
				if ( fabsf( h )<d ) { d = fabsf( h ); best = h; }
			}
			out[iz*G + ix] = best;
		}
}

static float AuraTime()			// seconds, small enough for a float
{
	return (float)( GetCurrentTime() % 3600000 )/1000.0f;
}

void PtAura_Draw( smSTAGE3D *ground0, smSTAGE3D *ground1 )
{
	static DWORD dwLast = 0;
	DWORD now = GetCurrentTime();
	float dt = ( now-dwLast )/1000.0f;
	dwLast = now;
	if ( dt>0.1f ) dt = 0.1f;
	if ( !lpCurPlayer || PtAura_Setting<=0 || ( !nWearer && !Preview ) ) return;

	// who is here and seen, nearest first
	struct SEEN { WEARER *w; smCHAR *c; float d; } seen[AURA_DRAWN];
	int n = 0;
	for ( int i=0; i<nWearer; i++ ) {
		WEARER *w = &Wearer[i];
		int gone = w->Round!=Round;					// not in the last answer: fades out, then forgotten
		w->Fade += gone ? -dt : dt;
		if ( w->Fade>1 ) w->Fade = 1;
		if ( w->Fade<=0 && gone ) { *w = Wearer[--nWearer]; i--; continue; }

		smCHAR *c = NULL;
		if ( !lstrcmpi( lpCurPlayer->smCharInfo.szName , w->Name ) ) c = lpCurPlayer;
		else for ( int k=0; k<OTHER_PLAYER_MAX; k++ )
			if ( chrOtherPlayer[k].Flag && chrOtherPlayer[k].smCharInfo.State==smCHAR_STATE_USER &&
				!lstrcmpi( chrOtherPlayer[k].smCharInfo.szName , w->Name ) ) { c = &chrOtherPlayer[k]; break; }
		if ( !c || !c->DisplayFlag || !c->Pattern || !c->MotionInfo || c->PlayVanish>0 ) continue;
		if ( c!=lpCurPlayer && !c->FlagShow ) continue;		// no news from him for long: not drawn (smCHAR::Draw)
		if ( c->MotionInfo->State==CHRMOTION_STATE_DEAD ) continue;
		float dx = (float)( c->pX-lpCurPlayer->pX )/fONE, dz = (float)( c->pZ-lpCurPlayer->pZ )/fONE;
		float d = sqrtf( dx*dx + dz*dz );
		if ( d>=AURA_FAR || ( DispCharLimitMode && d>=640 ) ) continue;
		if ( Preview && c==lpCurPlayer ) continue;
		int at = n<AURA_DRAWN ? n++ : AURA_DRAWN;
		while ( at>0 && seen[at-1].d>d ) { if ( at<AURA_DRAWN ) seen[at] = seen[at-1]; at--; }
		if ( at<AURA_DRAWN ) { seen[at].w = w; seen[at].c = c; seen[at].d = d; }
	}
	if ( Preview ) {
		static WEARER self;
		self.Kind = Preview; self.Fade = 1;
		if ( n<AURA_DRAWN ) n++;
		for ( int i=n-1; i>0; i-- ) seen[i] = seen[i-1];
		seen[0].w = &self; seen[0].c = lpCurPlayer; seen[0].d = 0;
	}
	if ( !n ) return;

	static PtAura auras[AURA_DRAWN];
	for ( int i=0; i<n; i++ ) {
		WEARER *w = seen[i].w; smCHAR *c = seen[i].c; PtAura *a = &auras[i];
		int lift = Mount_Lift( c );
		int riding = ( c==lpCurPlayer ) ? Mount_Riding()>=0 : c->MountIdx>0;
		a->Kind = w->Kind;
		a->Class = (int)c->smCharInfo.JOB_CODE;
		a->Pos[0] = (double)c->pX/fONE; a->Pos[1] = (double)c->pY/fONE; a->Pos[2] = (double)c->pZ/fONE;
		a->Scale = 1;
		a->Wide = riding ? 1.45f : 1;				// round the mount too
		float h = (float)c->PatHeight/fONE;
		a->Height = ( h<44 ? 44 : h>70 ? 70 : h ) + (float)lift/fONE;
		a->Alpha = w->Fade*( seen[i].d>AURA_FAR*0.75f ? ( AURA_FAR-seen[i].d )/( AURA_FAR*0.25f ) : 1 );
		a->bLight = PtAura_Setting==1 || i>=AURA_FULL;
		a->Phase = (float)( ( w->Name[0]*7 + w->Name[1]*13 )%50 );		// two of the same do not move as one
		if ( !w->HaveGround || abs( c->pX-w->GroundX )>3*fONE || abs( c->pZ-w->GroundZ )>3*fONE || abs( c->pY-w->GroundY )>2*fONE ) {
			LookGround( w->Heights, ground0, ground1, c->pX, c->pY, c->pZ, PTAURA_GROUND*a->Wide );
			w->HaveGround = TRUE; w->GroundX = c->pX; w->GroundY = c->pY; w->GroundZ = c->pZ;
		}
		memcpy( a->Heights, w->Heights, sizeof(a->Heights) );
	}

	PtWeatherScene s;
	memset( &s, 0, sizeof(s) );
	smRender_GetWeatherCamera( &s );
	s.Time = AuraTime();
	PtGfx_AuraDraw( &s, auras, n );
}

void PtAura_DrawTest( smSTAGE3D *ground )
{
	static int on = -1;
	if ( on<0 ) on = EM_ASM_INT({ return /[?&]auratest/.test( location.search ) ? 1 : 0; });
	if ( !on || !ground ) return;
	PtWeatherScene s;
	memset( &s, 0, sizeof(s) );
	smRender_GetWeatherCamera( &s );
	s.Time = AuraTime();
	float fx = s.Rot[2], fz = s.Rot[8], l = sqrtf( fx*fx + fz*fz );
	if ( l<1e-3f ) return;
	fx /= l; fz /= l;
	static PtAura auras[AURA_KINDS];
	for ( int i=0; i<AURA_KINDS; i++ ) {
		PtAura *a = &auras[i];
		memset( a, 0, sizeof(*a) );
		float ahead = 260, side = ( i - 3 )*75.0f;
		a->Kind = i+1; a->Class = 6; a->Scale = 1; a->Wide = 1; a->Height = 50; a->Alpha = 1;
		a->bLight = EM_ASM_INT({ return /auratest=light/.test( location.search ) ? 1 : 0; });
		a->Pos[0] = s.Cam[0] + fx*ahead + s.Rot[0]*side;
		a->Pos[2] = s.Cam[2] + fz*ahead + s.Rot[6]*side;
		int x = (int)( a->Pos[0]*fONE ), z = (int)( a->Pos[2]*fONE ), y = ground->GetHeight( x, z );
		a->Pos[1] = y>-200*fONE ? (double)y/fONE : s.Cam[1] - 60;
		LookGround( a->Heights, ground, NULL, x, (int)( a->Pos[1]*fONE ), z, PTAURA_GROUND );
	}
	PtGfx_AuraDraw( &s, auras, AURA_KINDS );
}

#else
int PtAura_Setting = 0;
void PtAura_Line( const char * ) {}
void PtAura_Frame() {}
void PtAura_Draw( smSTAGE3D *, smSTAGE3D * ) {}
void PtAura_DrawTest( smSTAGE3D * ) {}
#endif
