"""Creates the project's assets: materials, synthesized sounds and the (empty) arena level.

Run with: UnrealEditor-Cmd.exe EightLimbs.uproject -run=pythonscript -script=Scripts/setup_assets.py
"""
import math
import os
import random
import struct
import wave

import unreal

AT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
WHITE = unreal.load_asset('/Engine/EngineResources/WhiteSquareTexture')


def log(msg):
    unreal.log('[EL setup] ' + msg)


def fresh(name, folder, cls, factory):
    path = folder + '/' + name
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    return AT.create_asset(name, folder, cls, factory)


def expr(mat, cls, x, y, **props):
    e = MEL.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def vparam(mat, name, x, y, c=(1, 1, 1, 1)):
    return expr(mat, unreal.MaterialExpressionVectorParameter, x, y, parameter_name=name, default_value=unreal.LinearColor(*c))


def sparam(mat, name, x, y, v):
    return expr(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=v)


def connect(a, a_out, b, b_in):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        raise RuntimeError('could not connect %s.%s -> %s.%s' % (a.get_name(), a_out, b.get_name(), b_in))


def custom(mat, x, y, code, inputs, out_type):
    c = expr(mat, unreal.MaterialExpressionCustom, x, y)
    c.set_editor_property('code', code)
    c.set_editor_property('output_type', out_type)
    ins = []
    for n in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property('input_name', n)
        ins.append(ci)
    c.set_editor_property('inputs', ins)
    return c


# ---------------------------------------------------------------- materials

