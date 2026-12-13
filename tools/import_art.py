#!/usr/bin/env python3
"""Downloads the game's art from OpenGameArt.org and converts it into resources/.

Every asset is CC0 (see resources/CREDITS.md). Needs ImageMagick (`magick`) and network access;
the downloads are cached, so a second run works offline.

usage: tools/import_art.py [cache_dir]
"""
import json
import math
import shutil
import struct
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import un7z  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "resources"
CACHE = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / ".cache" / "art"
FILES = "https://opengameart.org/sites/default/files/"

# name: (archive file on OpenGameArt, its page)
SOURCES = {
    "protagonists": ("kenney_animated-characters-protanogists-1.2.zip", "animated-characters-protagonists"),
    "characters1": ("kenney_animated-characters-1.zip", "animated-characters-1"),
    "blasters": ("kenney_blaster-kit_2.1.zip", "blaster-kit"),
    "firstaid": ("_first_aid_kit_3d_v1.1.zip", "first-aid-kit-3d"),
    "skies": ("retro_skyboxes_pack.zip", "retro-skyboxes-pack"),
    "tiles1": ("bricks_and_tiles_1.7z", "bricks-and-tiles"),
    "tiles2": ("bricks_and_tiles_2.7z", "bricks-and-tiles"),
}

# Character id (as the game names its file) -> (Kenney body, skin, skin pack).
CHARACTERS = {
    "trooper": ("character-medium", "Skins/adventurer.png", "protagonists"),
    "bolt": ("character-feminine", "Skins/cyborg-feminine.png", "protagonists"),
    "sirclank": ("character-large", "Skins/criminal-masculine.png", "protagonists"),
    "zorp": ("character-medium", "Skins/zombieA.png", "characters1"),
    "rattles": ("character-small", "Skins/zombieC.png", "characters1"),
}

# The joints the game drives; every other skin joint is folded into the nearest one above it.
KEEP_JOINTS = ["Hips", "Spine", "Chest", "Neck", "Head"] + [
    side + part
    for side in ("Left", "Right")
    for part in ("Shoulder", "Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "Toes")
]

# Static models: output name -> Blaster Kit model.
BLASTER_MODELS = {
    "rifle": "blaster-d", "nova": "blaster-b", "rail": "blaster-e", "scatter": "blaster-l",
    "dubstep": "blaster-o", "peel": "blaster-h", "cricket": "blaster-i", "grav": "blaster-m",
    "shrink": "blaster-a", "swap": "blaster-k", "singularity": "blaster-n", "freeze": "blaster-q",
    "clucker": "blaster-c", "bees": "blaster-j", "anvil": "blaster-g", "polymorph": "blaster-f",
    "bowling": "blaster-r", "gaze": "blaster-p", "buddy": "blaster-a", "jelly": "blaster-h",
    "grenade": "grenade-a", "mine": "grenade-b", "ammo": "clip-small", "armor": "crate-small",
    "hilt": "silencer-small",
}

# Arena -> (floor texture, wall texture) from Bricks and Tiles, and skybox.
ARENAS = {
    "bastion": (("tiles2", "Textures_2/004"), ("tiles1", "Textures_1/001"), "Classic"),
    "foundry": (("tiles1", "Textures_1/004"), ("tiles1", "Textures_1/003"), "Apocalypse Land"),
    "frostspire": (("tiles1", "Textures_1/002"), ("tiles2", "Textures_2/001"), "Sinister Land"),
    "quarantine": (("tiles2", "Textures_2/002"), ("tiles2", "Textures_2/003"), "Dusk Land"),
}


def fetch(name):
    archive, _ = SOURCES[name]
    path = CACHE / archive
    if not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        print("downloading", archive)
        request = urllib.request.Request(FILES + archive, headers={"User-Agent": "evo-tournament-art-import"})
        with urllib.request.urlopen(request) as response, open(str(path) + ".part", "wb") as out:
            shutil.copyfileobj(response, out)
        Path(str(path) + ".part").rename(path)
    target = CACHE / name
    if not target.exists():
        print("extracting", archive)
        if archive.endswith(".7z"):
            un7z.main(str(path), str(target))
        else:
            with zipfile.ZipFile(path) as z:
                for member in z.namelist():
                    dest = (target / member).resolve()
                    if not str(dest).startswith(str(target.resolve())):
                        raise ValueError("unsafe path in archive: " + member)
                z.extractall(target)
    return target


def find(base, suffix):
    matches = sorted(p for p in base.rglob("*") if p.as_posix().endswith(suffix))
    if not matches:
        raise FileNotFoundError(f"{suffix} in {base}")
    return matches[0]


def magick(*args):
    subprocess.run(["magick", *map(str, args)], check=True)


# --- glTF ----------------------------------------------------------------------------------------

COMPONENT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


def read_glb(path):
    data = Path(path).read_bytes()
    length = struct.unpack("<I", data[12:16])[0]
    doc = json.loads(data[20:20 + length])
    offset = 20 + length
    binary = b""
    if offset < len(data):
        bin_length = struct.unpack("<I", data[offset:offset + 4])[0]
        binary = data[offset + 8:offset + 8 + bin_length]
    return doc, binary


def read_accessor(doc, binary, index):
    accessor = doc["accessors"][index]
    view = doc["bufferViews"][accessor["bufferView"]]
    fmt = COMPONENT[accessor["componentType"]]
    n = COUNT[accessor["type"]]
    size = struct.calcsize("<" + fmt)
    stride = view.get("byteStride", size * n)
    start = view.get("byteOffset", 0) + accessor.get("byteOffset", 0)
    out = []
    for i in range(accessor["count"]):
        out.append(struct.unpack_from("<" + fmt * n, binary, start + i * stride))
    return out


def mat_mul(a, b):
    # Column-major 4x4.
    return [sum(a[k * 4 + r] * b[c * 4 + k] for k in range(4)) for c in range(4) for r in range(4)]


def node_matrix(node):
    if "matrix" in node:
        return list(node["matrix"])
    tx, ty, tz = node.get("translation", [0, 0, 0])
    x, y, z, w = node.get("rotation", [0, 0, 0, 1])
    sx, sy, sz = node.get("scale", [1, 1, 1])
    rot = [
        1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w), 0,
        2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w), 0,
        2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y), 0,
        0, 0, 0, 1,
    ]
    scale = [sx, 0, 0, 0, 0, sy, 0, 0, 0, 0, sz, 0, 0, 0, 0, 1]
    m = mat_mul(rot, scale)
    m[12], m[13], m[14] = tx, ty, tz
    return m


