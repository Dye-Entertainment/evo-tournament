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
import urllib.parse
import urllib.request
import zipfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import fbx_ascii  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
RES = ROOT / "resources"
CACHE = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / ".cache" / "art"
FILES = "https://opengameart.org/sites/default/files/"

# name: (archive file on OpenGameArt, its page)
SOURCES = {
    "soldiers": ("Sci-fi Soldiers.zip", "sci-fi-soldier"),
    "cyborg": ("EvilCyborg.zip", "evil-cyborg"),
    "essentials": ("sci-fi_essentials_kit_models.zip", "sci-fi-essentials-kit"),
    "afps": ("afps_weapons.zip", "oldschool-afps-weapons"),
    "gunpack": ("ultimate_gun_pack_by_quaternius.zip", "low-poly-guns-pack"),
    "skies": ("retro_skyboxes_pack.zip", "retro-skyboxes-pack"),
    "megakit": ("modular_scifi_megakitstandard.zip", "modular-sci-fi-megakit"),
}

# The soldiers' Rigify skeleton and the cyborg's, by the names the game looks for.
SOLDIER_JOINTS = {"hips": "Hips", "spine": "Spine", "chest": "Chest", "neck": "Neck", "head": "Head"} | {
    f"{bone}_{side[0]}": side + part
    for side in ("Left", "Right")
    for bone, part in (("shoulder", "Shoulder"), ("upper_arm", "Arm"), ("forearm", "ForeArm"), ("hand", "Hand"),
                       ("thigh", "UpLeg"), ("shin", "Leg"), ("foot", "Foot"), ("toe", "Toes"))
}
# The cyborg's hips, spine and upper legs are stand-ins at the origin; the real ones are a level down.
CYBORG_JOINTS = {"Spine": "SpineRoot", "Spine1": "Spine", "Spine2": "Chest"} | {
    f"{side}{old}": f"{side}{new}"
    for side in ("Left", "Right")
    for old, new in (("UpLeg", "UpLegRoot"), ("Leg", "UpLeg"), ("Leg2", "Leg"))
}

# Character id (as the game names its file) -> (pack, FBX file, rename, meshes, skin, glow, recolor).
CHARACTERS = {
    "trooper": ("soldiers", "Mesh.fbx", SOLDIER_JOINTS, ("Body", "Head1", "HandSimple"),
                "MilitarySkin_Albedo.tga", "MilitarySkin_Emission.png", None),
    "bolt": ("soldiers", "Mesh.fbx", SOLDIER_JOINTS, ("Body", "Head2", "HandSimple"),
             "FederalSoldierSkin_Albedo.tga", "FederalSoldierSkin_Emission.png", None),
    "sirclank": ("soldiers", "Mesh.fbx", SOLDIER_JOINTS, ("Body", "Head3", "HandSimple"),
                 "EvilSkin_Albedo.tga", "EvilSkin_Emission.png", None),
    "zorp": ("soldiers", "Mesh.fbx", SOLDIER_JOINTS, ("Body", "Head2", "HandSimple"),
             "FederalSoldierSkin_Albedo.tga", "FederalSoldierSkin_Emission.png", ["-modulate", "100,120,45"]),
    "rattles": ("cyborg", "CyborgLowPoly.fbx", CYBORG_JOINTS, ("LowPoly",), "BossDiffuse.tga", None, None),
}

# The joints the game drives; every other skin joint is folded into the nearest one above it.
KEEP_JOINTS = ["Hips", "Spine", "Chest", "Neck", "Head"] + [
    side + part
    for side in ("Left", "Right")
    for part in ("Shoulder", "Arm", "ForeArm", "Hand", "UpLeg", "Leg", "Foot", "Toes")
]

