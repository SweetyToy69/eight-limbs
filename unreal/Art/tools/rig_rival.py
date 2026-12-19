# Usage: python rig_rival.py <Meshy rival .glb> <output .glb> <folder holding manny_joints.json>
#
# Rigs Meshy's unrigged rival (GLB) with the game's mannequin bone names, and writes a skinned glTF (GLB).
#
# Frame (as in the GLB and in Manny's glTF export): +X the fighter's left, +Y up, +Z forward, metres.
# 1. Scale the mesh to 180 cm with the feet on the ground.
# 2. Place the joints: Manny's joints for the spine and head; legs centred in the rival's legs; arms fitted
#    along the rival's arm axis with Manny's segment proportions.
# 3. Weight each vertex to the two nearest bone segments (limbs limited to their own side and region).
import json, math, struct, sys

SRC, OUT, TOOLS = sys.argv[1], sys.argv[2], sys.argv[3]

# ---------------------------------------------------------------- read the GLB
b = open(SRC, 'rb').read()
JL = struct.unpack_from('<I', b, 12)[0]
J = json.loads(b[20:20 + JL])
BIN0 = 20 + JL + 8
BINLEN = struct.unpack_from('<I', b, 20 + JL)[0]
BIN = bytearray(b[BIN0:BIN0 + BINLEN])


def acc(i):
    a = J['accessors'][i]; v = J['bufferViews'][a['bufferView']]
    o = v.get('byteOffset', 0) + a.get('byteOffset', 0)
    n = {'VEC3': 3, 'VEC2': 2, 'VEC4': 4, 'SCALAR': 1}[a['type']]
    f = '<%d%s' % (n, 'f' if a['componentType'] == 5126 else 'I')
    st = v.get('byteStride', 4 * n)
    return [list(struct.unpack_from(f, BIN, o + k * st)) for k in range(a['count'])], o, st


prim = J['meshes'][0]['primitives'][0]
P, POFF, PST = acc(prim['attributes']['POSITION'])
IDX = [t[0] for t in acc(prim['indices'])[0]]

ymin = min(p[1] for p in P); ymax = max(p[1] for p in P)
S = 1.80 / (ymax - ymin)
cx = (min(p[0] for p in P) + max(p[0] for p in P)) / 2
for p in P:
    p[0] = (p[0] - cx) * S; p[1] = (p[1] - ymin) * S; p[2] = p[2] * S
for k, p in enumerate(P):
    struct.pack_into('<3f', BIN, POFF + k * PST, *p)
pa = J['accessors'][prim['attributes']['POSITION']]
pa['min'] = [min(p[i] for p in P) for i in range(3)]
pa['max'] = [max(p[i] for p in P) for i in range(3)]

# ---------------------------------------------------------------- Manny's joints (metres, this frame)
# manny_joints.json: the reference-pose position of every bone of SKM_Manny_Simple, exported from the editor.
MANNY = json.load(open(TOOLS + '/manny_joints.json'))


def manny(n):
    return list(MANNY[n])


def sub(a, b): return [a[i] - b[i] for i in range(3)]
def add(a, b): return [a[i] + b[i] for i in range(3)]
def mul(a, s): return [a[i] * s for i in range(3)]
def dot(a, b): return sum(a[i] * b[i] for i in range(3))
def norm(a): return math.sqrt(dot(a, a))
def unit(a): n = norm(a); return mul(a, 1 / n)


BONES = [  # name, parent
    ('root', None), ('pelvis', 'root'), ('spine_01', 'pelvis'), ('spine_02', 'spine_01'), ('spine_03', 'spine_02'),
    ('spine_04', 'spine_03'), ('spine_05', 'spine_04'), ('neck_01', 'spine_05'), ('head', 'neck_01'),
]
for s in 'lr':
    BONES += [('clavicle_' + s, 'spine_05'), ('upperarm_' + s, 'clavicle_' + s), ('lowerarm_' + s, 'upperarm_' + s),
              ('hand_' + s, 'lowerarm_' + s), ('middle_01_' + s, 'hand_' + s), ('middle_02_' + s, 'middle_01_' + s),
              ('middle_03_' + s, 'middle_02_' + s),
              ('thigh_' + s, 'pelvis'), ('calf_' + s, 'thigh_' + s), ('foot_' + s, 'calf_' + s), ('ball_' + s, 'foot_' + s)]