def transform(m, v, w):
    return tuple(m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r] * w for r in range(3))


class GlbWriter:
    def __init__(self):
        self.doc = {"asset": {"version": "2.0", "generator": "evo-tournament import_art.py"},
                    "buffers": [{"byteLength": 0}], "bufferViews": [], "accessors": []}
        self.binary = bytearray()

    def view(self, data, target=None):
        while len(self.binary) % 4:
            self.binary.append(0)
        view = {"buffer": 0, "byteOffset": len(self.binary), "byteLength": len(data)}
        if target:
            view["target"] = target
        self.binary += data
        self.doc["bufferViews"].append(view)
        return len(self.doc["bufferViews"]) - 1

    def accessor(self, values, kind, component=5126, target=34962):
        fmt = COMPONENT[component]
        flat = [x for v in values for x in (v if isinstance(v, (tuple, list)) else (v,))]
        accessor = {"bufferView": self.view(struct.pack("<" + fmt * len(flat), *flat), target),
                    "componentType": component, "count": len(values), "type": kind}
        if kind == "VEC3" and component == 5126:
            accessor["min"] = [min(v[i] for v in values) for i in range(3)]
            accessor["max"] = [max(v[i] for v in values) for i in range(3)]
        self.doc["accessors"].append(accessor)
        return len(self.doc["accessors"]) - 1

    def texture(self, png_bytes, name):
        # The engine keeps glTF materials and images by name, so each file's must be its own.
        doc = self.doc
        doc.setdefault("images", []).append({"name": f"{name}.png", "bufferView": self.view(png_bytes),
                                             "mimeType": "image/png"})
        doc.setdefault("samplers", [{"magFilter": 9729, "minFilter": 9987, "wrapS": 10497, "wrapT": 10497}])
        doc.setdefault("textures", []).append({"source": len(doc["images"]) - 1, "sampler": 0})
        doc.setdefault("materials", []).append({
            "name": name,
            "pbrMetallicRoughness": {"baseColorTexture": {"index": len(doc["textures"]) - 1},
                                     "metallicFactor": 0.0, "roughnessFactor": 0.8}})
        return len(doc["materials"]) - 1

    def save(self, path):
        while len(self.binary) % 4:
            self.binary.append(0)
        self.doc["buffers"][0]["byteLength"] = len(self.binary)
        text = json.dumps(self.doc, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        out = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(text) + 8 + len(self.binary))
        out += struct.pack("<II", len(text), 0x4E4F534A) + text
        out += struct.pack("<II", len(self.binary), 0x004E4942) + bytes(self.binary)
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        Path(path).write_bytes(out)


