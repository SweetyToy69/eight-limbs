using UnityEngine;

namespace EightLimbs
{
    /// <summary>Hit sparks, impact flashes, camera flashes in the crowd, and dust drifting in the spotlight.</summary>
    public class FX
    {
        readonly ParticleSystem sparks, flashes, dust;

        public FX(Transform parent)
        {
            var dot = Tex.Dot(64);
            sparks = Make(parent, "Sparks", dot, 800, .7f, null);
            var grow = new AnimationCurve(new Keyframe(0, .6f), new Keyframe(1, 1.4f));
            flashes = Make(parent, "Flashes", dot, 64, 0f, grow);
            dust = Make(parent, "Dust", dot, 300, 0f, null);
            var main = dust.main;
            main.startLifetime = 14f; main.startSize = .035f; main.startColor = new Color(1f, .94f, .82f, .55f);
            main.prewarm = true;
            var em = dust.emission; em.enabled = true; em.rateOverTime = 14f;
            var sh = dust.shape; sh.enabled = true; sh.shapeType = ParticleSystemShapeType.Box; sh.scale = new Vector3(6.8f, 7f, 6.8f);
            sh.position = new Vector3(0, 3.5f, 0);
            var vel = dust.velocityOverLifetime; vel.enabled = true; vel.space = ParticleSystemSimulationSpace.World;
            vel.x = new ParticleSystem.MinMaxCurve(-.03f, .03f); vel.y = new ParticleSystem.MinMaxCurve(.08f, .14f); vel.z = new ParticleSystem.MinMaxCurve(-.03f, .03f);
            var col = dust.colorOverLifetime; col.enabled = true;
            var g = new Gradient();
            g.SetKeys(new[] { new GradientColorKey(Color.white, 0), new GradientColorKey(Color.white, 1) },
                      new[] { new GradientAlphaKey(0, 0), new GradientAlphaKey(1, .2f), new GradientAlphaKey(1, .8f), new GradientAlphaKey(0, 1) });
            col.color = g;
            dust.Stop(true, ParticleSystemStopBehavior.StopEmittingAndClear);
            dust.Play();
        }

        static ParticleSystem Make(Transform parent, string name, Texture2D tex, int max, float gravity, AnimationCurve size)
        {
            var go = new GameObject(name);
            go.transform.SetParent(parent, false);
            var ps = go.AddComponent<ParticleSystem>();
            ps.Stop(true, ParticleSystemStopBehavior.StopEmittingAndClear);
            var main = ps.main;
            main.loop = true; main.playOnAwake = false; main.maxParticles = max;
            main.simulationSpace = ParticleSystemSimulationSpace.World;
            main.startSpeed = 0f; main.gravityModifier = gravity; main.startLifetime = .3f; main.startSize = .1f;
            var em = ps.emission; em.enabled = false;
            var shape = ps.shape; shape.enabled = false;
            var col = ps.colorOverLifetime; col.enabled = true;
            var g = new Gradient();
            g.SetKeys(new[] { new GradientColorKey(Color.white, 0), new GradientColorKey(Color.white, 1) },
                      new[] { new GradientAlphaKey(1, 0), new GradientAlphaKey(0, 1) });
            col.color = g;
            if (size != null) { var sz = ps.sizeOverLifetime; sz.enabled = true; sz.size = new ParticleSystem.MinMaxCurve(1f, size); }
            var r = go.GetComponent<ParticleSystemRenderer>();
            r.material = Mat.Additive(new Color(.5f, .5f, .5f, .5f), tex);
            r.renderMode = ParticleSystemRenderMode.Billboard;
            r.shadowCastingMode = UnityEngine.Rendering.ShadowCastingMode.Off;
            r.receiveShadows = false;
            ps.Play();
            return ps;
        }

        public void Burst(Vector3 pos, int n, Color c, float spd)
        {
            for (int k = 0; k < n; k++)
            {
                Vector3 dir = Random.onUnitSphere;
                float s = Random.Range(.3f, 1f) * spd;
                var ep = new ParticleSystem.EmitParams
                {
                    position = pos,
                    velocity = dir * s + Vector3.up,
                    startColor = c,
                    startLifetime = Random.Range(.2f, .45f),
                    startSize = Random.Range(.05f, .1f),
                };
                sparks.Emit(ep, 1);
            }
        }

        public void Flash(Vector3 pos, float size, float life = .16f, Color? color = null)
        {
            var ep = new ParticleSystem.EmitParams
            {
                position = pos,
                velocity = Vector3.zero,
                startColor = color ?? new Color(1f, .95f, .8f, 1f),
                startLifetime = life,
                startSize = size,
            };
            flashes.Emit(ep, 1);
        }
    }
}
