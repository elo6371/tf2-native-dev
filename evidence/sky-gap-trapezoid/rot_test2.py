
import numpy as np, math
from PIL import Image
H,W=681,1264
posmap=np.load('D:/tmp-r3-sky-gap/skyposmap.npy')
raw={}
for f in ['rt','lf','bk','ft','up','dn']:
    a=np.array(Image.open('D:/tmp-r3-sky-gap/skytex/%s.png'%f).convert('RGB'))
    h,w,_=a.shape; side=512
    iy=(np.arange(side)*h//side).clip(0,h-1); ix=(np.arange(side)*w//side).clip(0,w-1)
    raw[f]=a[np.ix_(iy,ix)].astype(np.float64)
names=['rt','lf','bk','ft','up','dn']
base=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
m=~np.isnan(posmap[:,:,0]); ys_,xs_=np.nonzero(m); P=posmap[m]
ax,ay,az=np.abs(P[:,0]),np.abs(P[:,1]),np.abs(P[:,2])
ma=np.maximum(np.maximum(ax,ay),az)
dom=np.argmax(np.stack([ax,ay,az],1),1)
face=np.where(dom==0,np.where(P[:,0]>0,0,1),np.where(dom==1,np.where(P[:,1]>0,2,3),np.where(P[:,2]>0,4,5)))
U=np.zeros(len(P)); V=np.zeros(len(P))
for k in range(6):
    s=face==k
    if k in (0,1):
        U[s]=(np.where(k==0,-P[s,2],P[s,2])/ma[s]+1)/2; V[s]=(-P[s,1]/ma[s]+1)/2
    elif k in (2,3):
        U[s]=(P[s,0]/ma[s]+1)/2; V[s]=(np.where(k==2,P[s,2],-P[s,2])/ma[s]+1)/2
    else:
        U[s]=(np.where(k==4,P[s,0],-P[s,0])/ma[s]+1)/2; V[s]=(-P[s,1]/ma[s]+1)/2
def sample(texdict,shift=None):
    out=np.zeros((len(P),3))
    sh=512
    fxc=U*sh-0.5; fyc=V*sh-0.5
    x0=np.floor(fxc).astype(int); y0=np.floor(fyc).astype(int); tx=fxc-x0; ty=fyc-y0
    x0i=x0%sh; y0i=y0%sh; x1i=(x0+1)%sh; y1i=(y0+1)%sh
    for k in range(6):
        s=face==k
        if not s.any(): continue
        t=texdict[names[k]]
        c=(t[y0i[s],x0i[s]]*(1-tx[s])[:,None]*(1-ty[s])[:,None]
           +t[y0i[s],x1i[s]]*tx[s][:,None]*(1-ty[s])[:,None]
           +t[y1i[s],x0i[s]]*(1-tx[s])[:,None]*ty[s][:,None]
           +t[y1i[s],x1i[s]]*tx[s][:,None]*ty[s][:,None])
        out[s]=c
    return out
cur=sample(raw)
img=np.full((H,W,3),np.nan); img[ys_,xs_]=cur
print('== brightest pixels ==')
sums=base.sum(axis=2); flat=np.argsort(-sums.ravel())[:8]
for idx in flat:
    yy,xx=divmod(int(idx),W)
    i=np.flatnonzero((ys_==yy)&(xs_==xx))
    if len(i)==0: continue
    i=i[0]
    print('(%4d,%3d) obs=%s face=%d %s u=%.3f v=%.3f tex=%s'%(xx,yy,tuple(int(v) for v in base[yy,xx]),face[i],names[face[i]],U[i],V[i],tuple(int(v) for v in cur[i])))
for mode in ('orig','lfA','lfB','lfC'):
    td={k:v for k,v in raw.items()}
    if mode=='lfA': td['lf']=np.rot90(raw['lf'],1)
    if mode=='lfB': td['lf']=np.rot90(raw['lf'],3)
    if mode=='lfC': td['lf']=raw['lf'][::-1,::-1]
    c=sample(td); im=np.dstack([c[:,0].reshape(H,W)[:, :],c[:,1].reshape(H,W),c[:,2].reshape(H,W)])
    full=np.full((H,W,3),np.nan); full[ys_,xs_]=c
    Image.fromarray(np.nan_to_num(full).astype(np.uint8)).save('D:/tmp-r3-sky-gap/pred_%s.png'%mode)
    L=np.nanmean(full[:358,326:340],axis=1); R=np.nanmean(full[:358,352:366],axis=1)
    d=np.abs(L-R)
    ok=~np.isnan(d)
    print('%-4s seam jump %.1f  trap-region mean %s'%(mode,d[ok].mean(),np.nanmean(full[80:340,220:340],axis=(0,1)).round(1)))
