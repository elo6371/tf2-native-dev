import hashlib, os, sys
out = sys.argv[1]
def sha(p):
    if not os.path.exists(p): return "missing"
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""): h.update(chunk)
    return h.hexdigest()
def tail(p, needle):
    if not os.path.exists(p): return ["(missing %s)" % os.path.basename(p)]
    hit = [l for l in open(p, encoding="utf-8", errors="replace") if needle in l]
    return hit[-1:] if hit else ["(no %s line)" % needle]
print("== POST-HOC summary regenerated 13:56 from the archived L6 evidence (the in-run block never ran: its python heredoc was missing its PY terminator)")
print("== exe")
for name in ("new-exe.sha256", "base-exe.sha256", "weapon-body-probe.sha256"):
    p = os.path.join(out, name)
    print(open(p).read().strip() if os.path.exists(p) else name + " missing")
p = os.path.join(out, "text-sha.txt")
print(open(p).read().strip() if os.path.exists(p) else "text-sha missing")
print("== arms: bmp sha | last viewmodel | last snapshot")
for tag, bmp in (("tp-new", "fp0/third-person.bmp"), ("ff-new", "fp0/free-look.bmp"),
                 ("orb-new", "fp0/orbit.bmp"), ("bagel-probe", "fp1/bagel-in-eye.bmp")):
    print("--", tag, sha(os.path.join(out, bmp)))
    for l in tail(os.path.join(out, tag + ".trace"), "viewmodel: drawn="): print("   ", l.strip())
    for l in tail(os.path.join(out, tag + ".trace"), "camera: snapshot label="): print("   ", l.strip())
print("== off (new vs baseline, same tick)")
for tag in ("off-a", "off-b"):
    a = os.path.join(out, "off", tag + "-new.bmp"); b = os.path.join(out, "off", tag + "-base.bmp")
    sa, sb = sha(a), sha(b)
    print(tag, "new=" + sa, "base=" + sb, "equal=" + str(sa == sb))
p = os.path.join(out, "fp0", "a2-stability.txt")
print("== A2 stability:", open(p).read().strip() if os.path.exists(p) else "not run")
p = os.path.join(out, "a1fix", "a1fix.log")
print("== a1fix:", [l.strip() for l in open(p, encoding="utf-8", errors="replace") if "A1FIX" in l or "last viewmodel" in l][-2:] if os.path.exists(p) else "missing")
d = os.path.join(out, "owner-review")
print("== owner PNGs:", ", ".join(sorted(os.listdir(d))) if os.path.isdir(d) else "missing")