
import numpy as np
from PIL import Image
im=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
A=np.all(im==np.array([89,91,137]),axis=2)
B=np.zeros(A.shape,bool)
for c in [(91,92,137),(90,92,137),(92,93,137),(92,93,136),(91,92,136)]:
    B |= np.all(im==np.array(c),axis=2)
print('A px',int(A.sum()),'B px',int(B.sum()),'overlap',int((A&B).sum()))
for nm,m in (('A',A),('B',B)):
    ys,xs=np.nonzero(m)
    print(nm,'bbox x',xs.min(),xs.max(),'y',ys.min(),ys.max())
    for y in range(0,681,80):
        row=np.nonzero(m[y])[0]
        if len(row)>8:
            # summarise runs
            runs=[]; s=row[0]; p=row[0]
            for v in row[1:]:
                if v!=p+1: runs.append((s,p)); s=v
                p=v
            runs.append((s,p))
            big=[r for r in runs if r[1]-r[0]>15]
            print('   y=%3d n=%4d runs>15px:'%(y,len(row)), big[:6])
img=np.zeros((681,1264,3),np.uint8); img[A]=[0,0,255]; img[B]=[255,0,0]
Image.fromarray(img).save('D:/tmp-r3-sky-gap/fieldsAB.png')
