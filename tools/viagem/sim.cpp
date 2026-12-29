// headless simulator of the auto travel: the real AutoHunt.cpp over the real maps
#include <stdio.h>
#define LoadStageFromField SimLoadStage
#include "autohunt.cpp"
#include "cam_inc.cpp"		// Caminho.cpp without its includes (build.sh)
#include <map>
static smSTAGE3D *Cache[FIELD_MAX];
static DWORD CacheUse[FIELD_MAX]; static DWORD UseN;
static smSTAGE3D *Get( int i )
{
	CacheUse[i] = ++UseN;
	if ( Cache[i] ) return Cache[i];
	int n=0, old=-1; for ( int k=0;k<FIELD_MAX;k++ ) if ( Cache[k] ) { n++; if ( &sField[k]!=StageField[0] && &sField[k]!=StageField[1] && k!=i && ( old<0 || CacheUse[k]<CacheUse[old] ) ) old=k; }
	if ( n>14 && old>=0 ) { delete Cache[old]; Cache[old]=0; }
	smSTAGE3D *s = new smSTAGE3D;
	s->VectLight.x = s->VectLight.y = s->VectLight.z = 0; s->Bright = 160; s->Contrast = 300;
	if ( !smSTAGE3D_ReadASE( sField[i].szName , s ) ) { printf( "LOADFAIL %d %s\n", i, sField[i].szName ); return 0; }
	s->Head = TRUE; return Cache[i] = s;
}
smSTAGE3D *SimLoadStage( sFIELD *f , sFIELD *second )
{
	if ( f==StageField[0] ) return smGameStage[0];
	if ( f==StageField[1] ) return smGameStage[1];
	smSTAGE3D *s = Get( (int)( f-sField ) );
	if ( !s ) return 0;
	if ( second && second==StageField[0] ) { smGameStage[1] = s; StageField[1] = f; }
	else if ( !second || second==StageField[1] ) { smGameStage[0] = s; StageField[0] = f; }
	return s;
}
// PlayNearGateField (field.cpp) with our loader
static void SimFieldMain( int x, int z )
{
	sFIELD *a = StageField[0], *b = StageField[1], *near_[2] = {0,0};
	for ( int k=0;k<2;k++ ) {
		sFIELD *f = k?b:a, *o = k?a:b; int nd = DIST_TRANSLEVEL_CONNECT;
		if ( !f ) continue;
		for ( int c=0;c<f->GateCount;c++ ) if ( f->FieldGate[c].lpsField!=o ) {
			int dx=(x>>FLOATNS)-f->FieldGate[c].x, dz=(z>>FLOATNS)-f->FieldGate[c].z;
			if ( abs(dx)<16384 && abs(dz)<16384 && dx*dx+dz*dz<nd ) { nd=dx*dx+dz*dz; near_[k]=f->FieldGate[c].lpsField; }
		}
	}
	int w = PtGo_NextField();
	if ( w>=0 ) { if ( a!=&sField[w] && b!=&sField[w] ) SimLoadStage( &sField[w], StageField[lpCurPlayer->OnStageField] ); return; }
	if ( !near_[0]==!near_[1] ) return;
	if ( near_[0] ) SimLoadStage( near_[0], a ); else SimLoadStage( near_[1], b );
}
static smCHAR *Me; static smPAT3D *Pat; static smMOTIONINFO Mot;
static int Dbg=3; static int PH; static int Falls, MaxFall;
static void SimMove( int step )		// smCHAR::MoveAngle2
{
	smCHAR *c = Me; POINT3D P, M; int x,y,z,he=0,hy, L[2];
	P.x=x=c->pX; P.y=y=c->pY; P.z=z=c->pZ;
	int old = c->OnStageField; c->OnStageField = -1;
	if ( step==0 || PH<y ) {
		if ( smGameStage[0] ) { he = smGameStage[0]->GetFloorHeight( x,y,z,c->Pattern->SizeHeight ); c->OnStageField = 0; }
		if ( smGameStage[1] ) { hy = smGameStage[1]->GetFloorHeight( x,y,z,c->Pattern->SizeHeight ); if ( he<hy ) { he=hy; c->OnStageField=1; } }
		if ( he!=CLIP_OUT ) y=he; else y=-80*fONE;
		if ( c->pY-y>8*fONE ) { PH=y; c->pY-=8*fONE; } else { c->pY=y; PH=y; }
		return;
	}
	L[0]=L[1]=0;
	if ( smGameStage[0] && (L[0]=smGameStage[0]->CheckNextMove( &P,&c->Angle,&M,step,c->Pattern->SizeWidth,c->Pattern->SizeHeight,0 ))>0 )
		if ( StageField[0]->LimitLevel<=c->smCharInfo.Level ) { c->OnStageField=0; he=M.y; x=M.x;y=M.y;z=M.z; }
	if ( c->OnStageField!=0 ) he=CLIP_OUT;
	if ( smGameStage[1] && (L[1]=smGameStage[1]->CheckNextMove( &P,&c->Angle,&M,step,c->Pattern->SizeWidth,c->Pattern->SizeHeight,0 )>0) )
		if ( StageField[1]->LimitLevel<=c->smCharInfo.Level ) {
			if ( L[0] && abs(he-M.y)<fONE*8 ) { if ( L[0]>L[1] ) { x=M.x;y=M.y;z=M.z; c->OnStageField=1; } }
			else if ( he<M.y ) { x=M.x;y=M.y;z=M.z; c->OnStageField=1; }
		}
	if(Dbg){Dbg--;printf("  mv step=%d L=%d,%d P=%d,%d,%d x=%d y=%d z=%d A=%d,%d,%d\n",step,L[0],L[1],P.x,P.y,P.z,x,y,z,c->Angle.x,c->Angle.y,c->Angle.z);}
	c->pX=x; c->pZ=z;
	if ( c->pY-y>8*fONE ) { if ( c->pY-y>32*fONE ) { Falls++; if ( (c->pY-y)/fONE>MaxFall ) MaxFall=(c->pY-y)/fONE; } PH=y; c->pY-=8*fONE; } else { c->pY=y; PH=y; }
	if ( c->OnStageField<0 ) c->OnStageField=old;
}
extern DWORD dwWarpDelayTime;
static DWORD SimWarpT;

