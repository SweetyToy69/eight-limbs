using UnityEngine;

namespace EightLimbs
{
    public enum GState { Menu, Intro, Fight, RoundEnd, KO, Over, Paused }

    /// <summary>Creates the game when any scene loads, so the project needs no hand-made scene content.</summary>
    public static class Bootstrap
    {
        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
        static void Go()
        {
            if (Object.FindAnyObjectByType<GameManager>() == null) new GameObject("Eight Limbs").AddComponent<GameManager>();
        }
    }

    /// <summary>Fight rules, CPU opponent, rounds, camera and audio. The UI lives in GameUI.cs.</summary>
    public partial class GameManager : MonoBehaviour
    {
        public const float ROUND_T = 60f;
        const float S = Arena.S;

        public static readonly Diff[] DIFF =
        {
            new Diff { label = "Novice", name = "Lek the rookie", react = .5f, aggr = .3f, blk = .2f, think0 = .5f, think1 = 1f, dmg = .75f, spd = .85f },
            new Diff { label = "Fighter", name = "Kraisorn", react = .3f, aggr = .5f, blk = .45f, think0 = .3f, think1 = .7f, dmg = 1f, spd = 1f },
            new Diff { label = "Champion", name = "Iron Shin Phet", react = .17f, aggr = .72f, blk = .68f, think0 = .18f, think1 = .45f, dmg = 1.15f, spd = 1.1f },
        };

        Fighter P1, P2;
        int diff = 1, cpuBuilt = -1;
        GState state = GState.Menu, prevState;
        float stT, timer = ROUND_T, slow = 1f, slowT, hitstop, cheer, clock, shakeA;
        int round = 1;
        readonly int[] wins = new int[2];
        Fighter koBy;
        string resultTitle = "", resultLine = "";
        bool resultLose;

        Camera cam;
        Vector3 camPos = new Vector3(0, 3.2f, 8), camLook = new Vector3(0, 1, 0);
        Arena arena;
        FX fx;
        AudioSource sfx, crowdSrc, musicSrc;
        AudioClip[] hitClips;
        AudioClip blockClip, whooshClip, bellClip;
        bool soundOn = true;
        int recW, recL, recD;

        readonly Inp inp = new Inp(), noIn = new Inp();

        // ---------------------------------------------------------------- setup
        void Awake()
        {
            Application.targetFrameRate = 60;
            Screen.sleepTimeout = SleepTimeout.NeverSleep;
            Screen.autorotateToPortrait = false;
            Screen.autorotateToPortraitUpsideDown = false;
            Screen.autorotateToLandscapeLeft = true;
            Screen.autorotateToLandscapeRight = true;
            Screen.orientation = ScreenOrientation.AutoRotation;
            QualitySettings.shadows = ShadowQuality.All;
            QualitySettings.shadowDistance = 25f;
            QualitySettings.shadowResolution = ShadowResolution.High;
            QualitySettings.pixelLightCount = 4;
            QualitySettings.antiAliasing = 4;

            foreach (var c in FindObjectsByType<Camera>()) Destroy(c.gameObject);
            var cg = new GameObject("Camera");
            cg.transform.SetParent(transform, false);
            cam = cg.AddComponent<Camera>();
            cam.fieldOfView = 48f; cam.nearClipPlane = .1f; cam.farClipPlane = 120f;
            cam.clearFlags = CameraClearFlags.SolidColor; cam.backgroundColor = Mat.Hex(0x0e0907);
            cg.AddComponent<AudioListener>();

            arena = new Arena(transform);
            fx = new FX(transform);
            SetupAudio();
            LoadPrefs();
            P1 = new Fighter(true, FighterBuilder.Build(Looks.Player, transform));
            SetCpu(diff);
            Place();
            InitUI();
            StartAutoTestIfRequested();
        }

