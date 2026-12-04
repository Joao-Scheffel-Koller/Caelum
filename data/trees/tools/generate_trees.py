#!/usr/bin/env python3
"""AI-assisted: generate the 3D tree meshes that replace the map's tree billboards.

Usage (from the repository root):
    python3 -I data/trees/tools/generate_trees.py

Standard library only. Deterministic: the same output on every run.

Every model is a unit tree: base at the origin, +Y up, height 1 and crown
width 1 (X and Z in [-0.5, 0.5]). The game scales each instance to the height
and width of the OSM2World billboard it replaces (docs/trees.md).

Writes into data/trees/:
  broadleaf.obj     trunk and branches (tapered cylinders) + crossed foliage cards
  conifer.obj       trunk + tiers of drooping branch cards
  broadleaf_far.obj two crossed quads, the original billboard, for far trees
  conifer_far.obj   idem for conifers
  trees.mtl         materials of all four
  textures/bark.png              procedural bark (made here)
  textures/broadleaf_foliage.png crop of the OSM2World broad-leaved tree image
  textures/conifer_branch.png    crop of the OSM2World coniferous tree image

The two crops come from the OSM2World default style images already in
data/rio/chunks/textures (public domain/CC0, see data/ASSETS.md).
"""
import math
import os
import random
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.dirname(HERE)
RIO_TEXTURES = os.path.join(OUT, "..", "rio", "chunks", "textures")
BROAD_IMAGE = "311ded243f5d_arbaro_tree_broad_leaved.png"
CONIFER_IMAGE = "bcd526a81eba_arbaro_tree_coniferous.png"


# ---------------------------------------------------------------- PNG (RGBA8)
def read_png(path):
    """Decode a non-interlaced 8-bit RGBA or RGB PNG into rows of RGBA bytes."""
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise SystemExit("not a PNG: " + path)
    offset, idat, header = 8, b"", None
    while offset < len(data):
        length, kind = struct.unpack(">I4s", data[offset:offset + 8])
        body = data[offset + 8:offset + 8 + length]
        if kind == b"IHDR":
            header = struct.unpack(">IIBBBBB", body)
        elif kind == b"IDAT":
            idat += body
        offset += 12 + length
    width, height, depth, color, _, _, interlace = header
    if depth != 8 or color not in (2, 6) or interlace:
        raise SystemExit("unsupported PNG format: " + path)
    channels = 4 if color == 6 else 3
    raw = zlib.decompress(idat)
    stride = width * channels
    rows, previous, position = [], bytearray(stride), 0
    for _ in range(height):
        kind = raw[position]
        line = bytearray(raw[position + 1:position + 1 + stride])
        position += 1 + stride
        for i in range(stride):
            left = line[i - channels] if i >= channels else 0
            up = previous[i]
            corner = previous[i - channels] if i >= channels else 0
            if kind == 1:
                line[i] = (line[i] + left) & 255
            elif kind == 2:
                line[i] = (line[i] + up) & 255
            elif kind == 3:
                line[i] = (line[i] + (left + up) // 2) & 255
            elif kind == 4:
                p = left + up - corner
                pa, pb, pc = abs(p - left), abs(p - up), abs(p - corner)
                line[i] = (line[i] + (left if pa <= pb and pa <= pc else up if pb <= pc else corner)) & 255
        previous = line
        if channels == 3:
            line = bytearray(b"".join(bytes(line[i:i + 3]) + b"\xff" for i in range(0, stride, 3)))
        rows.append(line)
    return width, height, rows


def write_png(path, width, height, rows):
    raw = b"".join(b"\x00" + bytes(row) for row in rows)

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff)

    with open(path, "wb") as output:
        output.write(b"\x89PNG\r\n\x1a\n")
        output.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)))
        output.write(chunk(b"IDAT", zlib.compress(raw, 9)))
        output.write(chunk(b"IEND", b""))


