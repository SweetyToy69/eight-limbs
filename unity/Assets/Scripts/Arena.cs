using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

namespace EightLimbs
{
    /// <summary>The stadium: ring, ropes, lights, light rig, flags and an instanced, cheering crowd.</summary>
    public class Arena
    {
        public const float S = 3.5f;
        readonly Transform root;

        struct Spot { public Vector3 p; public float ry, ph, s, amp; }
        readonly List<Spot> spots = new List<Spot>();
        readonly List<int>[] bodyGroups, headGroups;
        readonly Matrix4x4[][] bodyM, headM;
        readonly Material[] bodyMats, headMats;
        bool still;

        public Arena(Transform parent)
        {
            root = new GameObject("Arena").transform;
            root.SetParent(parent, false);
            Lights();
            Ring();
            Rig();
            Flags();

            // crowd tiers
            var tierM = Mat.Std(0x1d1410, 0f);
            var riseM = Mat.Std(0x120c09, 0f);
            var rnd = new System.Random(3);
            for (int r = 0; r < 8; r++)
            {
                float rad = 8.6f + r * 1.05f, y = -1.1f + r * .55f;
                int n = Mathf.FloorToInt(Mathf.PI * 2f * rad / .6f);
                FighterBuilder.Part(ProcMesh.Annulus(rad - .52f, rad + .53f, 72), tierM, root, 0, y, 0, shadows: false);
                FighterBuilder.Part(ProcMesh.Lathe(72, true, rad - .52, y - .55, rad - .52, y), riseM, root, shadows: false);
                for (int i = 0; i < n; i++)
                {
                    if (rnd.NextDouble() < .14) continue;
                    float a = (float)((i + rnd.NextDouble() * .3) / n * Mathf.PI * 2);
                    float x = Mathf.Cos(a) * rad, z = Mathf.Sin(a) * rad;
                    spots.Add(new Spot { p = new Vector3(x, y, z), ry = Mathf.Atan2(-x, -z) * Mathf.Rad2Deg, ph = (float)rnd.NextDouble() * 6.3f,
                                         s = .85f + (float)rnd.NextDouble() * .27f, amp = .4f + (float)rnd.NextDouble() * .6f });
                }
            }
            int[] shirts = { 0xc23b3b, 0xe8e2d0, 0x2f5fb3, 0xd9a13b, 0x3a3a3a, 0x6b8f3a, 0x8a4f9a, 0xe07a2e, 0x2a8a8a, 0xf2f2f2 };
            int[] skins = { 0xc68a5e, 0x9b6a44, 0xe2b48c, 0x7a5236, 0xd8a073 };
            bodyMats = new Material[shirts.Length * 2];
            for (int i = 0; i < shirts.Length; i++)
                for (int k = 0; k < 2; k++) { var c = Mat.Hex(shirts[i]) * (k == 0 ? .55f : .85f); c.a = 1; bodyMats[i * 2 + k] = Mat.Std(c, .1f); }
            headMats = new Material[skins.Length];
            for (int i = 0; i < skins.Length; i++) { var c = Mat.Hex(skins[i]) * .85f; c.a = 1; headMats[i] = Mat.Std(c, .2f); }
            bodyGroups = new List<int>[bodyMats.Length]; headGroups = new List<int>[headMats.Length];
            for (int i = 0; i < bodyGroups.Length; i++) bodyGroups[i] = new List<int>();
            for (int i = 0; i < headGroups.Length; i++) headGroups[i] = new List<int>();
            for (int i = 0; i < spots.Count; i++)
            {
                bodyGroups[(i % shirts.Length) * 2 + rnd.Next(2)].Add(i);
                headGroups[rnd.Next(skins.Length)].Add(i);
            }
            bodyM = new Matrix4x4[bodyGroups.Length][]; headM = new Matrix4x4[headGroups.Length][];
            for (int i = 0; i < bodyGroups.Length; i++) bodyM[i] = new Matrix4x4[bodyGroups[i].Count];
            for (int i = 0; i < headGroups.Length; i++) headM[i] = new Matrix4x4[headGroups[i].Count];
            Place(0f, 0f);
        }

        public Vector3 RandomSeat() { var s = spots[Random.Range(0, spots.Count)]; return s.p + Vector3.up * .9f; }

