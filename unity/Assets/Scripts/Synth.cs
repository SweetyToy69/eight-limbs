using UnityEngine;

namespace EightLimbs
{
    /// <summary>Generates every sound in code: impacts, blocks, whooshes, the ring bell, crowd and Thai-style fight music.</summary>
    public static class Synth
    {
        static int SR => AudioSettings.outputSampleRate > 0 ? AudioSettings.outputSampleRate : 44100;
        static readonly System.Random rng = new System.Random(7);
        static float Noise() => (float)(rng.NextDouble() * 2.0 - 1.0);
        const float TAU = Mathf.PI * 2f;

        /// <summary>State-variable filter: low, band and high outputs.</summary>
        struct Svf
        {
            public float low, band;
            public void Step(float x, float fc, float q, int sr, out float lo, out float bp, out float hi)
            {
                float f = 2f * Mathf.Sin(Mathf.PI * Mathf.Min(fc, sr / 6f) / sr);
                low += f * band;
                float high = x - low - q * band;
                band += f * high;
                lo = low; bp = band; hi = high;
            }
        }

        static AudioClip Clip(string name, float[] d)
        {
            float peak = 0f;
            foreach (var s in d) peak = Mathf.Max(peak, Mathf.Abs(s));
            if (peak > .98f) for (int i = 0; i < d.Length; i++) d[i] *= .98f / peak;
            var c = AudioClip.Create(name, d.Length, 1, SR, false);
            c.SetData(d, 0);
            return c;
        }

        public static AudioClip Hit(float p)
        {
            int sr = SR, n = (int)(sr * .32f);
            var d = new float[n];
            var f = new Svf();
            float ph = 0f, k = Mathf.Min(1.3f, p + .35f);
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / sr;
                f.Step(Noise(), 1500f, 1f, sr, out float lo, out _, out _);
                float freq = 160f * Mathf.Pow(45f / 160f, Mathf.Min(1f, t / .2f));
                ph += TAU * freq / sr;
                d[i] = (lo * 1.4f * Mathf.Exp(-t / (.05f + .04f * p)) * .75f + Mathf.Sin(ph) * Mathf.Exp(-t * 12f) * .7f) * k;
            }
            return Clip("hit", d);
        }