        void SetupAudio()
        {
            sfx = gameObject.AddComponent<AudioSource>();
            crowdSrc = gameObject.AddComponent<AudioSource>();
            musicSrc = gameObject.AddComponent<AudioSource>();
            hitClips = new[] { Synth.Hit(.35f), Synth.Hit(1f) };
            blockClip = Synth.Block(); whooshClip = Synth.Whoosh(); bellClip = Synth.Bell();
            crowdSrc.clip = Synth.Crowd(); crowdSrc.loop = true; crowdSrc.volume = .15f; crowdSrc.Play();
            musicSrc.clip = Synth.Music(); musicSrc.loop = true; musicSrc.volume = .45f;
        }

        void LoadPrefs()
        {
            diff = Mathf.Clamp(PlayerPrefs.GetInt("el_diff", 1), 0, 2);
            soundOn = PlayerPrefs.GetInt("el_sound", 1) == 1;
            recW = PlayerPrefs.GetInt("el_w", 0); recL = PlayerPrefs.GetInt("el_l", 0); recD = PlayerPrefs.GetInt("el_d", 0);
            AudioListener.volume = soundOn ? 1f : 0f;
        }

        void SavePrefs()
        {
            PlayerPrefs.SetInt("el_diff", diff); PlayerPrefs.SetInt("el_sound", soundOn ? 1 : 0);
            PlayerPrefs.SetInt("el_w", recW); PlayerPrefs.SetInt("el_l", recL); PlayerPrefs.SetInt("el_d", recD);
            PlayerPrefs.Save();
        }

        void SetCpu(int d)
        {
            if (cpuBuilt == d && P2 != null) return;
            if (P2 != null) Destroy(P2.m.root.gameObject);
            P2 = new Fighter(false, FighterBuilder.Build(Looks.Cpu[d], transform));
            cpuBuilt = d;
            Place();
        }

        void Place()
        {
            if (P1 == null || P2 == null) return;
            P1.x = -1.5f; P1.z = 0; P2.x = 1.5f; P2.z = 0; P1.face = Mathf.PI / 2; P2.face = -Mathf.PI / 2;
            foreach (var f in new[] { P1, P2 })
            {
                f.mv = null; f.stun = 0; f.hitT = 0; f.kx = f.kz = 0; f.block = false; f.ko = false; f.koT = 0; f.win = false;
                f.buf = null; f.st = 100; f.spd = 0;
                f.m.tilt.localRotation = Quaternion.identity; f.m.tilt.localPosition = Vector3.zero;
            }
        }

        void PlaySfx(AudioClip c, float vol) { if (c) sfx.PlayOneShot(c, vol); }

        // ---------------------------------------------------------------- moves
        void StartMove(Fighter f, string name)
        {
            var m = Move.All[name];
            f.mv = m; f.mt = 0; f.done = false; f.st = Mathf.Max(0, f.st - m.c); f.thrown++;
            PlaySfx(whooshClip, name == "kick" || name == "kickl" || name == "teep" ? .9f : .55f);
        }

        bool TryAct(Fighter f, string a)
        {
            if (f.ko || f.stun > 0 || f.mv != null) return false;
            if (a == "punch") { f.punchN = clock - f.lastPunch < .7f ? f.punchN + 1 : 0; a = f.punchN % 2 == 1 ? "cross" : "jab"; }
            if (a == "jab" || a == "cross") f.lastPunch = clock;
            StartMove(f, a);
            return true;
        }

