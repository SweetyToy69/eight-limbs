using UnityEngine;

namespace EightLimbs
{
    /// <summary>Small anti-aliased pixel painter for procedural textures. y = 0 is the bottom row.</summary>
    public class Painter
    {
        public readonly int W, H;
        public readonly Color32[] px;
        public bool wrapX;

        public Painter(int w, int h, Color32 fill)
        {
            W = w; H = h; px = new Color32[w * h];
            for (int i = 0; i < px.Length; i++) px[i] = fill;
        }

        public void Blend(int x, int y, Color32 c, float a)
        {
            if (wrapX) x = ((x % W) + W) % W;
            if ((uint)x >= (uint)W || (uint)y >= (uint)H || a <= 0f) return;
            int i = y * W + x;
            a *= c.a / 255f;
            if (a > 1f) a = 1f;
            Color32 o = px[i];
            px[i] = new Color32((byte)(o.r + (c.r - o.r) * a), (byte)(o.g + (c.g - o.g) * a), (byte)(o.b + (c.b - o.b) * a),
                                (byte)Mathf.Max(o.a, (byte)(o.a + (c.a - o.a) * a)));
        }

        public void Rect(float x, float y, float w, float h, Color32 c)
        {
            for (int yy = Mathf.FloorToInt(y); yy < Mathf.CeilToInt(y + h); yy++)
                for (int xx = Mathf.FloorToInt(x); xx < Mathf.CeilToInt(x + w); xx++) Blend(xx, yy, c, 1f);
        }

        public void Disc(float cx, float cy, float r, Color32 c)
        {
            for (int y = Mathf.FloorToInt(cy - r - 1); y <= Mathf.CeilToInt(cy + r + 1); y++)
                for (int x = Mathf.FloorToInt(cx - r - 1); x <= Mathf.CeilToInt(cx + r + 1); x++)
                {
                    float d = Mathf.Sqrt((x + .5f - cx) * (x + .5f - cx) + (y + .5f - cy) * (y + .5f - cy));
                    Blend(x, y, c, Mathf.Clamp01(r - d + .5f));
                }
        }

        public void Ring(float cx, float cy, float r, float th, Color32 c)
        {
            float ro = r + th * .5f + 1;
            for (int y = Mathf.FloorToInt(cy - ro); y <= Mathf.CeilToInt(cy + ro); y++)
                for (int x = Mathf.FloorToInt(cx - ro); x <= Mathf.CeilToInt(cx + ro); x++)
                {
                    float d = Mathf.Sqrt((x + .5f - cx) * (x + .5f - cx) + (y + .5f - cy) * (y + .5f - cy));
                    Blend(x, y, c, Mathf.Clamp01(th * .5f - Mathf.Abs(d - r) + .5f));
                }
        }

        public void Line(float x0, float y0, float x1, float y1, float th, Color32 c)
        {
            float minx = Mathf.Min(x0, x1) - th, maxx = Mathf.Max(x0, x1) + th, miny = Mathf.Min(y0, y1) - th, maxy = Mathf.Max(y0, y1) + th;
            Vector2 a = new Vector2(x0, y0), b = new Vector2(x1, y1), ab = b - a;
            float len2 = Mathf.Max(ab.sqrMagnitude, 1e-5f);
            for (int y = Mathf.FloorToInt(miny); y <= Mathf.CeilToInt(maxy); y++)
                for (int x = Mathf.FloorToInt(minx); x <= Mathf.CeilToInt(maxx); x++)
                {
                    Vector2 p = new Vector2(x + .5f, y + .5f);
                    float k = Mathf.Clamp01(Vector2.Dot(p - a, ab) / len2);
                    float d = Vector2.Distance(p, a + ab * k);
                    Blend(x, y, c, Mathf.Clamp01(th * .5f - d + .5f));
                }
        }

        /// <summary>Quadratic Bezier stroke.</summary>
        public void Curve(Vector2 p0, Vector2 p1, Vector2 p2, float th, Color32 c, int steps = 12)
        {
            Vector2 prev = p0;
            for (int i = 1; i <= steps; i++)
            {
                float t = (float)i / steps;
                Vector2 q = (1 - t) * (1 - t) * p0 + 2 * (1 - t) * t * p1 + t * t * p2;
                Line(prev.x, prev.y, q.x, q.y, th, c);
                prev = q;
            }
        }

