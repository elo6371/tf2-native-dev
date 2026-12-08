
import numpy as np, math
from PIL import Image
W,H=1264,681
FWD=np.array([-0.172109,0.975163,0.139412]); VFOV=math.radians(73.7398); ASPECT=1264.0/681.0
PIN=1.0-1e-6; HE=40.0; HFLIP=1
basis=[(1,0,0, 0,0,-1, 0,-1,0),(-1,0,0, 0,0,1, 0,-1,0),
       (0,1,0, 1,0,0, 0,0,1),(0,-1,0, 1,0,0, 0,0,-1),
       (0,0,1, 1,0,0, 0,-1,0),(0,0,-1,-1,0,0, 0,-1,0)]
corners=[(0,0),(1,0),(1,1),(0,1)]; order=[0,1,2,0,2,3]
verts=[]; tris=[]
for f,(dx,dy,dz,ux,uy,uz,vx,vy,vz) in enumerate(basis):
    base=len(verts)
    for ci in order:
        su,sv=corners[ci]; a=2*su-1; b=2*sv-1
        verts.append([HE*(dx+a*ux+b*vx),HE*(dy+a*uy+b*vy),HE*(dz+a*uz+b*vz)])
    for t in range(2): tris.append((f,base+3*t,base+3*t+1,base+3*t+2))
verts=np.array(verts,float)
z=FWD/np.linalg.norm(FWD); up=np.array([0.,0,1.])
x=np.cross(up,z); x/=np.linalg.norm(x); y=np.cross(z,x)
R=np.stack([x,y,z]); view=verts@R.T
f_=1.0/math.tan(VFOV/2.0); sx=(-1.0 if HFLIP else 1.0)*f_/ASPECT
posmap=np.full((H,W,3),np.nan)
def clip_poly(poly):
    out=poly
    for axis,sign in ((0,1),(0,-1),(1,1),(1,-1),(3,1)):
        if len(out)==0: return out
        inp=out; out=[]
        def d(v): return -v[3] if axis==3 else sign*v[axis]-v[3]
        for i in range(len(inp)):
            a=inp[i]; b=inp[(i+1)%len(inp)]
            da=d(a); db=d(b)
            if da<=0: out.append(a)
            if (da<=0)!=(db<=0):
                t=da/(da-db); out.append(a+(b-a)*t)
    return np.array(out)
for (face,i0,i1,i2) in tris:
    ids=[i0,i1,i2]
    rows=[]
    for i in ids:
        p=view[i]; q=verts[i]
        rows.append([p[0]*sx,p[1]*f_,PIN*p[2],p[2], q[0],q[1],q[2]])
    cp=clip_poly(np.array(rows,float))
    if len(cp)<3: continue
    ndc=cp[:,:2]/cp[:,3:4]
    xs=(ndc[:,0]*0.5+0.5)*W; ys=(0.5-ndc[:,1]*0.5)*H
    for k in range(1,len(cp)-1):
        idx=[0,k,k+1]
        X=xs[idx]; Y=ys[idx]
        minx=max(0,int(math.floor(X.min()))); maxx=min(W-1,int(math.ceil(X.max())))
        miny=max(0,int(math.floor(Y.min()))); maxy=min(H-1,int(math.ceil(Y.max())))
        if maxx<minx or maxy<miny: continue
        PX,PY=np.meshgrid(np.arange(minx,maxx+1)+0.5,np.arange(miny,maxy+1)+0.5)
        den=(Y[1]-Y[2])*(X[0]-X[2])+(X[2]-X[1])*(Y[0]-Y[2])
        if abs(den)<1e-12: continue
        l0=((Y[1]-Y[2])*(PX-X[2])+(X[2]-X[1])*(PY-Y[2]))/den
        l1=((Y[2]-Y[0])*(PX-X[2])+(X[0]-X[2])*(PY-Y[2]))/den
        l2=1.0-l0-l1
        inside=(l0>=-1e-9)&(l1>=-1e-9)&(l2>=-1e-9)
        if not inside.any(): continue
        w=cp[idx,3]; iw=1.0/w
        a0=l0*iw[0]; a1=l1*iw[1]; a2=l2*iw[2]; s=a0+a1+a2
        for c in range(3):
            Pc=cp[idx,4+c]
            val=(a0*Pc[0]+a1*Pc[1]+a2*Pc[2])/s
            posmap[miny:maxy+1,minx:maxx+1,c][inside]=val[inside]