        void Resolve(Fighter f, Fighter o, Move m, float dist, float ux, float uz)
        {
            if (o.ko || dist > m.r + .05f) return;
            Vector3 tip = f.m.tips[m.tip].position;
            if (o.block && o.st > 0)
            {
                o.hp = Mathf.Max(1, o.hp - m.dmg * .12f); o.st = Mathf.Max(0, o.st - m.dmg * 1.3f);
                o.kx += ux * m.push * 1.6f; o.kz += uz * m.push * 1.6f; o.hitT = .14f; o.hitP = Pose.GuardHit;
                fx.Burst(tip, 8, new Color(.7f, .85f, 1f), 2.2f); PlaySfx(blockClip, .8f); shakeA = Mathf.Max(shakeA, .03f);
                return;
            }
            bool counter = o.mv != null;
            float dmg = m.dmg * (counter ? 1.35f : 1f) * (f.st < 12 ? .6f : 1f) * (f.isPlayer ? 1f : DIFF[diff].dmg) * Random.Range(.9f, 1.1f);
            o.hp -= dmg; o.mv = null; o.stun = m.stun * (counter ? 1.3f : 1f); o.hitT = .32f; o.hitP = m.head ? Pose.HeadHit : Pose.BodyHit;
            o.kx += ux * m.push * 3f; o.kz += uz * m.push * 3f; o.st = Mathf.Max(0, o.st - dmg * .4f);
            f.combo = clock - f.lastHit < 1.1f ? f.combo + 1 : 1; f.lastHit = clock; f.best = Mathf.Max(f.best, f.combo); f.landed++; f.dmg += dmg;
            bool big = m.dmg > 9;
            fx.Burst(tip, big ? 28 : 14, big ? new Color(1f, .6f, .2f) : new Color(1f, .85f, .5f), big ? 4.2f : 3f);
            fx.Flash(tip, big ? 1.1f : .7f);
            if (big) { fx.Burst(tip, 10, new Color(.7f, .85f, 1f), 2.5f); for (int i = 0; i < 4; i++) CrowdFlash(); }
            PlaySfx(hitClips[big ? 1 : 0], big ? 1f : .8f);
            shakeA = Mathf.Max(shakeA, big ? .16f : .07f); hitstop = big ? .085f : .045f; cheer += m.dmg / 22f;
            if (f.isPlayer) { if (counter) Pop("Counter"); else if (f.combo >= 3) Pop(f.combo + " hit combo"); }
            if (o.hp <= 0) { o.hp = 0; DoKO(o, f); }
        }

        void CrowdFlash() => fx.Flash(arena.RandomSeat(), Random.Range(.5f, .9f), .12f);

        void Upd(Fighter f, Fighter o, Inp input, float dt)
        {
            float dx = o.x - f.x, dz = o.z - f.z, dist = Mathf.Max(.001f, Mathf.Sqrt(dx * dx + dz * dz)), ux = dx / dist, uz = dz / dist;
            if (f.ko) { f.koT += dt; return; }
            float df = Mathf.Atan2(dx, dz) - f.face; df = Mathf.Atan2(Mathf.Sin(df), Mathf.Cos(df)); f.face += df * Mathf.Min(1f, dt * 14f);
            f.stun = Mathf.Max(0, f.stun - dt); f.hitT = Mathf.Max(0, f.hitT - dt);
            if (f.mv != null)
            {
                var m = f.mv; f.mt += dt;
                if (f.mt < m.h && dist > .8f) { float s = m.lunge * dt / m.h; f.x += ux * s; f.z += uz * s; }
                if (!f.done && f.mt >= m.h) { f.done = true; Resolve(f, o, m, dist, ux, uz); }
                if (f.mt >= m.d) f.mv = null;
            }
            if (f.mv == null && f.stun <= 0 && f.buf != null && clock - f.bufT < .35f && state == GState.Fight) { var a = f.buf; f.buf = null; TryAct(f, a); }
            f.block = input.block && f.mv == null && f.stun <= 0 && !f.win;
            if (f.mv == null) f.st = Mathf.Min(100, f.st + dt * (f.block ? 6f : 13f));
            float sp = 0;
            if (f.mv == null && f.stun <= 0 && state == GState.Fight)
            {
                float bs = (f.block ? 1f : 2.1f) * (f.isPlayer ? 1f : DIFF[diff].spd), fx2 = input.mx, sy = input.my;
                if (fx2 > 0 && dist < .85f) fx2 = 0;
                // forward = towards the opponent; sidestep: +my moves into the screen
                float vx = (ux * fx2 - uz * sy) * bs, vz = (uz * fx2 + ux * sy) * bs;
                f.x += vx * dt; f.z += vz * dt; sp = Mathf.Sqrt(vx * vx + vz * vz);
            }
            f.x += f.kx * dt; f.z += f.kz * dt; float kd = Mathf.Exp(-dt * 6f); f.kx *= kd; f.kz *= kd;
            f.spd += (sp - f.spd) * Mathf.Min(1f, dt * 10f); f.walk += dt * (3f + f.spd * 5f);
            float L = S - .4f; f.x = Mathf.Clamp(f.x, -L, L); f.z = Mathf.Clamp(f.z, -L, L);
        }