        void Place(float cheer, float t)
        {
            for (int g = 0; g < bodyGroups.Length; g++)
                for (int k = 0; k < bodyGroups[g].Count; k++)
                {
                    var s = spots[bodyGroups[g][k]];
                    float b = Bob(s, cheer, t);
                    bodyM[g][k] = Matrix4x4.TRS(s.p + Vector3.up * (.31f * s.s + b), Quaternion.Euler(0, s.ry, 0), new Vector3(.42f, .62f, .28f) * s.s);
                }
            for (int g = 0; g < headGroups.Length; g++)
                for (int k = 0; k < headGroups[g].Count; k++)
                {
                    var s = spots[headGroups[g][k]];
                    float b = Bob(s, cheer, t);
                    headM[g][k] = Matrix4x4.TRS(s.p + Vector3.up * (.74f * s.s + b), Quaternion.Euler(0, s.ry, 0), Vector3.one * .12f * s.s);
                }
        }

        static float Bob(Spot s, float cheer, float t) => cheer > 0 ? Mathf.Max(0f, Mathf.Sin(t * 9f + s.ph)) * .2f * Mathf.Min(1f, cheer) * s.amp : 0f;

        /// <summary>Call every frame: animates the crowd while it cheers and draws it.</summary>
        public void DrawCrowd(float cheer, float t)
        {
            if (cheer > .03f) { Place(cheer, t); still = false; }
            else if (!still) { Place(0f, 0f); still = true; }
            for (int g = 0; g < bodyM.Length; g++)
                if (bodyM[g].Length > 0)
                    Graphics.RenderMeshInstanced(new RenderParams(bodyMats[g]) { shadowCastingMode = ShadowCastingMode.Off, receiveShadows = false }, ProcMesh.Cube, 0, bodyM[g]);
            for (int g = 0; g < headM.Length; g++)
                if (headM[g].Length > 0)
                    Graphics.RenderMeshInstanced(new RenderParams(headMats[g]) { shadowCastingMode = ShadowCastingMode.Off, receiveShadows = false }, ProcMesh.Sphere, 0, headM[g]);
        }

        void Lights()
        {
            RenderSettings.ambientMode = AmbientMode.Trilight;
            RenderSettings.ambientSkyColor = new Color(.5f, .43f, .36f);
            RenderSettings.ambientEquatorColor = new Color(.26f, .19f, .14f);
            RenderSettings.ambientGroundColor = new Color(.06f, .04f, .03f);
            RenderSettings.fog = true;
            RenderSettings.fogMode = FogMode.Linear;
            RenderSettings.fogColor = Mat.Hex(0x0e0907);
            RenderSettings.fogStartDistance = 13f;
            RenderSettings.fogEndDistance = 34f;
            RenderSettings.skybox = null;
            RenderSettings.defaultReflectionMode = DefaultReflectionMode.Custom;
            RenderSettings.customReflectionTexture = StadiumCube();
            RenderSettings.reflectionIntensity = .7f;

            var key = NewLight("Key spot", LightType.Spot, 0xfff0d8, 5f, new Vector3(0, 11, 1.5f));
            key.range = 24f; key.spotAngle = 74f; key.innerSpotAngle = 44f;
            key.shadows = LightShadows.Soft; key.shadowStrength = .85f; key.shadowBias = .03f; key.shadowNormalBias = .3f;
            key.transform.LookAt(Vector3.zero);
            var red = NewLight("Red fill", LightType.Point, 0xff3a2a, 2.2f, new Vector3(-6, 3.5f, -5)); red.range = 18f;
            var blue = NewLight("Blue fill", LightType.Point, 0x3a6aff, 2.2f, new Vector3(6, 3.5f, 5)); blue.range = 18f;
            var front = NewLight("Front fill", LightType.Directional, 0xffd9a8, .35f, new Vector3(0, 4, 8));
            front.transform.LookAt(Vector3.zero);
        }

        Light NewLight(string name, LightType type, int hex, float intensity, Vector3 pos)
        {
            var go = new GameObject(name);
            go.transform.SetParent(root, false);
            go.transform.position = pos;
            var l = go.AddComponent<Light>();
            l.type = type; l.color = Mat.Hex(hex); l.intensity = intensity;
            l.renderMode = LightRenderMode.ForcePixel;
            return l;
        }

        /// <summary>Warm stadium dome for reflections on skin, satin and leather.</summary>
        static Cubemap StadiumCube()
        {
            const int n = 32;
            var cube = new Cubemap(n, TextureFormat.RGBA32, false);
            var px = new Color[n * n];
            CubemapFace[] sides = { CubemapFace.PositiveX, CubemapFace.NegativeX, CubemapFace.PositiveZ, CubemapFace.NegativeZ };
            foreach (var f in sides)
            {
                for (int y = 0; y < n; y++)
                {
                    float t = (float)y / (n - 1); // row 0 = top of the face
                    Color c = Color.Lerp(new Color(.55f, .4f, .27f), new Color(.05f, .03f, .02f), t);
                    for (int x = 0; x < n; x++) px[y * n + x] = c;
                }
                cube.SetPixels(px, f);
            }
            for (int i = 0; i < px.Length; i++) px[i] = new Color(1f, .93f, .8f);
            for (int k = 0; k < 6; k++) px[(n / 2) * n + k * 5 + 2] = Color.white;
            cube.SetPixels(px, CubemapFace.PositiveY);
            for (int i = 0; i < px.Length; i++) px[i] = new Color(.03f, .02f, .015f);
            cube.SetPixels(px, CubemapFace.NegativeY);
            cube.Apply();
            return cube;
        }

