"""A reader for ASCII FBX 6.1 files (the kind Blender 2.4x-2.7x exports): skinned meshes only.

read(path) gives the meshes in their bind pose with their skin, and the skeleton:

    {"meshes": [{"name", "positions", "normals", "uvs", "indices", "weights"}],
     "joints": [{"name", "parent", "matrix"}]}

Positions and normals are in world space at bind time, triangulated, one vertex per polygon
corner; "weights" holds a {joint index: weight} dict per vertex. Joint matrices are their world
bind matrices, column-major (as glTF has them). Coordinates are left as the file has them.
"""
import math
import re

_TOKEN = re.compile(r'"[^"]*"|[^,\s]+')


class Node:
    __slots__ = ("name", "values", "children")

    def __init__(self, name, values):
        self.name = name
        self.values = values
        self.children = []

    def find(self, name):
        return next((c for c in self.children if c.name == name), None)

    def all(self, name):
        return [c for c in self.children if c.name == name]

    def numbers(self, name):
        child = self.find(name)
        return [float(v) for v in child.values] if child else []


def _value(token):
    return token[1:-1] if token.startswith('"') else token


def parse(text):
    root = Node("", [])
    stack = [root]
    last = None
    open_list = False
    for raw in text.splitlines():
        line = raw.strip()
        if not line or line.startswith(";"):
            continue
        if line == "}":
            stack.pop()
            last = None
            continue
        # A long list wraps onto lines that start with a comma, or after one that ends with one.
        if last is not None and (line.startswith(",") or open_list):
            last.values.extend(_value(t) for t in _TOKEN.findall(line.lstrip(",")))
            open_list = line.endswith(",")
            continue
        name, _, rest = line.partition(":")
        rest = rest.strip()
        opens = rest.endswith("{")
        if opens:
            rest = rest[:-1].strip()
        node = Node(name.strip(), [_value(t) for t in _TOKEN.findall(rest)])
        open_list = rest.endswith(",")
        stack[-1].children.append(node)
        last = node
        if opens:
            stack.append(node)
            last = None
    return root


def mat_mul(a, b):
    return [sum(a[k * 4 + r] * b[c * 4 + k] for k in range(4)) for c in range(4) for r in range(4)]


def mat_inverse(m):
    # General 4x4 inverse (column-major in, column-major out) by Gauss-Jordan.
    a = [[m[c * 4 + r] for c in range(4)] + [1.0 if r == c else 0.0 for c in range(4)] for r in range(4)]
    for col in range(4):
        pivot = max(range(col, 4), key=lambda r: abs(a[r][col]))
        a[col], a[pivot] = a[pivot], a[col]
        p = a[col][col]
        a[col] = [v / p for v in a[col]]
        for r in range(4):
            if r != col:
                f = a[r][col]
                a[r] = [v - f * w for v, w in zip(a[r], a[col])]
    return [a[r][4 + c] for c in range(4) for r in range(4)]


def transform(m, v, w=1.0):
    return tuple(m[r] * v[0] + m[4 + r] * v[1] + m[8 + r] * v[2] + m[12 + r] * w for r in range(3))


def _properties(model):
    props = {}
    block = model.find("Properties60")
    for p in block.all("Property") if block else []:
        props[p.values[0]] = p.values[3:]
    return props


def _euler_xyz(deg):
    # FBX's default rotation order XYZ: R = Rz * Ry * Rx.
    x, y, z = (math.radians(float(d)) for d in deg)
    cx, sx, cy, sy, cz, sz = math.cos(x), math.sin(x), math.cos(y), math.sin(y), math.cos(z), math.sin(z)
    rx = [1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0, 0, 0, 0, 1]
    ry = [cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1]
    rz = [cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]
    return mat_mul(rz, mat_mul(ry, rx))


def local_matrix(model):
    props = _properties(model)
    t = [float(v) for v in props.get("Lcl Translation", [0, 0, 0])]
    r = props.get("Lcl Rotation", [0, 0, 0])
    s = [float(v) for v in props.get("Lcl Scaling", [1, 1, 1])]
    pre = props.get("PreRotation", [0, 0, 0])
    m = mat_mul(_euler_xyz(pre), _euler_xyz(r))
    m = mat_mul(m, [s[0], 0, 0, 0, 0, s[1], 0, 0, 0, 0, s[2], 0, 0, 0, 0, 1])
    m[12], m[13], m[14] = t
    return m


def _strip(name):
    return name.split("::", 1)[1] if "::" in name else name


