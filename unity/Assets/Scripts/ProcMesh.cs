using System.Collections.Generic;
using UnityEngine;

namespace EightLimbs
{
    /// <summary>Procedural meshes: spheres, lathes (turned profiles), torus, boxes, rings and planes.</summary>
    public static class ProcMesh
    {
        static Mesh sphere, cube;
        public static Mesh Sphere => sphere ? sphere : (sphere = MakeSphere(22, 16, 0f, Mathf.PI));
        public static Mesh Cube => cube ? cube : (cube = MakeBox());

        /// <summary>Builds the mesh and fixes every triangle so its front face points along its normals.</summary>
        static Mesh Finish(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> t, string name)
        {
            for (int i = 0; i < t.Count; i += 3)
            {
                Vector3 a = v[t[i]], b = v[t[i + 1]], c = v[t[i + 2]];
                Vector3 nn = n[t[i]] + n[t[i + 1]] + n[t[i + 2]];
                if (Vector3.Dot(Vector3.Cross(b - a, c - a), nn) < 0f) { int k = t[i + 1]; t[i + 1] = t[i + 2]; t[i + 2] = k; }
            }
            var m = new Mesh { name = name };
            if (v.Count > 65000) m.indexFormat = UnityEngine.Rendering.IndexFormat.UInt32;
            m.SetVertices(v);
            m.SetNormals(n);
            m.SetUVs(0, uv);
            m.SetTriangles(t, 0);
            m.RecalculateBounds();
            m.RecalculateTangents();
            return m;
        }

        /// <summary>Unit UV sphere; theta runs from t0 (top) to t1, so a partial range makes a cap.</summary>
        public static Mesh MakeSphere(int seg, int rings, float t0, float t1)
        {
            var v = new List<Vector3>(); var n = new List<Vector3>(); var uv = new List<Vector2>(); var t = new List<int>();
            for (int r = 0; r <= rings; r++)
            {
                float th = Mathf.Lerp(t0, t1, (float)r / rings);
                for (int s = 0; s <= seg; s++)
                {
                    float ph = (float)s / seg * Mathf.PI * 2f;
                    var p = new Vector3(Mathf.Sin(th) * Mathf.Sin(ph), Mathf.Cos(th), Mathf.Sin(th) * Mathf.Cos(ph));
                    v.Add(p); n.Add(p); uv.Add(new Vector2((float)s / seg, 1f - (float)r / rings));
                }
            }
            for (int r = 0; r < rings; r++)
                for (int s = 0; s < seg; s++)
                {
                    int a = r * (seg + 1) + s, b = a + seg + 1;
                    t.Add(a); t.Add(b); t.Add(a + 1);
                    t.Add(b); t.Add(b + 1); t.Add(a + 1);
                }
            return Finish(v, n, uv, t, "sphere");
        }

        /// <summary>Surface of revolution around Y. p is pairs of (radius, y). invert points normals inward.</summary>
        public static Mesh Lathe(int seg, bool invert, params double[] p)
        {
            int cnt = p.Length / 2;
            var pts = new List<Vector2>();
            for (int i = 0; i < cnt; i++) pts.Add(new Vector2(Mathf.Max((float)p[i * 2], 0.0001f), (float)p[i * 2 + 1]));
            pts.Sort((a, b) => a.y.CompareTo(b.y));
            var nn = new Vector2[cnt];
            for (int i = 0; i < cnt; i++)
            {
                Vector2 tan = Vector2.zero;
                if (i > 0) tan += (pts[i] - pts[i - 1]).normalized;
                if (i < cnt - 1) tan += (pts[i + 1] - pts[i]).normalized;
                Vector2 nr = new Vector2(tan.y, -tan.x).normalized; // (radial, y), pointing outward
                nn[i] = invert ? -nr : nr;
            }
            var v = new List<Vector3>(); var n = new List<Vector3>(); var uv = new List<Vector2>(); var t = new List<int>();
            for (int j = 0; j < cnt; j++)
                for (int s = 0; s <= seg; s++)
                {
                    float ph = (float)s / seg * Mathf.PI * 2f, sn = Mathf.Sin(ph), cs = Mathf.Cos(ph);
                    v.Add(new Vector3(pts[j].x * sn, pts[j].y, pts[j].x * cs));
                    n.Add(new Vector3(nn[j].x * sn, nn[j].y, nn[j].x * cs).normalized);
                    uv.Add(new Vector2((float)s / seg, cnt > 1 ? (float)j / (cnt - 1) : 0f));
                }
            for (int j = 0; j < cnt - 1; j++)
                for (int s = 0; s < seg; s++)
                {
                    int a = j * (seg + 1) + s, b = a + seg + 1;
                    t.Add(a); t.Add(a + 1); t.Add(b);
                    t.Add(b); t.Add(a + 1); t.Add(b + 1);
                }
            return Finish(v, n, uv, t, "lathe");
        }

