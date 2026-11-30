import io
p=r"D:/TF2_Native_Worktrees/t46-lt2-r2/native/src/main.cpp"
lines=open(p,encoding='utf-8').read().split('\n')
for i in range(11066,11090):  # 0-based: lines 11067..11090
    if lines[i].strip():
        lines[i]='  '+lines[i]
open(p,'w',encoding='utf-8',newline='').write('\n'.join(lines))
print('reindented')
