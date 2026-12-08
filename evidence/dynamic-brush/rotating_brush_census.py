import struct, sys, os, re, collections

DEMO_DIR = r'D:/TF2_Demo_Player/testdata/demos'
TF = r'D:/SteamLibrary/steamapps/common/Team Fortress 2/tf'

def demo_header(path):
    with open(path, 'rb') as f:
        head = f.read(8)
        if head != b'HL2DEMO\x00':
            return None
        blob = f.read(1072 - 8)
    def s(off, n):
        raw = blob[off:off + n]
        return raw.split(b'\x00')[0].decode('utf-8', 'replace')
    ver = struct.unpack('<i', blob[0:4])[0]
    netp = struct.unpack('<i', blob[4:8])[0]
    server = s(8, 260)
    client = s(268, 260)
    mapname = s(528, 260)
    gamedir = s(788, 260)
    secs = struct.unpack('<f', blob[1048:1052])[0]
    ticks = struct.unpack('<i', blob[1052:1056])[0]
    return dict(ver=ver, netproto=netp, map=mapname, gamedir=gamedir, secs=secs, ticks=ticks)

def find_bsp(name):
    for sub in ('maps', 'download/maps'):
        p = os.path.join(TF, sub, name + '.bsp')
        if os.path.exists(p):
            return p, sub
    return None, None

def entities(bsp):
    with open(bsp, 'rb') as f:
        data = f.read()
    if data[0:4] != b'VBSP':
        return [], 'not-vbsp'
    off, length = struct.unpack('<ii', data[8:16])
    if length <= 0 or off + length > len(data):
        return [], 'bad-lump'
    text = data[off:off + length].decode('utf-8', 'replace')
    out = []
    for m in re.finditer(r'\{(.*?)\}', text, re.S):
        blob = m.group(1)
        d = {}
        for line in blob.split('\n'):
            line = line.strip()
            mm = re.match(r'"([^"]+)"\s+"([^"]*)"', line)
            if mm:
                d[mm.group(1).lower()] = mm.group(2)
        if d:
            out.append(d)
    return out, 'ok'

ROT = ('func_door_rotating', 'func_rotating')
MOVE = ('func_door', 'func_movelinear', 'func_tracktrain', 'func_wall_toggle', 'func_breakable')

print('=== demo headers ===')
maps = {}
for fn in sorted(os.listdir(DEMO_DIR)):
    if not fn.endswith('.dem'):
        continue
    h = demo_header(os.path.join(DEMO_DIR, fn))
    if h is None:
        print(fn, 'NOT-A-DEMO')
        continue
    print('%-70s map=%-28s ticks=%-7d secs=%.1f' % (fn, h['map'], h['ticks'], h['secs']))
    maps.setdefault(h['map'].lower(), []).append(fn)

print('')
print('=== map entity census (installed maps only) ===')
for name in sorted(maps):
    p, sub = find_bsp(name)
    if p is None:
        print('%-28s NOT INSTALLED (referenced by %s)' % (name, maps[name]))
        continue
    ents, why = entities(p)
    if why != 'ok':
        print('%-28s %s (%s)' % (name, why, sub))
        continue
    cls = collections.Counter(e.get('classname', '') for e in ents)
    rotd = [e for e in ents if e.get('classname', '') in ROT]
    print('%-28s [%s] entities=%d func_door_rotating=%d func_rotating=%d func_door=%d func_movelinear=%d func_breakable=%d'
          % (name, sub, len(ents), cls['func_door_rotating'], cls['func_rotating'], cls['func_door'],
             cls['func_movelinear'], cls['func_breakable']))
    for e in rotd:
        ang = e.get('m_angrotation') or e.get('angles') or '<absent>'
        print('    rotating: class=%s targetname=%s angles=%s spawnflags=%s speed=%s'
              % (e.get('classname'), e.get('targetname', '-'), ang,
                 e.get('spawnflags', '-'), e.get('speed', '-')))

print('')
print('=== every installed map with rotating brushes (no demo needed for this part) ===')
for sub in ('maps', 'download/maps'):
    d = os.path.join(TF, sub)
    if not os.path.isdir(d):
        continue
    for fn in sorted(os.listdir(d)):
        if not fn.endswith('.bsp'):
            continue
        ents, why = entities(os.path.join(d, fn))
        if why != 'ok':
            continue
        n_rot = sum(1 for e in ents if e.get('classname', '') in ROT)
        if n_rot:
            print('%-40s [%s] rotating=%d  demo=%s' % (fn, sub, n_rot, maps.get(fn[:-4].lower(), 'NONE')))