def crop(source, target, left, top, right, bottom):
    width, height, rows = read_png(source)
    right, bottom = min(right, width), min(bottom, height)
    out = [rows[y][4 * left:4 * right] for y in range(top, bottom)]
    write_png(target, right - left, bottom - top, out)


def bark_texture(path, width=128, height=256):
    """Vertical bark ridges. Integer frequencies tile in both directions."""
    rng = random.Random(7)
    waves = [(rng.randint(5, 16), rng.randint(1, 4), rng.uniform(0, 2 * math.pi), rng.uniform(.3, 1)) for _ in range(10)]
    rows = []
    for y in range(height):
        row = bytearray()
        v = y / height
        for x in range(width):
            u = x / width
            ridge = 0.0
            for k, m, phase, weight in waves:
                ridge += weight * math.sin(2 * math.pi * (k * u + .12 * math.sin(2 * math.pi * m * v + phase)))
            ridge = .5 + .5 * math.tanh(ridge * .7)            # dark cracks between plates
            grain = rng.uniform(-.10, .10)
            shade = .45 + .45 * ridge + grain
            row += bytes((int(255 * min(1, max(0, c * shade))) for c in (.62, .50, .40))) + b"\xff"
        rows.append(row)
    write_png(path, width, height, rows)


# ---------------------------------------------------------------- OBJ writer
class Mesh:
    def __init__(self):
        self.v, self.vt, self.vn, self.groups = [], [], [], []

    def group(self, name, material):
        self.groups.append((name, material, []))

    def vertex(self, p, uv, n):
        length = math.sqrt(sum(c * c for c in n)) or 1
        self.v.append(p)
        self.vt.append(uv)
        self.vn.append(tuple(c / length for c in n))
        return len(self.v)

    def triangle(self, a, b, c):
        self.groups[-1][2].append((a, b, c))

    def quad(self, a, b, c, d):
        self.triangle(a, b, c)
        self.triangle(a, c, d)

    def triangles(self):
        return sum(len(faces) for _, _, faces in self.groups)

    def write(self, path, header):
        with open(path, "w", newline="\n") as out:
            out.write("# " + header + "\n# Generated by data/trees/tools/generate_trees.py (AI-assisted).\n")
            out.write("mtllib trees.mtl\n")
            for p in self.v:
                out.write("v %.5f %.5f %.5f\n" % p)
            for t in self.vt:
                out.write("vt %.5f %.5f\n" % t)
            for n in self.vn:
                out.write("vn %.5f %.5f %.5f\n" % n)
            for name, material, faces in self.groups:
                out.write("o %s\nusemtl %s\n" % (name, material))
                for face in faces:
                    out.write("f " + " ".join("%d/%d/%d" % (i, i, i) for i in face) + "\n")


def tube(mesh, start, end, r0, r1, sides, segments, v_repeat, u_repeat=1.0):
    """Tapered cylinder from start to end (open ends), UV wrapped around it."""
    axis = [e - s for s, e in zip(start, end)]
    length = math.sqrt(sum(c * c for c in axis))
    axis = [c / length for c in axis]
    helper = (0, 0, 1) if abs(axis[1]) > .9 and abs(axis[2]) < .9 else (0, 1, 0)
    side = cross(axis, helper)
    side = normalize(side)
    other = cross(axis, side)
    rings = []
    for j in range(segments + 1):
        t = j / segments
        center = [s + (e - s) * t for s, e in zip(start, end)]
        radius = r0 + (r1 - r0) * t
        ring = []
        for i in range(sides + 1):
            angle = 2 * math.pi * i / sides
            direction = [math.cos(angle) * a + math.sin(angle) * b for a, b in zip(side, other)]
            point = tuple(c + radius * d for c, d in zip(center, direction))
            ring.append(mesh.vertex(point, (u_repeat * i / sides, v_repeat * t), direction))
        rings.append(ring)
    for j in range(segments):
        for i in range(sides):
            mesh.quad(rings[j][i], rings[j][i + 1], rings[j + 1][i + 1], rings[j + 1][i])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def normalize(a):
    length = math.sqrt(sum(c * c for c in a)) or 1
    return tuple(c / length for c in a)


