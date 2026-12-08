import struct, re, collections, os, lzma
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
        actual = struct.unpack('<I', raw[4:8])[0]
        lzsize = struct.unpack('<I', raw[8:12])[0]
        props = raw[12:17]
        pb_lp_lc = props[0]
        lc = pb_lp_lc % 9
        rest = pb_lp_lc // 9
        lp = rest % 5
        pb = rest // 5
        dict_size = struct.unpack('<I', props[1:5])[0]
        filt = [{'id': lzma.FILTER_LZMA1, 'dict_size': dict_size, 'lc': lc, 'lp': lp, 'pb': pb}]
        body = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=filt).decompress(raw[17:17 + lzsize])
        return body, 'lzma(actual=%d,got=%d)' % (actual, len(body))
    if raw[0:2] == b'\x1f\x8b':
        import gzip
        return gzip.decompress(raw), 'gzip'
    return raw, 'plain'

def entities(bsp):
    d = open(bsp, 'rb').read()
    if d[0:4] != b'VBSP':
        return None, 'not-vbsp'
    body, how = decompress_lump(read_lump(d, 0))
    t = body.decode('utf-8', 'replace')
    out = []
    for m in re.finditer(r'\{(.*?)\}', t, re.S):
        e = {}
        for line in m.group(1).split('\n'):
            mm = re.match(r'"([^"]+)"\s+"([^"]*)"', line.strip())
            if mm: e[mm.group(1).lower()] = mm.group(2)
        if e: out.append(e)
    return (out, how)

DEMOS = [('pl_upward_f12', 'a9630c..pl_upward_f12.dem'),
         ('cp_snakewater_final1', 'bb841c..cp_snakewater_final1.dem'),
         ('koth_bagel_rc11', 'dfbce6..koth_bagel_rc11.dem'),
         ('cp_sultry_b8a', 'autorecord_2026-06-16.dem')]
print('=== entity census of the maps the fixture demos play ===')
for name, why in DEMOS:
    p = None
    for sub in ('maps', 'download/maps'):
        c = os.path.join(TF, sub, name + '.bsp')
        if os.path.exists(c):
            p = c; break
    if p is None:
        print('%-22s NOT INSTALLED  (%s)' % (name, why)); continue
    es, how = entities(p)
    if es is None:
        print('%-22s %s' % (name, how)); continue
    c = collections.Counter(e.get('classname', '') for e in es)
    print('%-22s %-28s entities=%-5d door=%-3d door_rotating=%-3d rotating=%-3d movelinear=%-3d breakable=%d'
          % (name, how, len(es), c['func_door'], c['func_door_rotating'], c['func_rotating'],
             c['func_movelinear'], c['func_breakable']))
    for e in es:
        if e.get('classname') in ('func_door_rotating', 'func_rotating'):
            print('    ROTATING %s angles=%s angle=%s origin=%s spawnflags=%s speed=%s'
                  % (e['classname'], e.get('angles', '-'), e.get('angle', '-'), e.get('origin', '-'),
                     e.get('spawnflags', '-'), e.get('speed', '-')))
    for e in [x for x in es if x.get('classname') == 'func_door'][:3]:
        print('    door angle=%s angles=%s origin=%s' % (e.get('angle', '-'), e.get('angles', '-'), e.get('origin', '-')))
