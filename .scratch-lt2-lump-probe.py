import sys, struct, glob, os, math
def lumps(p):
    d=open(p,'rb').read(8+64*16+4)
    assert d[:4]==b'VBSP', p
    out=[]
    for i in range(64):
        off,ln=struct.unpack_from('<ii',d,8+i*16)
        out.append((off,ln))
    return out
maps = sys.argv[1:]
for p in maps:
    try:
        t=lumps(p)
        l15=t[15]; l54=t[54]
        print(os.path.basename(p), 'size', os.path.getsize(p), 'L15', l15, 'L54', l54,
              '15%92', l15[1]%92, '15%88', l15[1]%88, '15%80', l15[1]%80,
              '54%92', l54[1]%92, '54%88', l54[1]%88, '54%80', l54[1]%80)
    except Exception as e:
        print(p,'ERR',e)