static int SimWarps()		// CheckWarpGate
{
	smCHAR *c=Me; if ( c->OnStageField<0 || SimWarpT+3000>dwPlayTime ) return 0;
	sFIELD *f = StageField[c->OnStageField];
	for ( int i=0;i<f->WarpGateCount;i++ ) {
		sWARPGATE *w=&f->WarpGate[i]; if ( w->SpecialEffect==2 || !w->OutGateCount || w->LimitLevel>c->smCharInfo.Level ) continue;
		int dx=(w->x-c->pX)>>FLOATNS, dz=(w->z-c->pZ)>>FLOATNS, dy=w->y?abs(c->pY-w->y):0, s=w->size>>FLOATNS;
		if ( abs(dx)<1024 && abs(dz)<1024 && dx*dx+dz*dz<s*s && dy<w->height ) {
			int r=rand()%w->OutGateCount;
			SimLoadStage( w->OutGate[r].lpsField, f );
			c->pX=w->OutGate[r].x; c->pY=w->OutGate[r].y; c->pZ=w->OutGate[r].z; if ( c->pY==0 ) { c->pY=smGameStage[0]?smGameStage[0]->GetHeight( c->pX,c->pZ ):0; if ( smGameStage[1] ) { int sy=smGameStage[1]->GetHeight( c->pX,c->pZ ); if ( c->pY<sy ) c->pY=sy; } } c->pY-=2*fONE; PH=c->pY; c->MoveFlag=0;
			c->OnStageField = 0;
			if ( smGameStage[0]->GetFloorHeight( c->pX,c->pY,c->pZ,c->Pattern->SizeHeight )==CLIP_OUT && smGameStage[1] ) c->OnStageField=1;
			SimWarpT=dwPlayTime; return 1;
		}
	}
	return 0;
}
extern int GameMode;
int InitField(); void initSinCos();
extern "C" EMSCRIPTEN_KEEPALIVE void SimInit()
{
	initSinCos(); InitField();
	Me = new smCHAR; Pat = new smPAT3D; memset( &Mot,0,sizeof Mot );
	Pat->SizeWidth = 9*fONE; Pat->SizeHeight = 42*fONE;	// overwritten by SimSize
	Me->Pattern = Pat; Me->MotionInfo = &Mot; Mot.State = CHRMOTION_STATE_RUN;
	Me->smCharInfo.Level = 200; Me->MoveSpeed = 250; Me->Flag = 1;
	lpCurPlayer = Me; GameMode = 2; dwPlayTime = 100000; AtlasTowns = 0;
	sinChar = &Me->smCharInfo; SimWarpT = 0;
	for ( int i=0;i<FIELD_MAX;i++ ) { if ( sField[i].szName[0] ) { printf( "F %d %s st=%x lim=%d/%d c=%d,%d |", i, sField[i].szName, sField[i].State, sField[i].LimitLevel, FieldLimitLevel_Table[i], sField[i].cX, sField[i].cZ );
		for ( int g=0;g<sField[i].GateCount;g++ ) printf( " G%d(%d,%d)", (int)(sField[i].FieldGate[g].lpsField-sField), sField[i].FieldGate[g].x, sField[i].FieldGate[g].z );
		for ( int g=0;g<sField[i].WarpGateCount;g++ ) { sWARPGATE *w=&sField[i].WarpGate[g]; printf( " W%d(%d,%d,%d;%d)", w->OutGateCount?(int)(w->OutGate[0].lpsField-sField):-1, w->x>>8, w->z>>8, w->y>>8, w->SpecialEffect ); }
		for ( int g=0;g<sField[i].StartPointCnt;g++ ) printf( " S(%d,%d)", sField[i].StartPoint[g].x, sField[i].StartPoint[g].y );
		printf( "\n" ); } }
}
extern "C" EMSCRIPTEN_KEEPALIVE void SimSpeed( int s , int w , int h ) { Me->MoveSpeed=s; if ( w ) { Pat->SizeWidth=w; Pat->SizeHeight=h; } }
// put on field f at x,z (map units); 0 = no ground
extern "C" EMSCRIPTEN_KEEPALIVE int SimPut( int f , int x , int z , int yref )
{
	StageField[0]=StageField[1]=0; smGameStage[0]=smGameStage[1]=0;
	if ( !SimLoadStage( &sField[f], 0 ) ) return 0;
	int y;
	if ( yref!=-99999 ) y = smGameStage[0]->GetFloorHeight( x*fONE, yref*fONE, z*fONE, Pat->SizeHeight );
	else y = smGameStage[0]->GetHeight( x*fONE, z*fONE );
	if ( y==CLIP_OUT || y<=-200*fONE ) return 0;
	Me->Angle.x=Me->Angle.y=Me->Angle.z=0; Me->pX=x*fONE; Me->pY=y; Me->pZ=z*fONE; PH=y; Me->OnStageField=0; GoTarget=-1; Falls=MaxFall=0;
	return 1;
}
static int GoRes; // from GoReport through Module.ptGoToChanged
static double Budget=1;
// walks to field t (point if px!=-1). prints; returns 1 arrived
static int LiveStep=0, Every=1; extern "C" EMSCRIPTEN_KEEPALIVE void SimLive( int st, int ev ) { LiveStep=st; Every=ev; }
extern "C" EMSCRIPTEN_KEEPALIVE int SimGo( int t , int hasP , int px , int pz , int maxSec , int verbose )
{
	DWORD t0=dwPlayTime; int f0=CurFieldIdx();
	int r = hasP ? PtWeb_GoToPoint( t,px,pz,0 ) : PtWeb_GoToField( t,0 );
	int x0=Me->pX>>8, z0=Me->pZ>>8;
	if ( r<0 ) { printf( "R noroute %d from=%d to=%d\n", r, f0, t ); return 0; }
	int last=-1, still=0, idle=0, jams=0, pj=0, wx=0,wz=0; const char *res="arrived"; double real=NowMs();
	int lx=Me->pX, lz=Me->pZ; DWORD lastv=0;
	for ( int fr=0; GoTarget>=0; fr++ ) {
		dwPlayTime += 14;
		if ( (fr&63)==0 ) SimFieldMain( Me->pX, Me->pZ );
		if ( fr%Every==0 ) GoTo_Frame();
		if ( GoTarget<0 ) break;
		if ( GoTripOnly ) { res="TRIP(stuck)"; GoStop("x"); break; }
		if ( GoKind==GO_TRIP && GoLeg ) { res="TRIP"; GoStop("x"); break; }
		if ( PH<Me->pY ) SimMove( 0 );
		else if ( Me->MoveFlag ) SimMove( LiveStep?LiveStep:( Me->MoveSpeed*460 )>>8 ); else still++;
		SimWarps();
		if ( Me->pX==lx && Me->pZ==lz ) idle++; lx=Me->pX; lz=Me->pZ;
		if ( GoJams>pj ) jams++; pj=GoJams;
		int f=CurFieldIdx();
		if ( verbose && ( f!=last || dwPlayTime-lastv>(DWORD)verbose ) ) { printf( "  t=%d f=%d (%d,%d,%d) next=%d kind=%d how=%d st=%d try=%d nodes=%d rep=%d path=%d/%d left=%d jams=%d shut=%d slots=%d,%d on=%d\n", (int)(dwPlayTime-t0)/1000, f, Me->pX>>8,Me->pY>>8,Me->pZ>>8, GoNextField,GoKind,GoHowNow,Cam_State(),CamTryN,CamExpanded,CamRepairs,(int)CamPathI,(int)CamPath.size(),Cam_Left(),GoJams,GoShutN, StageField[0]?(int)(StageField[0]-sField):-1, StageField[1]?(int)(StageField[1]-sField):-1, Me->OnStageField ); lastv=dwPlayTime; }
		last=f;
		if ( dwPlayTime-t0>(DWORD)maxSec*1000 ) { res="TIMEOUT"; GoStop("x"); break; }
	}
	int f=CurFieldIdx();
	int ok = f==t && !strcmp(res,"arrived");
	if ( ok && hasP ) { int dx=px-(Me->pX>>8), dz=pz-(Me->pZ>>8); if ( abs(dx)>230||abs(dz)>230 ) ok=0; }
	printf( "R %s from=%d(%d,%d) to=%d end=%d(%d,%d,%d) sec=%d idle=%d jams=%d falls=%d/%d real=%dms shut=%d\n", ok?"OK":(strcmp(res,"arrived")?res:"STOPPED"), f0,x0,z0, t, f, Me->pX>>8,Me->pZ>>8,Me->pY>>8, (int)(dwPlayTime-t0)/1000, idle*14/1000, jams, Falls, MaxFall, (int)(NowMs()-real), GoShutN );
	return ok;
}

