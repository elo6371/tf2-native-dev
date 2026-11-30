import struct, math
p=r"D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/maps/arena_badlands.bsp"
d=open(p,'rb').read(8+64*16+4)
def lump(i):
    off,ln=struct.unpack_from('<ii',d,8+i*16)
    f=open(p,'rb'); f.seek(off); b=f.read(ln); f.close(); return b
FMT='<12fi7f3i'  # 12f + type(int) + 7f + 3i = 92
def recs(b):
    return [struct.unpack_from(FMT,b,k*92) for k in range(len(b)//92)]
l15,l54=lump(15),lump(54)
r15,r54=recs(l15),recs(l54)
print('count',len(r15),len(r54))
for name,rs in (('L15',r15),('L54',r54)):
    types={}
    for o in rs: types[o[12]]=types.get(o[12],0)+1
    print(name,'types',types)
print('--- first 5 L15 ---')
for o in r15[:5]:
    print('origin',[round(x,1) for x in o[0:3]],'inten',[round(x,3) for x in o[3:6]],
      'normal',[round(x,2) for x in o[6:9]],'shadow',[round(x,1) for x in o[9:12]],
      'type',o[12],'stop',round(o[13],3),round(o[14],3),'exp',round(o[15],2),
      'radius',round(o[16],1),'attn',[round(o[17],4),round(o[18],5),round(o[19],6)],
      'flags',o[20],'texinfo',o[21],'owner',o[22])
ints=[max(o[3:6]) for o in r15]; rad=[o[16] for o in r15]
print('intensity max: min',min(ints),'max',max(ints),'| radius min',min(rad),'max',max(rad))
print('ca range',min(o[17] for o in r15),max(o[17] for o in r15))
print('la zero count',sum(1 for o in r15 if o[18]==0),'qa zero',sum(1 for o in r15 if o[19]==0))
# per-record intensity comparison LDR vs HDR
import statistics
ratios=[max(o[3:6])/max(h[3:6]) if max(h[3:6])>0 else 0 for o,h in zip(r15,r54)]
print('HDR/LDR intensity ratio: min',round(min(ratios),3),'max',round(max(ratios),3))
diffs=[k for k,(a,b) in enumerate(zip(l15,l54)) if a!=b]
print('byte diffs count',len(diffs))