POS = {n: ([0.0, 0.0, 0.0] if n == 'root' else manny(n)) for n, _ in BONES}


def centroid(pts):
    return [sum(p[i] for p in pts) / len(pts) for i in range(3)]


# legs: centre each joint in the rival's leg cross-section at that height
for s, sg in (('l', 1), ('r', -1)):
    for n in ('thigh_', 'calf_', 'foot_'):
        j = POS[n + s]
        band = [p for p in P if abs(p[1] - j[1]) < 0.02 and p[0] * sg > 0.02 and abs(p[0]) < 0.3]
        if len(band) > 10:
            c = centroid(band)
            if n == 'thigh_': c[2] = j[2]  # keep the hip joint's depth
            j[0], j[2] = c[0], (c[2] if n != 'foot_' else j[2])
    POS['ball_' + s][0] = POS['foot_' + s][0] + (POS['ball_' + s][0] - manny('foot_' + s)[0])

# arms: principal axis of the arm vertices, from the shoulder out to the fingertips
AX = {}
for s, sg in (('l', 1), ('r', -1)):
    sh = POS['upperarm_' + s]
    arm = [p for p in P if p[0] * sg > abs(sh[0]) + 0.06 and p[1] > 0.75]
    c = centroid(arm)
    # power iteration for the main axis
    C = [[sum((p[i] - c[i]) * (p[k] - c[k]) for p in arm) for k in range(3)] for i in range(3)]
    v = [sg, -1.0, 0.0]
    for _ in range(50):
        v = unit([dot(C[i], v) for i in range(3)])
    if v[0] * sg < 0: v = mul(v, -1)
    tip = max(arm, key=lambda p: dot(sub(p, c), v))
    # shoulder joint: on the axis, nearest Manny's shoulder
    t0 = dot(sub(sh, c), v)
    sh2 = add(c, mul(v, t0))
    sh2[1] = max(sh2[1], sh[1] - 0.03)
    L = dot(sub(tip, sh2), v)
    AX[s] = (sh2, v)
    ref = [manny(n + s) for n in ('upperarm_', 'lowerarm_', 'hand_', 'middle_01_', 'middle_02_', 'middle_03_')]
    seg = [norm(sub(ref[i + 1], ref[i])) for i in range(5)] + [0.025]
    tot = sum(seg)
    d = 0.0
    for i, n in enumerate(('upperarm_', 'lowerarm_', 'hand_', 'middle_01_', 'middle_02_', 'middle_03_')):
        POS[n + s] = add(sh2, mul(v, d * L / tot))
        d += seg[i]
    # the arm axis runs through the middle of the arm; nudge each joint to the local cross-section centre
    for n in ('lowerarm_', 'hand_'):
        j = POS[n + s]
        near = [p for p in arm if abs(dot(sub(p, j), v)) < 0.02]
        if len(near) > 6:
            POS[n + s] = centroid(near)
    POS['clavicle_' + s] = [POS['upperarm_' + s][0] * 0.25, POS['upperarm_' + s][1] - 0.01, manny('clavicle_' + s)[2]]

for n, _ in BONES:
    print('%-12s %s' % (n, ' '.join('%7.3f' % x for x in POS[n])))

