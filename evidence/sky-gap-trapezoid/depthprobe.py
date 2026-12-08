
import numpy as np
from PIL import Image
def readpgm(p):
    with open(p,'rb') as f:
        assert f.readline().strip()==b'P5'
        line=f.readline()
        while line.startswith(b'#'): line=f.readline()
        w,h=map(int,line.split()); mx=int(f.readline())
        return np.frombuffer(f.read(w*h),dtype=np.uint8).reshape(h,w)
d=readpgm('D:/tmp-r3-sky-gap/leadpose/base-pass-7-30-world-done.pgm')
print('depth shape',d.shape,'min',d.min(),'max',d.max(),'pct==255 %.2f%%'%(100.0*(d==255).mean()))
pts=[(250,200),(300,100),(320,300),(280,120),(600,200),(400,60),(1200,300),(500,400)]
for (x,y) in pts: print('  (%4d,%3d) depth=%d'%(x,y,d[y,x]))
# depth histogram inside the cool band x 210..345 y 60..340
band=d[60:340,210:346]
print('cool band: ==255 %.2f%%'%(100.0*(band==255).mean()),'hist top:',
      np.unique(band,return_counts=True)[0][np.argsort(-np.unique(band,return_counts=True)[1])][:8],
      np.sort(np.unique(band,return_counts=True)[1])[::-1][:8])
warm=d[60:340,400:900]
print('warm band: ==255 %.2f%%'%(100.0*(warm==255).mean()))
im=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
cool=np.all(np.abs(im-np.array([90,92,137]))<=3,axis=2)
print('cool-colour px',int(cool.sum()),'of which depth==255 %.2f%%'%(100.0*(d[cool]==255).mean()))
ys,xs=np.nonzero(cool); print('cool-colour bbox x',xs.min(),xs.max(),'y',ys.min(),ys.max())
