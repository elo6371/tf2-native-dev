import struct, re, collections, os
TF = r'D:/SteamLibrary/steamapps/common/Team Fortress 2/tf'
def ents(bsp):
    d = open(bsp, 'rb').read()
    off, ln = struct.unpack('<ii', d[8:16])
    t = d[off:off+ln].decode('utf-8', 'replace')
    out = []
    for m in re.finditer(r'\{(.*?)\}', t, re.S):
        e = {}
        for line in m.group(1).split('\n'):
            mm = re.match(r'"([^"]+)"\s+"([^"]*)"', line.strip())
            if mm: e[mm.group(1).lower()] = mm.group(2)
        if e: out.append(e)
    return out
names = ['cp_freight_final1','ctf_well','cp_gravelpit','pl_cactuscanyon','sd_doomsday','arena_well','cp_egypt_final',
         'trade_purrgatory_a1','achievement_apg_r16c','cp_orange_z7_n','vsh_minegay_b3','pass_brickyard','pl_thundermountain']
for n in names:
    for sub in ('maps','download/maps'):
        p = os.path.join(TF, sub, n + '.bsp')
        if not os.path.exists(p): continue
        es = ents(p)
        c = collections.Counter(e.get('classname','') for e in es)
        dr = [e for e in es if e.get('classname') == 'func_door_rotating']
        fr = [e for e in es if e.get('classname') == 'func_rotating']
        print('%-22s [%-13s] door_rotating=%-3d func_rotating=%-3d  sample_door_rot angles=%s spawnflags=%s speed=%s'
              % (n, sub, len(dr), len(fr), (dr[0].get('angles') if dr else '-'),
                 (dr[0].get('spawnflags') if dr else '-'), (dr[0].get('speed') if dr else '-')))
        if fr:
            print('     func_rotating sample: targetname=%s angles=%s spawnflags=%s speed=%s'
                  % (fr[0].get('targetname','-'), fr[0].get('angles','-'), fr[0].get('spawnflags','-'), fr[0].get('speed','-')))
        break