        void Separate()
        {
            float dx = P2.x - P1.x, dz = P2.z - P1.z, d = Mathf.Sqrt(dx * dx + dz * dz); const float min = .72f;
            if (d < min)
            {
                if (d < 1e-4f) { dx = 1; dz = 0; d = 1; }
                float p = (min - d) / 2; P1.x -= dx / d * p; P1.z -= dz / d * p; P2.x += dx / d * p; P2.z += dz / d * p;
            }
            float L = S - .4f;
            foreach (var f in new[] { P1, P2 }) { f.x = Mathf.Clamp(f.x, -L, L); f.z = Mathf.Clamp(f.z, -L, L); }
        }

        // ---------------------------------------------------------------- animation
        static float Ease(float x) => 1 - (1 - x) * (1 - x);
        static float Sm(float x) => x * x * (3 - 2 * x);
        static float Env(float t, Move m)
        {
            float a = m.h, h = .05f;
            if (t < a) return Ease(t / a);
            if (t < a + h) return 1;
            return 1 - Sm(Mathf.Clamp01((t - a - h) / (m.d - a - h)));
        }
        static void Blend(float[] tg, float[] p, float w) { for (int k = 0; k < Pose.N; k++) tg[k] += (p[k] - tg[k]) * w; }

        readonly float[] tg = new float[Pose.N];
        void PoseStep(Fighter f, float t, float dt)
        {
            System.Array.Copy(Pose.Stance, tg, Pose.N);
            if (f.ko) Blend(tg, Pose.KO, 1);
            else if (f.win) { Blend(tg, Pose.Win, 1); tg[Pose.BY] += Mathf.Abs(Mathf.Sin(t * 5)) * .07f; }
            else
            {
                tg[Pose.BY] += Mathf.Sin(t * 5.5f + (f.isPlayer ? 0 : 1.3f)) * .018f; tg[Pose.TX] += Mathf.Sin(t * 5.5f + .5f) * .02f;
                float s = Mathf.Sin(f.walk), a = Mathf.Min(1, f.spd / 1.4f);
                tg[Pose.LHX] += s * .35f * a; tg[Pose.RHX] -= s * .35f * a;
                tg[Pose.LK] += Mathf.Max(0, -s) * .45f * a; tg[Pose.RK] += Mathf.Max(0, s) * .45f * a;
                tg[Pose.BY] += Mathf.Abs(Mathf.Cos(f.walk)) * .03f * a;
                if (f.block) Blend(tg, Pose.Block, 1);
                if (f.mv != null) Blend(tg, f.mv.pose, Env(f.mt, f.mv));
                if (f.hitT > 0) Blend(tg, f.hitP, Mathf.Min(1, f.hitT / .18f));
            }
            float k = 1 - Mathf.Exp(-dt * (f.mv != null ? 32f : 16f));
            for (int i = 0; i < Pose.N; i++) f.pose[i] += (tg[i] - f.pose[i]) * k;

            var p = f.pose; var m = f.m;
            m.root.position = new Vector3(f.x, 0, f.z);
            // the body is mirrored on X, so the whole-body turn flips sign
            m.root.rotation = Quaternion.Euler(0, (f.face - p[Pose.TURN]) * Mathf.Rad2Deg, 0);
            m.hips.localPosition = new Vector3(0, .98f + p[Pose.BY], p[Pose.FWD]);
            m.torso.localRotation = FighterBuilder.Rot(p[Pose.TX], p[Pose.TY], p[Pose.TZ]);
            m.head.localRotation = FighterBuilder.Rot(p[Pose.HX], 0, 0);
            m.sh[0].localRotation = FighterBuilder.Rot(p[Pose.LSX], p[Pose.LSY], p[Pose.LSZ]);
            m.el[0].localRotation = FighterBuilder.Rot(p[Pose.LE], 0, 0);
            m.sh[1].localRotation = FighterBuilder.Rot(p[Pose.RSX], p[Pose.RSY], p[Pose.RSZ]);
            m.el[1].localRotation = FighterBuilder.Rot(p[Pose.RE], 0, 0);
            m.hp[0].localRotation = FighterBuilder.Rot(p[Pose.LHX], 0, p[Pose.LHZ]);
            m.kn[0].localRotation = FighterBuilder.Rot(p[Pose.LK], 0, 0);
            m.hp[1].localRotation = FighterBuilder.Rot(p[Pose.RHX], 0, p[Pose.RHZ]);
            m.kn[1].localRotation = FighterBuilder.Rot(p[Pose.RK], 0, 0);
            if (f.ko)
            {
                float q = Mathf.Min(1, f.koT / .7f);
                m.tilt.localRotation = Quaternion.Euler(-1.5f * q * q * Mathf.Rad2Deg, 0, 0);
                m.tilt.localPosition = new Vector3(0, .1f * q, 0);
                m.hips.localPosition = new Vector3(0, .98f * (1 - .08f * q), p[Pose.FWD]);
            }
            bool shut = f.ko || ((t + m.blink) % 3.8f) < .12f || f.hitT > .2f;
            for (int i = 0; i < m.eyes.Count; i++)
            {
                var sc = m.eyes[i].localScale; sc.y = m.eyeY[i] * (shut ? .15f : 1f); m.eyes[i].localScale = sc;
            }
            float wet = state == GState.Menu ? .15f : Mathf.Min(1f, .15f + (round - 1) * .2f + (1 - f.hp / 100f) * .4f + (ROUND_T - timer) / ROUND_T * .15f);
            foreach (var s in m.skins) s.SetFloat("_Glossiness", .32f + wet * .38f);
        }