        public Texture2D ToTexture(bool repeat = false, bool mips = true, bool linear = false)
        {
            var t = new Texture2D(W, H, TextureFormat.RGBA32, mips, linear);
            t.SetPixels32(px);
            t.wrapMode = repeat ? TextureWrapMode.Repeat : TextureWrapMode.Clamp;
            t.filterMode = mips ? FilterMode.Trilinear : FilterMode.Bilinear;
            t.anisoLevel = 4;
            t.Apply(mips, false);
            return t;
        }
    }

    /// <summary>All procedural textures used by the game.</summary>
    public static class Tex
    {
        public static Color32 C(int hex, byte a = 255) => new Color32((byte)((hex >> 16) & 255), (byte)((hex >> 8) & 255), (byte)(hex & 255), a);

        public static Texture2D Dot(int s)
        {
            var p = new Painter(s, s, new Color32(255, 255, 255, 0));
            for (int y = 0; y < s; y++)
                for (int x = 0; x < s; x++)
                {
                    float d = Vector2.Distance(new Vector2(x + .5f, y + .5f), new Vector2(s * .5f, s * .5f)) / (s * .5f);
                    float a = d < .35f ? Mathf.Lerp(1f, .6f, d / .35f) : Mathf.Lerp(.6f, 0f, (d - .35f) / .65f);
                    p.px[y * s + x] = new Color32(255, 255, 255, (byte)(Mathf.Clamp01(a) * 255));
                }
            return p.ToTexture();
        }

        /// <summary>Skin pores and mottling (near white, tinted by material colour); optional sak yant on the back.</summary>
        public static Texture2D Skin(bool tattoo, int seed)
        {
            var rng = new System.Random(seed);
            var p = new Painter(512, 512, new Color32(255, 255, 255, 255)) { wrapX = true };
            for (int i = 0; i < p.px.Length; i++)
            {
                int v = 222 + rng.Next(34);
                p.px[i] = new Color32((byte)(255 * .65f + v * .35f), (byte)(255 * .65f + (v - 10) * .35f), (byte)(255 * .65f + (v - 16) * .35f), 255);
            }
            if (tattoo) Yant(p);
            return p.ToTexture(true);
        }

        // Converted from a 512 canvas whose y grows downward: back of the torso is u = 0.5, top of the torso is the top row.
        static void Yant(Painter p)
        {
            var ink = new Color32(24, 30, 48, 210);
            float H = p.H, cx = p.W * .5f;
            System.Func<float, float> Y = cy => H - 1 - cy;
            for (int i = 0; i < 9; i++)
            {
                float x = cx - 64 + i * 16, b = H * .33f, top = H * (.13f + Mathf.Abs(i - 4) * .014f);
                p.Curve(new Vector2(x - 7, Y(b)), new Vector2(x - 7, Y(top + 22)), new Vector2(x, Y(top)), 2.5f, ink);
                p.Curve(new Vector2(x, Y(top)), new Vector2(x + 7, Y(top + 22)), new Vector2(x + 7, Y(b)), 2.5f, ink);
                p.Disc(x, Y(b - 10), 3, ink);
            }
            float rt = H * .335f, rb = rt + H * .1f;
            p.Line(cx - 74, Y(rt), cx + 74, Y(rt), 2.5f, ink); p.Line(cx - 74, Y(rb), cx + 74, Y(rb), 2.5f, ink);
            p.Line(cx - 74, Y(rt), cx - 74, Y(rb), 2.5f, ink); p.Line(cx + 74, Y(rt), cx + 74, Y(rb), 2.5f, ink);
            for (int r = 0; r < 3; r++)                      // rows of script-like loops
                for (int k = 0; k < 13; k++)
                {
                    float x = cx - 60 + k * 10, y = Y(H * .355f + r * 15);
                    p.Ring(x, y, 3f, 1.6f, ink);
                    p.Line(x + 3, y, x + 3, y - 5, 1.6f, ink);
                }
            float cy = Y(H * .52f);
            p.Ring(cx, cy, 28, 2.5f, ink); p.Ring(cx, cy, 18, 2.5f, ink);
            for (int k = 0; k < 8; k++)
            {
                float a = k / 8f * Mathf.PI * 2f;
                p.Line(cx + Mathf.Cos(a) * 18, cy + Mathf.Sin(a) * 18, cx + Mathf.Cos(a) * 38, cy + Mathf.Sin(a) * 38, 2.5f, ink);
            }
        }

        /// <summary>Shorts waistband: trim colour with edge stripes and a diamond chain on the front (u = 0).</summary>
        public static Texture2D Band(Look o)
        {
            var p = new Painter(256, 32, C(o.trim)) { wrapX = true };
            var s = C(o.shorts);
            p.Rect(0, 0, 256, 3, s); p.Rect(0, 29, 256, 3, s);
            for (int k = -3; k <= 3; k++)
            {
                float x = k * 12;
                p.Line(x - 5, 16, x, 21, 2, s); p.Line(x, 21, x + 5, 16, 2, s);
                p.Line(x + 5, 16, x, 11, 2, s); p.Line(x, 11, x - 5, 16, 2, s);
            }
            return p.ToTexture(true);
        }

