
import numpy as np
from PIL import Image
B=[(91,92,137),(90,92,137),(92,93,137),(92,93,136),(91,92,136)]
for f in ['rt','lf','bk','ft','up','dn']:
    im=Image.open('D:/tmp-r3-sky-gap/skytex/%s.png'%f)
    a=np.array(im.convert('RGB'))
    print('==',f,im.size,'unique',len(np.unique(a.reshape(-1,3),axis=0)))
    cols,cnt=np.unique(a.reshape(-1,3),axis=0,return_counts=True)
    order=np.argsort(-cnt)[:5]
    for i in order:
        print('   top %s n=%d (%.1f%%)'%(tuple(int(v) for v in cols[i]),cnt[i],100*cnt[i]/a.shape[0]/a.shape[1]))
    for c in B:
        hit=np.all(a==np.array(c),axis=2)
        if hit.any(): print('   HAS',c,int(hit.sum()))
    # mean
    print('   mean',a.reshape(-1,3).mean(axis=0).round(1))
