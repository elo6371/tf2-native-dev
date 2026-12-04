import os, sys
from PIL import Image
out = sys.argv[1]
pairs = [("fp0/third-person.bmp","third-person.png"),("fp0/free-look.bmp","free-look.png"),
         ("fp0/orbit.bmp","orbit.png"),("fp1/bagel-in-eye.bmp","bagel-in-eye.png")]
os.makedirs(os.path.join(out,"owner-review"), exist_ok=True)
for src,dst in pairs:
    p = os.path.join(out,src)
    if not os.path.exists(p): print("missing", p); continue
    Image.open(p).convert("RGB").save(os.path.join(out,"owner-review",dst))
    print("png", dst)