def make_solid():
    m = fresh('M_Solid', '/Game/EL', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('used_with_instanced_static_meshes', True)
    col = vparam(m, 'Color', -700, -100)
    tex = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 100, parameter_name='Tex', texture=WHITE)
    mul = expr(m, unreal.MaterialExpressionMultiply, -350, 0)
    connect(col, '', mul, 'A')
    connect(tex, 'RGB', mul, 'B')
    MEL.connect_material_property(mul, '', unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(sparam(m, 'Roughness', -350, 200, .5), '', unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(sparam(m, 'Metallic', -350, 300, 0.0), '', unreal.MaterialProperty.MP_METALLIC)
    MEL.recompile_material(m)
    return m


def make_unlit():
    m = fresh('M_Unlit', '/Game/EL', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    MEL.connect_material_property(vparam(m, 'Color', -400, 0), '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    return m


def make_add():
    m = fresh('M_Add', '/Game/EL', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('blend_mode', unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property('two_sided', True)
    m.set_editor_property('used_with_instanced_static_meshes', True)
    col = vparam(m, 'Color', -800, -100, (1, 1, 1, 1))
    tex = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -800, 100, parameter_name='Tex', texture=WHITE)
    soft = sparam(m, 'Soft', -800, 300, 0.0)
    n = expr(m, unreal.MaterialExpressionVertexNormalWS, -800, 400)
    v = expr(m, unreal.MaterialExpressionCameraVectorWS, -800, 500)
    code = ('float f = abs(dot(normalize(N), normalize(V)));\n'
            'float k = Soft > 0.001 ? pow(saturate(f), Soft) : 1.0;\n'
            'return Col.rgb * Col.a * T.rgb * k;')
    c = custom(m, -400, 0, code, ['Col', 'T', 'Soft', 'N', 'V'], unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    connect(col, 'RGBA', c, 'Col')
    connect(tex, 'RGBA', c, 'T')
    connect(soft, '', c, 'Soft')
    connect(n, '', c, 'N')
    connect(v, '', c, 'V')
    MEL.connect_material_property(c, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    MEL.recompile_material(m)
    return m


FIGHTER_CODE = r'''
// P: Manny's reference-pose position in cm (+Y forward, +X the fighter's left, +Z up).
// The face features (ELFighter BuildFace) use this material too, built in the same space.
float ax = abs(P.x);
// value noise at three scales: blotchy tone, fine tone, pores
float n[3];
for (int s = 0; s < 3; s++)
{
    float sc = s == 0 ? 0.3 : (s == 1 ? 1.4 : 6.5);
    float3 q = P * sc + s * 17.0;
    float3 i0 = floor(q), f = frac(q);
    f = f * f * (3.0 - 2.0 * f);
    float v = 0.0;
    for (int k = 0; k < 8; k++)
    {
        float3 o = float3(k & 1, (k >> 1) & 1, (k >> 2) & 1);
        float3 h3 = frac((i0 + o) * 0.1031);
        h3 += dot(h3, h3.zyx + 31.32);
        float h = frac((h3.x + h3.y) * h3.z);
        float3 w = lerp(1.0 - f, f, o);
        v += h * w.x * w.y * w.z;
    }
    n[s] = v;
}
float3 c = Skin.rgb * (1.0 + (n[0] - 0.5) * 0.10 + (n[1] - 0.5) * 0.05);
float rough = lerp(0.55, 0.32, Wet * (0.6 + 0.8 * n[1])) + (n[2] - 0.5) * 0.12;
float face = saturate((P.y - 4.0) / 2.0) * saturate((P.z - 152.0) / 1.0) * saturate((176.0 - P.z) / 1.0);
// warmer, redder skin where blood is close to the surface
float ear = saturate((ax - 7.6) / 0.6) * saturate((P.z - 159.5) / 1.0) * saturate((169.5 - P.z) / 1.0);
float cheek = face * saturate((3.6 - length(float2(ax - 4.8, P.z - 163.3))) / 2.6);
float nose = saturate((1.9 - ax) / 0.6) * saturate((P.z - 160.8) / 0.6) * saturate((166.5 - P.z) / 1.5) * saturate((P.y - 14.0) / 0.6);
c *= lerp(float3(1, 1, 1), float3(1.07, 0.9, 0.86), saturate(ear + cheek * 0.8 + nose));
// eye sockets a little darker, an upper lash line along the lid opening (ELHead), nostrils
float sock = face * saturate((2.7 - length(float2(ax - 3.3, (P.z - 167.6) * 1.2))) / 1.3);
c *= lerp(float3(1, 1, 1), float3(0.86, 0.8, 0.8), sock);
float eu = (ax - 3.3) / 1.35;
float ez = P.z - 167.55 - 0.1 * eu;
float ev = ez > 0.0 ? ez / 0.62 : ez / 0.46;
float er = sqrt(eu * eu + ev * ev);
float lt = (er - 0.97) / 0.07;
float lash = exp(-lt * lt) * saturate(ev * 3.0 + 0.4) * saturate((P.y - 8.0) / 1.0);
c = lerp(c, Hair.rgb * 0.7, lash * 0.5);
float nx = (ax - 0.7) / 0.28, nz = (P.z - 161.75) / 0.22;
float nost = exp(-nx * nx - nz * nz) * saturate((P.y - 12.5) / 0.5);
c *= 1.0 - 0.35 * nost;
// lips and the line of the mouth
float lips = saturate((2.3 - ax) / 0.6) * saturate((P.z - 157.4) / 0.35) * saturate((159.6 - P.z) / 0.35) * saturate((P.y - 12.0) / 0.6);
c = lerp(c, c * float3(0.82, 0.56, 0.52), lips);
float mouth = saturate(1.0 - abs(P.z - 158.55) / 0.16) * saturate((2.3 - ax) / 0.4) * saturate((P.y - 12.5) / 0.4);
c *= 1.0 - 0.55 * mouth;
rough = lerp(rough, 0.38, lips);
// stubble on the jaw, chin and upper lip
float top = 161.0 - saturate((ax - 3.0) / 3.0) * 2.2;
float beard = saturate((top - P.z) / 1.0) * saturate((P.z - 152.0) / 1.5) * saturate((P.y - 1.0) / 2.0) * saturate((9.5 - ax) / 1.0) * (1.0 - lips);
c = lerp(c, c * float3(0.45, 0.45, 0.5) + Hair.rgb * 0.15, beard * (0.4 + 0.4 * n[2]));
// eyebrows: thick at the inner end, arched, thinning outwards
float bt = lerp(0.55, 0.25, saturate((ax - 1.2) / 4.8));
float ba = (ax - 4.0) / 2.8;
float bz = 170.45 + 0.45 * (1.0 - ba * ba);
float brow = saturate((bt - abs(P.z - bz)) / 0.12) * saturate((ax - 1.1) / 0.4) * saturate((6.3 - ax) / 0.5) * saturate((P.y - 8.0) / 1.0);
c = lerp(c, Hair.rgb * (0.8 + 0.5 * n[2]), brow * (0.75 + 0.25 * n[2]));
// nipples and navel
float areola = saturate((1.5 - length(float2(ax - 9.5, P.z - 129.5))) / 0.35) * saturate((P.y - 8.0) / 1.0);
c = lerp(c, c * float3(0.6, 0.44, 0.4), areola);
float navel = saturate((0.75 - length(float2(P.x, (P.z - 111.5) * 0.7))) / 0.3) * saturate((P.y - 8.0) / 1.0);
c *= 1.0 - 0.5 * navel;
// T-zone and forehead pick up a little more shine
rough -= 0.06 * face * saturate((P.z - 160.0) / 3.0) * saturate((2.5 - ax) / 2.0);
// Muay Thai shorts: mid-thigh to the waist, with a trim hem and a wide waistband.
float legs = saturate((26.0 - ax) / 1.5);
float shorts = saturate((P.z - 67.0) / 1.2) * saturate((107.0 - P.z) / 1.2) * legs;
float band = saturate((P.z - 99.0) / 0.8) * saturate((107.0 - P.z) / 0.8) * legs;
float hem = saturate((P.z - 67.0) / 0.6) * saturate((70.5 - P.z) / 0.6) * legs;
// slit on the outside of each leg
float slit = saturate((P.z - 67.0) / 0.6) * saturate((80.0 - P.z) / 3.0) * saturate((ax - 13.5) / 1.0) * saturate((15.5 - ax) / 1.0) * saturate((P.y + 2.0) / 1.0) * saturate((6.0 - P.y) / 1.0);
float3 sh = lerp(Shorts.rgb, Trim.rgb, max(max(band, hem), slit));
// diamond chain on the waistband front
float2 q = float2(frac(P.x / 6.0) - 0.5, (P.z - 103.0) / 3.0);
float dia = band * saturate((0.45 - (abs(q.x) * 1.6 + abs(q.y))) * 6.0) * saturate((P.y - 4.0) / 2.0) * saturate((12.0 - ax) / 2.0);
sh = lerp(sh, Shorts.rgb, dia);
c = lerp(c, sh, shorts);
rough = lerp(rough, 0.3, shorts);
// hands carry the glove colour where the glove mesh does not cover them
float glove = saturate((ax - 42.0) / 1.5) * saturate((113.0 - P.z) / 1.5);
c = lerp(c, Glove.rgb, glove);
rough = lerp(rough, 0.4, glove);
// ankle wraps (toes stay bare)
float ank = saturate((P.z - 4.5) / 1.0) * saturate((19.0 - P.z) / 1.0) * saturate((6.0 - P.y) / 1.5);
c = lerp(c, Ankle.rgb, ank);
rough = lerp(rough, 0.8, ank);
// close-cropped hair: hairline slopes from the brow down to the nape, ragged with the hair grain
float hl = 174.5 - (8.0 - P.y) * 0.95 + (n[2] - 0.5) * 0.8;
float hair = saturate((P.z - hl) / 0.8) * saturate((P.z - 156.0) / 1.0) * saturate((12.0 - ax) / 1.0);
c = lerp(c, Hair.rgb * (0.75 + 0.5 * n[2]), hair * (0.85 + 0.15 * n[2]));
rough = lerp(rough, 0.75, hair);
// sak yant on the upper back for the champion
float2 b = float2(P.x, P.z - 132.0);
float back = saturate((-P.y - 6.0) / 2.0);
float rings = saturate(1.0 - abs(length(b) - 7.0) * 1.4) + saturate(1.0 - abs(length(b) - 4.0) * 1.6);
float rays = saturate(1.0 - abs(frac(atan2(b.y, b.x) * 1.2732) - 0.5) * 9.0) * saturate((length(b) - 7.5) * 2.0) * saturate((11.5 - length(b)) * 2.0);
float spires = saturate(1.0 - abs(frac(P.x / 3.2) - 0.5) * 7.0) * saturate((P.z - 141.0) / 1.0) * saturate((147.0 - P.z + abs(P.x) * 0.25) / 1.0) * saturate((13.0 - ax) / 1.0);
float ink = Tattoo * back * saturate(rings + rays + spires);
c = lerp(c, float3(0.025, 0.03, 0.05), ink * 0.85);
return float4(c, saturate(rough));
'''


def make_fighter():
    m = fresh('M_Fighter', '/Game/EL', unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property('used_with_skeletal_mesh', True)
    try:
        m.set_editor_property('float_precision_mode', unreal.MaterialFloatPrecisionMode.MFPM_FULL)
    except Exception as e:  # noqa: older engines name this differently
        log('full precision not set: ' + str(e))
    pos = expr(m, unreal.MaterialExpressionPreSkinnedPosition, -1400, -300)
    interp = expr(m, unreal.MaterialExpressionVertexInterpolator, -1200, -300)
    try:
        connect(pos, '', interp, 'VS')
    except RuntimeError:
        connect(pos, '', interp, '')
    names = [('SkinColor', 'Skin', (0.52, 0.32, 0.2, 1)), ('ShortsColor', 'Shorts', (0.6, 0.02, 0.03, 1)),
             ('TrimColor', 'Trim', (0.9, 0.5, 0.05, 1)), ('GloveColor', 'Glove', (0.5, 0.01, 0.02, 1)),
             ('HairColor', 'Hair', (0.01, 0.008, 0.006, 1)), ('AnkleColor', 'Ankle', (0.9, 0.88, 0.85, 1))]
    c = custom(m, -500, 0, FIGHTER_CODE, ['P', 'Skin', 'Shorts', 'Trim', 'Glove', 'Hair', 'Ankle', 'Wet', 'Tattoo'],
               unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    connect(interp, '', c, 'P')
    y = -100
    for pname, inp, dv in names:
        connect(vparam(m, pname, -1000, y, dv), '', c, inp)
        y += 110
    connect(sparam(m, 'Wet', -1000, y, .2), '', c, 'Wet')
    connect(sparam(m, 'Tattoo', -1000, y + 110, 0.0), '', c, 'Tattoo')
    rgb = expr(m, unreal.MaterialExpressionComponentMask, -200, -60, r=True, g=True, b=True, a=False)
    alpha = expr(m, unreal.MaterialExpressionComponentMask, -200, 60, r=False, g=False, b=False, a=True)
    connect(c, '', rgb, '')
    connect(c, '', alpha, '')
    MEL.connect_material_property(rgb, '', unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(alpha, '', unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(m, unreal.MaterialExpressionConstant, -200, 200, r=.36)
    MEL.connect_material_property(spec, '', unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(m)
    return m


# ---------------------------------------------------------------- sounds

SR = 32000
rng = random.Random(7)


def noise():
    return rng.random() * 2.0 - 1.0


class Svf:
    def __init__(self):
        self.low = 0.0
        self.band = 0.0

    def step(self, x, fc, q):
        f = 2.0 * math.sin(math.pi * min(fc, SR / 6.0) / SR)
        self.low += f * self.band
        high = x - self.low - q * self.band
        self.band += f * high
        return self.low, self.band, high


def norm(d):
    peak = max(1e-6, max(abs(s) for s in d))
    if peak > .98:
        d = [s * .98 / peak for s in d]
    return d


def hit(p):
    n = int(SR * .32)
    f = Svf()
    ph = 0.0
    k = min(1.3, p + .35)
    out = []
    for i in range(n):
        t = i / SR
        lo, _, _ = f.step(noise(), 1500.0, 1.0)
        freq = 160.0 * math.pow(45.0 / 160.0, min(1.0, t / .2))
        ph += 2 * math.pi * freq / SR
        out.append((lo * 1.4 * math.exp(-t / (.05 + .04 * p)) * .75 + math.sin(ph) * math.exp(-t * 12.0) * .7) * k)
    return norm(out)


def block():
    n = int(SR * .1)
    f = Svf()
    ph = 0.0
    out = []
    for i in range(n):
        t = i / SR
        _, bp, _ = f.step(noise(), 2400.0, .33)
        freq = 520.0 * math.pow(300.0 / 520.0, t / .06)
        ph += 2 * math.pi * freq / SR
        tri = 2.0 / math.pi * math.asin(math.sin(ph))
        out.append(bp * .45 * math.exp(-t * 45.0) + tri * .2 * math.exp(-t * 50.0))
    return norm(out)


def whoosh():
    n = int(SR * .22)
    f = Svf()
    out = []
    for i in range(n):
        u = i / n
        _, bp, _ = f.step(noise(), 450.0 + (2300.0 - 450.0) * u, .7)
        out.append(bp * .35 * math.sin(math.pi * u))
    return norm(out)


def bell():
    n = int(SR * 2.3)
    ratios = [1.0, 2.4, 3.9, 5.6]
    out = []
    for i in range(n):
        t = i / SR
        s = 0.0
        for k, r in enumerate(ratios):
            s += math.sin(2 * math.pi * 720.0 * r * t) * .2 / (k + 1) * math.exp(-t * (1.4 + k * .9))
        out.append(s * min(1.0, t * 400.0))
    return norm(out)


def crowd():
    ln, fade = SR * 6, SR // 2
    f = Svf()
    raw = []
    for i in range(ln + fade):
        t = i / SR
        _, bp, _ = f.step(noise(), 650.0, 2.0)
        raw.append(bp * .5 * (.75 + .25 * math.sin(t * 1.3) * math.sin(t * .71 + 1.0)))
    d = raw[:ln]
    for i in range(fade):
        a = i / fade
        d[i] = raw[i] * a + raw[ln + i] * (1.0 - a)
    return norm(d)


def music():
    spb = 60.0 / 140.0 / 2.0
    steps = 64
    ln = int(steps * spb * SR)
    d = [0.0] * ln
    scale = [392, 440, 494, 587, 659, 784, 880, 988]
    ni = 3
    r = random.Random(21)

    def add_noise(start, dur, hp, gain):
        f = Svf()
        for i in range(int(dur * SR)):
            _, _, hi = f.step(noise(), hp, 1.0)
            d[(start + i) % ln] += hi * gain * math.exp(-(i / SR) / (dur * .35))

    def add_drum(start, dur, f0, f1, gain):
        ph = 0.0
        for i in range(int(dur * SR)):
            t = i / SR
            ph += 2 * math.pi * f0 * math.pow(f1 / f0, t / dur) / SR
            d[(start + i) % ln] += math.sin(ph) * gain * math.exp(-t / (dur * .3))

    def add_pi(start, dur, freq):
        ph = 0.0
        lp = 0.0
        a = 1.0 - math.exp(-2 * math.pi * 1700.0 / SR)
        for i in range(int(dur * SR)):
            t = i / SR
            f = freq * ((.97 + .03 * t / .05) if t < .05 else 1.0) * (1.0 + .012 * math.sin(2 * math.pi * 6.0 * t))
            ph += f / SR
            saw = 2.0 * (ph - math.floor(ph)) - 1.0
            lp += (saw - lp) * a
            env = t / .03 if t < .03 else (max(0.0, 1.0 - (t - dur * .7) / (dur * .3)) if t > dur * .7 else 1.0)
            d[(start + i) % ln] += lp * .055 * 2.2 * env

    for st in range(steps):
        s = st % 16
        start = int(st * spb * SR)
        if s % 4 == 0:
            add_noise(start, .28, 5200.0, .1)
        elif s % 4 == 2:
            add_noise(start, .05, 7000.0, .06)
        if s in (0, 6, 10):
            add_drum(start, .18, 95.0, 58.0, .45)
        elif s in (3, 11, 14):
            add_drum(start, .1, 190.0, 150.0, .25)
        if s % 2 == 0 or r.random() < .35:
            ni = max(0, min(len(scale) - 1, ni + r.randrange(5) - 2))
            if r.random() < .85:
                add_pi(start, spb * (1.0 if s % 2 == 1 else 1.9), scale[ni])
    return norm(d)


def write_wav(path, data):
    with wave.open(path, 'wb') as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b''.join(struct.pack('<h', int(max(-1.0, min(1.0, s)) * 32767)) for s in data))


def make_sounds():
    tmp = os.path.join(unreal.Paths.project_saved_dir(), 'Wav')
    os.makedirs(tmp, exist_ok=True)
    sounds = [('S_HitLight', hit(.35), False), ('S_HitHeavy', hit(1.0), False), ('S_Block', block(), False),
              ('S_Whoosh', whoosh(), False), ('S_Bell', bell(), False), ('S_Crowd', crowd(), True), ('S_Music', music(), True)]
    tasks = []
    for name, data, loop in sounds:
        p = os.path.join(tmp, name + '.wav')
        write_wav(p, data)
        if EAL.does_asset_exist('/Game/Audio/' + name):
            EAL.delete_asset('/Game/Audio/' + name)
        t = unreal.AssetImportTask()
        t.set_editor_property('filename', p)
        t.set_editor_property('destination_path', '/Game/Audio')
        t.set_editor_property('destination_name', name)
        t.set_editor_property('automated', True)
        t.set_editor_property('replace_existing', True)
        t.set_editor_property('save', False)
        tasks.append((t, loop))
    AT.import_asset_tasks([t for t, _ in tasks])
    for (t, loop), (name, _, _) in zip(tasks, sounds):
        a = unreal.load_asset('/Game/Audio/' + name)
        if a is None:
            raise RuntimeError('sound import failed: ' + name)
        a.set_editor_property('looping', loop)
        EAL.save_loaded_asset(a)
        log('sound ' + name)


# ---------------------------------------------------------------- level

def make_level():
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    path = '/Game/Maps/Arena'
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    if not les.new_level(path):
        raise RuntimeError('could not create level')
    les.save_current_level()
    log('level ' + path)


for fn in (make_solid, make_unlit, make_add, make_fighter):
    mat = fn()
    EAL.save_loaded_asset(mat)
    log('material ' + mat.get_name())
make_sounds()
make_level()
log('DONE')
