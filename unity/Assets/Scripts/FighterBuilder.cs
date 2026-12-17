using UnityEngine;
using UnityEngine.Rendering;

namespace EightLimbs
{
    /// <summary>
    /// Builds a realistic Muay Thai fighter from procedural meshes: muscled torso and limbs, a detailed face,
    /// gloves, flared satin shorts, mongkhon, prajioud and ankle supports.
    /// The body hangs under a container mirrored on X: Unity is left-handed, and the mirror keeps the
    /// fighter orthodox (left foot forward) while every joint angle stays identical to the web version.
    /// </summary>
    public static class FighterBuilder
    {
        static Mesh torso, neck, pelvis, band, flare, hem, uarm, farm, wrap, cuff, label, arm1, thigh, shin, ankle, hair, mong, mong2, tail;
        static int seed = 11;

        static void Geo()
        {
            if (torso) return;
            torso = ProcMesh.Lathe(24, false, 0, -.06, .162, -.05, .16, .02, .156, .09, .148, .16, .165, .25, .2, .36, .226, .45, .216, .52, .17, .57, .1, .6, 0, .61);
            neck = ProcMesh.Lathe(14, false, .064, .55, .058, .64, .052, .73);
            pelvis = ProcMesh.Lathe(24, false, 0, -.16, .17, -.15, .2, -.08, .198, 0, .178, .06, .168, .15, 0, .155);
            band = ProcMesh.Lathe(28, false, .183, .03, .172, .155);
            flare = ProcMesh.Lathe(20, false, .1, .05, .116, -.04, .138, -.14, .153, -.23);
            hem = ProcMesh.Lathe(20, false, .154, -.212, .156, -.238);
            uarm = ProcMesh.Lathe(16, false, 0, .03, .045, .025, .06, 0, .062, -.06, .067, -.12, .058, -.19, .048, -.26, .044, -.285, 0, -.3);
            farm = ProcMesh.Lathe(16, false, 0, .02, .047, .01, .054, -.04, .051, -.09, .046, -.15, .043, -.19, 0, -.21);
            wrap = ProcMesh.Lathe(14, false, .047, -.15, .049, -.2);
            cuff = ProcMesh.Lathe(16, false, .05, -.19, .06, -.22, .064, -.265);
            label = ProcMesh.Lathe(16, false, .0615, -.226, .063, -.242);
            arm1 = ProcMesh.Lathe(14, false, .068, -.065, .068, -.095);
            thigh = ProcMesh.Lathe(16, false, 0, .04, .08, .02, .093, -.06, .089, -.18, .076, -.32, .058, -.42, 0, -.45);
            shin = ProcMesh.Lathe(16, false, 0, .03, .055, .01, .058, -.06, .06, -.12, .052, -.2, .042, -.3, .036, -.38, 0, -.41);
            ankle = ProcMesh.Lathe(16, false, .05, -.3, .053, -.38, .051, -.425);
            hair = ProcMesh.MakeSphere(24, 12, 0f, Mathf.PI * .56f);
            mong = ProcMesh.Torus(.094f, .017f, 30, 8);
            mong2 = ProcMesh.Torus(.096f, .007f, 30, 6);
            tail = ProcMesh.Lathe(6, false, 0, -.0851, .008, -.085, .015, .085, 0, .0851);
        }

        public static Quaternion Rot(double x, double y, double z) =>
            Quaternion.AngleAxis((float)x * Mathf.Rad2Deg, Vector3.right) *
            Quaternion.AngleAxis((float)y * Mathf.Rad2Deg, Vector3.up) *
            Quaternion.AngleAxis((float)z * Mathf.Rad2Deg, Vector3.forward);

        static Transform Group(string name, Transform parent, double x = 0, double y = 0, double z = 0)
        {
            var t = new GameObject(name).transform;
            t.SetParent(parent, false);
            t.localPosition = new Vector3((float)x, (float)y, (float)z);
            return t;
        }

