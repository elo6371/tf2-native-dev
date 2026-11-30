import struct
p=r"D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/maps/arena_badlands.bsp"
d=open(p,'rb').read(8+64*16+4)
off,ln=struct.unpack_from('<ii',d,8+15*16)
f=open(p,'rb'); f.seek(off); b=f.read(ln); f.close()
n=len(b)
for s in (80,84,88,92,96,100):
    cnt=n//s
    for base in (0,4):
        if (n-base)%s: continue
        cnt=(n-base)//s
        for o in range(0,s-3,4):
            ok=0
            for k in range(cnt):
                v=struct.unpack_from('<i',b,base+k*s+o)[0]
                if 0<=v<=8: ok+=1
            if ok==cnt and cnt>0:
                print('size',s,'base',base,'typeoff',o,'count',cnt)
