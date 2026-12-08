import struct, lzma, re, collections
TF = r'D:/SteamLibrary/steamapps/common/Team Fortress 2/tf'

def entities(bsp):
    with open(bsp, 'rb') as f:
        data = f.read()
    if data[0:4] != b'VBSP':
        return None, 'not-vbsp', None
    off, length = struct.unpack('<ii', data[8:16])
    ver = struct.unpack('<i', data[16:20])[0]
    raw = data[off:off+length]
    how = 'plain v=%d' % ver
    if raw and raw[0:2] == b'\x1f\x8b':
        import gzip; raw = gzip.decompress(raw); how += ' gzip'
    elif ver != 0:
        try:
            raw = lzma.decompress(raw, format=lzma.FORMAT_ALONE); how += ' lzma-alone'
        except Exception as e1:
            try:
                raw = lzma.decompress(raw); how += ' lzma'
            except Exception as e2:
                return None, 'cannot-decompress(%s|%s)' % (e1, e2), ver
    text = raw.decode('utf-8', 'replace')
    out = []
    for m in re.finditer(r'\{(.*?)\}', text, re.S):
        d = {}
        for line in m.group(1).split('\n'):
            mm = re.match(r'"([^"]+)"\s+"([^"]*)"', line.strip())
            if mm: d[mm.group(1).lower()] = mm.group(2)
        if d: out.append(d)
    return out, how, ver

for name in ('pl_upward_f12', 'cp_snakewater_final1', 'koth_bagel_rc11', 'cp_sultry_b8a', 'cp_freight_final1', 'ctf_well'):
    for sub in ('maps', 'download/maps'):
        p = TF + '/' + sub + '/' + name + '.bsp'
        try:
            import os
            ok = os.path.exists(p)
        except Exception:
            ok = False
        if not ok: continue
        ents, how, ver = entities(p)
        if ents is None:
            print('%-22s %s %s' % (name, sub, how)); break
        cls = collections.Counter(e.get('classname','') for e in ents)
        print('%-22s [%s] %s entities=%d door=%d door_rot=%d rot=%d move=%d breakable=%d' % (name, sub, how, len(ents),
              cls['func_door'], cls['func_door_rotating'], cls['func_rotating'], cls['func_movelinear'], cls['func_breakable']))
        n = 0
        for e in ents:
            if e.get('classname','') in ('func_door','func_door_rotating','func_rotating'):
                n += 1
                if n <= 6:
                    print('    %s angles=%s origin=%s' % (e.get('classname'), e.get('angles', e.get('m_angrotation','<absent>')), e.get('origin','-')))
        break
