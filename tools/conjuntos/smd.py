import struct,os,io,numpy as np
from PIL import Image
def cs(b): return b.split(b'\0')[0].decode('latin1')
def load(p):
    d=open(p,'rb').read()
    no,nm,mp,op,_=struct.unpack_from('<5i',d,24)
    objs=[(cs(d[556+40*i:588+40*i]),*struct.unpack_from('<2i',d,588+40*i)) for i in range(no)]
    mats=[]
    if nm:
        o=mp; cnt=struct.unpack_from('<I',d,o+8)[0]; o+=88
        for i in range(cnt):
            use,tc=struct.unpack_from('<2I',d,o); an=struct.unpack_from('<I',d,o+304)[0]
            blend=struct.unpack_from('<I',d,o+116)[0]; op2=struct.unpack_from('<I',d,o+108)[0]; o+=320; t=[]
            if use:
                L=struct.unpack_from('<i',d,o)[0]; s=d[o+4:o+4+L]; o+=4+L
                t=[x.decode('latin1') for x in s.split(b'\0')]
                t=[t[2*k] for k in range((tc or an)) if 2*k<len(t)]
            mats.append((use,t,blend,op2))
    out=[]
    for n,L,o in objs:
        nv,nf,nt=struct.unpack_from('<3i',d,o+84); rc,pc,sc=struct.unpack_from('<3i',d,o+684)
        tm=np.frombuffer(d,'<i4',16,o+240).reshape(4,4)/256.; phys=struct.unpack_from('<I',d,o+16)[0]
        q=o+2236
        v=np.frombuffer(d,'<i4',6*nv,q).reshape(-1,6)[:,:3]/256.; q+=24*nv
        f=np.frombuffer(d,np.dtype([('v','<u2',4),('t','<f4',(3,2)),('l','<u4')]),nf,q); q+=36*nf
        tl=np.frombuffer(d,'<f4',8*nt,q).reshape(-1,8); li=((f['l'].astype(np.int64)-struct.unpack_from('<I',d,o+12)[0])//32)
        ok=(li>=0)&(li<nt); uv=np.zeros((nf,3,2)); uv[ok]=np.nan_to_num(np.stack([tl[li[ok],:3],tl[li[ok],3:6]],-1))
        q+=32*nt+20*rc+16*pc+16*sc+64*rc
        ph=[cs(d[q+32*i:q+32*i+32]) for i in range(nv)] if phys and nv else None
        out.append(dict(uv=uv,name=n,v=v,f=f,tm=tm,ph=ph,parent=cs(d[o+204:o+236])))
    return mats,out
class Tex:
    def __init__(s,dirs):
        s.dirs=dirs;s.idx={};s.c={}
    def find(s,name):
        base=name.replace('\\','/').split('/')[-1].lower()
        for d in s.dirs:
            if d not in s.idx: s.idx[d]={x.lower():os.path.join(d,x) for x in os.listdir(d)}
            if base in s.idx[d]: return s.idx[d][base]
            b=base.rsplit('.',1)[0]
            for e in('.tga','.bmp'):
                if b+e in s.idx[d]: return s.idx[d][b+e]
    def get(s,name):
        if name in s.c: return s.c[name]
        p=s.find(name); a=None
        if p:
            try: a=np.asarray(imload(p).convert('RGB').resize((256,256)))
            except Exception as e: a=None
        s.c[name]=a; return a
def fix(d):
    if d[:2]==b'G8':
        h=bytearray(d[:18]); h[0]=h[1]=0
        for i in range(2,18): h[i]=(h[i]-i*i)&255
        return bytes(h)+d[18:]
    if d[:2]==b'A8':
        h=bytearray(d[:14]); h[0]=0x42;h[1]=0x4d
        for i in range(2,14): h[i]=(h[i]-i*i)&255
        return bytes(h)+d[14:]
    return d
def imload(p):
    d=fix(open(p,'rb').read())
    if d[:2]==b'BM': return Image.open(io.BytesIO(d))
    return Image.open(io.BytesIO(d),formats=["PNG"] if d[:4]==b"\x89PNG" else ["TGA"])
def render(p,tex,W=180,H=260,yaw=0.4,bones=None,bg=70):
    mats,objs=load(p); T=[];C=[];U=[]
    for ob in objs:
        if not len(ob['f']): continue
        v=ob['v']
        if ob['ph'] and bones:
            I=np.eye(4); v=np.stack([ (np.append(x,1)@bones.get(n,I))[:3] for x,n in zip(v,ob['ph'])])
        elif bones is None or not ob['ph']:
            v=v@ob['tm'][:3,:3]+ob['tm'][3,:3] if not ob['ph'] else v
        idx=ob['f']['v'][:,:3].astype(int); T.append(v[idx]); C.append(ob['f']['v'][:,3]); U.append(ob['uv'])
    T=np.concatenate(T);C=np.concatenate(C)
    U2=[]
    F=np.concatenate(U); 
    # smFTPOINT t[3] : u,v each
    c,s=np.cos(yaw),np.sin(yaw); P=T.copy(); P[...,0]=T[...,0]*c-T[...,1]*s; P[...,1]=T[...,0]*s+T[...,1]*c
    x,y,z=P[...,0],P[...,2],P[...,1]
    mn=(x.min(),y.min());mx=(x.max(),y.max()); sc=min((W-6)/(mx[0]-mn[0]+1e-6),(H-6)/(mx[1]-mn[1]+1e-6))
    X=(x-(mn[0]+mx[0])/2)*sc+W/2; Y=H/2-(y-(mn[1]+mx[1])/2)*sc
    img=np.full((H,W,3),bg,np.uint8); zb=np.full((H,W),1e9)
    n=np.cross(P[:,1]-P[:,0],P[:,2]-P[:,0]); n/=np.linalg.norm(n,axis=1,keepdims=True)+1e-9
    for i in range(len(P)):
        xs,ys,zs=X[i],Y[i],z[i]
        x0,x1=max(int(xs.min()),0),min(int(xs.max())+1,W-1); y0,y1=max(int(ys.min()),0),min(int(ys.max())+1,H-1)
        if x1<x0 or y1<y0: continue
        gy,gx=np.mgrid[y0:y1+1,x0:x1+1]; gx=gx+.0;gy=gy+.0
        d=(ys[1]-ys[2])*(xs[0]-xs[2])+(xs[2]-xs[1])*(ys[0]-ys[2])
        if abs(d)<1e-6: continue
        a=((ys[1]-ys[2])*(gx-xs[2])+(xs[2]-xs[1])*(gy-ys[2]))/d; b=((ys[2]-ys[0])*(gx-xs[2])+(xs[0]-xs[2])*(gy-ys[2]))/d; g=1-a-b
        m=(a>=-.01)&(b>=-.01)&(g>=-.01)
        if not m.any(): continue
        zz=a*zs[0]+b*zs[1]+g*zs[2]; sub=zb[y0:y1+1,x0:x1+1]; m&=zz<sub
        mt=mats[C[i]] if C[i]<len(mats) else (0,[],0,0); t=tex.get(mt[1][0]) if mt[1] else None
        if t is None: col=np.broadcast_to(np.array([255,0,255]),(*m.shape,3))
        else:
            uv=F[i]; u=a*uv[0,0]+b*uv[1,0]+g*uv[2,0]; w=a*uv[0,1]+b*uv[1,1]+g*uv[2,1]
            col=t[(np.floor(w*256).astype(int))%256,(np.floor(u*256).astype(int))%256]
        if t is not None: m=m&(col.sum(-1)>24)
        sh=.6+.4*abs(n[i,1]); sub[m]=zz[m]; img[y0:y1+1,x0:x1+1][m]=np.clip(col[m]*sh*1.25,0,255).astype(np.uint8)
    return Image.fromarray(img)