# ---------------------------------------------------------------- weights
PARENT = dict(BONES)
CHILD = {'pelvis': 'spine_01', 'spine_01': 'spine_02', 'spine_02': 'spine_03', 'spine_03': 'spine_04', 'spine_04': 'spine_05', 'spine_05': 'neck_01', 'neck_01': 'head'}
for s in 'lr':
    CHILD.update({'clavicle_' + s: 'upperarm_' + s, 'upperarm_' + s: 'lowerarm_' + s, 'lowerarm_' + s: 'hand_' + s,
                  'hand_' + s: 'middle_01_' + s, 'middle_01_' + s: 'middle_02_' + s, 'middle_02_' + s: 'middle_03_' + s,
                  'thigh_' + s: 'calf_' + s, 'calf_' + s: 'foot_' + s, 'foot_' + s: 'ball_' + s})
SEG = {}
for n, _ in BONES:
    if n == 'root': continue
    a = POS[n]
    if n in CHILD: e = POS[CHILD[n]]
    elif n == 'head': e = add(a, [0, 0.2, 0.02])
    elif n.startswith('middle_03'): e = add(a, mul(unit(sub(a, POS[PARENT[n]])), 0.03))
    elif n.startswith('ball'): e = add(a, [0, 0, 0.07])
    else: e = a
    SEG[n] = (a, e)


def dseg(p, a, e):
    ab = sub(e, a); L2 = dot(ab, ab)
    t = 0 if L2 == 0 else max(0, min(1, dot(sub(p, a), ab) / L2))
    return norm(sub(p, add(a, mul(ab, t))))


hip_y = POS['pelvis'][1]
JW = []
for p in P:
    side = 'l' if p[0] > 0 else 'r'
    sg = 1 if side == 'l' else -1
    cand = ['pelvis', 'spine_01', 'spine_02', 'spine_03', 'spine_04', 'spine_05', 'neck_01', 'head']
    allc = cand + [n for n, _ in BONES if n.endswith('_' + side)]
    shx = abs(POS['upperarm_' + side][0])
    if p[1] > hip_y + 0.15 and abs(p[0]) > shx * 0.55:
        cand += ['clavicle_' + side]
    if (p[1] > hip_y - 0.05 and abs(p[0]) > shx - 0.05) or abs(p[0]) > shx + 0.12:
        cand += ['upperarm_' + side, 'lowerarm_' + side, 'hand_' + side, 'middle_01_' + side, 'middle_02_' + side, 'middle_03_' + side]
    if abs(p[0]) > shx + 0.12:  # well out along the arm: arm bones only
        cand = [c for c in cand if c[:-2] in ('upperarm', 'lowerarm', 'hand', 'middle_01', 'middle_02', 'middle_03')]
    if p[1] < hip_y + 0.08 and abs(p[0]) < 0.33:
        cand += ['thigh_' + side, 'calf_' + side, 'foot_' + side, 'ball_' + side]
        if p[1] < hip_y - 0.12:  # below the crotch: leg bones only
            cand = [c for c in cand if c[:-2] in ('thigh', 'calf', 'foot', 'ball')]
    if not cand: cand = [c for c in allc if p[1] > hip_y or c[:-2] in ('thigh', 'calf', 'foot', 'ball')]
    arm = [c for c in cand if c[:-2] in ('upperarm', 'lowerarm', 'hand', 'middle_01', 'middle_02', 'middle_03')]
    if arm and abs(p[0]) > shx - 0.02:
        # along the arm: the bone is chosen by how far out along the arm the vertex lies, so that things
        # hanging from the arm (the armband tassels) stay with the bone they hang from
        o, v = AX[side]
        t = dot(sub(p, o), v)
        perp = norm(sub(sub(p, o), mul(v, t)))
        near_arm = perp < 0.08 or (perp < 0.18 and p[1] > hip_y + 0.12 and abs(p[0]) > shx)
        if t > 0.04 and near_arm:
            chain = ['upperarm_', 'lowerarm_', 'hand_', 'middle_01_', 'middle_02_', 'middle_03_']
            ts = [dot(sub(POS[n + side], o), v) for n in chain]
            k = max(i for i in range(len(chain)) if i == 0 or t >= ts[i])
            w = [(chain[k] + side, 1.0)]
            for i in (k, k + 1):  # blend across the joint at each end of this bone
                if 0 < i < len(chain):
                    u = (t - ts[i]) / 0.06 + 0.5
                    if 0 < u < 1:
                        sm = u * u * (3 - 2 * u)
                        w = [(chain[i - 1] + side, 1 - sm), (chain[i] + side, sm)]
            JW.append(w)
            continue
    ds = sorted((dseg(p, *SEG[c]), c) for c in cand)[:3]
    w = [(1.0 / max(d, 0.004) ** 4, c) for d, c in ds]
    tot = sum(x for x, _ in w)
    w = [(x / tot, c) for x, c in w if x / tot > 0.02]
    tot = sum(x for x, _ in w)
    JW.append([(c, x / tot) for x, c in w])

