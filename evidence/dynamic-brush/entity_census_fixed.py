import struct, re, collections, os
TF = r'D:/SteamLibrary/steamapps/common/Team Fortress 2/tf'

def read_lump(d, index):
    hdr = 8 + index * 8
    off, length = struct.unpack('<ii', d[hdr:hdr + 8])
    if length <= 0 or off + length > len(d):
        return b''
    return d[off:off + length]

def decompress_lump(raw):
    if not raw:
        return b'', 'empty'
    if raw[0:4] == b'LZMA':
        usize = struct.unpack('<I', raw[4:8])[0]
        import lzma
        body = lzma.decompress(raw[8:], format=lzma.FORMAT_ALONE)
        return body, 'lzma usize=%d' % usize
    if raw[0:2] == b'\x1f\x8b':
        import gzip
        return gzip.decompress(raw), 'gzip'
    return raw, 'plain'

def entities(bsp):
    d = open(bsp, 'rb').read()
    if d[0:4] != b'VBSP':
        return None, 'not-vbsp', 0
    raw = read_lump(d, 0)
    body, how = decompress_lump(raw)
    t = body.decode('utf-8', 'replace')
    out = []
    for m in re.finditer(r'\{(.*?)\}', t, re.S):
        e = {}
        for line in m.group(1).split('\n'):
            mm = re.match(r'"([^"]+)"\s+"([^"]*)"', line.strip())
            if mm: e[mm.group(1).lower()] = mm.group(2)
        if e: out.append(e)
    return out, how, len(raw)

DEMOS = {
  'pl_upward_f12': 'a9630c..pl_upward_f12.dem',
  'cp_snakewater_final1': 'bb841c..cp_snakewater_final1.dem',
  'koth_bagel_rc11': 'dfbce6..koth_bagel_rc11.dem',
  'cp_sultry_b8a': 'autorecord_2026-06-16.dem',
}
print('=== entity census of every map a fixture demo plays ===')
for name, why in DEMOS.items():
    p = None
    for sub in ('maps', 'download/maps'):
        c = os.path.join(TF, sub, name + '.bsp')
        if os.path.exists(c):
            p = c; break
    if p is None:
        print('%-22s NOT INSTALLED (%s)' % (name, why)); continue
    es, how, rawlen = entities(p)
    if es is None:
        print('%-22s %s' % (name, how)); continue
    c = collections.Counter(e.get('classname', '') for e in es)
    print('%-22s lump=%s bytes=%d entities=%d' % (name, how, rawlen, len(es)))
    print('    func_door=%d func_door_rotating=%d func_rotating=%d func_movelinear=%d func_tracktrain=%d func_breakable=%d func_physbox=%d'
          % (c['func_door'], c['func_door_rotating'], c['func_rotating'], c['func_movelinear'],
             c['func_tracktrain'], c['func_breakable'], c['func_physbox']))
    for e in es:
        if e.get('classname') in ('func_door_rotating', 'func_rotating'):
            print('    ROTATING %s angles=%s angle=%s origin=%s spawnflags=%s speed=%s'
                  % (e['classname'], e.get('angles', '-'), e.get('angle', '-'), e.get('origin', '-'),
                     e.get('spawnflags', '-'), e.get('speed', '-')))
    doors = [e for e in es if e.get('classname') == 'func_door']
    for e in doors[:4]:
        print('    func_door angle=%s angles=%s origin=%s move_anglespeed=%s'
              % (e.get('angle', '-'), e.get('angles', '-'), e.get('origin', '-'), e.get('movesnd', '-')))