def scene_meshes(doc, binary):
    """Every mesh primitive of the default scene, baked into world space: (node name, positions,
    normals, uvs, indices)."""
    result = []

    def visit(index, parent):
        node = doc["nodes"][index]
        world = mat_mul(parent, node_matrix(node))
        if "mesh" in node:
            for primitive in doc["meshes"][node["mesh"]]["primitives"]:
                attributes = primitive["attributes"]
                positions = [transform(world, p, 1.0) for p in read_accessor(doc, binary, attributes["POSITION"])]
                normals = []
                for n in read_accessor(doc, binary, attributes["NORMAL"]):
                    t = transform(world, n, 0.0)
                    length = math.sqrt(sum(c * c for c in t)) or 1.0
                    normals.append(tuple(c / length for c in t))
                uvs = read_accessor(doc, binary, attributes["TEXCOORD_0"])
                indices = [i[0] for i in read_accessor(doc, binary, primitive["indices"])]
                result.append((node.get("name", "mesh"), positions, normals, uvs, indices))
        for child in node.get("children", []):
            visit(child, world)

    identity = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    for root in doc["scenes"][doc.get("scene", 0)]["nodes"]:
        visit(root, identity)
    return result


def write_static(path, meshes, png_bytes):
    writer = GlbWriter()
    material = writer.texture(png_bytes, "model_" + Path(path).stem)
    doc = writer.doc
    doc["meshes"], doc["nodes"] = [], []
    for name, positions, normals, uvs, indices in meshes:
        primitive = {
            "attributes": {"POSITION": writer.accessor(positions, "VEC3"),
                           "NORMAL": writer.accessor(normals, "VEC3"),
                           "TEXCOORD_0": writer.accessor(uvs, "VEC2")},
            "indices": writer.accessor(indices, "SCALAR", 5125, 34963),
            "material": material,
        }
        doc["meshes"].append({"name": name, "primitives": [primitive]})
        doc["nodes"].append({"name": name, "mesh": len(doc["meshes"]) - 1})
    doc["scenes"] = [{"nodes": list(range(len(doc["nodes"])))}]
    doc["scene"] = 0
    writer.save(path)


def read_obj(path):
    """A triangulated OBJ (single object) as one mesh."""
    vs, vts, vns = [], [], []
    positions, normals, uvs, indices = [], [], [], []
    seen = {}
    for line in Path(path).read_text().splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "v":
            vs.append(tuple(map(float, parts[1:4])))
        elif parts[0] == "vt":
            vts.append((float(parts[1]), 1.0 - float(parts[2])))
        elif parts[0] == "vn":
            vns.append(tuple(map(float, parts[1:4])))
        elif parts[0] == "f":
            corners = []
            for corner in parts[1:]:
                if corner not in seen:
                    v, t, n = (corner.split("/") + ["", ""])[:3]
                    seen[corner] = len(positions)
                    positions.append(vs[int(v) - 1])
                    uvs.append(vts[int(t) - 1] if t else (0.0, 0.0))
                    normals.append(vns[int(n) - 1] if n else (0.0, 1.0, 0.0))
                corners.append(seen[corner])
            for i in range(1, len(corners) - 1):
                indices += [corners[0], corners[i], corners[i + 1]]
    return positions, normals, uvs, indices


# --- characters ----------------------------------------------------------------------------------

