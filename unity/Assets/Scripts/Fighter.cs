using System.Collections.Generic;
using UnityEngine;

namespace EightLimbs
{
    public class Look
    {
        public int skin, shorts, trim, glove, band, mong, hair, ank;
        public bool tattoo;
    }

    public static class Looks
    {
        public static readonly Look Player = new Look { skin = 0xc08560, shorts = 0xc8141f, trim = 0xf4b52a, glove = 0xb50e22, band = 0xf4b52a, mong = 0xc8141f, hair = 0x16110d, ank = 0xf2efe8 };
        public static readonly Look[] Cpu =
        {
            new Look { skin = 0xb27b54, shorts = 0x2a63d8, trim = 0xffffff, glove = 0x1d4fc4, band = 0xffffff, mong = 0x2a63d8, hair = 0x1e1712, ank = 0xf2efe8 },
            new Look { skin = 0x96633f, shorts = 0x1d45b0, trim = 0xf4b52a, glove = 0x1d4fc4, band = 0xf4b52a, mong = 0x1d45b0, hair = 0x0f0c0a, ank = 0x1d45b0 },
            new Look { skin = 0x80522f, shorts = 0x141414, trim = 0xf4b52a, glove = 0x1d4fc4, band = 0xd7192f, mong = 0xf4b52a, hair = 0x4a3526, ank = 0x141414, tattoo = true },
        };
    }

    public class Diff
    {
        public string label, name;
        public float react, aggr, blk, think0, think1, dmg, spd;
    }

    /// <summary>Joint angles (radians) indexed by the constants below, matching the web version.</summary>
    public static class Pose
    {
        public const int BY = 0, FWD = 1, TURN = 2, TX = 3, TY = 4, TZ = 5, HX = 6, LSX = 7, LSY = 8, LSZ = 9, LE = 10,
                         RSX = 11, RSY = 12, RSZ = 13, RE = 14, LHX = 15, LHZ = 16, LK = 17, RHX = 18, RHZ = 19, RK = 20, N = 21;

        public static readonly float[] Stance = { -.06f, 0f, .15f, .1f, -.3f, 0f, .08f, -1.05f, 0f, -.3f, -2.05f, -.8f, 0f, .35f, -2.3f, -.35f, .06f, .38f, .28f, -.06f, .32f };

        public static float[] Make(params double[] kv)
        {
            var p = (float[])Stance.Clone();
            for (int i = 0; i + 1 < kv.Length; i += 2) p[(int)kv[i]] = (float)kv[i + 1];
            return p;
        }

        public static readonly float[] Block = Make(LSX, -1.35, LE, -2.5, LSZ, -.45, RSX, -1.35, RE, -2.5, RSZ, .45, TX, .24, HX, .3, BY, -.1, TY, -.05);
        public static readonly float[] HeadHit = Make(TX, -.32, HX, -.6, TY, .2, LSX, -.7, LE, -1.7, RSX, -.6, RE, -1.8, FWD, -.08, BY, -.03);
        public static readonly float[] BodyHit = Make(TX, .5, HX, .25, TZ, .15, LSX, -.6, LE, -2.2, RSX, -.5, RE, -2.3, BY, -.13, FWD, -.05);
        public static readonly float[] GuardHit = Make(LSX, -1.3, LE, -2.55, LSZ, -.45, RSX, -1.3, RE, -2.55, RSZ, .45, TX, -.05, HX, .1, BY, -.12, FWD, -.06);
        public static readonly float[] Win = Make(LSX, -2.9, LSZ, -.35, LE, -.3, RSX, -2.9, RSZ, .35, RE, -.3, TX, -.1, HX, -.25, TY, 0, TURN, 0, BY, 0, LHX, -.1, LK, .1, RHX, .1, RK, .1);
        public static readonly float[] KO = Make(LSX, -.2, LSZ, -.9, LE, -.3, RSX, -.3, RSZ, .9, RE, -.2, TX, -.2, HX, -.4, TY, 0, TURN, 0, LHX, -.3, LK, .2, RHX, .1, RK, .4, LHZ, .2, RHZ, -.2, BY, 0);
    }

    public class Move
    {
        public string name, tip;
        public float d, h, r, dmg, c, stun, push, lunge;
        public bool head;
        public float[] pose;