        public static AudioClip Block()
        {
            int sr = SR, n = (int)(sr * .1f);
            var d = new float[n];
            var f = new Svf();
            float ph = 0f;
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / sr;
                f.Step(Noise(), 2400f, .33f, sr, out _, out float bp, out _);
                float freq = 520f * Mathf.Pow(300f / 520f, t / .06f);
                ph += TAU * freq / sr;
                float tri = 2f / Mathf.PI * Mathf.Asin(Mathf.Sin(ph));
                d[i] = bp * .45f * Mathf.Exp(-t * 45f) + tri * .2f * Mathf.Exp(-t * 50f);
            }
            return Clip("block", d);
        }

        public static AudioClip Whoosh()
        {
            int sr = SR, n = (int)(sr * .22f);
            var d = new float[n];
            var f = new Svf();
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / sr, u = t / .22f;
                f.Step(Noise(), Mathf.Lerp(450f, 2300f, u), .7f, sr, out _, out float bp, out _);
                d[i] = bp * .35f * Mathf.Sin(Mathf.PI * u);
            }
            return Clip("whoosh", d);
        }

        public static AudioClip Bell()
        {
            int sr = SR, n = (int)(sr * 2.3f);
            var d = new float[n];
            float[] ratios = { 1f, 2.4f, 3.9f, 5.6f };
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / sr, s = 0f;
                for (int k = 0; k < ratios.Length; k++)
                    s += Mathf.Sin(TAU * 720f * ratios[k] * t) * .2f / (k + 1) * Mathf.Exp(-t * (1.4f + k * .9f));
                d[i] = s * Mathf.Min(1f, t * 400f);
            }
            return Clip("bell", d);
        }

        /// <summary>Seamless crowd murmur loop.</summary>
        public static AudioClip Crowd()
        {
            int sr = SR, len = sr * 6, fade = sr / 2;
            var raw = new float[len + fade];
            var f = new Svf();
            for (int i = 0; i < raw.Length; i++)
            {
                float t = (float)i / sr;
                f.Step(Noise(), 650f, 2f, sr, out _, out float bp, out _);
                raw[i] = bp * .5f * (.75f + .25f * Mathf.Sin(t * 1.3f) * Mathf.Sin(t * .71f + 1f));
            }
            var d = new float[len];
            for (int i = 0; i < len; i++) d[i] = raw[i];
            for (int i = 0; i < fade; i++) { float a = (float)i / fade; d[i] = raw[i] * a + raw[len + i] * (1f - a); }
            return Clip("crowd", d);
        }

        /// <summary>Sarama-style loop: klong drums, ching cymbals and a wandering pi (oboe) line. 140 bpm, 4 bars.</summary>
        public static AudioClip Music()
        {
            int sr = SR;
            float spb = 60f / 140f / 2f;
            int steps = 64, len = (int)(steps * spb * sr);
            var d = new float[len];
            float[] scale = { 392, 440, 494, 587, 659, 784, 880, 988 };
            int ni = 3;
            var r = new System.Random(21);
            for (int st = 0; st < steps; st++)
            {
                int s = st % 16, start = (int)(st * spb * sr);
                if (s % 4 == 0) AddNoise(d, start, .28f, 5200f, .1f, sr);
                else if (s % 4 == 2) AddNoise(d, start, .05f, 7000f, .06f, sr);
                if (s == 0 || s == 6 || s == 10) AddDrum(d, start, .18f, 95f, 58f, .45f, sr);
                else if (s == 3 || s == 11 || s == 14) AddDrum(d, start, .1f, 190f, 150f, .25f, sr);
                if (s % 2 == 0 || r.NextDouble() < .35)
                {
                    ni = Mathf.Clamp(ni + r.Next(5) - 2, 0, scale.Length - 1);
                    if (r.NextDouble() < .85) AddPi(d, start, spb * (s % 2 == 1 ? 1f : 1.9f), scale[ni], sr);
                }
            }
            return Clip("music", d);
        }

        static void AddNoise(float[] d, int start, float dur, float hp, float gain, int sr)
        {
            int n = (int)(dur * sr);
            var f = new Svf();
            for (int i = 0; i < n; i++)
            {
                f.Step(Noise(), hp, 1f, sr, out _, out _, out float hi);
                d[(start + i) % d.Length] += hi * gain * Mathf.Exp(-(float)i / sr / (dur * .35f));
            }
        }

        static void AddDrum(float[] d, int start, float dur, float f0, float f1, float gain, int sr)
        {
            int n = (int)(dur * sr);
            float ph = 0f;
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / sr;
                ph += TAU * f0 * Mathf.Pow(f1 / f0, t / dur) / sr;
                d[(start + i) % d.Length] += Mathf.Sin(ph) * gain * Mathf.Exp(-t / (dur * .3f));
            }
        }

        static void AddPi(float[] d, int start, float dur, float freq, int sr)
        {
            int n = (int)(dur * sr);
            float ph = 0f, lp = 0f, a = 1f - Mathf.Exp(-TAU * 1700f / sr);
            for (int i = 0; i < n; i++)
            {
                float t = (float)i / sr;
                float f = freq * (t < .05f ? Mathf.Lerp(.97f, 1f, t / .05f) : 1f) * (1f + .012f * Mathf.Sin(TAU * 6f * t));
                ph += f / sr;
                float saw = 2f * (ph - Mathf.Floor(ph)) - 1f;
                lp += (saw - lp) * a;
                float env = t < .03f ? t / .03f : t > dur * .7f ? Mathf.Max(0f, 1f - (t - dur * .7f) / (dur * .3f)) : 1f;
                d[(start + i) % d.Length] += lp * .055f * 2.2f * env;
            }
        }
    }
}
