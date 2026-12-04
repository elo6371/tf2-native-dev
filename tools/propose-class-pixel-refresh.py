#!/usr/bin/env python3
"""tools/propose-class-pixel-refresh.py -- rewrite the class-pixels provenance
ledgers from the capture receipts that class-pixels-check.sh just wrote.

WHY THIS FILE EXISTS
  evidence/t91-merge/REPIN-2026-11-09.md names a `propose-refresh.py --apply`
  as step 2 of every re-pin, but that script is not in this repository and not
  in any worktree or delivery directory: the 2026-11-10 refresh was run from a
  scratch directory that was never committed. The re-pin then has no
  reproducible step 2, which is how a ledger ends up hand-edited -- exactly the
  failure pin-provenance-check.sh A18/A19 exist to catch. This is that step,
  committed.

WHAT IT DOES
  For each class directory under the pin root it reads entity-id.txt (the
  receipt class-pixels-check.sh appends its "frame: " block to), takes the four
  pinned BMP sha256 values, the request tuple and the judged identity from it,
  and writes provenance.json next to it. The binary sha256 recorded is the one
  the receipt itself recorded, so the ledger cannot name a binary other than
  the one that produced the bytes -- and the same binary must still be the one
  on disk, or the refresh refuses to write.

  git_head and native_tree_sha256 come from the repository, not from the
  receipt: they are the record a reader re-derives to prove which native/ tree
  produced the binary (pin-provenance-check.sh A20).

USAGE
  python tools/propose-class-pixel-refresh.py            # dry run: what changes
  python tools/propose-class-pixel-refresh.py --apply    # write the ledgers
  python tools/propose-class-pixel-refresh.py --pin DIR  # another pin root

EXIT
  0 nothing to do or applied, 1 the pin is not self-consistent (and nothing was
  written), 2 usage or input error.
"""
from __future__ import annotations

import hashlib
import json
import os
import subprocess
import sys

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
TAGS = ["animated", "identity", "identity-2", "off"]
FIELDS = {
    "captured_at": "mtime of entity-id.txt in this directory",
    "exe_sha256": "the binary that produced these pins; equals exe_sha256_at_capture because the refresh refuses a ledger whose binary is no longer on disk",
    "exe_sha256_at_capture": "value the capture receipt recorded in the same run that wrote the BMPs; asserted by pin-provenance-check.sh A18/A19",
    "git_head": "HEAD when the pins were re-verified; pin-provenance-check.sh A20 re-hashes native/ at this commit",
    "native_tree_sha256": "sha256 of 'git ls-tree -r <git_head> -- native' output, so a reader can tell which native/ tree the re-verification ran against",
    "expected_bmp_sha256": "asserted against the files by pin-provenance-check.sh A14 and against the receipt by A18",
    "identity": "the class body the identity frame was judged on",
    "request": ("the drive request copied out of the receipt: which demo, which tick, speed, camera and the "
                "flags that DRIVE the frame. The launch itself also pins --ui-shell off and "
                "--player-weapon-attach off (class-pixels-check.sh run_frame) so the frames stay shell-free and "
                "weapon-free like the baseline; those two are capture hygiene, not part of the drive set the "
                "animated/off pair is defined by."),
}
NOTES = ("expected_bmp_sha256 and request are copied out of entity-id.txt, the receipt written in the same run; "
         "git_head and native_tree_sha256 are measured in the repository at refresh time. Re-run "
         "class-pixels-check.sh before this tool: a ledger refreshed against a receipt from another binary "
         "is exactly what A18 refuses.")


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def git(*args):
    return subprocess.run(["git", "-C", REPO] + list(args),
                          capture_output=True, timeout=120, check=True).stdout


def read_receipt(path):
    """The "frame: " block, as a list of stripped lines."""
    with open(path, "r", encoding="utf-8", errors="replace") as fh:
        return [ln.rstrip("\r\n") for ln in fh if ln.startswith("frame: ")]