np.save('D:/tmp-r3-sky-gap/skyposmap.npy',posmap)
Image.fromarray(np.dstack([np.clip((posmap[:,:,0]+40)/80*255,0,255),np.clip((posmap[:,:,1]+40)/80*255,0,255),np.clip((posmap[:,:,2]+40)/80*255,0,255)]).astype(np.uint8)).save('D:/tmp-r3-sky-gap/skyposmap.png')
print('nan px',int(np.isnan(posmap[:,:,0]).sum()))
# sample faces
tex={}
for f in ['rt','lf','bk','ft','up','dn']:
    a=np.array(Image.open('D:/tmp-r3-sky-gap/skytex/%s.png'%f).convert('RGB'))
    h,w,_=a.shape
    side=512
    idx_y=(np.arange(side)*h//side).clip(0,h-1); idx_x=(np.arange(side)*w//side).clip(0,w-1)
    tex[f]=a[np.ix_(idx_y,idx_x)].astype(float)
def cpu_face(x,y,z):
    ax,ay,az=abs(x),abs(y),abs(z); major=max(ax,ay,az)
    if major<=0: return None
    if ax>=ay and ax>=az:
        face=0 if x>0 else 1; sc=(-z if face==0 else z); tc=-y
    elif ay>=az:
        face=2 if y>0 else 3; sc=x; tc=(z if face==2 else -z)
    else:
        face=4 if z>0 else 5; sc=(x if face==4 else -x); tc=-y
    u=(sc/major+1.0)*0.5; v=(1.0-tc/major)*0.5
    return face,u,v
names=['rt','lf','bk','ft','up','dn']
out=np.zeros((H,W,3),float); out[:,:]=np.nan
m=~np.isnan(posmap[:,:,0])
ys_,xs_=np.nonzero(m)
P=posmap[ys_,xs_]
res=np.empty((len(P),3),int)
for i in range(0,len(P),200000):
    chunk=P[i:i+200000]
    for j,(xx,yy,zz) in enumerate(chunk):
        fcc=cpu_face(xx,yy,zz)
        if fcc is None: res[i+j]=[0,0,0]; continue
        face,u,v=fcc
        t=tex[names[face]]; sh=t.shape[0]
        fx=(u*sh-0.5); fy=(v*sh-0.5)
        x0=math.floor(fx); y0=math.floor(fy); tx=fx-x0; ty=fy-y0
        x0i,y0i=int(x0)%sh,int(y0)%sh; x1i,y1i=int(x0+1)%sh,int(y0+1)%sh
        c=(t[y0i,x0i]*(1-tx)*(1-ty)+t[y0i,x1i]*tx*(1-ty)+t[y1i,x0i]*(1-tx)*ty+t[y1i,x1i]*tx*ty)
        res[i+j]=c.astype(int)
out[ys_,xs_]=res
np.save('D:/tmp-r3-sky-gap/pred_sky.npy',out)
Image.fromarray(out.astype(np.uint8)).save('D:/tmp-r3-sky-gap/pred_sky.png')
ob=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
print('== screen-point table (pred vs obs) ==')
for (xx,yy) in [(100,50),(150,150),(200,50),(250,100),(250,250),(300,100),(300,300),(330,200),(400,100),(500,100),(600,200),(800,100),(1100,100),(1230,50)]:
    fcc=cpu_face(*posmap[yy,xx])
    if fcc is None: print(xx,yy,'nopos'); continue
    face,u,v=fcc
    print('(%4d,%3d) P=(%7.2f,%7.2f,%7.2f) face=%d %s u=%.3f v=%.3f pred=%s obs=%s'%(xx,yy,*posmap[yy,xx],face,names[face],u,v,tuple(out[yy,xx].astype(int)),tuple(ob[yy,xx])))
