
import numpy as np, math
from PIL import Image
H,W=681,1264
posmap=np.load('D:/tmp-r3-sky-gap/skyposmap.npy')
tex={}
for f in ['rt','lf','bk','ft','up','dn']:
    a=np.array(Image.open('D:/tmp-r3-sky-gap/skytex/%s.png'%f).convert('RGB'))
    h,w,_=a.shape; side=512
    iy=(np.arange(side)*h//side).clip(0,h-1); ix=(np.arange(side)*w//side).clip(0,w-1)
    tex[f]=a[np.ix_(iy,ix)].astype(float)
names=['rt','lf','bk','ft','up','dn']
def dirs(x,y,z,mode):
    ax,ay,az=abs(x),abs(y),abs(z); ma=max(ax,ay,az)
    if ma<=0: return None
    if ax>=ay and ax>=az:
        face=0 if x>0 else 1; sc=(-z if face==0 else z); tc=-y
    elif ay>=az:
        face=2 if y>0 else 3; sc=x; tc=(z if face==2 else -z)
    else:
        face=4 if z>0 else 5; sc=(x if face==4 else -x); tc=-y
    if mode=='cpu':
        u=(sc/ma+1.0)*0.5; v=(1.0-tc/ma)*0.5
    else:
        u=(sc/ma+1.0)*0.5; v=(tc/ma+1.0)*0.5
    return face,u,v
def sample(P,mode):
    out=np.zeros((len(P),3),float)
    for i in range(len(P)):
        d=dirs(P[i,0],P[i,1],P[i,2],mode)
        if d is None: continue
        face,u,v=d; t=tex[names[face]]; sh=t.shape[0]
        fx=u*sh-0.5; fy=v*sh-0.5
        x0=math.floor(fx); y0=math.floor(fy); tx=fx-x0; ty=fy-y0
        x0i,y0i=int(x0)%sh,int(y0)%sh; x1i,y1i=int(x0+1)%sh,int(y0+1)%sh
        out[i]=(t[y0i,x0i]*(1-tx)*(1-ty)+t[y0i,x1i]*tx*(1-ty)+t[y1i,x0i]*(1-tx)*ty+t[y1i,x1i]*tx*ty)
    return out
m=~np.isnan(posmap[:,:,0]); ys_,xs_=np.nonzero(m); P=posmap[m]
base=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
nosky=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/nosky.bmp').convert('RGB')).astype(int)
sky=(np.abs(base-nosky).max(axis=2)>8)
print('sky mask px',int(sky.sum()))
res={}
for mode in ('cpu','d3d'):
    pr=sample(P,mode); img=np.full((H,W,3),np.nan); img[ys_,xs_]=pr
    res[mode]=img
    Image.fromarray(np.nan_to_num(img).astype(np.uint8)).save('D:/tmp-r3-sky-gap/pred_sky_%s.png'%mode)
    sel=sky[ys_,xs_]
    d=np.abs(pr[sel]-base[ys_,xs_][sel])
    print(mode,'MAD over sky px',d.mean().round(2),'median',np.median(d).round(2),'| frac within 8:',round(float((d.max(axis=1)<=8).mean()),4))
# per-region table for both
print('== region table ==')
regions={'left':(0,345,0,360),'mid':(345,900,0,360),'right':(900,1264,0,300)}
for nm,(x0,x1,y0,y1) in regions.items():
    sub=sky[y0:y1,x0:x1]
    for mode in ('cpu','d3d'):
        img=res[mode][y0:y1,x0:x1]
        ok=sub&(~np.isnan(img[:,:,0]))
        d=np.abs(img[ok]-base[y0:y1,x0:x1][ok])
        print('%-5s %-3s n=%6d MAD=%6.2f within8=%.3f predmean=%s obsmean=%s'%(nm,mode,int(ok.sum()),d.mean(),float((d.max(axis=1)<=8).mean()),img[ok].mean(axis=0).round(1),base[y0:y1,x0:x1][ok].mean(axis=0).round(1)))