# ---------------------------------------------------------------- models
def broadleaf():
    rng = random.Random(1047)
    mesh = Mesh()
    mesh.group("trunk", "TREE_BARK")
    # Trunk up into the crown; bark repeats about every 1.5 m on a 10 m tree.
    tube(mesh, (0, 0, 0), (0, .62, 0), .05, .022, 10, 5, 4.0)
    for i in range(6):
        azimuth = 2 * math.pi * (i + rng.uniform(-.2, .2)) / 6
        start_y = rng.uniform(.40, .56)
        reach = rng.uniform(.18, .27)
        end = (reach * math.cos(azimuth), start_y + rng.uniform(.15, .26), reach * math.sin(azimuth))
        tube(mesh, (0, start_y, 0), end, .018, .006, 6, 2, 1.5)
    mesh.group("foliage", "TREE_BROADLEAF_FOLIAGE")
    center = (0, .67, 0)
    radii = (.33, .25, .33)
    cards = 0
    while cards < 56:
        p = [rng.uniform(-1, 1) for _ in range(3)]
        r2 = sum(c * c for c in p)
        if r2 > 1 or r2 < .15:          # keep the cards in the outer part of the crown
            continue
        position = tuple(c + radius * value for c, radius, value in zip(center, radii, p))
        size = rng.uniform(.30, .42)
        yaw = rng.uniform(0, math.pi)
        tilt = rng.uniform(-.45, .45)
        right = (math.cos(yaw), 0, math.sin(yaw))
        facing = (-math.sin(yaw), 0, math.cos(yaw))
        up = tuple(math.cos(tilt) * u + math.sin(tilt) * f for u, f in zip((0, 1, 0), facing))
        corners = []
        for su, sv, uv in ((-1, -1, (0, 0)), (1, -1, (1, 0)), (1, 1, (1, 1)), (-1, 1, (0, 1))):
            point = tuple(c + .5 * size * (su * r + sv * u) for c, r, u in zip(position, right, up))
            # Normals point out of the crown (not out of the card): soft, round lighting.
            outward = [(a - b) / r for a, b, r in zip(point, center, radii)]
            outward[1] += .35
            corners.append(mesh.vertex(point, uv, outward))
        mesh.quad(*corners)
        cards += 1
    return mesh


def conifer():
    rng = random.Random(2077)
    mesh = Mesh()
    mesh.group("trunk", "TREE_BARK")
    tube(mesh, (0, 0, 0), (0, .97, 0), .035, .004, 8, 8, 6.0)
    mesh.group("branches", "TREE_CONIFER_FOLIAGE")
    tiers = 10
    golden = math.pi * (3 - math.sqrt(5))
    for tier in range(tiers):
        t = tier / (tiers - 1)
        y = .14 + .80 * t
        reach = .05 + .45 * (1 - t) ** 1.05
        count = 8 if t < .6 else 6 if t < .85 else 4
        for layer in range(2):                      # two staggered whorls per tier
            base = tier * golden + layer * math.pi / count
            layer_y = y - layer * .035
            for i in range(count):
                azimuth = base + 2 * math.pi * i / count + rng.uniform(-.12, .12)
                out = (math.cos(azimuth), 0, math.sin(azimuth))
                tangent = (-math.sin(azimuth), 0, math.cos(azimuth))
                length = reach * rng.uniform(.85, 1.05)
                half_in = .02
                half_out = max(.04, length * math.sin(math.pi / count) * 1.35)
                inner_y = layer_y + .025
                outer_y = layer_y - (.04 + .22 * length)
                normal = (out[0], .8, out[2])
                points = (
                    (tuple(.015 * o - half_in * g for o, g in zip(out, tangent)), inner_y, (0, .3)),
                    (tuple(.015 * o + half_in * g for o, g in zip(out, tangent)), inner_y, (0, .7)),
                    (tuple(length * o + half_out * g for o, g in zip(out, tangent)), outer_y, (1, 1)),
                    (tuple(length * o - half_out * g for o, g in zip(out, tangent)), outer_y, (1, 0)),
                )
                ids = [mesh.vertex((p[0], py, p[2]), uv, normal) for p, py, uv in points]
                mesh.quad(*ids)
    return mesh


