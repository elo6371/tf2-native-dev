import struct
p=r"D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/maps/arena_badlands.bsp"
d=open(p,'rb').read(8+64*16+4)
off,ln=struct.unpack_from('<ii',d,8+15*16)
f=open(p,'rb'); f.seek(off); b=f.read(ln); f.close()
S=88; n=len(b)//S
for j in range(22):
    fl=[]; it=[]
    for k in range(n):
        fl.append(struct.unpack_from('<f',b,k*S+j*4)[0])
        it.append(struct.unpack_from('<i',b,k*S+j*4)[0])
    nz=sum(1 for v in fl if v!=0.0)
    fmin=min(fl); fmax=max(fl)
    ints=set(it)
    small=all(-16<=v<=4096 for v in it)
    print('off%3d nonzero=%2d f=[%10.3f,%10.3f] ints: %s%s' % (
        j*4, nz, fmin, fmax,
        ('%d uniq, min %d max %d' % (len(ints), min(it), max(it))) if small else 'large',
        ' <== small-int' if small and len(ints)<12 else ''))
