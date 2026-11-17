#!/usr/bin/env python3
"""Attribute the residual sky-coloured cracks (task-6).

The question a crack pixel has to answer is "does the BSP contain a face that
covers it" -- and that answer has to come out of the file, not out of what this
build happened to draw.  So this script projects every face in the FACES lump
(brush polygons and displacement lattices, independent of the brush-class
whitelist, the cull pass and the emission rules) with the very matrix the
renderer used for the capture, then coverage-tests those triangles at the pixel.

The matrix and the map<->box correspondences come from one --world-face-trace
run: its per-point line carries mvp (four rows) plus mapA/box/mapAll/triScreen,
which is what makes the affine pre-transform solvable; the fitted projection then reproduces
triScreen to 0.105 px on pl_upward_f12 (57 points) and 0.008 px on cp_process_f12 (48 points).

Outcomes per pixel:
  raw face covers it and the product's any= names the same face  -> the face
      was emitted but not drawn (cull/vis) or drawn but overpainted   -> (b)
  raw face covers it and the product's any= does not name it         -> never
      emitted                                                          -> (b)
  no raw face covers it                                              -> (a) the
      asset has no geometry there; the enclosing faces and the measured 3D gap
      between them are reported
(c) sky-pass seams are excluded by construction: every pixel here is enclosed,
has the clear colour nowhere (enclosed_clear_colour_only = 0 at all pinned
poses) and the sky pass painted it, so the sky did draw.

The winding test alone cannot settle facing: this script's raw extraction orders the
displacement lattice differently from the emitter, so a second, independent reading is
taken from the BSP plane lump -- the capture eye is on a face's front side when
dot(normal, eye) - dist > epsilon.  Every hit is also measured against the three projected
edges, because a hit within a fraction of a pixel of an edge is a silhouette call, not a hole.

usage:
  world-disp-param-crack-attrib.py --pose up0 \
      --map "D:/SteamLibrary/steamapps/common/Team Fortress 2/tf/maps/pl_upward_f12.bsp" \
      --points .scratch/disp-param/attr/up0.json \
      --trace .scratch/disp-param/attr/up0-all.trace \
      --calib-trace .scratch/disp-param/attr/up0.trace \
      --frame .scratch/disp-param/after/frames/up0.bmp \
      --out analysis/world-disp-param-attrib-up0.txt \
      --json .scratch/disp-param/attr/up0-attrib.json \
      --dump-pixels .scratch/disp-param/attr/up0-labels.json

--map wants a full path ending in .bsp (a bare map name resolves to tf/<name> and raises
FileNotFoundError).  --calib-trace is the ordinary pose trace, used only for the front/back
calibration, because an all-pixel trace contains crack pixels only and has no drawn rows to
calibrate from.  --frame sets the projection size from the same run.
"""
import argparse
import importlib.util
import json
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
CHECKER = os.path.join(HERE, "world-disp-param-check.py")


def load_checker():
    spec = importlib.util.spec_from_file_location("dispcheck", CHECKER)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


display = load_checker()

LUMP_ENTITIES = 0
LUMP_PLANES = 1
LUMP_TEXDATA = 2
LUMP_TEXINFO = 6
LUMP_FACES = 7
LUMP_MODELS = 14
LUMP_TEXDATA_STRING_DATA = 43
LUMP_TEXDATA_STRING_TABLE = 44

TEXINFO_SIZE = 72
MODEL_SIZE = 48
TEXDATA_SIZE = 32

SURF_SKY = 0x4
SURF_WARP = 0x8
SURF_NODRAW = 0x20
SURF_HINT = 0x40
SURF_SKIP = 0x80

STATIC_BRUSH_CLASSES = {"func_brush", "func_wall", "func_lod", "func_illusionary"}


def read_string(blob, offset):
    if offset < 0 or offset >= len(blob):
        return ""
    end = blob.find(b"\0", offset)
    if end < 0:
        end = len(blob)
    return blob[offset:end].decode("latin-1", "replace")


