import os, struct
TF = r'D:/SteamLibrary/steamapps/common/Team Fortress 2/tf'
NEED = [b'func_door_rotating', b'func_rotating', b'func_door\x00', b'func_movelinear']
DEMO_MAPS = ['pl_upward_f12', 'cp_snakewater_final1', 'koth_bagel_rc11', 'koth_bagel_rc13', 'cp_sultry_b8a',
             'koth_bagel_rc12', 'cp_freight_final1', 'ctf_well']
def scan(path):
    with open(path, 'rb') as f:
        data = f.read()
    return {k.decode().replace(chr(0), ''): data.count(k) for k in NEED}, len(data)
print('=== class-name byte counts in the BSP (entity lump is plain text in every build) ===')
for name in DEMO_MAPS:
    shown = False
    for sub in ('maps', 'download/maps'):
        p = os.path.join(TF, sub, name + '.bsp')
        if os.path.exists(p):
            counts, size = scan(p)
            print('%-24s [%-13s] %6.1f MB rot_door=%-3d rot=%-3d door=%-3d movelinear=%d'
                  % (name, sub, size / 1e6, counts['func_door_rotating'], counts['func_rotating'],
                     counts['func_door'], counts['func_movelinear']))
            shown = True
            break
    if not shown:
        print('%-24s NOT INSTALLED' % name)