def parse(lines, cls):
    got = {"bmp": {}, "request": {}, "body": None, "class": None, "ent": None, "tick": None}
    for line in lines:
        body = line[len("frame: "):]
        if body.startswith("class="):
            head = body.split()
            kv = dict(x.split("=", 1) for x in head if "=" in x)
            got["class"] = kv.get("class")
            got["ent"] = kv.get("ent")
            got["tick"] = kv.get("tick")
        elif body.startswith("bmp "):
            # "bmp <tag> sha256=<hex>" -- one field pair, not three tokens.
            tag, _, digest = body[len("bmp "):].partition(" sha256=")
            if tag in TAGS and len(digest) == 64:
                got["bmp"][tag] = digest.strip()
        elif body.startswith("request "):
            rest = body[len("request "):]
            if rest.startswith("demo="):
                got["request"]["demo"] = rest[len("demo="):]
            elif rest.startswith("flags="):
                got["request"]["flags"] = rest[len("flags="):]
            elif rest.startswith("tick="):
                for tok in rest.split():
                    k, v = tok.split("=", 1)
                    got["request"][k] = int(v)
            elif rest.startswith("camera="):
                got["request"]["camera"] = [float(v) for v in rest[len("camera="):].split(",")]
    return got


def main(argv):
    pin = os.path.join(REPO, "evidence", "t62-matrix", "class-pixels")
    apply_ = False
    i = 0
    while i < len(argv):
        a = argv[i]
        if a == "--apply":
            apply_ = True
        elif a == "--pin":
            i += 1
            if i >= len(argv):
                print("propose-class-pixel-refresh: --pin needs a directory")
                return 2
            pin = os.path.abspath(argv[i])
        elif a in ("-h", "--help"):
            print(__doc__)
            return 0
        else:
            print("propose-class-pixel-refresh: unknown argument %r" % a)
            return 2
        i += 1

    if not os.path.isdir(pin):
        print("propose-class-pixel-refresh: no pin root at %s" % pin)
        return 2

    product = os.path.join(REPO, "native", "build-nmake", "tf2_demo_native.exe")
    if not os.path.isfile(product):
        print("propose-class-pixel-refresh: no product at %s" % product)
        return 2
    disk_exe = sha256_file(product)
    try:
        head = git("rev-parse", "HEAD").decode().strip()
        tree = hashlib.sha256(git("ls-tree", "-r", head, "--", "native")).hexdigest()
    except (OSError, subprocess.SubprocessError) as exc:
        print("propose-class-pixel-refresh: git unavailable: %s" % exc)
        return 2

    read_at = subprocess.run(
        ["python", "-c", "import datetime;print(datetime.datetime.now().astimezone().isoformat(timespec='seconds'))"],
        capture_output=True, text=True).stdout.strip()

    classes = [d for d in sorted(os.listdir(pin))
               if os.path.isfile(os.path.join(pin, d, "entity-id.txt"))]
    if not classes:
        print("propose-class-pixel-refresh: no class directory under %s holds an entity-id.txt" % pin)
        return 2

    problems = []
    proposed = {}
    for cls in classes:
        here = os.path.join(pin, cls)
        got = parse(read_receipt(os.path.join(here, "entity-id.txt")), cls)
        if got["class"] != cls:
            problems.append("%s: receipt says class=%r" % (cls, got["class"]))
        missing = [t for t in TAGS if t not in got["bmp"]]
        if missing:
            problems.append("%s: receipt has no bmp sha256 for %s" % (cls, ", ".join(missing)))
            continue
        need = ["demo", "tick", "speed", "camera", "flags"]
        if any(k not in got["request"] for k in need):
            problems.append("%s: receipt request is missing %s" % (
                cls, ", ".join(k for k in need if k not in got["request"])))
            continue
        # The binding: the receipt names the binary, and that binary must still
        # be on disk. Otherwise the ledger would claim provenance the tree can
        # no longer reproduce.
        recorded = None
        for line in read_receipt(os.path.join(here, "entity-id.txt")):
            if line.startswith("frame: product sha256="):
                recorded = line.split("sha256=", 1)[1].strip()
        if recorded != disk_exe:
            problems.append("%s: receipt product=%s but %s is %s" % (
                cls, (recorded or "missing")[:12], os.path.basename(product), disk_exe[:12]))
            continue
        for tag in TAGS:
            path = os.path.join(here, tag + ".bmp")
            if not os.path.isfile(path):
                problems.append("%s: no %s.bmp on disk" % (cls, tag))
                break
            if sha256_file(path) != got["bmp"][tag]:
                problems.append("%s: %s.bmp does not hash to the receipt value" % (cls, tag))
                break
        else:
            # The FIRST BODY line, which is the subject: t61 prints the bodies
            # largest mask first, and a frame may carry more than one body (the
            # Scout reframe also shows a Soldier in a corner). pin-provenance-check
            # A19 reads the receipt's first BODY line too, so taking the last one
            # here wrote a ledger that named the wrong body and the two channels
            # disagreed -- which is exactly what A19 exists to catch.
            body = None
            with open(os.path.join(here, "entity-id.txt"), "r", encoding="utf-8", errors="replace") as fh:
                for line in fh:
                    if line.startswith("BODY "):
                        body = line.rstrip("\r\n")
                        break
            ident = {"ent": None, "model": None,
                     "capture_twice_byte_identical": got["bmp"]["identity"] == got["bmp"]["identity-2"]}
            if body:
                for tok in body.split():
                    if tok.startswith("ent="):
                        ident["ent"] = int(tok[4:])
                    elif tok.startswith("model="):
                        ident["model"] = tok[6:]
            if ident["ent"] is None or not str(ident["model"]).endswith(".mdl"):
                problems.append("%s: the receipt has no usable BODY line" % cls)
                continue
            proposed[cls] = {
                "schema": "t62-class-pixels-provenance/1",
                "class": cls,
                "captured_at": subprocess.run(
                    ["python", "-c",
                     "import datetime,os,sys;print(datetime.datetime.fromtimestamp(os.path.getmtime(sys.argv[1])).astimezone().isoformat(timespec='seconds'))",
                     os.path.join(here, "entity-id.txt")],
                    capture_output=True, text=True).stdout.strip(),
                "read_at": read_at,
                "exe_sha256": recorded,
                "exe_sha256_at_capture": recorded,
                "git_head": head,
                "native_tree_sha256": tree,
                "request": got["request"],
                "expected_bmp_sha256": {t: got["bmp"][t] for t in TAGS},
                "identity": ident,
                "fields": FIELDS,
                "notes": NOTES,
            }

    if problems:
        print("propose-class-pixel-refresh: the pin is not self-consistent, nothing written:")
        for p in problems:
            print("  " + p)
        return 1

    for cls in sorted(proposed):
        new = proposed[cls]
        path = os.path.join(pin, cls, "provenance.json")
        old = None
        if os.path.isfile(path):
            try:
                with open(path, "r", encoding="utf-8") as fh:
                    old = json.load(fh)
            except Exception:  # noqa: BLE001 - an unreadable ledger is simply replaced
                old = None
        changed = [k for k in new if old is None or old.get(k) != new[k]]
        if not changed:
            print("  %-8s unchanged" % cls)
            continue
        print("  %-8s %d key(s): %s" % (cls, len(changed), ", ".join(changed)))
        for k in changed:
            if k in ("expected_bmp_sha256",):
                for t in TAGS:
                    before = (old or {}).get(k, {}).get(t, "<none>")
                    print("      %s: %s -> %s" % (t, str(before)[:12], str(new[k][t])[:12]))
            elif k == "request":
                print("      request: %s -> %s" % (json.dumps((old or {}).get(k)), json.dumps(new[k])))
            elif k == "fields":
                continue
            else:
                print("      %s: %s -> %s" % (k, str((old or {}).get(k))[:24], str(new[k])[:24]))
        if apply_:
            with open(path, "w", encoding="utf-8", newline="\n") as fh:
                json.dump(new, fh, indent=2, ensure_ascii=False)
                fh.write("\n")
            print("      wrote %s" % os.path.relpath(path, REPO).replace(os.sep, "/"))

    print("%s (%d classes)" % ("APPLIED" if apply_ else "DRY-RUN", len(proposed)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