        // ---------------------------------------------------------------- CPU
        float aiT, aiWant = 1.4f, aiStrafe, aiBFrom, aiBTo, aiActAt;
        int aiSeen = -1;
        string aiAct;
        readonly Inp aiInp = new Inp();

        void Brain(Fighter c, Fighter p, float dt)
        {
            var D = DIFF[diff];
            float dist = Mathf.Sqrt((p.x - c.x) * (p.x - c.x) + (p.z - c.z) * (p.z - c.z));
            if (p.mv != null && p.mt < .1f && aiSeen != p.thrown)
            {
                aiSeen = p.thrown;
                if (Random.value < D.blk) { aiBFrom = clock + D.react * .6f; aiBTo = aiBFrom + .5f; }
                else if (c.mv == null && Random.value < D.aggr * .35f) { aiAct = dist < 1.15f ? "knee" : "jab"; aiActAt = clock + D.react; }
            }
            aiInp.block = clock >= aiBFrom && clock < aiBTo;
            aiT -= dt;
            if (aiT <= 0)
            {
                aiT = Random.Range(D.think0, D.think1);
                bool low = c.st < 25;
                aiWant = low ? 2.3f : (Random.value < .5f ? 1.05f : 1.45f);
                aiStrafe = Random.value < .5f ? 0 : (Random.value < .5f ? -.7f : .7f);
                if (!low && aiAct == null && Random.value < D.aggr)
                {
                    string[] o = dist < 1.15f ? new[] { "knee", "elbow", "jab", "cross", "knee" }
                               : dist < 1.55f ? new[] { "jab", "cross", "kick", "jab", "kickl", "teep", "cross" }
                               : dist < 1.85f ? new[] { "kick", "teep" } : new string[0];
                    if (o.Length > 0) { aiAct = o[Random.Range(0, o.Length)]; aiActAt = clock + .05f; }
                }
                if (p.stun > 0 && dist < 1.6f && aiAct == null && Random.value < D.aggr + .2f) { aiAct = dist < 1.15f ? "elbow" : "cross"; aiActAt = clock; }
            }
            if (aiAct != null && clock >= aiActAt && !aiInp.block)
            {
                if (c.mv == null && c.stun <= 0)
                {
                    var a = aiAct; aiAct = null; TryAct(c, a);
                    if (a == "jab" && Random.value < D.aggr) { aiAct = "cross"; aiActAt = clock + .3f; }
                    else if (a == "cross" && Random.value < D.aggr * .6f) { aiAct = dist < 1.2f ? "knee" : "kick"; aiActAt = clock + .38f; }
                }
                else if (clock - aiActAt > .8f) aiAct = null;
            }
            float dd = dist - aiWant;
            aiInp.mx = aiInp.block ? 0 : Mathf.Abs(dd) > .15f ? Mathf.Sign(dd) * Mathf.Min(1, Mathf.Abs(dd) * 2) : 0;
            aiInp.my = aiStrafe;
        }

