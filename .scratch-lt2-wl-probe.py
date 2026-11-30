import sys, struct, os, lzma, math
def raw_lzma(data):
    if len(data)<17 or data[:4]!=b'LZMA': return None
    actual=struct.unpack_from('<i',data,4)[0]
    props=data[8]
    lc=props%9; lp=(props//9)%5; pb=props//45
    dic=struct.unpack_from('<i',data,9)[0]
    dec=lzma.LZMADecompressor(format=lzma.FORMAT_RAW,
        filters=[{'id':lzma.FILTER_LZMA1,'lc':lc,'lp':lp,'pb':pb,'dict_size':dic}])
    return dec.decompress(data[13:], max_length=actual)
def getlump(p,i):
    f=open(p,'rb'); d=f.read(8+64*16+4); f.close()
    off,ln=struct.unpack_from('<ii',d,8+i*16)
    f=open(p,'rb'); f.seek(off); raw=f.read(ln); f.close()
    out=raw_lzma(raw)
    return out if out is not None else raw
def scan(p):
    print('==',os.path.basename(p))
    light=None; which=None
    for i in (54,15):
        b=getlump(p,i)
        if len(b)%92==0 and len(b)>0:
            light=b; which=i; break
    if light is None:
        # report raw sizes
        print('  no 92-divisible lump; L15',len(getlump(p,15)),'L54',len(getlump(p,54)))
        return
    n=len(light)//92
    types={}; ints=[]; radii=[]; attns=[]; bad=0
    for k in range(n):
        o=struct.unpack_from('<12f3i',light,k*92)
        origin=o[0:3]; inten=o[3:6]; normal=o[6:9]; shadow=o[9:12]
        typ=o[12]; stopdot=o[13]; stopdot2=o[14]; expo=o[15]; radius=o[16]
        ca,la,qa=o[17],o[18],o[19]; flags,texinfo,owner=o[20],o[21],o[22]
        types[typ]=types.get(typ,0)+1
        if not all(map(math.isfinite,inten)): bad+=1
        ints.append(max(inten)); radii.append(radius); attns.append((ca,la,qa))
    print('  lump',which,'count',n,'types',types,'bad-nonfinite',bad)
    print('  intensity max range',min(ints) if ints else 0, max(ints) if ints else 0,
          'radius range', min(radii) if radii else 0, max(radii) if radii else 0)
    print('  attn sample',attns[:3])
    for k in range(min(3,n)):
        o=struct.unpack_from('<12f3i',light,k*92)
        print('   rec',k,{'origin':[round(x,1) for x in o[0:3]],'intensity':[round(x,2) for x in o[3:6]],
              'normal':[round(x,2) for x in o[6:9]],'type':o[12],'stopdot':round(o[13],3),
              'stopdot2':round(o[14],3),'exponent':round(o[15],2),'radius':round(o[16],1),
              'attn':[round(o[17],3),round(o[18],4),round(o[19],5)],'flags':o[20],'texinfo':o[21],'owner':o[22]})
maps=sys.argv[1:]
for p in maps: scan(p)