# Guns: output name -> (pack, model, which way its muzzle points, projectile colour or None).
# Each gun's lighter panels take on the colour of what it fires (GetWeaponDef's colour).
WEAPONS = {
    "rifle": ("essentials", "Gun_Rifle.gltf", "-x", (0.25, 0.9, 1.0)),
    "nova": ("afps", "weapon4.obj", "+z", (1.0, 0.55, 0.1)),
    "rail": ("afps", "weapon9.obj", "+z", (0.85, 0.3, 1.0)),
    "scatter": ("afps", "weapon8.obj", "+z", (1.0, 0.82, 0.25)),
    "dubstep": ("afps", "weapon3.obj", "+z", (0.35, 1.0, 0.55)),
    "peel": ("afps", "weapon5.obj", "+z", (1.0, 0.86, 0.2)),
    "cricket": ("essentials", "Gun_Revolver.gltf", "-x", (0.75, 0.88, 1.0)),
    "grav": ("afps", "weapon6.obj", "+z", (0.78, 0.5, 1.0)),
    "shrink": ("essentials", "Gun_Pistol.gltf", "-x", (1.0, 0.45, 0.85)),
    "swap": ("essentials", "Gun_Pistol.gltf", "-x", (0.3, 1.0, 0.8)),
    "singularity": ("afps", "weapon7.obj", "+z", (0.35, 0.4, 1.0)),
    "freeze": ("afps", "weapon1.obj", "+z", (0.55, 0.85, 1.0)),
    "clucker": ("afps", "weapon5.obj", "+z", (1.0, 0.92, 0.55)),
    "bees": ("afps", "weapon5.obj", "+z", (1.0, 0.78, 0.1)),
    "anvil": ("essentials", "Gun_Pistol.gltf", "-x", (0.62, 0.66, 0.75)),
    "polymorph": ("essentials", "Gun_Pistol.gltf", "-x", (1.0, 0.55, 0.2)),
    "bowling": ("afps", "weapon4.obj", "+z", (0.3, 0.5, 1.0)),
    "gaze": ("essentials", "Gun_Sniper.gltf", "-x", (1.0, 0.25, 0.3)),
    "buddy": ("afps", "weapon4.obj", "+z", (1.0, 0.42, 0.1)),
    "jelly": ("afps", "weapon3.obj", "+z", (0.35, 1.0, 0.3)),
}

# Pickups and gear: output name -> (pack, model, longest axis or None, colour or None).
PROPS = {
    "grenade": ("essentials", "Prop_Grenade.gltf", None, None),
    "mine": ("essentials", "Prop_Mine.gltf", None, None),
    "ammo": ("essentials", "Prop_Ammo_Small.gltf", None, None),
    "armor": ("essentials", "Prop_Chest.gltf", None, None),
    "health": ("essentials", "Prop_HealthPack.gltf", None, None),
    "hilt": ("gunpack", "Flashlight.obj", "-z", None),
}

# Arena skies: retro skybox folder per arena.
SKIES = {
    "bastion": "Classic",
    "foundry": "Apocalypse Land",
    "frostspire": "Sinister Land",
    "quarantine": "Dusk Land",
}

