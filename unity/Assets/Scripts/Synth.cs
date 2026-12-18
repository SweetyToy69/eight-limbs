using UnityEngine;

namespace EightLimbs
{
    /// <summary>Generates every sound in code: impacts, blocks, whooshes, the ring bell, crowd and rock fight music.</summary>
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

        /// <summary>
        /// Rock fight music, the same loop as the Unreal and web versions: 16 bars at 150 BPM in E minor.
        /// A palm-muted riff, then an open-chord chorus with a lead melody, over bass and drums. Note tails
        /// wrap round to the start, so it loops without a seam.
        /// </summary>
        public static AudioClip Music()
        {
            var m = new Rock(SR);
            return Clip("music", m.Render());
        }

        sealed class Rock
        {
            readonly int sr, ln;
            readonly float beat = 60f / 150f;
            readonly float[] drums, gtr, bass, lead;
            readonly System.Random r = new System.Random(150);

            public Rock(int sampleRate)
            {
                sr = sampleRate;
                ln = (int)(16 * 4 * beat * sr);
                drums = new float[ln]; gtr = new float[ln]; bass = new float[ln]; lead = new float[ln];
            }

            float Nz() => (float)(r.NextDouble() * 2.0 - 1.0);
            int At(float b) => (int)(b * beat * sr);

            static float Blep(float t, float dt)
            {
                if (t < dt) { t /= dt; return t + t - t * t - 1f; }
                if (t > 1f - dt) { t = (t - 1f) / dt; return t * t + t + t + 1f; }
                return 0f;
            }

            void Kick(float b, float g = .9f)
            {
                float ph = 0f;
                for (int i = 0, n = (int)(.3f * sr); i < n; i++)
                {
                    float t = (float)i / sr;
                    ph += TAU * (45f + 95f * Mathf.Exp(-t * 30f)) / sr;
                    drums[(At(b) + i) % ln] += (Mathf.Sin(ph) * Mathf.Exp(-t * 9f) + (t < .004f ? Nz() * .3f : 0f)) * g;
                }
            }

            void Snare(float b, float g = .55f)
            {
                var f = new Svf();
                float ph = 0f;
                for (int i = 0, n = (int)(.25f * sr); i < n; i++)
                {
                    float t = (float)i / sr;
                    f.Step(Nz(), 1800f, 1f, sr, out _, out _, out float hi);
                    ph += TAU * 185f / sr;
                    drums[(At(b) + i) % ln] += (hi * .8f * Mathf.Exp(-t * 16f) + Mathf.Sin(ph) * .6f * Mathf.Exp(-t * 30f)) * g;
                }
            }

            void Hat(float b, float g, float dur)
            {
                var f = new Svf();
                for (int i = 0, n = (int)(dur * 4f * sr); i < n; i++)
                {
                    f.Step(Nz(), 7500f, .8f, sr, out _, out _, out float hi);
                    drums[(At(b) + i) % ln] += hi * g * Mathf.Exp(-(float)i / sr / dur);
                }
            }

            void Crash(float b, float g = .22f)
            {
                var f = new Svf();
                for (int i = 0, n = (int)(1.6f * sr); i < n; i++)
                {
                    float t = (float)i / sr;
                    f.Step(Nz(), 4200f, .6f, sr, out _, out _, out float hi);
                    drums[(At(b) + i) % ln] += hi * g * Mathf.Exp(-t * 2.2f) * Mathf.Min(1f, t * 300f);
                }
            }

            /// <summary>Detuned sawtooths through a tanh overdrive and a two-pole low-pass: a distorted guitar.</summary>
            void Voice(float[] buf, float b, float dur, float[] fs, float gain, float drive, float cut, float decay, float rel = .04f)
            {
                var ph = new float[fs.Length];
                for (int k = 0; k < ph.Length; k++) ph[k] = (float)r.NextDouble();
                float l1 = 0f, l2 = 0f, a = 1f - Mathf.Exp(-TAU * cut / sr);
                int n = (int)((dur + rel) * sr), s0 = At(b);
                for (int i = 0; i < n; i++)
                {
                    float t = (float)i / sr, x = 0f;
                    for (int k = 0; k < fs.Length; k++)
                    {
                        float dt = fs[k] / sr;
                        ph[k] += dt;
                        if (ph[k] >= 1f) ph[k] -= 1f;
                        x += 2f * ph[k] - 1f - Blep(ph[k], dt);
                    }
                    x = (float)System.Math.Tanh(x * drive / fs.Length);
                    l1 += (x - l1) * a;
                    l2 += (l1 - l2) * a;
                    float env = Mathf.Min(1f, t * 500f) * Mathf.Exp(-t * decay);
                    if (t > dur) env *= Mathf.Max(0f, 1f - (t - dur) / rel);
                    buf[(s0 + i) % ln] += l2 * gain * env;
                }
            }

            static float[] Power(float root, int count = 6)
            {
                // root, fifth and octave, each doubled slightly out of tune
                float[] m = { 1f, 1.4983f, 2f };
                var o = new float[count];
                for (int k = 0; k < count; k++) o[k] = root * m[k / 2] * (k % 2 == 0 ? .997f : 1.003f);
                return o;
            }

            void BassNote(float b, float root) => Voice(bass, b, beat * .45f, new[] { root / 2f, root / 2f * 1.002f }, .42f, 1.6f, 420f, 3f, .03f);

