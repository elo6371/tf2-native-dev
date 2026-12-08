
import numpy as np, math
from PIL import Image
posmap=np.load('D:/tmp-r3-sky-gap/skyposmap.npy')
base=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
A=np.all(base==np.array([89,91,137]),axis=2)
B=np.zeros(A.shape,bool)
for c in [(91,92,137),(90,92,137),(92,93,137),(92,93,136),(91,92,136)]:
    B|=np.all(base==np.array(c),axis=2)
mask=A|B
ys,xs=np.nonzero(mask)
P=posmap[ys,xs]
print('trap px',len(P),'frac of frame %.2f%%'%(100*len(P)/(1264*681)))
ax,ay,az=np.abs(P[:,0]),np.abs(P[:,1]),np.abs(P[:,2])
ma=np.maximum(np.maximum(ax,ay),az)
dom=np.argmax(np.stack([ax,ay,az],1),1)
face=np.where(dom==0,np.where(P[:,0]>0,0,1),np.where(dom==1,np.where(P[:,1]>0,2,3),np.where(P[:,2]>0,4,5)))
print('faces in trap:',{int(k):int((face==k).sum()) for k in np.unique(face)})
for k in np.unique(face):
    s=face==k
    if k==1:
        u=(P[s,2]/ma[s]+1)/2; v=(-P[s,1]/ma[s]+1)/2
    elif k==2:
        u=(P[s,0]/ma[s]+1)/2; v=(P[s,2]/ma[s]+1)/2
    else:
        continue
    print('face',int(k),'u[%.3f,%.3f] v[%.3f,%.3f]'%(u.min(),u.max(),v.min(),v.max()))
# elevation/azimuth of trap
el=np.degrees(np.arcsin(np.clip(P[:,2]/np.linalg.norm(P,axis=1),-1,1)))
print('trap elevation deg [%.1f, %.1f]'%(el.min(),el.max()))
# fraction of the up elevation band that would be needed: elevation of zenith face boundary = 45deg
# how much of frame is the lf face and what does its flat top-left cover
lf=face==1
print('lf px in trap',int(lf.sum()))
# u,v of lf over the whole visible lf slab (from facemap): use posmap all pixels with |x| dominant
m=~np.isnan(posmap[:,:,0])
Q=posmap[m]; axx=np.abs(Q[:,0]); ayy=np.abs(Q[:,1]); azz=np.abs(Q[:,2])
sel=(axx>=ayy)&(axx>=azz)
u=(Q[sel,2]/axx[sel]+1)/2; v=(-Q[sel,1]/axx[sel]+1)/2
print('whole lf slab: n=%d u[%.3f,%.3f] v[%.3f,%.3f]  frac v<0.25: %.3f'%(sel.sum(),u.min(),u.max(),v.min(),v.max(),float((v<0.25).mean())))
