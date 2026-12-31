// Passo.cpp against the game's old step: the player's character against walls, people and monsters (fisica.md)
#include "../viagem/sim.cpp"
#include "playsub.h"
#include "netplay.h"
#include "Passo.h"
#include <math.h>
static void Old( int step )
{
	smCHAR *c=Me; int ox=c->pX, oz=c->pZ;
	c->MoveAngle2( step );
	if ( c->OverLapPosi || c->pX!=ox || c->pZ!=oz ) {
		if ( CheckOtherPlayPosi( c->pX,c->pY,c->pZ ) ) {
			if ( !c->OverLapPosi ) { c->pX=ox; c->pZ=oz; }
			if ( CheckOtherPlayPosi( c->pX,c->pY,c->pZ ) ) { c->OverLapPosi=1; c->OverLapPosi2=0; } else { c->OverLapPosi=0; c->OverLapPosi2=1; }
		} else c->OverLapPosi=c->OverLapPosi2=0;
	}
}
static int Near() { int m=1<<30; for ( int i=0;i<OTHER_PLAYER_MAX;i++ ) if ( chrOtherPlayer[i].Flag ) { double dx=(chrOtherPlayer[i].pX-Me->pX)/256.0,dz=(chrOtherPlayer[i].pZ-Me->pZ)/256.0; int d=sqrt(dx*dx+dz*dz)*10; if(d<m)m=d; } return m; }
extern "C" EMSCRIPTEN_KEEPALIVE void FBody( int n,int x,int z,int state ) { smCHAR *o=&chrOtherPlayer[n]; o->Flag=1; o->pX=Me->pX+x*fONE; o->pZ=Me->pZ+z*fONE; o->pY=Me->pY; o->smCharInfo.Life[0]=100; o->smCharInfo.State=state; o->dwObjectSerial=1000+n; }
static smMODELINFO NoMotion;
extern "C" EMSCRIPTEN_KEEPALIVE void FClear() { Me->smMotionInfo=&NoMotion; for ( int i=0;i<OTHER_PLAYER_MAX;i++ ) chrOtherPlayer[i].Flag=0; Me->OverLapPosi=Me->OverLapPosi2=0; }
// n steps at an angle, old or new way: how far, how many steps stood still, how rough
extern "C" EMSCRIPTEN_KEEPALIVE void FRun( const char *what,int mode,int ang,int n,int back )
{
	int x0=Me->pX,y0=Me->pY,z0=Me->pZ,st0=Me->OnStageField,still=0,rough=0,near_=1<<30,full=(250*460)>>8; double len=0,ldx=0,ldz=0; Me->PHeight=Me->pY; Me->MoveSpeed=250;
	Me->OverLapPosi=Me->OverLapPosi2=0; Me->Angle.y=ang;
	double t=NowMs();
	for ( int i=0;i<n;i++ ) {
		dwPlayTime+=14; for ( int k=0;k<OTHER_PLAYER_MAX;k++ ) if ( chrOtherPlayer[k].Flag ) chrOtherPlayer[k].dwLastTransTime=dwPlayTime;
		int ox=Me->pX,oz=Me->pZ; if ( mode ) Passo_Move( full ); else Old( full );
		double dx=Me->pX-ox,dz=Me->pZ-oz,l=sqrt(dx*dx+dz*dz); len+=l; if ( l<full*.2 ) still++; if ( i && hypot(dx-ldx,dz-ldz)>full*.4 ) rough++; ldx=dx;ldz=dz;
		int q=Near(); if(q<near_)near_=q;
	}
	t=NowMs()-t; double fx=(Me->pX-x0)/256.0,fz=(Me->pZ-z0)/256.0,a=ang*M_PI/2048;
	printf( "T %-22s %s ahead=%4.0f of %4.0f walked=%4.0f still=%3d jerks=%3d nearest=%.1f %.0fus/step\n",what,mode?"NEW":"old",fx*sin(a)+fz*cos(a),n*full/256.0,len/256,still,rough,near_/10.0,t*1000/n );
	if ( back ) { Me->pX=x0;Me->pY=y0;Me->pZ=z0;Me->PHeight=y0;Me->OnStageField=st0; }
}
extern "C" EMSCRIPTEN_KEEPALIVE void FStand( int n ) { Me->MotionInfo=&Mot; for(int i=0;i<n;i++){dwPlayTime+=14;for ( int k=0;k<OTHER_PLAYER_MAX;k++ ) if ( chrOtherPlayer[k].Flag ) chrOtherPlayer[k].dwLastTransTime=dwPlayTime; Passo_Stand();} printf("T stand nearest=%.1f\n",Near()/10.0); }
// random walks over a map: totals, and any fall that the old way did not have
extern "C" EMSCRIPTEN_KEEPALIVE void FMap( int f,int n,int seed )
{
	double tot[2]={0,0}; int still[2]={0,0},rough[2]={0,0},worse=0,falls[2]={0,0},done=0,better=0;
	StageField[0]=StageField[1]=0; smGameStage[0]=smGameStage[1]=0; if ( !SimLoadStage( &sField[f],0 ) ) return; FClear();
	smSTAGE3D *s=smGameStage[0]; srand(seed); Me->MoveSpeed=250; int full=(250*460)>>8;
	for ( int w=0;w<n*20&&done<n;w++ ) {
		smSTAGE_VERTEX *v=&s->Vertex[((rand()<<15)^rand())%s->nVertex]; int x=v->x+rand()%9000-4500,z=v->z+rand()%9000-4500,ang=rand()&4095,y=s->GetFloorHeight(x,v->y+2000,z,Pat->SizeHeight); if ( y==CLIP_OUT ) continue;
		double g[2]; int hitwall=0;
		for ( int m=0;m<2;m++ ) { Me->pX=x;Me->pY=y;Me->pZ=z;Me->PHeight=y;Me->OnStageField=0;Me->OverLapPosi=Me->OverLapPosi2=0;Me->Angle.y=ang; double ldx=0,ldz=0; int st=0,ro=0,fa=0;
			for ( int i=0;i<200;i++ ) { dwPlayTime+=14; int ox=Me->pX,oz=Me->pZ,oy=Me->pY; if(m)Passo_Move(full);else Old(full); double dx=Me->pX-ox,dz=Me->pZ-oz; if ( hypot(dx,dz)<full*.2 ) st++; if ( i&&hypot(dx-ldx,dz-ldz)>full*.4 ) ro++; ldx=dx;ldz=dz; if ( oy-Me->PHeight>32*fONE ) { fa++; break; } }
			double a=ang*M_PI/2048; g[m]=((Me->pX-x)*sin(a)+(Me->pZ-z)*cos(a))/256; if(!m)hitwall=st+ro>5; if(!m&&!hitwall)break; tot[m]+=g[m]; still[m]+=st; rough[m]+=ro; falls[m]+=fa; }
		if ( !hitwall ) continue; done++; if ( g[1]<g[0]-20 ) worse++; if ( g[1]>g[0]+20 ) better++;
	}
	printf( "M %d %s walks at walls=%d ahead old=%.0f new=%.0f still %d/%d jerks %d/%d falls %d/%d worse=%d better=%d\n",f,sField[f].szName,done,tot[0]/done,tot[1]/done,still[0],still[1],rough[0],rough[1],falls[0],falls[1],worse,better );
}