# ---------------------------------------------------------------- write the skinned GLB
first = len(J['nodes'])
idx = {n: first + i for i, (n, _) in enumerate(BONES)}
for n, par in BONES:
    t = POS[n] if par is None else sub(POS[n], POS[par])
    node = {'name': n, 'translation': t}
    kids = [idx[c] for c, pp in BONES if pp == n]
    if kids: node['children'] = kids
    J['nodes'].append(node)
J['nodes'][0]['skin'] = 0
J['scenes'][0]['nodes'] = [0, idx['root']]
jointlist = [n for n, _ in BONES]


def push(data, target=None):
    while len(BIN) % 4: BIN.append(0)
    off = len(BIN); BIN.extend(data)
    v = {'buffer': 0, 'byteOffset': off, 'byteLength': len(data)}
    if target: v['target'] = target
    J['bufferViews'].append(v)
    return len(J['bufferViews']) - 1


ji = bytearray(); wd = bytearray()
for jw in JW:
    js = [jointlist.index(c) for c, _ in jw] + [0] * (4 - len(jw))
    ws = [x for _, x in jw] + [0.0] * (4 - len(jw))
    ji += struct.pack('<4H', *js); wd += struct.pack('<4f', *ws)
J['accessors'].append({'bufferView': push(bytes(ji), 34962), 'componentType': 5123, 'count': len(P), 'type': 'VEC4'})
prim['attributes']['JOINTS_0'] = len(J['accessors']) - 1
J['accessors'].append({'bufferView': push(bytes(wd), 34962), 'componentType': 5126, 'count': len(P), 'type': 'VEC4'})
prim['attributes']['WEIGHTS_0'] = len(J['accessors']) - 1
ibm = bytearray()
for n in jointlist:
    q = POS[n]
    ibm += struct.pack('<16f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -q[0], -q[1], -q[2], 1)
J['accessors'].append({'bufferView': push(bytes(ibm)), 'componentType': 5126, 'count': len(jointlist), 'type': 'MAT4'})
J['skins'] = [{'joints': [idx[n] for n in jointlist], 'inverseBindMatrices': len(J['accessors']) - 1, 'skeleton': idx['root']}]
J['buffers'][0]['byteLength'] = len(BIN)
J['nodes'][0]['name'] = 'SKM_Rival'

js = json.dumps(J, separators=(',', ':')).encode()
while len(js) % 4: js += b' '
while len(BIN) % 4: BIN.append(0)
total = 12 + 8 + len(js) + 8 + len(BIN)
with open(OUT, 'wb') as f:
    f.write(struct.pack('<4sII', b'glTF', 2, total))
    f.write(struct.pack('<I4s', len(js), b'JSON')); f.write(js)
    f.write(struct.pack('<I4s', len(BIN), b'BIN\x00')); f.write(BIN)
from collections import Counter
print('vertices', len(P), 'bones', len(jointlist), 'dominant bone counts', Counter(max(jw, key=lambda t: t[1])[0] for jw in JW).most_common())