def far(material):
    """The original OSM2World look: two crossed vertical quads, full image."""
    mesh = Mesh()
    mesh.group("billboard", material)
    for axis in ((1, 0, 0), (0, 0, 1)):
        normal = (axis[2], 0, axis[0]) if axis[0] else (1, 0, 0)
        ids = [mesh.vertex((-.5 * axis[0], 0, -.5 * axis[2]), (0, 0), normal),
               mesh.vertex((.5 * axis[0], 0, .5 * axis[2]), (1, 0), normal),
               mesh.vertex((.5 * axis[0], 1, .5 * axis[2]), (1, 1), normal),
               mesh.vertex((-.5 * axis[0], 1, -.5 * axis[2]), (0, 1), normal)]
        mesh.quad(*ids)
    return mesh


MTL = """# AI-assisted materials of the generated trees (docs/trees.md).
# Foliage and far billboards keep the 0.5 diffuse of the OSM2World export, so
# near and far trees have the same brightness.

newmtl TREE_BARK
Kd 0.80 0.75 0.70
map_Kd textures/bark.png

newmtl TREE_BROADLEAF_FOLIAGE
Kd 0.55 0.55 0.55
map_Kd -clamp on textures/broadleaf_foliage.png
map_d -clamp on textures/broadleaf_foliage.png

newmtl TREE_CONIFER_FOLIAGE
Kd 0.55 0.55 0.55
map_Kd -clamp on textures/conifer_branch.png
map_d -clamp on textures/conifer_branch.png

newmtl TREE_BROADLEAF_FAR
Kd 0.5019608 0.5019608 0.5019608
map_Kd -clamp on ../rio/chunks/textures/%s
map_d -clamp on ../rio/chunks/textures/%s

newmtl TREE_CONIFER_FAR
Kd 0.5019608 0.5019608 0.5019608
map_Kd -clamp on ../rio/chunks/textures/%s
map_d -clamp on ../rio/chunks/textures/%s
""" % (BROAD_IMAGE, BROAD_IMAGE, CONIFER_IMAGE, CONIFER_IMAGE)


def main():
    textures = os.path.join(OUT, "textures")
    os.makedirs(textures, exist_ok=True)
    bark_texture(os.path.join(textures, "bark.png"))
    # Crown of the broad-leaved image (above the trunk) and the right half of
    # the coniferous one (branches leaving the trunk, which is at the left edge).
    crop(os.path.join(RIO_TEXTURES, BROAD_IMAGE), os.path.join(textures, "broadleaf_foliage.png"), 0, 0, 256, 330)
    crop(os.path.join(RIO_TEXTURES, CONIFER_IMAGE), os.path.join(textures, "conifer_branch.png"), 365, 520, 730, 900)
    with open(os.path.join(OUT, "trees.mtl"), "w", newline="\n") as out:
        out.write(MTL)
    models = {
        "broadleaf.obj": (broadleaf(), "Broad-leaved tree, unit size, near level of detail."),
        "conifer.obj": (conifer(), "Coniferous tree, unit size, near level of detail."),
        "broadleaf_far.obj": (far("TREE_BROADLEAF_FAR"), "Broad-leaved tree, far level of detail."),
        "conifer_far.obj": (far("TREE_CONIFER_FAR"), "Coniferous tree, far level of detail."),
    }
    for name, (mesh, header) in models.items():
        mesh.write(os.path.join(OUT, name), header)
        print("%-18s %4d triangles" % (name, mesh.triangles()))


if __name__ == "__main__":
    main()