        void Ring()
        {
            var mat = FighterBuilder.Part(ProcMesh.Plane(2 * S + .8f, 2 * S + .8f), Mat.Std(Color.white, .12f, 0f, Tex.RingMat()), root, 0, .002, 0, shadows: false);
            mat.GetComponent<MeshRenderer>().receiveShadows = true;
            FighterBuilder.Part(ProcMesh.Cube, Mat.Std(0x7d0f1a, .2f), root, 0, -.55, 0, 2 * S + .8, 1.1, 2 * S + .8, false);
            var steel = Mat.Std(0xa0a0a0, .75f, .8f);
            var post = ProcMesh.Lathe(12, false, 0, -.001, .06, 0, .06, 1.75, 0, 1.751);
            (float x, float z, int c)[] corners = { (-S, -S, 0xd7192f), (S, S, 0x2a63d8), (S, -S, 0xf0f0f0), (-S, S, 0xf0f0f0) };
            foreach (var k in corners)
            {
                FighterBuilder.Part(post, steel, root, k.x, 0, k.z);
                FighterBuilder.Part(ProcMesh.Cube, Mat.Std(k.c, .45f), root, k.x, .95, k.z, .24, 1.28, .24);
            }
            int[] ropeCol = { 0x2a63d8, 0xf5f5f5, 0xf5f5f5, 0xd7192f };
            float[] ys = { .42f, .78f, 1.14f, 1.5f };
            var rope = ProcMesh.Lathe(8, false, .028, -S, .028, S);
            for (int i = 0; i < 4; i++)
            {
                var m = Mat.Std(ropeCol[i], .55f);
                for (int k = 0; k < 4; k++)
                {
                    var r = FighterBuilder.Part(rope, m, root);
                    if (k < 2) { r.localRotation = Quaternion.Euler(0, 0, 90); r.localPosition = new Vector3(0, ys[i], k == 1 ? S : -S); }
                    else { r.localRotation = Quaternion.Euler(90, 0, 0); r.localPosition = new Vector3(k == 2 ? S : -S, ys[i], 0); }
                }
            }
            FighterBuilder.Part(ProcMesh.Plane(90, 90), Mat.Std(0x150e0a, 0f), root, 0, -1.1, 0, shadows: false);
        }

        void Rig()
        {
            var truss = Mat.Std(0x2a2522, .5f, .6f);
            for (int k = 0; k < 4; k++)
            {
                var b = FighterBuilder.Part(ProcMesh.Cube, truss, root, 0, 7, 0, 6.4, .18, .18, false);
                if (k < 2) b.localPosition = new Vector3(0, 7, k == 1 ? 3.2f : -3.2f);
                else { b.localRotation = Quaternion.Euler(0, 90, 0); b.localPosition = new Vector3(k == 2 ? 3.2f : -3.2f, 7, 0); }
            }
            var lamp = Mat.Unlit(Mat.Hex(0xfff3d0));
            for (int i = 0; i < 12; i++)
            {
                float a = i / 12f * Mathf.PI * 2f;
                FighterBuilder.Part(ProcMesh.Cube, lamp, root, Mathf.Cos(a) * 3.1f, 6.85, Mathf.Sin(a) * 3.1f, .32, .16, .32, false);
            }
            FighterBuilder.Part(ProcMesh.Lathe(40, false, 3.4, 0, .02, 9.5), Mat.Additive(new Color(1f, .9f, .75f, .045f), null), root, 0, .85, 0, shadows: false);
        }

        void Flags()
        {
            var tex = Tex.Flag();
            var mesh = ProcMesh.Wall(1.3f, 4.2f);
            for (int i = 0; i < 12; i++)
            {
                float a = i / 12f * Mathf.PI * 2f + .13f;
                var f = FighterBuilder.Part(mesh, Mat.Std(Color.white, 0f, 0f, tex), root, Mathf.Cos(a) * 17f, 7.8, Mathf.Sin(a) * 17f, shadows: false);
                f.LookAt(new Vector3(0, 7.8f, 0));
            }
        }
    }
}