def build_character(name, body, skin_png):
    doc, binary = read_glb(body)
    skin = doc["skins"][0]
    joints = skin["joints"]
    names = [doc["nodes"][j].get("name", "") for j in joints]
    parent = {}
    for i, node in enumerate(doc["nodes"]):
        for child in node.get("children", []):
            parent[child] = i
    kept = [j for j in joints if doc["nodes"][j].get("name") in KEEP_JOINTS]
    missing = set(KEEP_JOINTS) - {doc["nodes"][j]["name"] for j in kept}
    if missing:
        raise ValueError(f"{body} lacks joints {sorted(missing)}")
    hips = kept[[doc["nodes"][j]["name"] for j in kept].index("Hips")]
    # Each old joint index -> its index in the kept list (itself, or its nearest kept ancestor).
    remap = []
    for j in joints:
        node = j
        while node is not None and node not in kept:
            node = parent.get(node)
        remap.append(kept.index(node if node is not None else hips))

    writer = GlbWriter()
    writer.binary = bytearray(binary)
    writer.doc = doc
    doc["buffers"] = [{"byteLength": len(binary)}]
    inverse_binds = read_accessor(doc, binary, skin["inverseBindMatrices"])
    skin["inverseBindMatrices"] = writer.accessor([inverse_binds[joints.index(j)] for j in kept], "MAT4", 5126, None)
    skin["joints"] = kept
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            attributes = primitive["attributes"]
            old_joints = read_accessor(doc, binary, attributes["JOINTS_0"])
            old_weights = read_accessor(doc, binary, attributes["WEIGHTS_0"])
            new_joints, new_weights = [], []
            for js, ws in zip(old_joints, old_weights):
                merged = {}
                for j, w in zip(js, ws):
                    if w > 0:
                        merged[remap[j]] = merged.get(remap[j], 0.0) + w
                top = sorted(merged.items(), key=lambda kv: -kv[1])[:4]
                total = sum(w for _, w in top) or 1.0
                top += [(0, 0.0)] * (4 - len(top))
                new_joints.append(tuple(j for j, _ in top))
                new_weights.append(tuple(w / total for _, w in top))
            attributes["JOINTS_0"] = writer.accessor(new_joints, "VEC4", 5121)
            attributes["WEIGHTS_0"] = writer.accessor(new_weights, "VEC4", 5126)
            for unused in [k for k in attributes if k not in ("POSITION", "NORMAL", "TEXCOORD_0", "JOINTS_0", "WEIGHTS_0")]:
                del attributes[unused]
    doc.pop("images", None)
    doc.pop("textures", None)
    doc.pop("samplers", None)
    doc.pop("materials", None)
    material = writer.texture(skin_png, "character_" + name)
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            primitive["material"] = material
    # Drop animation-only extras (the rig is posed by the game).
    doc.pop("animations", None)
    writer.save(RES / "characters" / f"{name}.glb")
    print(f"characters/{name}.glb: {len(kept)} joints (was {len(names)})")


def png_bytes(path, size=None):
    if size is None:
        return Path(path).read_bytes()
    tmp = CACHE / "tmp.png"
    magick(path, "-resize", f"{size}x{size}", "-depth", "8", "-strip", tmp)
    return tmp.read_bytes()


def main():
    if shutil.which("magick") is None:
        sys.exit("ImageMagick's `magick` is needed")
    dirs = {name: fetch(name) for name in SOURCES}

    for name, (body, skin, pack) in CHARACTERS.items():
        model = find(dirs["protagonists"], f"GLB format/{body}.glb")
        build_character(name, model, png_bytes(find(dirs[pack], skin), 512))

    blaster_dir = find(dirs["blasters"], "GLB format/blaster-a.glb").parent
    colormap = (blaster_dir / "Textures" / "colormap.png").read_bytes()
    for name, model in BLASTER_MODELS.items():
        doc, binary = read_glb(blaster_dir / f"{model}.glb")
        meshes = scene_meshes(doc, binary)
        # The body first, then its parts (the magazine is named so reloads can hide it).
        meshes.sort(key=lambda m: m[0] != model)
        write_static(RES / "models" / f"{name}.glb", meshes, colormap)
    aid = find(dirs["firstaid"], "FirstAid.obj")
    write_static(RES / "models" / "health.glb", [("health", *read_obj(aid))],
                 png_bytes(aid.with_name("FirstAid.png"), 256))
    print(f"models: {len(BLASTER_MODELS) + 1} files")

    (RES / "textures").mkdir(parents=True, exist_ok=True)
    (RES / "sky").mkdir(parents=True, exist_ok=True)
    for arena, (floor, wall, sky) in ARENAS.items():
        for kind, (pack, stem) in (("floor", floor), ("wall", wall)):
            source = find(dirs[pack], f"{stem}_basecolor.png")
            magick(source, "-resize", "512x512", "-depth", "8", "-strip", "-quality", "88",
                   RES / "textures" / f"{arena}_{kind}.jpg")
        # Sky atlas: right, left, up / down, front, back (the +x, -x, +y / -y, +z, -z faces).
        faces = dirs["skies"] / sky
        stem = next(faces.glob("*_front.png")).name[:-len("_front.png")]
        tiles = [faces / f"{stem}_{side}.png" for side in ("right", "left", "up", "down", "front", "back")]
        magick(*tiles[:3], "+append", "(", *tiles[3:], "+append", ")", "-append", "-resize", "1536x1024",
               "-strip", "-quality", "90", RES / "sky" / f"{arena}.jpg")
    print("textures and skies done")


if __name__ == "__main__":
    main()
