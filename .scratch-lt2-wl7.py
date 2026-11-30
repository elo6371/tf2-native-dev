import struct, lzma, sys, os
def getlump(p,i):
    f=open(p,'rb'); d=f.read(8+64*16+4)
    off,ln=struct.unpack_from('<ii',d,8+i*16)
    f.seek(off); b=f.read(ln); f.close()
    if b[:4]==b'LZMA':
        actual=struct.unpack_from('<I',b,4)[0]
        props=b[12:17]
        lc=props[0]%9; lp=(props[0]//9)%5; pb=props[0]//45
        dic=struct.unpack_from('<I',props,1)[0]
        dec=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,
            filters=[{'id':lzma.FILTER_LZMA1,'lc':lc,'lp':lp,'pb':pb,'dict_size':dic}])
        return dec.decompress(b[17:],max_length=actual)
    return b
for p in sys.argv[1:]:
    print('==',os.path.basename(p))
    for i in (54,15):
        b=getlump(p,i)
        if len(b)%88==0 and len(b)>0:
            S=88; n=len(b)//88
            types={}; nzr=0; radii=[]; ints=[]; ca=[0,0]; la=[0,0]; qa=[0,0]; stop=[0,0]
            for k in range(n):
                F=[struct.unpack_from('<f',b,k*S+j*4)[0] for j in range(22)]
                I=[struct.unpack_from('<i',b,k*S+j*4)[0] for j in range(22)]
                types[I[10]]=types.get(I[10],0)+1
                radii.append(F[15]); ints.append(max(F[3:6]))
                if F[15]>0: nzr+=1
                ca=[min(ca[0],F[16]),max(ca[1],F[16])]
                la=[min(la[0],F[17]),max(la[1],F[17])]
                qa=[min(qa[0],F[18]),max(qa[1],F[18])]
            print('  lump',i,'count',n,'types',types,'radius>0',nzr,'radiamax',round(max(radii),1),
                  'inta max',round(max(ints),1),'ca',[round(x,4) for x in ca],'la',[round(x,6) for x in la],'qa',[round(x,8) for x in qa])
            break
        print('  lump',i,'len',len(b),'not /88', '(fallback next)')