        // ---------------------------------------------------------------- flow
        void NewMatch()
        {
            SetCpu(diff);
            round = 1; wins[0] = wins[1] = 0;
            foreach (var f in new[] { P1, P2 }) { f.hp = f.lag = 100; f.landed = f.thrown = f.best = 0; f.dmg = 0; f.combo = 0; }
            showHelp = false;
            StartRound();
        }

        void StartRound()
        {
            Place();
            if (round > 1) foreach (var f in new[] { P1, P2 }) { f.hp = Mathf.Min(100, f.hp + 25); f.lag = f.hp; }
            timer = ROUND_T; state = GState.Intro; stT = 0;
            Banner("Round " + round);
            musicSrc.pitch = 1f + (round - 1) * .03f; // the rock track drives a little harder each round
            if (!musicSrc.isPlaying) musicSrc.Play();
        }

        void EndRound()
        {
            state = GState.RoundEnd; stT = 0;
            float d = P1.hp - P2.hp;
            if (Mathf.Abs(d) < 1) Banner("Even round");
            else if (d > 0) { wins[0]++; Banner("Your round"); }
            else { wins[1]++; Banner("Blue round"); }
            PlaySfx(bellClip, 1f);
        }

        void DoKO(Fighter o, Fighter f)
        {
            state = GState.KO; stT = 0; o.ko = true; o.koT = 0; koBy = f; slow = .3f; slowT = 1.1f; cheer = 3f;
            Banner("KO!", true);
            StartCoroutine(Bells(3));
            for (int i = 0; i < 10; i++) Invoke(nameof(CrowdFlash), i * .09f);
#if UNITY_ANDROID || UNITY_IOS
            if (o.isPlayer) Handheld.Vibrate();
#endif
        }

        System.Collections.IEnumerator Bells(int n)
        {
            for (int i = 0; i < n; i++) { PlaySfx(bellClip, 1f); yield return new WaitForSecondsRealtime(.32f); }
        }

