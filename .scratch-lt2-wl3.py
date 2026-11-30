import struct, lzma, binascii
p=r"D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/maps/arena_badlands.bsp"
d=open(p,'rb').read(8+64*16+4)
def lump(i):
    off,ln=struct.unpack_from('<ii',d,8+i*16)
    f=open(p,'rb'); f.seek(off); b=f.read(ln); f.close(); return b
for i in (8,15,53,54):
    b=lump(i)
    print('lump',i,'len',len(b),'magic',b[:4],'hdr4',struct.unpack_from('<I',b,4)[0] if len(b)>=8 else None,
          'hdr8',struct.unpack_from('<I',b,8)[0] if len(b)>=12 else None)
b=lump(15)
# try decode: Source compressed lump = 'LZMA' + u32 actualSize + u32 packedSize? + props(5) + stream
if b[:4]==b'LZMA':
    actual=struct.unpack_from('<I',b,4)[0]
    print('actual',actual,'%80',actual%80,'%92',actual%92,'%84',actual%84)
    for hdrlen in (12,13,17):
        try:
            props=b[8:13] if hdrlen>=13 else b[8:13]
            lc=props[0]%9; lp=(props[0]//9)%5; pb=props[0]//45
            dic=struct.unpack_from('<I',props,1)[0]
            print('  try props lc/lp/pb',lc,lp,pb,'dict',dic)
            dec=lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[{'id':lzma.FILTER_LZMA1,'lc':lc,'lp':lp,'pb':pb,'dict_size':max(dic,4096)}])
            out=dec.decompress(b[hdrlen:],max_length=actual)
            print('   ok decoded',len(out))
            break
        except Exception as e:
            print('   fail',hdrlen,repr(e))