        /// <summary>Torus lying in the XY plane (axis along Z).</summary>
        public static Mesh Torus(float R, float r, int su, int sv)
        {
            var v = new List<Vector3>(); var n = new List<Vector3>(); var uv = new List<Vector2>(); var t = new List<int>();
            for (int i = 0; i <= su; i++)
            {
                float u = (float)i / su * Mathf.PI * 2f;
                var c = new Vector3(Mathf.Cos(u), Mathf.Sin(u), 0f);
                for (int j = 0; j <= sv; j++)
                {
                    float w = (float)j / sv * Mathf.PI * 2f;
                    v.Add(c * (R + r * Mathf.Cos(w)) + new Vector3(0f, 0f, r * Mathf.Sin(w)));
                    n.Add((c * Mathf.Cos(w) + new Vector3(0f, 0f, Mathf.Sin(w))).normalized);
                    uv.Add(new Vector2((float)i / su, (float)j / sv));
                }
            }
            for (int i = 0; i < su; i++)
                for (int j = 0; j < sv; j++)
                {
                    int a = i * (sv + 1) + j, b = a + sv + 1;
                    t.Add(a); t.Add(b); t.Add(a + 1);
                    t.Add(b); t.Add(b + 1); t.Add(a + 1);
                }
            return Finish(v, n, uv, t, "torus");
        }

        static Mesh MakeBox()
        {
            var v = new List<Vector3>(); var n = new List<Vector3>(); var uv = new List<Vector2>(); var t = new List<int>();
            Vector3[] dirs = { Vector3.right, Vector3.left, Vector3.up, Vector3.down, Vector3.forward, Vector3.back };
            foreach (var d in dirs)
            {
                Vector3 u = (d == Vector3.up || d == Vector3.down) ? Vector3.right : Vector3.up;
                Vector3 w = Vector3.Cross(d, u);
                int b = v.Count;
                v.Add(d * .5f - u * .5f - w * .5f); v.Add(d * .5f + u * .5f - w * .5f);
                v.Add(d * .5f + u * .5f + w * .5f); v.Add(d * .5f - u * .5f + w * .5f);
                for (int k = 0; k < 4; k++) n.Add(d);
                uv.Add(new Vector2(0, 0)); uv.Add(new Vector2(1, 0)); uv.Add(new Vector2(1, 1)); uv.Add(new Vector2(0, 1));
                t.Add(b); t.Add(b + 1); t.Add(b + 2); t.Add(b); t.Add(b + 2); t.Add(b + 3);
            }
            return Finish(v, n, uv, t, "box");
        }

        /// <summary>Flat ring facing up.</summary>
        public static Mesh Annulus(float rin, float rout, int seg)
        {
            var v = new List<Vector3>(); var n = new List<Vector3>(); var uv = new List<Vector2>(); var t = new List<int>();
            for (int s = 0; s <= seg; s++)
            {
                float ph = (float)s / seg * Mathf.PI * 2f, sn = Mathf.Sin(ph), cs = Mathf.Cos(ph);
                v.Add(new Vector3(rin * sn, 0, rin * cs)); v.Add(new Vector3(rout * sn, 0, rout * cs));
                n.Add(Vector3.up); n.Add(Vector3.up);
                uv.Add(new Vector2((float)s / seg, 0)); uv.Add(new Vector2((float)s / seg, 1));
            }
            for (int s = 0; s < seg; s++)
            {
                int a = s * 2;
                t.Add(a); t.Add(a + 1); t.Add(a + 2); t.Add(a + 1); t.Add(a + 3); t.Add(a + 2);
            }
            return Finish(v, n, uv, t, "annulus");
        }

        /// <summary>Horizontal plane facing up, centred on the origin.</summary>
        public static Mesh Plane(float w, float d) => Quad(new Vector3(w * .5f, 0, 0), new Vector3(0, 0, d * .5f), Vector3.up);

        /// <summary>Vertical quad facing +Z.</summary>
        public static Mesh Wall(float w, float h) => Quad(new Vector3(-w * .5f, 0, 0), new Vector3(0, h * .5f, 0), Vector3.forward);

        static Mesh Quad(Vector3 hu, Vector3 hv, Vector3 normal)
        {
            var v = new List<Vector3> { -hu - hv, hu - hv, hu + hv, -hu + hv };
            var n = new List<Vector3> { normal, normal, normal, normal };
            var uv = new List<Vector2> { new Vector2(0, 0), new Vector2(1, 0), new Vector2(1, 1), new Vector2(0, 1) };
            var t = new List<int> { 0, 1, 2, 0, 2, 3 };
            return Finish(v, n, uv, t, "quad");
        }
    }
}
