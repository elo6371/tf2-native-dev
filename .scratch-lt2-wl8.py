import struct, lzma
p=r"E:/demo测试/cp_sultry_b8a/地图/cp_sultry_b8a.bsp"
def getlump(p,i):
    f=open(p,'rb'); d=f.read(8+64*16+4)
    off,ln=struct.unpack_from('<ii',d,8+i*16)
    f.seek(off); b=f.read(ln); f.close()
    if b[:4]==b'LZMA':
        actual=struct.unpack_from('<I',b,4)[0]
        props=b[12:17]; lc=props[0]%9; lp=(props[0]//9)%5; pb=props[0]//45
        dic=struct.unpack_from('<I',props,1)[0]
        return lzma.LZMADecompressor(format=lzma.FORMAT_RAW,
            filters=[{'id':lzma.FILTER_LZMA1,'lc':lc,'lp':lp,'pb':pb,'dict_size':dic}]).decompress(b[17:],max_length=actual)
    return b
b=getlump(p,54); S=88; n=len(b)//S
print('records',n,'texinfo count',len(getlump(p,6))//72)
F=[[struct.unpack_from('<f',b,k*S+j*4)[0] for j in range(22)] for k in range(n)]
I=[[struct.unpack_from('<i',b,k*S+j*4)[0] for j in range(22)] for k in range(n)]
print('field ranges (float) / small-int:')
for j in range(22):
    col=[r[j] for r in F]
    icol=[r[j] for r in I]
    print(' %2d off%3d [%12.4f,%12.4f] intdistinct=%d maxint=%d' % (j,j*4,min(col),max(col),len(set(icol)),max(icol)))
print()
for t in (0,1,2,3,5):
    ks=[k for k in range(n) if I[k][10]==t][:2]
    for k in ks:
        print('type',t,'rec',k)
        print('  origin',[round(x,1) for x in F[k][0:3]],'intensity',[round(x,2) for x in F[k][3:6]])
        print('  normal',[round(x,3) for x in F[k][6:9]],'f9',I[k][9],'type',I[k][10],'f11',I[k][11],
              'stop',round(F[k][12],4),round(F[k][13],4),'exp',round(F[k][14],4),'f15',F[k][15],
              'attn',[round(F[k][16],5),round(F[k][17],7),round(F[k][18],8)],
              'f19-21',I[k][19],I[k][20],I[k][21])