# The level kit: the MegaKit pieces the game builds arenas from (see src/render/level_dressing.cpp).
KIT_PIECES = [
    "Platform_Simple", "Platform_Simple2", "Platform_Metal", "Platform_Metal2", "Platform_DarkPlates",
    "Platform_3Plates", "Platform_CenterPlate", "Platform_Squares", "Platform_X",
    "ShortWall_AccentStrip_Straight", "ShortWall_DarkMetal2_Straight", "ShortWall_DarkPlastic_Straight",
    "ShortWall_Metal2_Straight", "ShortWall_MetalPlates_Straight", "ShortWall_Simple1_Straight",
    "ShortWall_Simple2_Straight", "ShortWall_Triangles_Straight", "ShortWall_WhitePlate2_Straight",
    "ShortWall_Band2_Straight",
    "WallBand_Straight", "WallAstra_Straight", "WallAstra_Straight_Flat", "WallAstra_Straight_Divided",
    "TopSimple_Straight", "TopAstra_Straight", "TopPlastic_Straight",
    "BottomMetal_Straight", "BottomSimple_Straight",
    "Column_Simple", "Column_Round", "Column_Astra", "Column_Large_Straight",
    "Prop_Crate3", "Prop_Crate4", "Prop_Barrel_Large", "Prop_Light_Wide", "Prop_Vent_Big",
]
# Kit material -> texture slot (resources/kit/<slot>.jpg); None drops the triangles (decals need
# alpha). Slots starting with "#" are flat colours: "#rrggbb", "!" glows.
KIT_SLOTS = ["trim1", "trim2", "trim3", "cables", "padded", "flat"]
KIT_MATERIALS = {
    "MI_Trim_01": "trim1", "MI_Trim_01_Floor": "trim1", "MI_Trim_01_Stairs": "trim1",
    "MI_Trim_02": "trim2", "MI_Trim_02_Floor": "trim2", "MI_Trim_02_Rails": "trim2", "MI_Trim_02_Variation": "trim2",
    "MI_Trim_03": "trim3", "MI_Trim_03_Dark": "cables", "MI_Trim_03_Cables": "cables",
    "MI_Trim_03_Cables_Blue": "cables", "MI_PaddedWall": "padded",
    "M_Light": "!ffffff", "M_Glass": "#2a3440", "M_Black": "#060606", "MI_Decal_Line": "#cc4400",
}
KIT_TEXTURES = {
    "trim1": ("T_Trim_01_BaseColor.png", "T_Trim_01_Emissive.png"),
    "trim2": ("T_Trim_02_BaseColor.png", None),
    "trim3": ("T_Trim_03_BaseColor.png", None),
    "cables": ("T_Trim_03_Cables.png", None),
    "padded": ("T_PaddedWall_BaseColor.png", "T_PaddingWall_Emissive.png"),
}


def fetch(name):
    archive, _ = SOURCES[name]
    path = CACHE / archive
    if not path.exists():
        CACHE.mkdir(parents=True, exist_ok=True)
        print("downloading", archive)
        request = urllib.request.Request(FILES + urllib.parse.quote(archive), headers={"User-Agent": "evo-tournament-art-import"})
        with urllib.request.urlopen(request) as response, open(str(path) + ".part", "wb") as out:
            shutil.copyfileobj(response, out)
        Path(str(path) + ".part").rename(path)
    target = CACHE / name
    if not target.exists():
        print("extracting", archive)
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
    # Always write RGB: the engine loads a one-channel (grey) image into the red channel only.
    *inputs, output = map(str, args)
    subprocess.run(["magick", *inputs, "-type", "TrueColor", output], check=True)


# --- glTF ----------------------------------------------------------------------------------------

COMPONENT = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
COUNT = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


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

    def texture(self, image_bytes, name):
        # The engine keeps glTF materials and images by name, so each file's must be its own; the
        # image's extension picks its decoder.
        doc = self.doc
        jpeg = image_bytes[:2] == b"\xff\xd8"
        doc.setdefault("images", []).append({"name": f"{name}.{'jpg' if jpeg else 'png'}",
                                             "bufferView": self.view(image_bytes),
                                             "mimeType": "image/jpeg" if jpeg else "image/png"})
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


def write_static(path, meshes, image_bytes):
    writer = GlbWriter()
    material = writer.texture(image_bytes, "model_" + Path(path).stem)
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


def read_gltf(path):
    """A .gltf file and its one external buffer."""
    doc = json.loads(Path(path).read_text())
    binary = (Path(path).parent / doc["buffers"][0]["uri"]).read_bytes()
    return doc, binary


