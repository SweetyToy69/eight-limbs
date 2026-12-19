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
if (Style > 0.5)
{
    // traditional kit: red side panels edged in gold, a red waistband with a ribbed gold stripe and a
    // black label, and gold lettering with scrolls across the front (the Letters texture)
    float2 tq = float2(ax - 10.0, P.y - 2.5);
    float sd = tq.x * 0.75 - abs(tq.y);
    float side = saturate(sd / 0.5) * (1.0 - band);
    float edge = saturate(1.0 - abs(sd) / 0.45) * (1.0 - band);
    sh = lerp(Shorts.rgb, Panel.rgb, side);
    sh = lerp(sh, Trim.rgb, max(edge, hem));
    float stripe = saturate((P.z - 101.4) / 0.3) * saturate((104.6 - P.z) / 0.3);
    float rib = 0.82 + 0.18 * sin(P.z * 9.0);
    float3 wb = lerp(Panel.rgb, Trim.rgb * rib, stripe);
    float label = saturate((4.6 - ax) / 0.2) * saturate((P.z - 100.6) / 0.2) * saturate((105.4 - P.z) / 0.2) * saturate((P.y - 6.0) / 1.0);
    float lrim = label * (1.0 - saturate((4.2 - ax) / 0.2) * saturate((P.z - 101.0) / 0.2) * saturate((105.0 - P.z) / 0.2));
    wb = lerp(wb, float3(0.02, 0.02, 0.02), label);
    wb = lerp(wb, Trim.rgb, lrim);
    sh = lerp(sh, wb, band);
    float2 luv = float2((P.x + 19.0) / 38.0, (98.5 - P.z) / 31.5);
    float4 lt = Texture2DSample(Letters, LettersSampler, saturate(luv));
    float front = saturate((P.y - 1.5) / 2.0) * (1.0 - band) * (1.0 - hem);
    sh = lerp(sh, lt.rgb, lt.a * front);
}
c = lerp(c, sh, shorts);
rough = lerp(rough, 0.3, shorts);
// hands carry the glove colour where the glove mesh does not cover them
float glove = saturate((ax - 42.0) / 1.5) * saturate((113.0 - P.z) / 1.5);
if (Style > 0.5)
{
    // hand wraps instead: tape from mid-forearm over the hand to the knuckles, fingers bare
    float3 hp = float3(ax - 47.8, P.y - 15.7, P.z - 104.5);
    float hd = dot(hp, float3(0.505, 0.663, -0.558));
    glove = saturate((ax - 39.5) / 1.0) * saturate((117.0 - P.z) / 1.0) * saturate((9.6 - hd) / 0.5);
    float tape = 0.86 + 0.14 * saturate(abs(frac((P.z * 0.8 + P.y * 0.6 + ax * 0.3) * 0.9) - 0.5) * 4.0);
    c = lerp(c, Glove.rgb * tape * (0.94 + 0.12 * n[2]), glove);
    rough = lerp(rough, 0.85, glove);
}
else
{
    c = lerp(c, Glove.rgb, glove);
    rough = lerp(rough, 0.4, glove);
}
// ankle wraps (toes stay bare)
float ank = saturate((P.z - 4.5) / 1.0) * saturate((19.0 - P.z) / 1.0) * saturate((6.0 - P.y) / 1.5);
float3 ac = Ankle.rgb;
if (Style > 0.5)
{
    // wrapped tape with a red edge at the top
    ac *= 0.88 + 0.12 * saturate(abs(frac((P.z * 0.9 + P.y * 0.5 + ax * 0.4) * 0.8) - 0.5) * 4.0);
    ac = lerp(ac, Panel.rgb, saturate((P.z - 17.0) / 0.3) * saturate((18.8 - P.z) / 0.3));
}
c = lerp(c, ac, ank);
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