        public static Transform Part(Mesh mesh, Material mat, Transform parent, double x = 0, double y = 0, double z = 0, double sx = 1, double sy = 1, double sz = 1, bool shadows = true)
        {
            var go = new GameObject(mesh.name);
            go.transform.SetParent(parent, false);
            go.transform.localPosition = new Vector3((float)x, (float)y, (float)z);
            go.transform.localScale = new Vector3((float)sx, (float)sy, (float)sz);
            go.AddComponent<MeshFilter>().sharedMesh = mesh;
            var r = go.AddComponent<MeshRenderer>();
            r.sharedMaterial = mat;
            r.shadowCastingMode = shadows ? ShadowCastingMode.On : ShadowCastingMode.Off;
            r.receiveShadows = true;
            return go.transform;
        }

        static Transform E(Material m, Transform p, double x, double y, double z, double rx, double ry, double rz) =>
            Part(ProcMesh.Sphere, m, p, x, y, z, rx, ry, rz);

        public static Rig Build(Look o, Transform parent)
        {
            Geo();
            var rig = new Rig { blink = Random.value * 4f };
            seed++;
            Color skinC = Mat.Hex(o.skin);
            var sk = Mat.Std(skinC, .35f, 0f, Tex.Skin(false, seed));
            var skT = o.tattoo ? Mat.Std(skinC, .35f, 0f, Tex.Skin(true, seed + 50)) : sk;
            rig.skins.Add(sk); if (skT != sk) rig.skins.Add(skT);
            var sh = Mat.Std(o.shorts, .72f);
            var tr = Mat.Std(o.trim, .7f, .3f);
            var wb = Mat.Std(Color.white, .65f, 0f, Tex.Band(o));
            var gl = Mat.Std(o.glove, .86f);
            var wh = Mat.Std(0xf2efe8, .1f);
            var wh2 = Mat.Std(0xffffff, .5f);
            var ank = Mat.Std(o.ank, .15f);
            var hr = Mat.Std(o.hair, .05f);
            var bd = Mat.Std(o.band, .3f);
            var mw = Mat.Std(0xf4f1ea, .2f);
            var mr = Mat.Std(o.mong, .3f);
            var ew = Mat.Std(0xf1ece4, .9f);
            var ir = Mat.Std(0x1c120b, .95f);
            var lipC = skinC * .62f; lipC.a = 1f;
            var lip = Mat.Std(lipC, .55f);

            var root = Group("Fighter", parent);
            var tilt = Group("Tilt", root);
            var mirror = Group("Body", tilt);
            mirror.localScale = new Vector3(-1f, 1f, 1f);
            var hips = Group("Hips", mirror, 0, .98, 0);
            Part(pelvis, sh, hips, 0, 0, 0, 1, 1, .72);
            Part(band, wb, hips, 0, 0, 0, 1, 1, .73);

            var tor = Group("Torso", hips, 0, .1, 0);
            Part(torso, skT, tor, 0, 0, 0, 1, 1, .6);
            E(sk, tor, .085, .44, .085, .095, .065, .045).localRotation = Rot(0, 0, -.2);   // pecs
            E(sk, tor, -.085, .44, .085, .095, .065, .045).localRotation = Rot(0, 0, .2);
            for (int r = 0; r < 3; r++)                                                       // abs
                for (int s = -1; s <= 1; s += 2) E(sk, tor, .034 * s, .31 - r * .07, .078 + r * .004, .033, .03, .014);
            E(sk, tor, .165, .37, -.02, .055, .11, .075); E(sk, tor, -.165, .37, -.02, .055, .11, .075);   // lats
            E(sk, tor, 0, .555, -.03, .15, .05, .075);                                                    // traps
            E(sk, tor, .1, .15, .06, .05, .08, .04); E(sk, tor, -.1, .15, .06, .05, .08, .04);           // obliques
            Part(neck, sk, tor);

            var head = Group("Head", tor, 0, .64, 0);
            E(sk, head, 0, .13, 0, .1, .118, .112);           // cranium
            E(sk, head, 0, .075, .03, .082, .07, .085);       // jaw
            E(sk, head, 0, .042, .085, .03, .024, .025);      // chin
            E(sk, head, 0, .155, .088, .075, .022, .03);      // brow ridge
            E(sk, head, .07, .1, .06, .03, .025, .03); E(sk, head, -.07, .1, .06, .03, .025, .03);         // cheekbones
            E(sk, head, 0, .115, .106, .015, .03, .02);       // nose bridge
            E(sk, head, 0, .095, .113, .021, .016, .02);      // nose tip
            E(sk, head, .1, .12, -.005, .016, .032, .024); E(sk, head, -.1, .12, -.005, .016, .032, .024); // ears
            E(lip, head, 0, .061, .108, .022, .006, .008);    // mouth
            for (int s = -1; s <= 1; s += 2)
            {
                var eye = E(ew, head, .036 * s, .135, .1, .017, .013, .012);
                var iris = E(ir, head, .036 * s, .135, .111, .008, .008, .004);
                rig.eyes.Add(eye); rig.eyeY.Add(eye.localScale.y);
                rig.eyes.Add(iris); rig.eyeY.Add(iris.localScale.y);
                E(hr, head, .037 * s, .154, .112, .024, .006, .008).localRotation = Rot(0, 0, -.15 * s);   // brows
            }
            Part(hair, hr, head, 0, .135, -.004, .104, .122, .117).localRotation = Rot(-.35, 0, 0);
            Part(mong, mw, head, 0, .205, -.01, 1, 1.12, 1).localRotation = Rot(Mathf.PI / 2 - .3, 0, 0);
            Part(mong2, mr, head, 0, .205, -.01, 1, 1.12, 1).localRotation = Rot(Mathf.PI / 2 - .3, 0, 0);
            Part(tail, mw, head, 0, .2, -.16).localRotation = Rot(-1, 0, 0);

            for (int i = 0; i < 2; i++)
            {
                int s = i == 0 ? 1 : -1;
                string L = i == 0 ? "l" : "r";
                var sj = Group("Shoulder" + L, tor, .25 * s, .5, 0);
                E(sk, sj, 0, -.02, 0, .075, .08, .075);                    // deltoid
                Part(uarm, sk, sj, 0, 0, 0, 1, 1, .95);
                E(sk, sj, 0, -.13, .025, .045, .075, .04);                 // bicep
                Part(arm1, bd, sj); E(bd, sj, .06 * s, -.08, -.02, .02, .025, .02);   // prajioud + knot
                var ej = Group("Elbow" + L, sj, 0, -.28, 0);
                Part(farm, sk, ej); Part(wrap, wh, ej);
                Part(cuff, gl, ej); Part(label, wh2, ej);
                E(gl, ej, 0, -.315, .01, .072, .09, .082);                 // glove body
                E(gl, ej, 0, -.338, .045, .066, .066, .06);                // knuckle roll
                E(gl, ej, -.05 * s, -.3, .035, .024, .045, .026);          // thumb
                rig.tips[L + "g"] = Group("GloveTip", ej, 0, -.34, 0);
                rig.tips[L + "e"] = ej;
                rig.sh[i] = sj; rig.el[i] = ej;

                var hj = Group("Hip" + L, hips, .1 * s, -.08, 0);
                Part(thigh, sk, hj, 0, 0, 0, 1, 1, .92);
                Part(flare, sh, hj);
                Part(ProcMesh.Lathe(20, true, .1, .05, .116, -.04, .138, -.14, .153, -.23), sh, hj);   // inside of the flared leg
                Part(hem, tr, hj);
                var kj = Group("Knee" + L, hj, 0, -.43, 0);
                E(sk, kj, 0, .005, .035, .04, .04, .03);                   // kneecap
                Part(shin, sk, kj);
                E(sk, kj, 0, -.13, -.028, .048, .09, .045);                // calf
                Part(ankle, ank, kj); E(ank, kj, 0, -.425, .02, .05, .03, .055);
                E(sk, kj, 0, -.428, -.02, .04, .033, .045);                // heel
                E(sk, kj, 0, -.435, .06, .045, .026, .085);                // foot
                E(sk, kj, 0, -.44, .135, .042, .017, .028);                // toes
                rig.tips[L + "k"] = Group("KneeTip", kj, 0, 0, .07);
                rig.tips[L + "s"] = Group("ShinTip", kj, 0, -.28, 0);
                rig.tips[L + "f"] = Group("FootTip", kj, 0, -.44, .12);
                rig.hp[i] = hj; rig.kn[i] = kj;
            }

            rig.root = root; rig.tilt = tilt; rig.hips = hips; rig.torso = tor; rig.head = head;
            return rig;
        }
    }
}