def read(path):
    root = parse(open(path, encoding="latin-1").read())
    objects = root.find("Objects")
    models = {_strip(m.values[0]): m for m in objects.all("Model")}
    deformers = {_strip(d.values[0]): d for d in objects.all("Deformer")}
    parent_of = {}
    children_of = {}
    for c in root.find("Connections").all("Connect"):
        if c.values[0] == "OO":
            child, parent = _strip(c.values[1]), _strip(c.values[2])
            # Bones also connect to the skin clusters that use them: a parent is a model.
            if parent in models or parent == "Scene":
                parent_of.setdefault(child, parent)
            children_of.setdefault(parent, []).append(child)
    poses = {}
    for pose in objects.all("Pose"):
        for node in pose.all("PoseNode"):
            poses[_strip(node.find("Node").values[0])] = node.numbers("Matrix")

    def world(name):
        # The bind pose if the file has one, else the scene's own transforms.
        if name in poses:
            return poses[name]
        m = local_matrix(models[name])
        parent = parent_of.get(name)
        return mat_mul(world(parent), m) if parent in models else m

    # Joints: every Limb, parents before children.
    limbs = [n for n, m in models.items() if len(m.values) > 1 and m.values[1] == "Limb"]
    order = []

    def visit(name):
        if name in order:
            return
        parent = parent_of.get(name)
        if parent in limbs:
            visit(parent)
        order.append(name)

    for name in limbs:
        visit(name)
    joint_index = {n: i for i, n in enumerate(order)}
    link_matrix = {}

    meshes = []
    for name, model in models.items():
        if len(model.values) < 2 or model.values[1] != "Mesh":
            continue
        corners = model.numbers("Vertices")
        points = [tuple(corners[i:i + 3]) for i in range(0, len(corners), 3)]
        polygon = [int(v) for v in model.numbers("PolygonVertexIndex")]
        normal_layer = model.find("LayerElementNormal")
        uv_layer = model.find("LayerElementUV")
        normals = normal_layer.numbers("Normals") if normal_layer else []
        per_point = normal_layer is not None and normal_layer.find("MappingInformationType").values[0] in ("ByVertice", "ByVertex")
        uv = uv_layer.numbers("UV") if uv_layer else []
        uv_index = [int(v) for v in uv_layer.numbers("UVIndex")] if uv_layer and uv_layer.find("UVIndex") else None

        # Skin: per control point, joint -> weight.
        point_weights = [dict() for _ in points]
        mesh_bind = None
        for skin_name in [d for d in children_of.get(name, []) if d in deformers]:
            for cluster_name in children_of.get(skin_name, []):
                cluster = deformers.get(cluster_name)
                if cluster is None:
                    continue
                links = [n for n in children_of.get(cluster_name, []) if n in joint_index]
                links += [n for n, p in parent_of.items() if p == cluster_name and n in joint_index]
                if not links:
                    continue
                joint = joint_index[links[0]]
                link = cluster.numbers("TransformLink")
                if link:
                    link_matrix[links[0]] = link
                    # Transform is the link's inverse times the mesh's own bind matrix.
                    mesh_bind = mat_mul(link, cluster.numbers("Transform"))
                for i, w in zip(cluster.numbers("Indexes"), cluster.numbers("Weights")):
                    if w > 0:
                        point_weights[int(i)][joint] = point_weights[int(i)].get(joint, 0.0) + w
        if mesh_bind is None:
            mesh_bind = world(name)
        normal_matrix = mat_inverse(mesh_bind)
        normal_matrix = [normal_matrix[r * 4 + c] for c in range(4) for r in range(4)]  # inverse transpose

        positions, out_normals, uvs, weights, indices = [], [], [], [], []
        start = 0
        corner = 0
        for k, raw in enumerate(polygon):
            if raw >= 0:
                continue
            face = list(range(start, k + 1))
            base = len(positions)
            for c in face:
                p = polygon[c] if polygon[c] >= 0 else -polygon[c] - 1
                positions.append(transform(mesh_bind, points[p]))
                if normals:
                    n_at = p if per_point else c
                    n = transform(normal_matrix, normals[n_at * 3:n_at * 3 + 3], 0.0)
                    length = math.sqrt(sum(x * x for x in n)) or 1.0
                    out_normals.append(tuple(x / length for x in n))
                else:
                    out_normals.append((0.0, 1.0, 0.0))
                if uv:
                    u = uv_index[c] if uv_index is not None else c
                    uvs.append((uv[u * 2], uv[u * 2 + 1]))
                else:
                    uvs.append((0.0, 0.0))
                weights.append(point_weights[p])
            for i in range(1, len(face) - 1):
                indices += [base, base + i, base + i + 1]
            corner += len(face)
            start = k + 1
        meshes.append({"name": name, "positions": positions, "normals": out_normals, "uvs": uvs,
                       "indices": indices, "weights": weights})

    joints = [{"name": n, "parent": joint_index.get(parent_of.get(n)),
               "matrix": link_matrix.get(n) or world(n)} for n in order]
    return {"meshes": meshes, "joints": joints}