        void Finish(bool ko)
        {
            state = GState.Over; stT = 0; musicSrc.Stop();
            int win;
            if (ko) win = koBy == P1 ? 1 : -1;
            else { win = System.Math.Sign(wins[0] - wins[1]); if (win == 0) win = System.Math.Sign(Mathf.Round(P1.dmg - P2.dmg)); }
            if (win > 0) P1.win = true; else if (win < 0) P2.win = true;
            if (win > 0) recW++; else if (win < 0) recL++; else recD++;
            SavePrefs();
            resultTitle = win > 0 ? "You win" : win < 0 ? "You lose" : "Draw";
            resultLose = win < 0;
            resultLine = ko ? (win > 0 ? "Knockout" : "Knocked out") + " in round " + round + " against " + DIFF[diff].name + "."
                            : "Decision after " + round + " rounds, rounds won " + wins[0] + " to " + wins[1] + ".";
            overShowAt = clock + 1.4f;
        }

        void Flow(float dt)
        {
            if (state == GState.Intro)
            {
                if (stT > 1.3f && stT - dt <= 1.3f) { Banner("Fight!"); PlaySfx(bellClip, 1f); }
                if (stT > 1.6f) state = GState.Fight;
            }
            else if (state == GState.Fight) { timer -= dt; if (timer <= 0) { timer = 0; EndRound(); } }
            else if (state == GState.RoundEnd && stT > 2.6f)
            {
                if (round >= 3 || wins[0] >= 2 || wins[1] >= 2) Finish(false); else { round++; StartRound(); }
            }
            else if (state == GState.KO && stT > 3.2f) Finish(true);
        }

        bool InFight => state == GState.Fight || state == GState.Intro || state == GState.RoundEnd;

        void Pause()
        {
            if (state == GState.Paused || !InFight) return;
            prevState = state; state = GState.Paused; musicSrc.Pause();
        }

        void Resume()
        {
            if (state != GState.Paused) return;
            state = prevState; musicSrc.UnPause();
        }

        void ToMenu()
        {
            state = GState.Menu; musicSrc.Stop(); Place();
            foreach (var f in new[] { P1, P2 }) { f.hp = f.lag = 100; }
        }

        void ToggleSound() { soundOn = !soundOn; AudioListener.volume = soundOn ? 1f : 0f; SavePrefs(); }

        void OnApplicationPause(bool paused) { if (paused) Pause(); }

        // ---------------------------------------------------------------- loop
        void Update()
        {
            float dt = Mathf.Min(.05f, Time.unscaledDeltaTime);
            HandleKeys();
            if (state == GState.Paused) { arena.DrawCrowd(0, clock); return; }
            clock += dt; stT += dt;
            if (slowT > 0) { slowT -= dt; if (slowT <= 0) slow = 1; }
            float g = dt * slow;
            if (hitstop > 0) { hitstop -= dt; g = 0; }
            Flow(dt);
            HandlePointers();
            if (state == GState.Fight)
            {
                ReadInput();
                Brain(P2, P1, g);
                Upd(P1, P2, inp, g); Upd(P2, P1, aiInp, g); Separate();
            }
            else if (state != GState.Menu) { Upd(P1, P2, noIn, g); Upd(P2, P1, noIn, g); Separate(); }
            else { float a = Mathf.Atan2(P2.x - P1.x, P2.z - P1.z); P1.face = a; P2.face = a + Mathf.PI; }
            PoseStep(P1, clock, g > 0 ? g : dt * .2f); PoseStep(P2, clock, g > 0 ? g : dt * .2f);
            cheer *= Mathf.Exp(-dt * .7f);
            crowdSrc.volume = .15f + Mathf.Min(.55f, cheer * .35f);
            arena.DrawCrowd(cheer, clock);
            if (state == GState.Over && Random.value < dt * 3f) CrowdFlash();
            foreach (var f in new[] { P1, P2 }) { if (f.lag > f.hp) f.lag = Mathf.Max(f.hp, f.lag - dt * 28f); else f.lag = f.hp; }
        }