extern "C" EMSCRIPTEN_KEEPALIVE int SimSizes( char *f )
{
	smPAT3D *p = smASE_Read( f , 0 ); if ( !p ) return 0;
	printf( "Z %s %d %d\n", f, p->SizeWidth, p->SizeHeight ); return 1;
}
extern "C" EMSCRIPTEN_KEEPALIVE int SimFloors( int f , int x , int z )
{
	smSTAGE3D *s=Get(f); int y=5000*fONE,n=0,last=0; printf( "Y %d,%d:", x,z );
	while ( n<9 ) { int h=s->GetFloorHeight( x*fONE,y,z*fONE,42*fONE ); if ( h==CLIP_OUT ) break; printf( " %d", h/fONE ); y=h-11*fONE; n++; }
	printf( "\n" ); return n;
}
extern "C" EMSCRIPTEN_KEEPALIVE void SimProbe()
{
	for ( int d=128; d<=2048; d+=128 ) { printf( "P %d:", d ); for ( int a=0;a<4096;a+=512 ) { POINT3D P,A,M; P.x=Me->pX;P.y=Me->pY;P.z=Me->pZ;A.x=A.z=0;A.y=a; int r=smGameStage[0]->CheckNextMove(&P,&A,&M,d,Pat->SizeWidth,Pat->SizeHeight,0); printf(" %d(%d)",r,r?(M.y-P.y):0); } printf("\n"); }
}
extern "C" EMSCRIPTEN_KEEPALIVE void SimProbe2()
{
	for ( int a=0;a<4096;a+=256 ) { int x=Me->pX,y=Me->pY,z=Me->pZ,n=0; Me->Angle.y=a; for ( ;n<4000;n++ ) { int ox=Me->pX,oz=Me->pZ; SimMove(449); if ( ox==Me->pX&&oz==Me->pZ ) break; } printf("a%d n=%d (%d,%d,%d)\n",a,n,Me->pX>>8,Me->pY>>8,Me->pZ>>8); Me->pX=x;Me->pY=y;PH=y;Me->pZ=z; }
}