def read_obj_palette(path):
    """An OBJ whose materials are flat colours (its .mtl's Kd): one mesh, with each material's
    triangles mapped to a cell of a small palette image. Returns (mesh, palette PNG bytes)."""
    colours, current = {}, None
    mtl = Path(path).with_suffix(".mtl")
    for line in mtl.read_text().splitlines():
        parts = line.split()
        if parts[:1] == ["newmtl"]:
            current = parts[1]
        elif parts[:1] == ["Kd"] and current:
            # Blender writes linear colours; the palette is sRGB.
            colours[current] = tuple(min(1.0, float(c)) ** (1 / 2.2) for c in parts[1:4])
    names = list(colours)
    vs, vns = [], []
    positions, normals, uvs, indices = [], [], [], []
    cell = 0
    for line in Path(path).read_text().splitlines():
        parts = line.split()
        if not parts:
            continue
        if parts[0] == "v":
            vs.append(tuple(map(float, parts[1:4])))
        elif parts[0] == "vn":
            vns.append(tuple(map(float, parts[1:4])))
        elif parts[0] == "usemtl":
            cell = names.index(parts[1]) if parts[1] in names else 0
        elif parts[0] == "f":
            corners = []
            for corner in parts[1:]:
                v, _, n = (corner.split("/") + ["", ""])[:3]
                corners.append(len(positions))
                positions.append(vs[int(v) - 1])
                normals.append(vns[int(n) - 1] if n else (0.0, 1.0, 0.0))
                uvs.append(((cell + 0.5) / len(names), 0.5))
            for i in range(1, len(corners) - 1):
                indices += [corners[0], corners[i], corners[i + 1]]
    tmp = CACHE / "palette.png"
    magick(*[f"xc:rgb({','.join(str(round(c * 255)) for c in colours[n])})" for n in names], "+append",
           "-scale", f"{len(names) * 8}x8!", tmp)
    return (Path(path).stem, positions, normals, uvs, indices), tmp.read_bytes()


def face_forward(meshes, muzzle):
    """Turns meshes about y so the side named by `muzzle` ("-x", "+x", "-z" or "+z") faces -z."""
    turn = {"-z": lambda x, y, z: (x, y, z), "+z": lambda x, y, z: (-x, y, -z),
            "-x": lambda x, y, z: (-z, y, x), "+x": lambda x, y, z: (z, y, -x)}[muzzle]
    return [(name, [turn(*p) for p in positions], [turn(*n) for n in normals], uvs, indices)
            for name, positions, normals, uvs, indices in meshes]


def tinted(image, colour, size):
    """The image with its light, unsaturated parts recoloured: panels take the colour, dark metal
    and painted details stay as they are."""
    tmp = CACHE / "tinted.jpg"
    hexcolour = "#%02x%02x%02x" % tuple(round(c * 255) for c in colour)
    magick(image, "-alpha", "off", "-resize", f"{size}x{size}",
           "(", "+clone", "-colorspace", "gray", "+level-colors", f"black,{hexcolour}", ")",
           "(", "-clone", "0", "-colorspace", "HSL", "-channel", "G", "-separate", "+channel", "-negate",
           "(", "-clone", "0", "-colorspace", "gray", "-level", "30%,75%", ")",
           "-compose", "multiply", "-composite", ")",
           "-compose", "over", "-composite", "-strip", "-quality", "88", tmp)
    return tmp.read_bytes()


def model_texture(path, size):
    tmp = CACHE / "texture.jpg"
    magick(path, "-alpha", "off", "-resize", f"{size}x{size}", "-strip", "-quality", "88", tmp)
    return tmp.read_bytes()


def load_model(dirs, pack, model):
    """(meshes, texture path or palette bytes) of a model from one of the packs."""
    path = find(dirs[pack], ("glTF/" if model.endswith(".gltf") else "") + model)
    if model.endswith(".gltf"):
        doc, binary = read_gltf(path)
        image = doc["images"][doc["textures"][doc["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"]["index"]]["source"]]
        return scene_meshes(doc, binary), path.parent / image["uri"]
    if (path.with_suffix(".png")).exists():
        return [(path.stem, *read_obj(path))], path.with_suffix(".png")
    mesh, palette = read_obj_palette(path)
    return [mesh], palette


# --- level kit -----------------------------------------------------------------------------------