        void ReadInput()
        {
            float mx = 0, my = 0;
            if (Input.GetKey(KeyCode.RightArrow) || Input.GetKey(KeyCode.D)) mx += 1;
            if (Input.GetKey(KeyCode.LeftArrow) || Input.GetKey(KeyCode.A)) mx -= 1;
            if (Input.GetKey(KeyCode.UpArrow) || Input.GetKey(KeyCode.W)) my += 1;
            if (Input.GetKey(KeyCode.DownArrow) || Input.GetKey(KeyCode.S)) my -= 1;
            mx += joyX; my += joyY;
            inp.mx = Mathf.Clamp(mx, -1, 1); inp.my = Mathf.Clamp(my, -1, 1);
            inp.block = Input.GetKey(KeyCode.Space) || Input.GetKey(KeyCode.LeftShift) || Input.GetKey(KeyCode.RightShift) || btnBlock;
        }

        void Act(string a)
        {
            if (state != GState.Fight) return;
            P1.buf = a; P1.bufT = clock;
        }

        void HandleKeys()
        {
            if (Input.GetKeyDown(KeyCode.J)) Act("punch");
            if (Input.GetKeyDown(KeyCode.H)) Act("kickl");
            if (Input.GetKeyDown(KeyCode.K)) Act("kick");
            if (Input.GetKeyDown(KeyCode.L)) Act("teep");
            if (Input.GetKeyDown(KeyCode.U)) Act("knee");
            if (Input.GetKeyDown(KeyCode.I)) Act("elbow");
            if (Input.GetKeyDown(KeyCode.P)) { if (state == GState.Paused) Resume(); else Pause(); }
            if (Input.GetKeyDown(KeyCode.Escape)) // Android back button
            {
                if (state == GState.Paused) Resume();
                else if (InFight) Pause();
                else if (state == GState.Over) ToMenu();
                else if (state == GState.Menu) { if (showHelp) showHelp = false; else Application.Quit(); }
            }
        }

        void LateUpdate()
        {
            float dt = Mathf.Min(.05f, Time.unscaledDeltaTime);
            Vector3 tp, tl;
            if (state == GState.Menu || state == GState.Over)
            {
                float a = clock * .12f, r = state == GState.Over ? 4.2f : 7f;
                Fighter c = state == GState.Over ? (P1.win ? P1 : P2.win ? P2 : null) : null;
                float cx = c != null ? c.x : 0, cz = c != null ? c.z : 0;
                tp = new Vector3(cx + Mathf.Sin(a) * r, state == GState.Over ? 2.2f : 3.1f, cz + Mathf.Cos(a) * r);
                tl = new Vector3(cx, 1.1f, cz);
            }
            else
            {
                float mx = (P1.x + P2.x) / 2, mz = (P1.z + P2.z) / 2, dx = P2.x - P1.x, dz = P2.z - P1.z, d = Mathf.Max(1e-3f, Mathf.Sqrt(dx * dx + dz * dz));
                dx /= d; dz /= d;
                bool port = cam.aspect < 1;
                float dist = (port ? 5f : 2.7f) + d * (port ? 1.4f : .85f);
                if (state == GState.KO) dist *= .8f;
                float lim = S + 1.2f;
                // camera sits on the side that puts the player on the left of the screen
                tp = new Vector3(Mathf.Clamp(mx + dz * dist, -lim, lim), port ? 2.5f : 2.2f, Mathf.Clamp(mz - dx * dist, -lim, lim));
                tl = new Vector3(mx, .95f, mz);
            }
            camPos = Vector3.Lerp(camPos, tp, 1 - Mathf.Exp(-dt * 3.5f));
            camLook = Vector3.Lerp(camLook, tl, 1 - Mathf.Exp(-dt * 6f));
            var pos = camPos;
            if (shakeA > .002f) { pos += new Vector3(Random.Range(-1f, 1f), Random.Range(-1f, 1f), 0) * shakeA; shakeA *= Mathf.Exp(-dt * 14f); }
            cam.transform.position = pos;
            cam.transform.LookAt(camLook);
        }
    }
}