extern "C" EMSCRIPTEN_KEEPALIVE int SimDiff( int f , int n , int seed )
{
	// Cam's StageMove against the game's CheckNextMove
	srand( seed ); int bad=0, hits=0; double ta=0,tb=0;
	StageField[0]=StageField[1]=0; smGameStage[0]=smGameStage[1]=0; SimLoadStage( &sField[f],0 ); StageSync();
	smSTAGE3D *s=smGameStage[0]; if ( !s ) return -1;
	POINT3D P={0,0,0}; int have=0;
	for ( int i=0;i<n;i++ ) {
		if ( !have || rand()%200==0 ) {
			smSTAGE_VERTEX *v=&s->Vertex[((rand()<<15)^rand())%s->nVertex]; P.x=v->x+rand()%9000-4500; P.z=v->z+rand()%9000-4500; P.y=v->y+rand()%8000;
			int y=s->GetFloorHeight( P.x,P.y,P.z,Pat->SizeHeight ); if ( y==CLIP_OUT ) { have=0; continue; } P.y=y; have=1; }
		POINT3D A={0,rand()&4095,0}, M={0,0,0}, N={0,0,0}; int d = i&1 ? 449+rand()%600 : 2048;
		int a = s->CheckNextMove( &P,&A,&M,d,Pat->SizeWidth,Pat->SizeHeight,0 );
		int b = StageMove( 0,&P,A.y,d,Pat->SizeWidth,Pat->SizeHeight,&N,3 );
		if ( a!=b || ( a && ( M.x!=N.x||M.y!=N.y||M.z!=N.z ) ) ) { if ( bad++<3 ) printf( "DIFF f=%d a=%d b=%d P=%d,%d,%d ang=%d d=%d M=%d,%d,%d N=%d,%d,%d\n", f,a,b,P.x,P.y,P.z,A.y,d,M.x,M.y,M.z,N.x,N.y,N.z ); }
		if ( a ) { hits++; P=M; }
	}
	POINT3D M,A={0,0,0}; if ( have ) { double t=NowMs(); for ( int i=0;i<3000;i++ ) { A.y=(i*77)&4095; s->CheckNextMove( &P,&A,&M,2048,Pat->SizeWidth,Pat->SizeHeight,0 ); } ta=NowMs()-t; t=NowMs(); for ( int i=0;i<3000;i++ ) StageMove( 0,&P,(i*77)&4095,2048,Pat->SizeWidth,Pat->SizeHeight,&M,3 ); tb=NowMs()-t; }
	printf( "D %d n=%d moves=%d bad=%d old=%.2fus new=%.2fus\n", f,n,hits,bad,ta/3,tb/3 );
	return bad;
}
extern "C" EMSCRIPTEN_KEEPALIVE void SimWhy( int f,int x,int y,int z,int ang,int d )
{
	StageField[0]=StageField[1]=0; smGameStage[0]=smGameStage[1]=0; SimLoadStage( &sField[f],0 ); StageSync();
	smSTAGE3D *p=smGameStage[0]; POINT3D P={x,y,z},ep; smLINE3D L[4]; TLines( &P,ang,d,Pat->SizeWidth,Pat->SizeHeight,L,&ep );
	int ax=((x-fONE*64)>>14)&255, az=((z-fONE*64)>>14)&255;
	std::vector<sCAM_FACE>&v=AreaOf(0,x,z); printf("Y ep=%d,%d,%d kept=%d\n",ep.x,ep.y,ep.z,(int)v.size());
	for(int i=0;i<4;i++){ smAREA_INDEX*a=p->StageArea[(ax+(i>>1))&255][(az+(i&1))&255]; if(!a)continue; for(int k=1;k<=(int)a[0];k++){ smSTAGE_FACE*q=&p->Face[a[k]]; smMATERIAL*m=&p->smMaterial[q->Vertex[3]]; int solid=!!(m->MeshState&SMMAT_STAT_CHECK_FACE);
		int h=p->GetPolyHeight(q,ep.x,ep.z), im=solid?p->GetTriangleImact(q,L,4):0; if(h!=CLIP_OUT||im){ printf("Y face %d solid=%d h=%d imp=%d tr=%f ms=%x",(int)a[k],solid,h,im,m->Transparency,m->MeshState); for(int c=0;c<3;c++) printf(" (%d,%d,%d)",p->Vertex[q->Vertex[c]].x,p->Vertex[q->Vertex[c]].y,p->Vertex[q->Vertex[c]].z);
			for(int c=0;c<4;c++) printf(" [%d %d]",p->GetPlaneProduct(q,&L[c].sp),p->GetPlaneProduct(q,&L[c].ep)); printf(" n=%d,%d,%d\n",q->VectNormal[0],q->VectNormal[1],q->VectNormal[2]); } } }
}
extern "C" EMSCRIPTEN_KEEPALIVE void SimGrid( int a,int b,int x,int z,int y,int st,int n )
{
	StageField[0]=StageField[1]=0; smGameStage[0]=smGameStage[1]=0; SimLoadStage( &sField[a],0 ); SimLoadStage( &sField[b],&sField[a] ); StageSync();
	for ( int r=n;r>=-n;r-- ) { char L[400]; int k=0; for ( int c=-n;c<=n;c++ ) { int X=(x+c*st)*256,Z=(z+r*st)*256; int p=Floor(0,X,y*256,Z), q=Floor(1,X,y*256,Z); L[k++]= p==CLIP_OUT&&q==CLIP_OUT?' ':p==CLIP_OUT?'n':q==CLIP_OUT?'o':abs(p-q)<8*256?'=':p>q?'O':'N'; } L[k]=0; printf("%6d |%s|\n",z+r*st,L); }
}
extern "C" EMSCRIPTEN_KEEPALIVE void SimWalk( int a,int b,int x,int z,int y,int ang,int step,int n )
{
	StageField[0]=StageField[1]=0; smGameStage[0]=smGameStage[1]=0; SimLoadStage( &sField[a],0 ); SimLoadStage( &sField[b],&sField[a] ); StageSync();
	int w=Pat->SizeWidth,h=Pat->SizeHeight; POINT3D P={x*256,y*256,z*256}; int st=0;
	for ( int i=0;i<n;i++ ) { POINT3D M={0,0,0},N={0,0,0},E; int p=StageMove(0,&P,ang,step,w,h,&M,3),q=StageMove(1,&P,ang,step,w,h,&N,3); int r=Cam_Move(&P,ang,step,&E,&st,3);
		printf("W %d,%d,%d | 0:%d y%d | 1:%d y%d | r%d st%d\n",P.x>>8,P.y>>8,P.z>>8,p,M.y>>8,q,N.y>>8,r,st); if(!r) break; P=E; }
}