            public float[] Render()
            {
                const float E2 = 82.41f, G2 = 98f, A2 = 110f, B2 = 123.47f, C3 = 130.81f, D3 = 146.83f;
                // verse riff (bars 0-7): palm-muted eighths with an open hit on each bar
                float[][] verse = { new[] { E2, E2 }, new[] { E2, E2 }, new[] { C3, C3 }, new[] { D3, D3 }, new[] { E2, E2 }, new[] { E2, E2 }, new[] { G2, A2 }, new[] { B2, B2 } };
                for (int bar = 0; bar < 8; bar++)
                    for (int e = 0; e < 8; e++)
                    {
                        float root = verse[bar][e / 4], bb = bar * 4 + e * .5f;
                        if (e == 0 || (e == 4 && verse[bar][0] != verse[bar][1])) Voice(gtr, bb, beat * .9f, Power(root), .32f, 7f, 2600f, 2f);
                        else if (e != 5) Voice(gtr, bb, beat * .3f, Power(root, 4), .3f, 6f, 900f, 14f, .02f);
                        BassNote(bb, root);
                    }
                // chorus (bars 8-15): ringing power chords
                float[] chorus = { E2, C3, G2, D3, E2, C3, A2, B2 };
                for (int k = 0; k < 8; k++)
                {
                    float b0 = (8 + k) * 4;
                    Voice(gtr, b0, beat * 2.4f, Power(chorus[k]), .34f, 8f, 3200f, .7f);
                    Voice(gtr, b0 + 2.5f, beat * 1.4f, Power(chorus[k]), .3f, 8f, 3200f, 1f);
                    for (int e = 0; e < 8; e++) BassNote(b0 + e * .5f, chorus[k]);
                }
                // lead melody over the chorus (E minor pentatonic): beat, length in beats, Hz
                const float E4 = 329.63f, G4 = 392f, A4 = 440f, B4 = 493.88f, D5 = 587.33f, E5 = 659.26f;
                float[,] mel = { { 0, 2, B4 }, { 2, 1, A4 }, { 3, 1, G4 }, { 4, 3, E4 }, { 7, 1, G4 }, { 8, 2, D5 }, { 10, 1, B4 }, { 11, 1, A4 },
                                 { 12, 4, A4 }, { 16, 2, B4 }, { 18, 1, D5 }, { 19, 1, E5 }, { 20, 2, E5 }, { 22, 1, D5 }, { 23, 1, B4 },
                                 { 24, 2, A4 }, { 26, 1, G4 }, { 27, 1, A4 }, { 28, 4, B4 } };
                for (int m = 0; m < mel.GetLength(0); m++)
                {
                    float bt = mel[m, 0], lb = mel[m, 1], fq = mel[m, 2];
                    int n = (int)((lb * beat + .05f) * sr), s0 = At(32 + bt);
                    float[] ph = { (float)r.NextDouble(), (float)r.NextDouble() }, det = { .998f, 1.002f };
                    float lp = 0f, a = 1f - Mathf.Exp(-TAU * 2400f / sr);
                    for (int i = 0; i < n; i++)
                    {
                        float t = (float)i / sr, v = 1f + .006f * Mathf.Sin(TAU * 5.5f * t) * Mathf.Min(1f, t * 3f), x = 0f;
                        for (int k = 0; k < 2; k++)
                        {
                            float dt = fq * det[k] * v / sr;
                            ph[k] = (ph[k] + dt) % 1f;
                            x += 2f * ph[k] - 1f - Blep(ph[k], dt);
                        }
                        lp += ((float)System.Math.Tanh(x * 3f) - lp) * a;
                        float env = Mathf.Min(1f, t * 200f) * (1f - Mathf.Max(0f, (t - lb * beat) / .05f)) * (.85f + .15f * Mathf.Exp(-t * 4f));
                        lead[(s0 + i) % ln] += lp * .2f * env;
                    }
                }
                // drums, with a snare fill into the loop on the last bar
                for (int bar = 0; bar < 16; bar++)
                {
                    float b0 = bar * 4;
                    bool ch = bar >= 8;
                    if (bar == 0 || bar == 8 || (ch && bar % 2 == 0)) Crash(b0);
                    foreach (float k in ch ? new[] { 0f, 1.5f, 2f, 2.5f } : new[] { 0f, 2f, 2.5f }) Kick(b0 + k);
                    if (bar == 15)
                    {
                        Snare(b0 + 1); Snare(b0 + 2);
                        for (int k = 0; k < 4; k++) Snare(b0 + 3 + k * .25f, .3f + .1f * k);
                    }
                    else
                    {
                        Snare(b0 + 1); Snare(b0 + 3);
                        for (int e = 0; e < 8; e++) Hat(b0 + e * .5f, e % 2 == 1 ? .09f : .14f, ch ? .07f : .04f);
                    }
                }
                var o = new float[ln];
                float pk = 1e-6f;
                for (int i = 0; i < ln; i++) { o[i] = drums[i] * .75f + gtr[i] * .55f + bass[i] * .6f + lead[i] * .8f; pk = Mathf.Max(pk, Mathf.Abs(o[i])); }
                for (int i = 0; i < ln; i++) o[i] = (float)System.Math.Tanh(o[i] / pk * 1.3f) * .9f;
                return o;
            }
        }
    }
}
