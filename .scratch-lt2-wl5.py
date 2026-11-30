import struct, math
p=r"D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/maps/arena_badlands.bsp"
d=open(p,'rb').read(8+64*16+4)
def lump(i):
    off,ln=struct.unpack_from('<ii',d,8+i*16)
    f=open(p,'rb'); f.seek(off); b=f.read(ln); f.close(); return b
b15=lump(15); b54=lump(54)
S=88
for k in (0,1,2):
    print('--- rec',k)
    for j in range(22):
        fl=struct.unpack_from('<f',b15,k*S+j*4)[0]
        it=struct.unpack_from('<i',b15,k*S+j*4)[0]
        print('  off%3d fl=%12.4f int=%11d' % (j*4, fl, it))
print('=== intensity compare LDR/HDR (field 3..5) ===')
for k in (0,1,2,3):
    a=struct.unpack_from('<3f',b15,k*S+12); h=struct.unpack_from('<3f',b54,k*S+12)
    print(k,'ldr',[round(x,3) for x in a],'hdr',[round(x,3) for x in h])
print('=== normal lengths field 6..8 ===')
for k in range(4):
    v=struct.unpack_from('<3f',b15,k*S+24); print(k,round(math.sqrt(sum(x*x for x in v)),4),[round(x,3) for x in v])