class RawBsp(display.Bsp):
    """The checker's BSP reader plus the lumps a *material/class* answer needs."""

    def __init__(self, path):
        super().__init__(path)
        self.planes = self._lump(LUMP_PLANES)
        self.texdata = self._lump(LUMP_TEXDATA)
        self.texinfo = self._lump(LUMP_TEXINFO)
        self.models = self._lump(LUMP_MODELS)
        self.entities = self._lump(LUMP_ENTITIES)
        self.stringData = self._lump(LUMP_TEXDATA_STRING_DATA)
        self.stringTable = self._lump(LUMP_TEXDATA_STRING_TABLE)
        self.names = {}
        for i in range(len(self.texdata) // TEXDATA_SIZE):
            ident = struct.unpack_from("<i", self.texdata, i * TEXDATA_SIZE + 12)[0]
            if 0 <= ident and (ident + 1) * 4 <= len(self.stringTable):
                offset = struct.unpack_from("<i", self.stringTable, ident * 4)[0]
                self.names[i] = read_string(self.stringData, offset)
        self.faceModel = [0] * (len(self.faces) // 56)
        self.modelClass = {}
        self._read_models()
        self._read_entities()
        self._triangles = None

    def _read_models(self):
        for index in range(len(self.models) // MODEL_SIZE):
            first = struct.unpack_from("<i", self.models, index * MODEL_SIZE + 40)[0]
            count = struct.unpack_from("<i", self.models, index * MODEL_SIZE + 44)[0]
            if first < 0 or count <= 0:
                continue
            for face in range(first, min(first + count, len(self.faceModel))):
                self.faceModel[face] = index

    def _read_entities(self):
        text = self.entities.decode("latin-1", "replace")
        blocks = []
        current = {}
        in_block = False
        i = 0
        while i < len(text):
            c = text[i]
            if c == "{":
                current = {}
                in_block = True
                i += 1
                continue
            if c == "}":
                if in_block:
                    blocks.append(current)
                in_block = False
                i += 1
                continue
            if c != '"':
                i += 1
                continue
            key_end = text.find('"', i + 1)
            if key_end < 0:
                break
            key = text[i + 1:key_end]
            at = key_end + 1
            while at < len(text) and text[at] in " \t\r\n":
                at += 1
            if at < len(text) and text[at] == '"':
                value_end = text.find('"', at + 1)
                if value_end < 0:
                    break
                value = text[at + 1:value_end]
                i = value_end + 1
            else:
                value = ""
                i = at
            current[key] = value
        for block in blocks:
            model = block.get("model", "")
            if model.startswith("*"):
                try:
                    index = int(model[1:])
                except ValueError:
                    continue
                self.modelClass.setdefault(index, block.get("classname", ""))

    def face_texinfo(self, face):
        return struct.unpack_from("<h", self.faces, face * 56 + 10)[0]

    def face_material(self, face):
        info = self.face_texinfo(face)
        if info < 0 or (info + 1) * TEXINFO_SIZE > len(self.texinfo):
            return "?"
        index = struct.unpack_from("<i", self.texinfo, info * TEXINFO_SIZE + 68)[0]
        return self.names.get(index, "?texdata%d" % index)

    def face_flags(self, face):
        info = self.face_texinfo(face)
        if info < 0 or (info + 1) * TEXINFO_SIZE > len(self.texinfo):
            return 0
        return struct.unpack_from("<i", self.texinfo, info * TEXINFO_SIZE + 64)[0]

    def face_plane(self, face):
        index = struct.unpack_from("<H", self.faces, face * 56)[0]
        if (index + 1) * 20 > len(self.planes):
            return None
        normal = struct.unpack_from("<3f", self.planes, index * 20)
        dist = struct.unpack_from("<f", self.planes, index * 20 + 12)[0]
        return normal, dist

    def face_dispinfo(self, face):
        return struct.unpack_from("<h", self.faces, face * 56 + 12)[0]

    def face_kind(self, face):
        di = self.face_dispinfo(face)
        if di >= 0 and di < self.ndisp:
            poly = self.polygon(face)
            usable = len(poly) == 4 and display.corner_of(poly, self.d_start(di))[1] <= 1.0 \
                and 2 <= self.d_power(di) <= 4
            return "displacement" if usable else "displacement-fallback"
        flags = self.face_flags(face)
        if flags & SURF_SKY:
            return "sky"
        if flags & SURF_WARP:
            return "water"
        model = self.faceModel[face]
        if model > 0:
            return "brush(%s)" % (self.modelClass.get(model, "unknown") or "unknown")
        return "brush"

    def face_model_class(self, face):
        model = self.faceModel[face]
        if model == 0:
            return "worldspawn"
        return self.modelClass.get(model, "") or "unknown"

    def raw_triangles(self):
        """Every triangle the file says is there: brush polygons fanned, and
        displacement faces as their engine-grid cells (the flat quad only when
        the grid is unusable, which is also what the product falls back to)."""
        if self._triangles is not None:
            return self._triangles
        out = []
        for face in range(len(self.faces) // 56):
            poly = self.polygon(face)
            if len(poly) < 3:
                continue
            kind = self.face_kind(face)
            if kind == "displacement":
                di = self.face_dispinfo(face)
                grid = display.grid_engine(self, di)
                if grid is None:
                    continue
                size = len(grid)
                for i in range(size - 1):
                    for j in range(size - 1):
                        a = grid[i][j]
                        b = grid[i + 1][j]
                        c = grid[i + 1][j + 1]
                        d = grid[i][j + 1]
                        out.append((face, a, b, c))
                        out.append((face, a, c, d))
                continue
            for k in range(1, len(poly) - 1):
                out.append((face, poly[0], poly[k], poly[k + 1]))
        self._triangles = out
        return out


# ---------------------------------------------------------------- trace parsing

MILLIS = re.compile(r"^\s*[0-9.]+\s+")


def decode_text(path):
    raw = open(path, "rb").read()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        return raw.decode("utf-16", "replace")
    if raw[1:2] == b"\x00":
        return raw.decode("utf-16-le", "replace")
    return raw.decode("utf-8", "replace")


DESCRIBE = re.compile(r"face=(-?\d+) material=(\S+) tri=(-?\d+) depth=([-0-9.eE+]+)")


def parse_describe(text):
    if text == "-" or not text:
        return None
    match = DESCRIBE.search(text)
    if not match:
        return {"raw": text}
    return {"face": int(match.group(1)), "material": match.group(2),
            "tri": int(match.group(3)), "depth": float(match.group(4))}


def parse_hole_line(line):
    at = line.find("hole-trace point=")
    if at < 0:
        return None
    rest = line[at + len("hole-trace point="):]
    head = rest.split(" ", 1)[0]
    try:
        x, y = (int(v) for v in head.split(","))
    except ValueError:
        return None
    out = {"point": (x, y)}
    for key in ("drawn", "any", "sky"):
        token = key + "="
        start = rest.find(token)
        if start < 0:
            out[key] = None
            continue
        start += len(token)
        end = len(rest)
        for other in ("drawn=", "any=", "sky=", "frameDepth=", "lightluv="):
            if other == token:
                continue
            found = rest.find(other, start)
            if found >= 0:
                end = min(end, found)
        out[key] = parse_describe(rest[start:end].strip())
    depth = re.search(r"frameDepth=([-0-9.eE+]+)", rest)
    out["frameDepth"] = float(depth.group(1)) if depth else None
    return out


def parse_trace(path, width, height):
    """Everything the capture said: the matrix, the calibration vertices, the
    eye and the per-point hole-trace rows."""
    text = decode_text(path)
    rows = {}
    calibration = []
    holes = {}
    eye = None
    box = None
    for raw_line in text.splitlines():
        line = MILLIS.sub("", raw_line.strip())
        if "world mvp row=" in line:
            fields = line.split("world mvp row=")[1].split()
            rows[int(fields[0])] = [float(v) for v in fields[1:5]]
            continue
        if "mapAll=" in line and "triScreen=" in line:
            try:
                screen = line.split("triScreen=")[1].split(" ")[0].split(";")
                maps = line.split("mapAll=")[1].split(" ")[0].split(";")
                points = [[float(v) for v in item.split(",")] for item in maps]
                projected = [[float(v) for v in item.split(",")] for item in screen]
                if len(points) == 3 and len(projected) == 3:
                    calibration.append((points, projected))
            except (IndexError, ValueError):
                pass
            if "box=" in line:
                try:
                    box = [float(v) for v in line.split("box=")[1].split(" ")[0].split(",")]
                except ValueError:
                    pass
            continue
        if "camera: capture eye=" in line:
            try:
                eye = [float(v) for v in line.split("camera: capture eye=")[1].split(",")[:3]]
            except ValueError:
                pass
            continue
        hole = parse_hole_line(line)
        if hole is not None:
            holes[hole["point"]] = hole
    mvp = None
    if len(rows) == 4:
        mvp = [rows[r] for r in range(4)]
    return {"mvp": mvp, "calibration": calibration, "holes": holes, "eye": eye,
            "box": box, "width": width, "height": height}


# ------------------------------------------------------- projection calibration

def clip_w(mvp, box):
    """Clip-space w for a box-space point: the m[3],m[7],m[11],m[15] column."""
    return box[0] * mvp[0][3] + box[1] * mvp[1][3] + box[2] * mvp[2][3] + mvp[3][3]


def project_box(mvp, box, scale=None):
    """The renderer's own projectMapPoint, in box space.

    m is mvp[16] as the trace prints it, one row per line, and the shader
    multiplies a row vector: clip_x = x*m[0] + y*m[4] + z*m[8] + m[12]. So the
    coefficient of x in result row r is mvp[r][0], not mvp[0][r] -- writing it
    transposed is what made the first calibration attempt miss by ten pixels.
    """
    cx = box[0] * mvp[0][0] + box[1] * mvp[1][0] + box[2] * mvp[2][0] + mvp[3][0]
    cy = box[0] * mvp[0][1] + box[1] * mvp[1][1] + box[2] * mvp[2][1] + mvp[3][1]
    cz = box[0] * mvp[0][2] + box[1] * mvp[1][2] + box[2] * mvp[2][2] + mvp[3][2]
    cw = box[0] * mvp[0][3] + box[1] * mvp[1][3] + box[2] * mvp[2][3] + mvp[3][3]
    return cx / cw, cy / cw, cz / cw, cw


class Transform:
    """world -> box: (x - centerX) * scale, (y - centerY) * scale,
    (z - minZ) / spanZ * 0.8 + 0.1.  Unknowns are fitted to the capture's own
    mapAll/triScreen pairs, with the printed box= line only as a starting guess
    (it is printed to six decimals, i.e. about five pixels of screen error)."""

    def __init__(self, mvp, calibration, box, width, height):
        self.mvp = mvp
        self.width = width
        self.height = height
        self.start = box
        params = [box[0], box[1], box[2], box[3], box[4]]
        params = self._refine(params, calibration)
        self.scale, self.centerX, self.centerY, self.minZ, self.spanZ = params
        self.residual = self._residual(params, calibration)

    def box_of(self, point):
        return ((point[0] - self.centerX) * self.scale,
                (point[1] - self.centerY) * self.scale,
                (point[2] - self.minZ) / self.spanZ * 0.8 + 0.1)

    def map_of(self, box):
        return (box[0] / self.scale + self.centerX,
                box[1] / self.scale + self.centerY,
                (box[2] - 0.1) / 0.8 * self.spanZ + self.minZ)

    def screen_of(self, point):
        x, y, depth, cw = project_box(self.mvp, self.box_of(point))
        return ((x * 0.5 + 0.5) * self.width, (0.5 - y * 0.5) * self.height, depth, cw)

    def _screens(self, params, points):
        scale, centerX, centerY, minZ, spanZ = params
        out = []
        for point in points:
            box = ((point[0] - centerX) * scale, (point[1] - centerY) * scale,
                   (point[2] - minZ) / spanZ * 0.8 + 0.1)
            x, y, depth, cw = project_box(self.mvp, box)
            out.append(((x * 0.5 + 0.5) * self.width, (0.5 - y * 0.5) * self.height))
        return out

    def _residual(self, params, calibration):
        worst = 0.0
        for points, projected in calibration:
            for got, want in zip(self._screens(params, points), projected):
                if not (math.isfinite(got[0]) and math.isfinite(got[1])):
                    return float("inf")
                worst = max(worst, abs(got[0] - want[0]), abs(got[1] - want[1]))
        return worst

    def _refine(self, params, calibration, rounds=40):
        """Gauss-Newton on the five pre-transform unknowns.

        The box= line is printed to three decimals, worth about nine pixels on
        screen, so the printed values are only a starting guess. Five unknowns
        against two equations per calibration vertex: well determined as long
        as the calibration points span the view, which the capture's own
        tri-proj points do.
        """
        if not calibration:
            return list(params)
        best = list(params)
        best_res = self._residual(best, calibration)

        def residuals(values):
            out = []
            for points, projected in calibration:
                for got, want in zip(self._screens(values, points), projected):
                    out.append(got[0] - want[0])
                    out.append(got[1] - want[1])
            return out

        for _ in range(rounds):
            base = residuals(best)
            if not base or max(abs(value) for value in base) < 0.02:
                break
            steps = [abs(best[0]) * 1.0e-3, 1.0e-2, 1.0e-2, 1.0e-2, 1.0e-2]
            jacobian = []
            for axis in range(5):
                trial = list(best)
                trial[axis] += steps[axis]
                column = [(a - b) / steps[axis] for a, b in zip(residuals(trial), base)]
                jacobian.append(column)
            normal = [[sum(jacobian[i][row] * jacobian[j][row] for row in range(len(base)))
                       for j in range(5)] for i in range(5)]
            target = [-sum(jacobian[i][row] * base[row] for row in range(len(base)))
                      for i in range(5)]
            for i in range(5):
                normal[i][i] *= 1.000001
            delta = solve_n(normal, target)
            if delta is None:
                break
            accepted = False
            shrink = 1.0
            for _attempt in range(6):
                candidate = [best[i] + delta[i] * shrink for i in range(5)]
                res = self._residual(candidate, calibration)
                if math.isfinite(res) and res < best_res:
                    best, best_res, accepted = candidate, res, True
                    break
                shrink *= 0.5
            if not accepted:
                break
        return best

    def ray(self, px, py):
        """Screen pixel -> map-space ray (near and far point)."""
        ndc_x = (px + 0.5) / self.width * 2.0 - 1.0
        ndc_y = 1.0 - (py + 0.5) / self.height * 2.0
        points = []
        for depth in (0.0, 1.0):
            # row-vector convention again: result row r = box . column r.
            m = [[self.mvp[0][0] - ndc_x * self.mvp[0][3],
                  self.mvp[1][0] - ndc_x * self.mvp[1][3],
                  self.mvp[2][0] - ndc_x * self.mvp[2][3]],
                 [self.mvp[0][1] - ndc_y * self.mvp[0][3],
                  self.mvp[1][1] - ndc_y * self.mvp[1][3],
                  self.mvp[2][1] - ndc_y * self.mvp[2][3]],
                 [self.mvp[0][2] - depth * self.mvp[0][3],
                  self.mvp[1][2] - depth * self.mvp[1][3],
                  self.mvp[2][2] - depth * self.mvp[2][3]]]
            rhs = [ndc_x * self.mvp[3][3] - self.mvp[3][0],
                   ndc_y * self.mvp[3][3] - self.mvp[3][1],
                   depth * self.mvp[3][3] - self.mvp[3][2]]
            box = solve3(m, rhs)
            if box is None:
                return None
            points.append(self.map_of(box))
        delta = [points[1][k] - points[0][k] for k in range(3)]
        length = math.sqrt(sum(v * v for v in delta))
        if length <= 0.0 or not math.isfinite(length):
            return None
        return points[0], [v / length for v in delta]


def solve3(m, rhs):
    a = [row[:] + [rhs[i]] for i, row in enumerate(m)]
    for col in range(3):
        pivot = max(range(col, 3), key=lambda r: abs(a[r][col]))
        if abs(a[pivot][col]) < 1e-12:
            return None
        a[col], a[pivot] = a[pivot], a[col]
        for row in range(3):
            if row == col:
                continue
            factor = a[row][col] / a[col][col]
            for k in range(col, 4):
                a[row][k] -= factor * a[col][k]
    return [a[i][3] / a[i][i] for i in range(3)]


def solve_n(matrix, rhs):
    """Gauss-Jordan with partial pivoting for the 5x5 normal equations."""
    n = len(matrix)
    a = [list(matrix[i]) + [rhs[i]] for i in range(n)]
    for col in range(n):
        pivot = max(range(col, n), key=lambda r: abs(a[r][col]))
        if abs(a[pivot][col]) < 1e-14:
            return None
        a[col], a[pivot] = a[pivot], a[col]
        for row in range(n):
            if row == col:
                continue
            factor = a[row][col] / a[col][col]
            for k in range(col, n + 1):
                a[row][k] -= factor * a[col][k]
    return [a[i][n] / a[i][i] for i in range(n)]


def bmp_size(path):
    """The capture frame is written at the render target size, so its header is
    the authority for the projection's width and height."""
    with open(path, "rb") as handle:
        head = handle.read(26)
    width, height = struct.unpack_from("<ii", head, 18)
    return width, abs(height)


# ------------------------------------------------------------ raw face coverage

def build_screen_triangles(transform, triangles, width, height):
    """Project every raw triangle and keep the screen-space AABB plus the
    per-vertex depth. Near-plane crossing triangles are clipped, not dropped."""
    out = []
    near = 1.0e-5
    for face, a, b, c in triangles:
        poly = [a, b, c]
        boxes = [transform.box_of(p) for p in poly]
        ws = [clip_w(transform.mvp, box) for box in boxes]
        if max(ws) < near:
            continue
        if min(ws) < near:
            clipped = []
            for i in range(len(boxes)):
                nxt = (i + 1) % len(boxes)
                wi, wj = ws[i], ws[nxt]
                clipped.append((boxes[i], wi))
                if (wi - near) * (wj - near) < 0.0:
                    t = (near - wi) / (wj - wi)
                    clipped.append(([boxes[i][k] + (boxes[nxt][k] - boxes[i][k]) * t for k in range(3)], near))
            boxes = [entry[0] for entry in clipped]
        screen = []
        for box in boxes:
            x, y, depth, cw = project_box(transform.mvp, box)
            if cw <= near or not math.isfinite(cw):
                screen = []
                break
            screen.append(((x * 0.5 + 0.5) * width, (0.5 - y * 0.5) * height, depth))
        if len(screen) < 3:
            continue
        for k in range(1, len(screen) - 1):
            tri = (screen[0], screen[k], screen[k + 1])
            xs = [p[0] for p in tri]
            ys = [p[1] for p in tri]
            winding = ((tri[1][0] - tri[0][0]) * (tri[2][1] - tri[0][1])
                       - (tri[2][0] - tri[0][0]) * (tri[1][1] - tri[0][1]))
            out.append((min(xs), max(xs), min(ys), max(ys), tri, face, winding))
    return out


def coverage(screen_triangles, pixel, width, height, front_sign=0):
    """What the lump says is behind one pixel: (nearest_any, nearest_front).

    nearest_any is the nearest triangle of any orientation as (depth, face,
    winding); nearest_front is the nearest front-facing one as (depth, face).
    Only a front-facing hit is geometry a rasteriser would paint -- back faces
    are culled and the face behind them shows -- so the pair separates "the
    brush is there but you are looking at its back" from "no brush at all".

    Fill rule: the pixel centre inside the triangle, edges included within a
    hundredth of a pixel. Winding is the signed screen-space area; once the
    front/back convention is calibrated it is what separates "the lump has a
    face here" from "the lump has a face here that nobody would ever draw"."""
    px, py = pixel[0] + 0.5, pixel[1] + 0.5
    best = None
    best_front = None
    for lo_x, hi_x, lo_y, hi_y, tri, face, winding in screen_triangles:
        if px < lo_x - 0.01 or px > hi_x + 0.01 or py < lo_y - 0.01 or py > hi_y + 0.01:
            continue
        (x0, y0, d0), (x1, y1, d1), (x2, y2, d2) = tri
        denominator = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(denominator) < 1e-12:
            continue
        l0 = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) / denominator
        l1 = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) / denominator
        l2 = 1.0 - l0 - l1
        if l0 < -0.01 or l1 < -0.01 or l2 < -0.01:
            continue
        depth = l0 * d0 + l1 * d1 + l2 * d2
        if best is None or depth < best[0]:
            best = (depth, face, winding)
        if front_sign and (1 if winding > 0 else -1) == front_sign:
            if best_front is None or depth < best_front[0]:
                best_front = (depth, face)
    return best, best_front


def point_edge_distance(px, py, a, b):
    """Distance in pixels from a point to a screen-space line segment's line."""
    ax, ay = a[0], a[1]
    dx, dy = b[0] - ax, b[1] - ay
    length = math.hypot(dx, dy)
    if length < 1e-9:
        return float("inf")
    return abs((px - ax) * dy - (py - ay) * dx) / length


def plane_coverage(bsp, eye, screen_triangles, pixel, width, height, epsilon=0.01):
    """Nearest raw triangle covering the pixel whose face plane faces the eye.

    Returns (depth, face, edge_px) where edge_px is the pixel distance from the
    sample point to the nearest edge of the projected triangle. A hit with
    edge_px well under a pixel is a silhouette/edge call, not a surface: it says
    the pixel sits on the very rim of the face, which is where a projection and
    a rasteriser are allowed to disagree about who owns the pixel.
    """
    if eye is None:
        return None
    px, py = pixel[0] + 0.5, pixel[1] + 0.5
    best = None
    for lo_x, hi_x, lo_y, hi_y, tri, face, _winding in screen_triangles:
        if px < lo_x - 0.01 or px > hi_x + 0.01 or py < lo_y - 0.01 or py > hi_y + 0.01:
            continue
        plane = bsp.face_plane(face)
        if plane is None:
            continue
        normal, dist = plane
        side = normal[0] * eye[0] + normal[1] * eye[1] + normal[2] * eye[2] - dist
        if side <= epsilon:
            continue
        (x0, y0, d0), (x1, y1, d1), (x2, y2, d2) = tri
        denominator = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
        if abs(denominator) < 1e-12:
            continue
        l0 = ((y1 - y2) * (px - x2) + (x2 - x1) * (py - y2)) / denominator
        l1 = ((y2 - y0) * (px - x2) + (x0 - x2) * (py - y2)) / denominator
        l2 = 1.0 - l0 - l1
        if l0 < -0.01 or l1 < -0.01 or l2 < -0.01:
            continue
        depth = l0 * d0 + l1 * d1 + l2 * d2
        edge_px = min(point_edge_distance(px, py, tri[0], tri[1]),
                      point_edge_distance(px, py, tri[1], tri[2]),
                      point_edge_distance(px, py, tri[2], tri[0]))
        if best is None or depth < best[0]:
            best = (depth, face, edge_px)
    return best


def calibrate_facing(trace, screen_triangles, width, height):
    """Decide which screen-space winding sign this rasteriser treats as front,
    and check the projection against the product's own answers.

    The trace already contains both answers: a row with a drawn face is a pixel
    where a front-facing triangle survived cull and clip; a row with any but no
    drawn is a pixel where the nearest triangle was rejected. Calibrating the
    convention from the trace beats trusting a remembered D3D default, and the
    face-id agreement rate is the projection's own regression check.
    """
    drawn_total = 0
    drawn_sign = {1: 0, -1: 0}
    id_match = 0
    id_total = 0
    culled_total = 0
    culled_sign = {1: 0, -1: 0}
    unmatched = 0
    by_kind = {}
    for point, row in trace["holes"].items():
        hit, _hit_front = coverage(screen_triangles, point, width, height)
        if hit is None:
            unmatched += 1
            continue
        _depth, face, winding = hit
        sign = 1 if winding > 0 else -1
        drawn = row.get("drawn")
        any_hit = row.get("any")
        if isinstance(drawn, dict) and "face" in drawn:
            drawn_total += 1
            drawn_sign[sign] += 1
            id_total += 1
            if drawn["face"] == face:
                id_match += 1
            kind = str(drawn.get("kind", "?"))
            entry = by_kind.setdefault(kind, {1: 0, -1: 0, "match": 0, "total": 0})
            entry[sign] += 1
            entry["total"] += 1
            if drawn["face"] == face:
                entry["match"] += 1
        elif isinstance(any_hit, dict) and "face" in any_hit:
            culled_total += 1
            culled_sign[sign] += 1
    front = 1 if drawn_sign[1] >= drawn_sign[-1] else -1
    report = ("facing calibration: %d drawn points (sign + agrees %d, sign - agrees %d) "
              "-> front=%+d; %d cull-rejected points (front-sign %d, back-sign %d); "
              "raw nearest face == drawn face at %d of %d points; %d points with no raw coverage"
              % (drawn_total, drawn_sign[1], drawn_sign[-1], front, culled_total,
                 culled_sign[front], culled_sign[-front], id_match, id_total, unmatched))
    if drawn_total == 0:
        report += " [WARNING no drawn calibration points: front sign is a guess]"
    for kind, entry in sorted(by_kind.items()):
        report += ("; drawn kind=%-14s n=%-3d sign+=%-3d sign-=%-3d id-match=%d"
                   % (kind, entry["total"], entry[1], entry[-1], entry["match"]))
    return front, report


def point_polygon_distance(point, poly):
    """Distance from a point to a convex polygon in 3D (plane projection when
    the foot lands inside, nearest edge otherwise)."""
    normal = polygon_normal(poly)
    if normal is None:
        return min(math.dist(point, vertex) for vertex in poly)
    offset = sum(normal[k] * poly[0][k] for k in range(3))
    plane_distance = abs(sum(normal[k] * point[k] for k in range(3)) - offset)
    best = None
    for i in range(len(poly)):
        a = poly[i]
        b = poly[(i + 1) % len(poly)]
        d = segment_distance(point, a, b)
        if best is None or d < best:
            best = d
    return min(best, plane_distance) if normal is not None else best


def polygon_normal(poly):
    if len(poly) < 3:
        return None
    u = [poly[1][k] - poly[0][k] for k in range(3)]
    v = [poly[2][k] - poly[0][k] for k in range(3)]
    n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
    length = math.sqrt(sum(value * value for value in n))
    if length <= 0.0:
        return None
    return [value / length for value in n]


def segment_distance(point, a, b):
    ab = [b[k] - a[k] for k in range(3)]
    ap = [point[k] - a[k] for k in range(3)]
    denominator = sum(v * v for v in ab)
    if denominator <= 0.0:
        return math.dist(point, a)
    t = max(0.0, min(1.0, sum(ab[k] * ap[k] for k in range(3)) / denominator))
    closest = [a[k] + ab[k] * t for k in range(3)]
    return math.dist(point, closest)


def polygon_pair_distance(poly_a, poly_b):
    best = None
    for point in poly_a:
        d = point_polygon_distance(point, poly_b)
        if best is None or d < best:
            best = d
    for point in poly_b:
        d = point_polygon_distance(point, poly_a)
        if best is None or d < best:
            best = d
    return best


# ------------------------------------------------------------------ the report

def describe_face(bsp, face):
    info = {"id": face, "kind": bsp.face_kind(face),
            "material": bsp.face_material(face),
            "class": bsp.face_model_class(face),
            "flags": "0x%04x" % (bsp.face_flags(face) & 0xFFFF)}
    di = bsp.face_dispinfo(face)
    if di >= 0:
        info["dispinfo"] = di
    plane = bsp.face_plane(face)
    if plane is not None:
        info["normal"] = [round(v, 3) for v in plane[0]]
        info["dist"] = round(plane[1], 2)
    return info


def main(argv=None):
    parser = argparse.ArgumentParser()
    parser.add_argument("--pose", required=True)
    parser.add_argument("--map", required=True, help="BSP path as the checker's MAPS uses it")
    parser.add_argument("--points", required=True, help="crack-pixels JSON")
    parser.add_argument("--trace", required=True, help="projection capture trace")
    parser.add_argument("--frame", default="", help="capture frame from the same run; its size sets the projection's width/height")
    parser.add_argument("--out", default="")
    parser.add_argument("--tf-root", default=display.TF_ROOT_DEFAULT)
    parser.add_argument("--sample", type=int, default=0, help="caps how many crack pixels are coverage-tested per component (0 = all)")
    parser.add_argument("--json", default="", help="machine-readable sidecar")
    parser.add_argument("--dump-pixels", default="",
                        help="write the per-pixel bucket map (x,y -> bucket) for the\n switch experiments: the same pixel can then be looked up in a frame\n captured with a rule switched off")
    parser.add_argument("--calib-trace", default="",
                        help="trace used only for the front/back calibration; defaults to --trace, "
                             "pass a trace of border pixels when --trace carries only crack pixels")
    parser.add_argument("--front-sign", type=int, default=0, choices=[0, 1, -1],
                        help="override the calibrated screen-area sign (0 = calibrate)")
    args = parser.parse_args(argv)

    payload = json.load(open(args.points, encoding="utf-8"))
    width, height = payload["size"]
    frame_note = ""
    if args.frame:
        width, height = bmp_size(args.frame)
        if (width, height) != tuple(payload["size"]):
            frame_note = ("WARNING crack pixels were measured on %dx%d but this capture "
                          "projects into %dx%d; pixel coordinates are not comparable"
                          % (payload["size"][0], payload["size"][1], width, height))
    trace = parse_trace(args.trace, width, height)
    if trace["mvp"] is None:
        raise SystemExit("trace has no mvp rows - was --world-face-trace on a point that hit geometry?")
    bsp_path = display.resolve_bsp(args.map, args.map, args.tf_root, args.tf_root)
    bsp = RawBsp(bsp_path)
    transform = Transform(trace["mvp"], trace["calibration"], trace["box"] or [0.0, 0.0, 0.0, 0.0, 1.0], width, height)
    lines = []
    def emit(text=""):
        lines.append(text)

    emit("%s crack attribution" % args.pose)
    emit("map %s" % bsp_path)
    emit("trace %s" % args.trace)
    emit("transform scale=%.9f centerX=%.4f centerY=%.4f minZ=%.4f spanZ=%.4f calibration_residual=%.4f px over %d points"
         % (transform.scale, transform.centerX, transform.centerY, transform.minZ, transform.spanZ,
            transform.residual, sum(len(points) for points, _ in trace["calibration"])))
    emit("projection %dx%d from %s" % (width, height, args.frame or "crack JSON"))
    if frame_note:
        emit(frame_note)
    emit("eye %s" % (["%.3f" % v for v in trace["eye"]] if trace["eye"] else "?"))
    emit("faces=%d triangles=%d" % (len(bsp.faces) // 56, len(bsp.raw_triangles())))
    emit()

    raw_triangles = bsp.raw_triangles()
    solid = [entry for entry in raw_triangles
             if not (bsp.face_flags(entry[0]) & (SURF_SKY | SURF_WARP))]
    screen_triangles = build_screen_triangles(transform, solid, width, height)
    emit("raw triangles=%d solid=%d skipped(sky/water)=%d; projected on screen=%d"
         % (len(raw_triangles), len(solid), len(raw_triangles) - len(solid), len(screen_triangles)))
    calib = trace
    if args.calib_trace:
        calib = parse_trace(args.calib_trace, width, height)
        emit("calibration trace %s" % args.calib_trace)
    front_sign, facing_report = calibrate_facing(calib, screen_triangles, width, height)
    if args.front_sign:
        front_sign = args.front_sign
        facing_report += " (front sign overridden to %+d)" % front_sign
    emit(facing_report)
    emit()

    results = []
    pixel_labels = {}
    for index, component in enumerate(payload["components"]):
        pixels = [tuple(p) for p in (component.get("points")
                                     or (component["samples"] + component["border"]))]
        limit = args.sample or len(pixels)
        tested = display.spread(pixels, limit) if limit < len(pixels) else pixels
        trace_points = [tuple(p) for p in component["samples"]] + [tuple(p) for p in component["border"]]
        covered = []
        for pixel in tested:
            hit, hit_front = coverage(screen_triangles, pixel, width, height, front_sign)
            if hit is not None or hit_front is not None:
                covered.append((pixel, hit, hit_front))
        hole_rows = [trace["holes"][point] for point in trace_points if point in trace["holes"]]
        drawn_faces = {}
        any_faces = {}
        sky_faces = {}
        for row in hole_rows:
            for key, table in (("drawn", drawn_faces), ("any", any_faces), ("sky", sky_faces)):
                value = row.get(key)
                if isinstance(value, dict) and "face" in value:
                    face = value["face"]
                    table.setdefault(face, [0, 0.0, value.get("material", "?")])
                    table[face][0] += 1
                    table[face][1] += value.get("depth", 0.0)
        static_classes = {"worldspawn", "func_brush", "func_wall", "func_lod",
                          "func_illusionary"}
        raw_faces = {}
        front_faces = {}
        buckets = {}
        excluded = {}
        back_invisible = 0
        back_invisible_class = {}
        back_solid = 0
        back_solid_faces = {}
        for pixel, hit, hit_front in covered:
            if hit is not None:
                depth_all, face_all, _winding = hit
                raw_faces.setdefault(face_all, [0, 0.0])
                raw_faces[face_all][0] += 1
                raw_faces[face_all][1] += depth_all
            if hit_front is None:
                if hit is not None:
                    buckets["a-backface-only"] = buckets.get("a-backface-only", 0) + 1
                    pixel_labels["%d,%d" % pixel] = "a-backface-only"
                    # Which face is it? A trigger/tool brush or a nodraw face is
                    # invisible by design, so the sky behind it is the correct
                    # render; a drawable face means the eye is behind real
                    # geometry. The two read completely differently in a report.
                    back_face = hit[1]
                    back_info = describe_face(bsp, back_face)
                    backflags = bsp.face_flags(back_face) & 0xFFFF
                    if (backflags & SURF_NODRAW) or back_info["class"] not in static_classes:
                        back_invisible += 1
                        key = "%s(flags=0x%04x)" % (back_info["class"], backflags)
                        back_invisible_class[key] = back_invisible_class.get(key, 0) + 1
                    else:
                        back_solid += 1
                        back_solid_faces[back_face] = back_solid_faces.get(back_face, 0) + 1
                continue
            depth, face = hit_front
            front_faces.setdefault(face, [0, 0.0])
            front_faces[face][0] += 1
            front_faces[face][1] += depth
            info = describe_face(bsp, face)
            if bsp.face_flags(face) & SURF_NODRAW:
                bucket = "a-front-is-nodraw"
            elif info["class"] not in static_classes:
                bucket = "b-excluded-class"
                excluded[info["class"]] = excluded.get(info["class"], 0) + 1
            else:
                bucket = "b-frontfacing-not-drawn"
            buckets[bucket] = buckets.get(bucket, 0) + 1
            pixel_labels["%d,%d" % pixel] = bucket
        missing = len(tested) - len(covered)
        buckets["a-no-face-at-all"] = missing
        for pixel in tested:
            pixel_labels.setdefault("%d,%d" % pixel, "a-no-face-at-all")
        # --- the map's own answer: is the camera on the face's front side? ------
        # The winding reading depends on triangle order, and my extraction orders
        # the displacement lattice differently from the product's emitter (which
        # orients its triangles with pushTriangle(..., true)). The BSP plane is
        # the authoritative facing: the engine draws a face from the side its
        # plane normal points to, and the winding is supposed to follow from
        # that. Classifying a second time from the planes lump therefore tests
        # the attribution, not just repeats it -- where the two readings disagree
        # the winding is the suspect.
        plane_buckets = {}
        plane_faces = {}
        plane_vs_winding = {}
        plane_inside = {}
        for pixel in tested:
            plane_hit = plane_coverage(bsp, trace["eye"], screen_triangles, pixel, width, height)
            winding_bucket = pixel_labels.get("%d,%d" % pixel, "a-no-face-at-all")
            if plane_hit is None:
                bucket_plane = "a-plane-back-or-nothing"
            else:
                _depth, face, edge_px = plane_hit
                plane_faces[face] = plane_faces.get(face, 0) + 1
                row = trace["holes"].get(pixel)
                any_face = row.get("any") if isinstance(row, dict) else None
                has_display = isinstance(any_face, dict) and "face" in any_face
                bucket_plane = ("b-plane-front-display-has-it" if has_display
                                else "b-plane-front-display-lacks-it")
                plane_inside.setdefault(bucket_plane, []).append(edge_px)
            plane_buckets[bucket_plane] = plane_buckets.get(bucket_plane, 0) + 1
            key = "%s | %s" % (winding_bucket, bucket_plane)
            plane_vs_winding[key] = plane_vs_winding.get(key, 0) + 1

        if missing == len(tested):
            verdict = "a"
        elif missing:
            verdict = "mixed"
        else:
            verdict = "covered"
        classification = sorted(buckets)
        emit("-" * 78)
        emit("component %d: %d px bbox=%s colours=%s" % (index, component["pixels"], component["bbox"],
                                                         component["colours"][:3]))
        emit("  coverage: tested=%d covered=%d missing=%d verdict=%s" % (len(tested), len(covered), missing, verdict))
        emit("  border faces (drawn at the enclosing pixels):")
        for face, (count, depth_sum, material) in sorted(drawn_faces.items(), key=lambda kv: -kv[1][0])[:8]:
            info = describe_face(bsp, face)
            emit("    face %-7d n=%-4d depth=%.4f kind=%-24s class=%-16s material=%s"
                 % (face, count, depth_sum / count, info["kind"], info["class"], info["material"]))
        emit("  any= faces (display map, cull/clip ignored):")
        for face, (count, depth_sum, material) in sorted(any_faces.items(), key=lambda kv: -kv[1][0])[:8]:
            info = describe_face(bsp, face)
            emit("    face %-7d n=%-4d depth=%.4f kind=%-24s class=%-16s material=%s"
                 % (face, count, depth_sum / count, info["kind"], info["class"], info["material"]))
        emit("  sky faces at the crack pixels:")
        for face, (count, depth_sum, material) in sorted(sky_faces.items(), key=lambda kv: -kv[1][0])[:6]:
            info = describe_face(bsp, face)
            emit("    face %-7d n=%-4d depth=%.4f kind=%-24s material=%s"
                 % (face, count, depth_sum / count, info["kind"], info["material"]))
        emit("  front-facing lump faces at the tested pixels (what a correct rasteriser would draw):")
        if front_faces:
            for face, (count, depth_sum) in sorted(front_faces.items(), key=lambda kv: -kv[1][0])[:8]:
                info = describe_face(bsp, face)
                emit("    face %-7d n=%-4d depth=%.4f kind=%-24s class=%-16s material=%s flags=%s"
                     % (face, count, depth_sum / count, info["kind"], info["class"],
                        info["material"], info["flags"]))
        else:
            emit("    none - every tested pixel is behind a back face or empty space")
        emit("  raw BSP coverage at the tested pixels (orientation-blind):")
        if raw_faces:
            for face, (count, depth_sum) in sorted(raw_faces.items(), key=lambda kv: -kv[1][0])[:8]:
                info = describe_face(bsp, face)
                emit("    face %-7d n=%-4d depth=%.4f kind=%-24s class=%-16s material=%s"
                     % (face, count, depth_sum / count, info["kind"], info["class"], info["material"]))
        else:
            emit("    none - no face in the FACES lump covers a tested pixel")
        gap = None
        border_ids = [face for face in sorted(drawn_faces, key=lambda f: -drawn_faces[f][0])[:2]]
        if missing and len(border_ids) >= 2:
            poly_a = bsp.polygon(border_ids[0])
            poly_b = bsp.polygon(border_ids[1])
            if len(poly_a) >= 3 and len(poly_b) >= 3:
                gap = polygon_pair_distance(poly_a, poly_b)
                emit("  gap: nearest distance between the two enclosing faces = %.3f map units" % gap)
        emit("  buckets: %s" % ", ".join("%s=%d" % item for item in sorted(buckets.items())))
        emit("  plane-side reading (BSP plane says the eye is on the face's front side; independent of winding):")
        for bucket_plane, count in sorted(plane_buckets.items(), key=lambda kv: (-kv[1], kv[0])):
            emit("    %-38s %d" % (bucket_plane, count))
        if plane_faces:
            emit("    nearest plane-front lump faces:")
            for face, count in sorted(plane_faces.items(), key=lambda kv: (-kv[1], kv[0]))[:8]:
                info = describe_face(bsp, face)
                emit("      face %-7d n=%-4d kind=%-24s class=%-16s material=%s"
                     % (face, count, info["kind"], info["class"], info["material"]))
        for bucket_plane in ("b-plane-front-display-has-it", "b-plane-front-display-lacks-it"):
            values = sorted(plane_inside.get(bucket_plane) or [])
            if not values:
                continue
            near = sum(1 for value in values if value < 1.0)
            emit("    edge distance (%s): n=%d min=%.3f median=%.3f max=%.3f  under-1px=%d"
                 % (bucket_plane, len(values), values[0], values[len(values) // 2],
                    values[-1], near))
        emit("  backface-only pixels, by the face that covers them:")
        emit("    invisible brush face (nodraw flag, or class outside worldspawn/func_*): %d" % back_invisible)
        for key, count in sorted(back_invisible_class.items(), key=lambda kv: (-kv[1], kv[0])):
            emit("      %s n=%d" % (key, count))
        emit("    drawable brush face, i.e. the eye is behind real geometry: %d" % back_solid)
        if back_solid_faces:
            emit("      %s" % ", ".join("face %d n=%d" % item for item in
                                        sorted(back_solid_faces.items(), key=lambda kv: -kv[1])[:6]))
        emit("    winding reading vs plane reading:")
        for key, count in sorted(plane_vs_winding.items(), key=lambda kv: (-kv[1], kv[0])):
            emit("      %-66s %d" % (key, count))

        if excluded:
            emit("  excluded classes: %s" % ", ".join("%s=%d" % item for item in sorted(excluded.items())))
        emit("  classification: %s" % ", ".join(sorted(set(classification))) )
        results.append({
            "index": index,
            "pixels": component["pixels"],
            "bbox": component["bbox"],
            "tested": len(tested),
            "covered": len(covered),
            "missing": missing,
            "verdict": verdict,
            "border": [{"face": face, "count": drawn_faces[face][0]} for face in border_ids],
            "raw": [{"face": face, "count": count} for face, (count, _depth) in
                    sorted(raw_faces.items(), key=lambda kv: -kv[1][0])[:8]],
            "gap_units": gap,
            "buckets": buckets,
            "plane_buckets": plane_buckets,
            "backface_split": {"invisible": back_invisible, "solid": back_solid,
                               "invisible_by_class": back_invisible_class},
            "plane_edge_px": {key: {"n": len(value), "under_1px": sum(1 for v in value if v < 1.0),
                                    "min": min(value), "max": max(value)}
                              for key, value in plane_inside.items()},
            "plane_vs_winding": plane_vs_winding,
            "plane_front": [{"face": face, "count": count} for face, count in
                            sorted(plane_faces.items(), key=lambda kv: -kv[1])[:8]],
            "front": [{"face": face, "count": count} for face, (count, _depth) in
                      sorted(front_faces.items(), key=lambda kv: -kv[1][0])[:8]],
            "excluded": excluded,
            "front_sign": front_sign,
            "classification": sorted(set(classification)),
        })
    text = "\n".join(lines) + "\n"
    if args.out:
        os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
        with open(args.out, "w", encoding="utf-8") as handle:
            handle.write(text)
    if args.json:
        with open(args.json, "w", encoding="utf-8") as handle:
            json.dump({"pose": args.pose, "map": bsp_path, "components": results}, handle, indent=1)
    if args.dump_pixels:
        with open(args.dump_pixels, "w", encoding="utf-8") as handle:
            json.dump({"pose": args.pose, "pixels": pixel_labels}, handle)
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
