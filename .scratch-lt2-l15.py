import struct, lzma
p=r"E:/demo测试/cp_sultry_b8a/地图/cp_sultry_b8a.bsp"
def getlump(p,i):
    f=open(p,'rb'); d=f.read(8+64*16+4)
    off,ln=struct.unpack_from('<ii',d,8+i*16); f.seek(off); b=f.read(ln); f.close()
    if b[:4]==b'LZMA':
        actual=struct.unpack_from('<I',b,4)[0]; props=b[12:17]
        dic=struct.unpack_from('<I',props,1)[0]
        return lzma.LZMADecompressor(format=lzma.FORMAT_RAW,filters=[{'id':lzma.FILTER_LZMA1,'lc':props[0]%9,'lp':(props[0]//9)%5,'pb':props[0]//45,'dict_size':dic}]).decompress(b[17:],max_length=actual)
    return b
b=getlump(p,15); S=88; n=len(b)//S
print('lump15 records',n,'len',len(b))
from collections import Counter
rows=[]
for k in range(n):
    v=struct.unpack_from('<22f',b,k*S)
    iv=struct.unpack_from('<22i',b,k*S)
    rows.append((iv[10],v[3:6],iv[9],v[12],v[13],v[14],v[15],v[16],v[17],v[18],iv[19],iv[20],iv[21]))
print('types',Counter(r[0] for r in rows))
for t in sorted(set(r[0] for r in rows)):
    rs=[r for r in rows if r[0]==t]
    mx=[max(x[1]) for x in rs]
    mx.sort()
    print('type',t,'count',len(rs),'maxIntensity q0/50/90/100',round(mx[0],2),round(mx[len(mx)//2],2),round(mx[int(len(mx)*0.9)],2),round(mx[-1],2))
    c=Counter((round(x[7],4),round(x[8],6),round(x[9],4)) for x in rs)
    print('   attn top', c.most_common(4))
    print('   radius nonzero',sum(1 for x in rs if x[6]!=0),'cluster q',sorted(set(x[2] for x in rs))[:5],'...max',max(x[2] for x in rs))
    print('   flags',Counter(x[10] for x in rs),'texinfo nonzero',sum(1 for x in rs if x[11]!=0),'owner',Counter(x[12] for x in rs))