        public static readonly Dictionary<string, Move> All = new Dictionary<string, Move>
        {
            ["jab"] = new Move { name = "jab", d = .34f, h = .13f, r = 1.5f, dmg = 4, c = 4, stun = .22f, push = .12f, lunge = .12f, head = true, tip = "lg",
                pose = Pose.Make(Pose.LSX, -1.62, Pose.LSZ, -.12, Pose.LE, -.05, Pose.TY, -.5, Pose.TX, .18, Pose.TURN, .25, Pose.FWD, .06) },
            ["cross"] = new Move { name = "cross", d = .42f, h = .17f, r = 1.5f, dmg = 7, c = 7, stun = .3f, push = .2f, lunge = .18f, head = true, tip = "rg",
                pose = Pose.Make(Pose.RSX, -1.62, Pose.RSZ, .05, Pose.RE, -.05, Pose.TY, .5, Pose.TX, .2, Pose.TURN, .05, Pose.LSX, -1.15, Pose.LE, -2.25, Pose.RHX, .4, Pose.RK, .12, Pose.FWD, .1) },
            ["kick"] = new Move { name = "kick", d = .78f, h = .36f, r = 1.75f, dmg = 13, c = 15, stun = .45f, push = .35f, lunge = .1f, head = false, tip = "rs",
                pose = Pose.Make(Pose.TURN, 1, Pose.TY, .25, Pose.TZ, -.45, Pose.TX, -.12, Pose.HX, 0, Pose.RHX, -.25, Pose.RHZ, -1.35, Pose.RK, .12, Pose.LHX, 0, Pose.LK, .12, Pose.LHZ, .1, Pose.RSX, .5, Pose.RSZ, -.2, Pose.RE, -.3, Pose.LSX, -1.2, Pose.LE, -2.3, Pose.BY, .03) },
            ["kickl"] = new Move { name = "kickl", d = .6f, h = .27f, r = 1.65f, dmg = 9, c = 10, stun = .34f, push = .24f, lunge = .12f, head = false, tip = "ls",
                pose = Pose.Make(Pose.TURN, -1, Pose.TY, -.25, Pose.TZ, .45, Pose.TX, -.12, Pose.HX, 0, Pose.LHX, -.25, Pose.LHZ, 1.35, Pose.LK, .12, Pose.RHX, 0, Pose.RK, .12, Pose.RHZ, -.1, Pose.LSX, .5, Pose.LSZ, .2, Pose.LE, -.3, Pose.RSX, -1.2, Pose.RE, -2.3, Pose.BY, .03) },
            ["teep"] = new Move { name = "teep", d = .62f, h = .27f, r = 1.8f, dmg = 5, c = 9, stun = .3f, push = 1.6f, lunge = 0, head = false, tip = "lf",
                pose = Pose.Make(Pose.LHX, -1.5, Pose.LK, .2, Pose.LHZ, 0, Pose.TX, -.28, Pose.HX, .1, Pose.RHX, .15, Pose.RK, .28, Pose.LSX, -1, Pose.LE, -2.2, Pose.RSX, -.7, Pose.RE, -2.4, Pose.TY, -.15, Pose.FWD, -.05, Pose.BY, 0) },
            ["knee"] = new Move { name = "knee", d = .58f, h = .26f, r = 1.15f, dmg = 11, c = 12, stun = .4f, push = .3f, lunge = .25f, head = false, tip = "rk",
                pose = Pose.Make(Pose.RHX, -1.75, Pose.RK, 2.3, Pose.RHZ, 0, Pose.TX, -.3, Pose.FWD, .15, Pose.LSX, -1.5, Pose.LE, -.95, Pose.LSZ, -.45, Pose.RSX, -1.5, Pose.RE, -.95, Pose.RSZ, .45, Pose.TY, .15, Pose.LHX, .12, Pose.LK, .08, Pose.BY, .05) },
            ["elbow"] = new Move { name = "elbow", d = .5f, h = .21f, r = 1.1f, dmg = 12, c = 11, stun = .42f, push = .25f, lunge = .25f, head = true, tip = "re",
                pose = Pose.Make(Pose.RSX, -1.5, Pose.RSZ, .15, Pose.RE, -2.55, Pose.TY, .9, Pose.TX, .25, Pose.TURN, -.1, Pose.LSX, -1.1, Pose.LE, -2.2, Pose.RHX, .42, Pose.RK, .25, Pose.FWD, .14) },
        };
    }

    /// <summary>Transforms and materials of one built fighter body.</summary>
    public class Rig
    {
        public Transform root, tilt, hips, torso, head;
        public Transform[] sh = new Transform[2], el = new Transform[2], hp = new Transform[2], kn = new Transform[2];
        public Dictionary<string, Transform> tips = new Dictionary<string, Transform>();
        public List<Transform> eyes = new List<Transform>();
        public List<float> eyeY = new List<float>();
        public List<Material> skins = new List<Material>();
        public float blink;
    }

    public class Inp { public float mx, my; public bool block; }

    public class Fighter
    {
        public readonly bool isPlayer;
        public Rig m;
        public float x, z, face, hp = 100, lag = 100, st = 100, mt, stun, hitT, kx, kz, walk, spd, koT, lastHit = -9, lastPunch = -9, bufT, dmg;
        public Move mv;
        public bool done, block, ko, win;
        public float[] hitP = Pose.HeadHit;
        public float[] pose = (float[])Pose.Stance.Clone();
        public int combo, punchN, landed, thrown, best;
        public string buf;

        public Fighter(bool player, Rig rig) { isPlayer = player; m = rig; }
    }
}