def build_kit(kit_dir):
    """resources/kit/pieces.bin: the level pieces, little-endian:

        "EVOKIT1\\0", u32 piece count, then per piece: u8 name length, name, u32 vertex count,
        vertices (position 3f, normal 3f, uv 2f, colour 3f, glow 1f), u32 index count, u32 indices,
        u8 texture slot per triangle (index into KIT_SLOTS).

    Flat-coloured triangles go to the "flat" slot with their colour in the vertices; textured
    ones have white vertices. Also writes each slot's texture, <slot>.jpg and <slot>_glow.jpg."""
    out = RES / "kit"
    out.mkdir(parents=True, exist_ok=True)
    blob = bytearray(b"EVOKIT1\0")
    blob += struct.pack("<I", len(KIT_PIECES))
    total = 0
    for name in KIT_PIECES:
        path = find(kit_dir, f"/{name}.gltf")
        doc, binary = read_gltf(path)
        vertices, indices, slots = [], [], []
        identity = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]

        def visit(index, parent):
            node = doc["nodes"][index]
            world = mat_mul(parent, node_matrix(node))
            if "mesh" in node:
                for primitive in doc["meshes"][node["mesh"]]["primitives"]:
                    material = doc["materials"][primitive["material"]]["name"]
                    slot = KIT_MATERIALS.get(material)
                    if slot is None:
                        continue
                    attributes = primitive["attributes"]
                    positions = read_accessor(doc, binary, attributes["POSITION"])
                    normals = read_accessor(doc, binary, attributes["NORMAL"])
                    uvs = read_accessor(doc, binary, attributes["TEXCOORD_0"]) if "TEXCOORD_0" in attributes else [(0.0, 0.0)] * len(positions)
                    colour, glow = (1.0, 1.0, 1.0), 0.0
                    if slot[0] in "#!":
                        colour = tuple(int(slot[i:i + 2], 16) / 255 for i in (1, 3, 5))
                        glow = 1.0 if slot[0] == "!" else 0.0
                        slot = "flat"
                    base = len(vertices)
                    for p, n, uv in zip(positions, normals, uvs):
                        wp = transform(world, p, 1.0)
                        wn = transform(world, n, 0.0)
                        length = math.sqrt(sum(c * c for c in wn)) or 1.0
                        vertices.append((*wp, *(c / length for c in wn), *uv, *colour, glow))
                    triangle_indices = [i[0] for i in read_accessor(doc, binary, primitive["indices"])]
                    indices.extend(base + i for i in triangle_indices)
                    slots.extend([KIT_SLOTS.index(slot)] * (len(triangle_indices) // 3))
            for child in node.get("children", []):
                visit(child, world)

        for root in doc["scenes"][doc.get("scene", 0)]["nodes"]:
            visit(root, identity)
        encoded = name.encode()
        blob += struct.pack("<B", len(encoded)) + encoded
        blob += struct.pack("<I", len(vertices))
        for v in vertices:
            blob += struct.pack("<12f", *v)
        blob += struct.pack("<I", len(indices)) + struct.pack(f"<{len(indices)}I", *indices)
        blob += bytes(slots)
        total += len(indices) // 3
    (out / "pieces.bin").write_bytes(bytes(blob))
    textures = find(kit_dir, "Textures/T_Trim_01_BaseColor.png").parent
    for slot, (albedo, glow) in KIT_TEXTURES.items():
        magick(textures / albedo, "-alpha", "off", "-resize", "1024x1024", "-strip", "-quality", "88", out / f"{slot}.jpg")
        if glow:
            magick(textures / glow, "-alpha", "off", "-resize", "512x512", "-strip", "-quality", "85", out / f"{slot}_glow.jpg")
    magick("-size", "4x4", "xc:white", out / "flat.jpg")
    magick("-size", "4x4", "xc:black", out / "none_glow.jpg")
    print(f"kit: {len(KIT_PIECES)} pieces, {total} triangles, {len(blob) // 1024} KB")


# --- characters ----------------------------------------------------------------------------------

def matrix_to_trs(m):
    # A rigid column-major matrix as glTF translation and rotation (x, y, z, w).
    r = [[m[c * 4 + row] for c in range(3)] for row in range(3)]
    trace = r[0][0] + r[1][1] + r[2][2]
    if trace > 0:
        k = math.sqrt(trace + 1.0) * 2
        q = ((r[2][1] - r[1][2]) / k, (r[0][2] - r[2][0]) / k, (r[1][0] - r[0][1]) / k, 0.25 * k)
    elif r[0][0] > r[1][1] and r[0][0] > r[2][2]:
        k = math.sqrt(1.0 + r[0][0] - r[1][1] - r[2][2]) * 2
        q = (0.25 * k, (r[0][1] + r[1][0]) / k, (r[0][2] + r[2][0]) / k, (r[2][1] - r[1][2]) / k)
    elif r[1][1] > r[2][2]:
        k = math.sqrt(1.0 + r[1][1] - r[0][0] - r[2][2]) * 2
        q = ((r[0][1] + r[1][0]) / k, 0.25 * k, (r[1][2] + r[2][1]) / k, (r[0][2] - r[2][0]) / k)
    else:
        k = math.sqrt(1.0 + r[2][2] - r[0][0] - r[1][1]) * 2
        q = ((r[0][2] + r[2][0]) / k, (r[1][2] + r[2][1]) / k, 0.25 * k, (r[1][0] - r[0][1]) / k)
    length = math.sqrt(sum(x * x for x in q))
    return [m[12], m[13], m[14]], [x / length for x in q]


def bind_frame(m, fix_scale, fix_offset):
    # A joint's bind matrix as the game's rig wants it: just its position (the rig turns joints
    # from an unrotated bind pose), moved and scaled like the mesh.
    out = [1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0, 0, 0, 0, 0, 1.0]
    for r in range(3):
        out[12 + r] = (m[12 + r] + fix_offset[r]) * fix_scale
    return out


def build_fbx_character(name, fbx, rename, parts, skin_bytes, height=2.0):
    """A skinned character from an ASCII FBX file: the named meshes merged into one, its skeleton
    cut down to the joints the game drives, standing on y=0 and `height` tall."""
    data = fbx_ascii.read(fbx)
    joints = data["joints"]
    names = [rename.get(j["name"], j["name"]) for j in joints]
    optional = {side + part for side in ("Left", "Right") for part in ("Shoulder", "Toes")}
    kept = [i for i, n in enumerate(names) if n in KEEP_JOINTS]
    missing = set(KEEP_JOINTS) - optional - {names[i] for i in kept}
    if missing:
        raise ValueError(f"{fbx} lacks joints {sorted(missing)}")
    hips = kept[[names[i] for i in kept].index("Hips")]
    remap = []
    for i in range(len(joints)):
        j = i
        while j is not None and j not in kept:
            j = joints[j]["parent"]
        remap.append(kept.index(j if j is not None else hips))

    meshes = [m for m in data["meshes"] if m["name"] in parts]
    low = min(p[1] for m in meshes for p in m["positions"])
    high = max(p[1] for m in meshes for p in m["positions"])
    scale = height / (high - low)
    offset = (0.0, -low, 0.0)

    positions, normals, uvs, joint_ids, weights, indices = [], [], [], [], [], []
    for m in meshes:
        base = len(positions)
        positions += [tuple((p[r] + offset[r]) * scale for r in range(3)) for p in m["positions"]]
        normals += m["normals"]
        uvs += [(u, 1.0 - v) for u, v in m["uvs"]]
        for w in m["weights"]:
            merged = {}
            for j, value in w.items():
                merged[remap[j]] = merged.get(remap[j], 0.0) + value
            top = sorted(merged.items(), key=lambda kv: -kv[1])[:4] or [(kept.index(hips), 1.0)]
            total = sum(v for _, v in top)
            top += [(0, 0.0)] * (4 - len(top))
            joint_ids.append(tuple(j for j, _ in top))
            weights.append(tuple(v / total for _, v in top))
        indices += [base + i for i in m["indices"]]

    writer = GlbWriter()
    doc = writer.doc
    world = [bind_frame(joints[i]["matrix"], scale, offset) for i in kept]
    nodes = []
    for k, i in enumerate(kept):
        parent = joints[i]["parent"]
        while parent is not None and parent not in kept:
            parent = joints[parent]["parent"]
        local = world[k] if parent is None else fbx_ascii.mat_mul(fbx_ascii.mat_inverse(world[kept.index(parent)]), world[k])
        translation, rotation = matrix_to_trs(local)
        nodes.append({"name": names[i], "translation": translation, "rotation": rotation, "_parent": parent})
    for k, node in enumerate(nodes):
        parent = node.pop("_parent")
        if parent is not None:
            nodes[kept.index(parent)].setdefault("children", []).append(k)
    material = writer.texture(skin_bytes, "character_" + name)
    attributes = {
        "POSITION": writer.accessor(positions, "VEC3"),
        "NORMAL": writer.accessor(normals, "VEC3"),
        "TEXCOORD_0": writer.accessor(uvs, "VEC2"),
        "JOINTS_0": writer.accessor(joint_ids, "VEC4", 5121),
        "WEIGHTS_0": writer.accessor(weights, "VEC4"),
    }
    doc["meshes"] = [{"name": name, "primitives": [{
        "attributes": attributes, "material": material,
        "indices": writer.accessor(indices, "SCALAR", 5125, 34963)}]}]
    inverse_binds = [fbx_ascii.mat_inverse(m) for m in world]
    doc["skins"] = [{"joints": list(range(len(nodes))),
                     "inverseBindMatrices": writer.accessor(inverse_binds, "MAT4", 5126, None)}]
    nodes.append({"name": name, "mesh": 0, "skin": 0})
    doc["nodes"] = nodes
    roots = [k for k in range(len(nodes)) if not any(k in n.get("children", []) for n in nodes)]
    doc["scenes"] = [{"nodes": roots}]
    doc["scene"] = 0
    writer.save(RES / "characters" / f"{name}.glb")
    print(f"characters/{name}.glb: {len(kept)} joints (was {len(joints)}), {len(indices) // 3} triangles")


def skin_texture(albedo, emission=None, size=1024, recolor=None):
    """A character's skin as a JPEG: the albedo with any glow map added on top."""
    tmp = CACHE / "skin.jpg"
    args = [albedo, "-alpha", "off"]
    if emission:
        args += ["(", emission, "-alpha", "off", ")", "-compose", "plus", "-composite"]
    if recolor:
        args += recolor
    magick(*args, "-resize", f"{size}x{size}", "-strip", "-quality", "90", tmp)
    return tmp.read_bytes()


def main():
    if shutil.which("magick") is None:
        sys.exit("ImageMagick's `magick` is needed")
    dirs = {name: fetch(name) for name in SOURCES}

    for name, (pack, fbx, rename, parts, albedo, glow, recolor) in CHARACTERS.items():
        skin = skin_texture(find(dirs[pack], albedo), find(dirs[pack], glow) if glow else None, recolor=recolor)
        build_fbx_character(name, find(dirs[pack], fbx), rename, parts, skin)

    for name, (pack, model, muzzle, colour) in {**WEAPONS, **PROPS}.items():
        meshes, texture = load_model(dirs, pack, model)
        if muzzle:
            meshes = face_forward(meshes, muzzle)
        if isinstance(texture, bytes):
            image = texture
        elif colour:
            image = tinted(texture, colour, 512)
        else:
            image = model_texture(texture, 512)
        write_static(RES / "models" / f"{name}.glb", meshes, image)
    print(f"models: {len(WEAPONS) + len(PROPS)} files")

    build_kit(dirs["megakit"])
    (RES / "sky").mkdir(parents=True, exist_ok=True)
    for arena, sky in SKIES.items():
        # Sky atlas: right, left, up / down, front, back (the +x, -x, +y / -y, +z, -z faces).
        faces = dirs["skies"] / sky
        stem = next(faces.glob("*_front.png")).name[:-len("_front.png")]
        tiles = [faces / f"{stem}_{side}.png" for side in ("right", "left", "up", "down", "front", "back")]
        magick(*tiles[:3], "+append", "(", *tiles[3:], "+append", ")", "-append", "-resize", "1536x1024",
               "-strip", "-quality", "90", RES / "sky" / f"{arena}.jpg")
    print("skies done")


if __name__ == "__main__":
    main()
