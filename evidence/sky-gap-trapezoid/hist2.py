
import numpy as np
from PIL import Image
im=np.array(Image.open('D:/tmp-r3-sky-gap/leadpose/base.bmp').convert('RGB')).astype(int)
def hist(name,sub):
    col,cnt=np.unique(sub.reshape(-1,3),axis=0,return_counts=True)
    o=np.argsort(-cnt)[:10]
    print(name,'n=',sub.shape[0]*sub.shape[1])
    for i in o: print('    ',tuple(int(v) for v in col[i]),int(cnt[i]),'%.2f%%'%(100.0*cnt[i]/cnt.sum()))
    print('   unique colours',len(col))
hist('COOL x220..340 y80..340',im[80:340,220:340])
hist('UP  x300..650 y0..45',im[0:45,300:650])
hist('WARM x420..900 y60..200',im[60:200,420:900])
a=Image.fromarray(im[80:340,200:360].astype(np.uint8)).resize((160*4,260*4),Image.NEAREST)
a.save('D:/tmp-r3-sky-gap/crop_cool.png')
b=Image.fromarray(im[0:50,290:660].astype(np.uint8)).resize((370*2,50*2),Image.NEAREST)
b.save('D:/tmp-r3-sky-gap/crop_up.png')