def make_letters():
    """Imports the gold lettering and scrolls for the front of the player's shorts (Scripts/shorts_letters.png)."""
    src = os.path.abspath(os.path.join(unreal.Paths.project_dir(), 'Scripts', 'shorts_letters.png'))
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', src)
    t.set_editor_property('destination_path', '/Game/EL')
    t.set_editor_property('destination_name', 'T_ShortsLetters')
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    AT.import_asset_tasks([t])
    tex = unreal.load_asset('/Game/EL/T_ShortsLetters')
    if tex is None:
        raise RuntimeError('lettering import failed: ' + src)
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    tex.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    EAL.save_loaded_asset(tex)
    log('texture T_ShortsLetters')
    return tex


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
             ('HairColor', 'Hair', (0.01, 0.008, 0.006, 1)), ('AnkleColor', 'Ankle', (0.9, 0.88, 0.85, 1)),
             ('PanelColor', 'Panel', (0.45, 0.005, 0.01, 1))]
    c = custom(m, -500, 0, FIGHTER_CODE, ['P', 'Skin', 'Shorts', 'Trim', 'Glove', 'Hair', 'Ankle', 'Wet', 'Tattoo', 'Panel', 'Style', 'Letters'],
               unreal.CustomMaterialOutputType.CMOT_FLOAT4)
    connect(interp, '', c, 'P')
    y = -100
    for pname, inp, dv in names:
        connect(vparam(m, pname, -1000, y, dv), '', c, inp)
        y += 110
    connect(sparam(m, 'Wet', -1000, y, .2), '', c, 'Wet')
    connect(sparam(m, 'Tattoo', -1000, y + 110, 0.0), '', c, 'Tattoo')
    connect(sparam(m, 'Style', -1000, y + 220, 0.0), '', c, 'Style')
    letters = expr(m, unreal.MaterialExpressionTextureObjectParameter, -1000, y + 330, parameter_name='Letters', texture=make_letters())
    connect(letters, '', c, 'Letters')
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
    """An original rock loop: 16 bars at 150 BPM in E minor. Eight bars of a palm-muted riff, then an
    open-chord chorus with a lead melody, over bass and a full drum kit. It loops seamlessly (note
    tails wrap round to the start)."""
    beat = 60.0 / 150.0
    bars = 16
    ln = int(bars * 4 * beat * SR)
    drums, gtr, bass, lead = [0.0] * ln, [0.0] * ln, [0.0] * ln, [0.0] * ln
    r = random.Random(150)
    at = lambda b: int(b * beat * SR)  # sample index of a beat

    def blep(t, dt):
        # PolyBLEP correction, to keep the sawtooth from aliasing
        if t < dt:
            t /= dt
            return t + t - t * t - 1.0
        if t > 1.0 - dt:
            t = (t - 1.0) / dt
            return t * t + t + t + 1.0
        return 0.0

    def kick(b, g=.9):
        ph = 0.0
        for i in range(int(.3 * SR)):
            t = i / SR
            ph += 2 * math.pi * (45.0 + 95.0 * math.exp(-t * 30.0)) / SR
            drums[(at(b) + i) % ln] += (math.sin(ph) * math.exp(-t * 9.0) + (noise() * .3 if t < .004 else 0.0)) * g

    def snare(b, g=.55):
        f = Svf()
        ph = 0.0
        for i in range(int(.25 * SR)):
            t = i / SR
            _, _, hi = f.step(noise(), 1800.0, 1.0)
            ph += 2 * math.pi * 185.0 / SR
            drums[(at(b) + i) % ln] += (hi * .8 * math.exp(-t * 16.0) + math.sin(ph) * .6 * math.exp(-t * 30.0)) * g

    def hat(b, g=.12, dur=.05):
        f = Svf()
        for i in range(int(dur * 4 * SR)):
            t = i / SR
            _, _, hi = f.step(noise(), 7500.0, .8)
            drums[(at(b) + i) % ln] += hi * g * math.exp(-t / dur)

    def crash(b, g=.22):
        f = Svf()
        for i in range(int(1.6 * SR)):
            t = i / SR
            _, _, hi = f.step(noise(), 4200.0, .6)
            drums[(at(b) + i) % ln] += hi * g * math.exp(-t * 2.2) * min(1.0, t * 300.0)

    def saw_voice(buf, b, dur, freqs, gain, drive, cutoff, decay, release=.04):
        """Detuned sawtooths through a tanh overdrive and a two-pole low-pass: a distorted guitar."""
        phs = [r.random() for _ in freqs]
        lp1 = lp2 = 0.0
        a = 1.0 - math.exp(-2 * math.pi * cutoff / SR)
        n = int((dur + release) * SR)
        for i in range(n):
            t = i / SR
            x = 0.0
            for k, fq in enumerate(freqs):
                dt = fq / SR
                phs[k] += dt
                if phs[k] >= 1.0:
                    phs[k] -= 1.0
                x += 2.0 * phs[k] - 1.0 - blep(phs[k], dt)
            x = math.tanh(x * drive / len(freqs))
            lp1 += (x - lp1) * a
            lp2 += (lp1 - lp2) * a
            env = min(1.0, t * 500.0) * math.exp(-t * decay)
            if t > dur:
                env *= max(0.0, 1.0 - (t - dur) / release)
            buf[(at(b) + i) % ln] += lp2 * gain * env

    def power(root):
        # root, fifth and octave, each doubled slightly out of tune
        out = []
        for m in (1.0, 1.4983, 2.0):
            out += [root * m * .997, root * m * 1.003]
        return out

    E2, G2, A2, B2, C3, D3 = 82.41, 98.0, 110.0, 123.47, 130.81, 146.83

    # ---- verse riff (bars 0-7): palm-muted eighths with an open hit on each bar
    verse = [E2, E2, C3, D3, E2, E2, (G2, A2), B2]
    for bar, ch in enumerate(verse):
        b0 = bar * 4
        roots = ch if isinstance(ch, tuple) else (ch, ch)
        for e in range(8):
            root = roots[e // 4]
            bb = b0 + e * .5
            if e in (0, 4) and (e == 0 or roots[0] != roots[1]):
                saw_voice(gtr, bb, beat * .9, power(root), .32, 7.0, 2600.0, 2.0)
            elif e not in (5,):
                saw_voice(gtr, bb, beat * .3, power(root)[:4], .3, 6.0, 900.0, 14.0, .02)
            saw_voice(bass, bb, beat * .45, [root / 2.0, root / 2.0 * 1.002], .42, 1.6, 420.0, 3.0, .03)

    # ---- chorus (bars 8-15): ringing power chords
    chorus = [E2, C3, G2, D3, E2, C3, A2, B2]
    for k, root in enumerate(chorus):
        b0 = (8 + k) * 4
        saw_voice(gtr, b0, beat * 2.4, power(root), .34, 8.0, 3200.0, .7)
        saw_voice(gtr, b0 + 2.5, beat * 1.4, power(root), .3, 8.0, 3200.0, 1.0)
        for e in range(8):
            saw_voice(bass, b0 + e * .5, beat * .45, [root / 2.0, root / 2.0 * 1.002], .42, 1.6, 420.0, 3.0, .03)

    # lead melody over the chorus (E minor pentatonic), as (beat, length in beats, frequency)
    E4, G4, A4, B4, D5, E5 = 329.63, 392.0, 440.0, 493.88, 587.33, 659.26
    mel = [(0, 2, B4), (2, 1, A4), (3, 1, G4), (4, 3, E4), (7, 1, G4), (8, 2, D5), (10, 1, B4), (11, 1, A4),
           (12, 4, A4), (16, 2, B4), (18, 1, D5), (19, 1, E5), (20, 2, E5), (22, 1, D5), (23, 1, B4),
           (24, 2, A4), (26, 1, G4), (27, 1, A4), (28, 4, B4)]
    for bt, lb, fq in mel:
        start = 32 + bt
        n = int((lb * beat + .05) * SR)
        ph = [r.random(), r.random()]
        lp = 0.0
        a = 1.0 - math.exp(-2 * math.pi * 2400.0 / SR)
        for i in range(n):
            t = i / SR
            vib = 1.0 + .006 * math.sin(2 * math.pi * 5.5 * t) * min(1.0, t * 3.0)
            x = 0.0
            for k, det in enumerate((.998, 1.002)):
                dt = fq * det * vib / SR
                ph[k] = (ph[k] + dt) % 1.0
                x += 2.0 * ph[k] - 1.0 - blep(ph[k], dt)
            x = math.tanh(x * 3.0)
            lp += (x - lp) * a
            env = min(1.0, t * 200.0) * (1.0 - max(0.0, (t - lb * beat) / .05)) * (.85 + .15 * math.exp(-t * 4.0))
            lead[(at(start) + i) % ln] += lp * .2 * env

    # ---- drums
    for bar in range(bars):
        b0 = bar * 4
        chorus_bar = bar >= 8
        if bar in (0, 8) or (chorus_bar and bar % 2 == 0):
            crash(b0)
        for k in (0, 2, 2.5) if not chorus_bar else (0, 1.5, 2, 2.5):
            kick(b0 + k)
        if bar == 15:
            # fill into the loop: snare sixteenths on the last beat
            snare(b0 + 1)
            snare(b0 + 2)
            for k in range(4):
                snare(b0 + 3 + k * .25, .3 + .1 * k)
        else:
            snare(b0 + 1)
            snare(b0 + 3)
            for e in range(8):
                hat(b0 + e * .5, .14 if e % 2 == 0 else .09, .07 if chorus_bar else .04)

    mix = [drums[i] * .75 + gtr[i] * .55 + bass[i] * .6 + lead[i] * .8 for i in range(ln)]
    peak = max(1e-6, max(abs(x) for x in mix))
    return [math.tanh(x / peak * 1.3) * .9 for x in mix]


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

def make_logo():
    """Imports the game's logo badge (logo/badge-256.png in the repository) as /Game/EL/T_Logo for the menu."""
    src = os.path.abspath(os.path.join(unreal.Paths.project_dir(), '..', 'logo', 'badge-256.png'))
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', src)
    t.set_editor_property('destination_path', '/Game/EL')
    t.set_editor_property('destination_name', 'T_Logo')
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    AT.import_asset_tasks([t])
    tex = unreal.load_asset('/Game/EL/T_Logo')
    if tex is None:
        raise RuntimeError('logo import failed: ' + src)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property('srgb', True)
    EAL.save_loaded_asset(tex)
    log('texture T_Logo')


def make_warrior():
    """Imports the player's fighter (Art/Warrior.fbx, made with Meshy from the reference picture and rigged
    with UE5 Mannequin bone names) as /Game/Fighter/SKM_Warrior. It has its own skeleton; in the game it
    follows the hidden, animated mannequin bone by bone (AELFighter::Init)."""
    src = os.path.abspath(os.path.join(unreal.Paths.project_dir(), 'Art', 'Warrior.fbx'))
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', True)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    ui.set_editor_property('import_materials', True)
    ui.set_editor_property('import_textures', True)
    ui.set_editor_property('import_animations', False)
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', src)
    t.set_editor_property('destination_path', '/Game/Fighter')
    t.set_editor_property('destination_name', 'SKM_Warrior')
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    t.set_editor_property('options', ui)
    AT.import_asset_tasks([t])
    paths = list(t.get_editor_property('imported_object_paths'))
    if not any(p.endswith('SKM_Warrior') for p in paths):
        raise RuntimeError('warrior import failed: ' + src)
    for p in paths:
        EAL.save_loaded_asset(unreal.load_asset(p))
    log('mesh SKM_Warrior (%d assets)' % len(paths))


def make_rival():
    """Imports the opponent (Art/Rival.glb: made with Meshy from a generated picture, rigged with the
    mannequin's bone names by Art/tools/rig_rival.py) as /Game/Fighter/SKM_Rival."""
    src = os.path.abspath(os.path.join(unreal.Paths.project_dir(), 'Art', 'Rival.glb'))
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', src)
    t.set_editor_property('destination_path', '/Game/Fighter/Rival')
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    AT.import_asset_tasks([t])
    paths = list(t.get_editor_property('imported_object_paths'))
    mesh = None
    for p in paths:
        a = unreal.load_asset(p)
        log('rival asset ' + p + ' ' + a.get_class().get_name())
        if isinstance(a, unreal.SkeletalMesh):
            mesh = a
    if mesh is None:
        raise RuntimeError('rival import made no skeletal mesh: ' + src)
    for p in paths:
        EAL.save_loaded_asset(unreal.load_asset(p))
    b = mesh.get_bounds()
    log('mesh %s bounds %s %s' % (mesh.get_path_name(), b.origin, b.box_extent))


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
make_logo()
make_warrior()
make_rival()
make_level()
log('DONE')
