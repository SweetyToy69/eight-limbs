using UnityEngine;

namespace EightLimbs
{
    /// <summary>Material factory. Base materials live in Resources so their shaders are included in builds.</summary>
    public static class Mat
    {
        static Material std, add, unlit;

        static Material Base(ref Material cache, string res, string shader)
        {
            if (cache) return cache;
            cache = Resources.Load<Material>(res);
            if (!cache) cache = new Material(Shader.Find(shader));
            return cache;
        }

        public static Color Hex(int h) => new Color(((h >> 16) & 255) / 255f, ((h >> 8) & 255) / 255f, (h & 255) / 255f, 1f);

        /// <summary>Standard (PBR) material. smooth 0 = matte, 1 = mirror-like.</summary>
        public static Material Std(Color c, float smooth = .3f, float metal = 0f, Texture tex = null)
        {
            var m = new Material(Base(ref std, "EL_Standard", "Standard"));
            m.color = c;
            m.SetFloat("_Glossiness", smooth);
            m.SetFloat("_Metallic", metal);
            if (tex) m.mainTexture = tex;
            m.enableInstancing = true;
            return m;
        }

        public static Material Std(int hex, float smooth = .3f, float metal = 0f, Texture tex = null) => Std(Hex(hex), smooth, metal, tex);

        /// <summary>Additive glow (particles, light beam). tint alpha sets strength.</summary>
        public static Material Additive(Color tint, Texture tex)
        {
            var m = new Material(Base(ref add, "EL_Additive", "Legacy Shaders/Particles/Additive"));
            m.SetColor("_TintColor", tint);
            m.mainTexture = tex ? tex : Texture2D.whiteTexture;
            return m;
        }

        public static Material Unlit(Color c)
        {
            var m = new Material(Base(ref unlit, "EL_Unlit", "Unlit/Color"));
            m.color = c;
            return m;
        }
    }
}