        public static Texture2D RingMat()
        {
            var p = new Painter(512, 512, C(0x1c3f93));
            for (int i = 0; i < 512; i += 4)
            {
                var c = (i % 8 == 0) ? new Color32(255, 255, 255, 255) : new Color32(0, 0, 0, 255);
                for (int k = 0; k < 512; k++) { p.Blend(i, k, c, .06f); p.Blend(k, i, c, .06f); }
            }
            var white = new Color32(255, 255, 255, 255);
            p.Rect(18, 18, 476, 5, white); p.Rect(18, 489, 476, 5, white); p.Rect(18, 18, 5, 476, white); p.Rect(489, 18, 5, 476, white);
            p.Disc(256, 256, 125, new Color32(0, 0, 0, 56));
            p.Ring(256, 256, 116, 9, C(0xf4b52a));
            p.Ring(256, 256, 100, 3, C(0xd7192f));
            p.Ring(256, 286, 26, 8, C(0xf4b52a));   // "8" emblem
            p.Ring(256, 226, 30, 8, C(0xf4b52a));
            return p.ToTexture();
        }

        public static Texture2D Flag()
        {
            var p = new Painter(64, 256, C(0xd7192f));
            p.Rect(0, 42, 64, 42, C(0xf4efe4));
            p.Rect(0, 84, 64, 88, C(0x23408f));
            p.Rect(0, 172, 64, 42, C(0xf4efe4));
            return p.ToTexture();
        }

        // ---- UI ----
        public static Texture2D UiDisc(int s)
        {
            var p = new Painter(s, s, new Color32(255, 255, 255, 0));
            p.Disc(s * .5f, s * .5f, s * .5f - 1, new Color32(255, 255, 255, 255));
            return p.ToTexture(false, false);
        }

        public static Texture2D UiRing(int s, float th)
        {
            var p = new Painter(s, s, new Color32(255, 255, 255, 0));
            p.Ring(s * .5f, s * .5f, s * .5f - th, th, new Color32(255, 255, 255, 255));
            return p.ToTexture(false, false);
        }

        public static Texture2D UiRound(int s, float r)
        {
            var p = new Painter(s, s, new Color32(255, 255, 255, 0));
            for (int y = 0; y < s; y++)
                for (int x = 0; x < s; x++)
                {
                    float qx = Mathf.Max(Mathf.Abs(x + .5f - s * .5f) - (s * .5f - r), 0), qy = Mathf.Max(Mathf.Abs(y + .5f - s * .5f) - (s * .5f - r), 0);
                    float d = Mathf.Sqrt(qx * qx + qy * qy);
                    p.px[y * s + x] = new Color32(255, 255, 255, (byte)(Mathf.Clamp01(r - d + .5f) * 255));
                }
            return p.ToTexture(false, false);
        }

        /// <summary>Horizontal fade from dark (left) to transparent (right).</summary>
        public static Texture2D UiFade(int hex, float a0, float a1, bool vertical)
        {
            int n = 128;
            var p = vertical ? new Painter(1, n, C(hex)) : new Painter(n, 1, C(hex));
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / (n - 1);
                var c = C(hex, (byte)(Mathf.Lerp(a0, a1, t) * 255));
                if (vertical) p.px[i] = c; else p.px[i] = c;
            }
            return p.ToTexture(false, false);
        }

        public static Texture2D Icon(int s)
        {
            var p = new Painter(s, s, C(0xc8102e));
            float k = s / 108f;
            var gold = C(0xf4b52a); var white = new Color32(255, 255, 255, 255);
            p.Ring(54 * k, (108 - 52) * k, 22 * k, 6 * k, gold);
            p.Curve(new Vector2(54 * k, (108 - 30) * k), new Vector2(60 * k, (108 - 20) * k), new Vector2(72 * k, (108 - 22) * k), 5 * k, gold);
            p.Disc(47 * k, (108 - 53) * k, 10 * k, white); p.Rect(41 * k, (108 - 71) * k, 12 * k, 7 * k, white);
            p.Disc(61 * k, (108 - 53) * k, 10 * k, white); p.Rect(55 * k, (108 - 71) * k, 12 * k, 7 * k, white);
            return p.ToTexture(false, true);
        }
    }
}
