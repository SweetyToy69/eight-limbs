using System.Collections.Generic;
using UnityEngine;

namespace EightLimbs
{
    /// <summary>
    /// Immediate-mode UI and multi-touch controls. Layout is in virtual units where the screen is 400 tall,
    /// converted to pixels when drawn so text stays sharp on high-density phones.
    /// </summary>
    public partial class GameManager
    {
        const float VH = 400f;
        float Sc => Screen.height / VH;
        float VW => Screen.width / Sc;
        Rect safe;

        Texture2D tWhite, tDisc, tRing, tRound, tFadeH, tFadeV;
        Font fAnton, fBarlow;
        GUIStyle sTitle, sTag, sBody, sLabel, sBtn, sBtnBig, sName, sNameR, sClock, sSmallC, sBanner, sPop, sBtnLbl, sCardT, sStat, sStatL;
        int stylesFor = -1;

        string bannerTxt = ""; float bannerT0 = -9; bool bannerKO;
        string popTxt = ""; float popT0 = -9;
        bool showHelp; float overShowAt;

        // touch state
        float joyX, joyY; int joyId = -1; Vector2 joyO, joyKnob; bool btnBlock; int blockId = -1;
        readonly Dictionary<string, float> btnFlash = new Dictionary<string, float>();
        bool touchUI;

        struct Btn { public string act, label; public Vector2 c; public float r; public Color col; }
        readonly List<Btn> btns = new List<Btn>();

        static readonly Color Gold = Mat.Hex(0xf4b52a), Red = Mat.Hex(0xd7192f), Ink = Mat.Hex(0xfff6e8), Muted = Mat.Hex(0xbfae98), Dark = Mat.Hex(0x0e0907);

        void InitUI()
        {
            tWhite = Texture2D.whiteTexture;
            tDisc = Tex.UiDisc(128); tRing = Tex.UiRing(128, 4); tRound = Tex.UiRound(32, 11);
            tFadeH = Tex.UiFade(0x0e0907, .95f, 0f, false); tFadeV = Tex.UiFade(0x0e0907, .97f, 0f, true);
            fAnton = Resources.Load<Font>("Fonts/Anton"); fBarlow = Resources.Load<Font>("Fonts/Barlow");
            touchUI = Application.isMobilePlatform || Input.touchSupported || Application.isEditor;
        }

        int FS(float s) => Mathf.Max(8, Mathf.RoundToInt(s * Sc));
        Rect R(float x, float y, float w, float h) => new Rect(x * Sc, y * Sc, w * Sc, h * Sc);
        Rect R(Rect v) => R(v.x, v.y, v.width, v.height);

        GUIStyle St(Font f, float size, TextAnchor a, Color c, bool wrap = false)
        {
            var s = new GUIStyle(GUI.skin.label) { font = f, fontSize = FS(size), alignment = a, wordWrap = wrap, clipping = TextClipping.Overflow, richText = false };
            s.normal.textColor = c;
            s.padding = new RectOffset(0, 0, 0, 0); s.margin = new RectOffset(0, 0, 0, 0);
            return s;
        }

        GUIStyle BtnStyle(float size, Font f)
        {
            var s = new GUIStyle(GUI.skin.button) { font = f, fontSize = FS(size), alignment = TextAnchor.MiddleCenter, border = new RectOffset(12, 12, 12, 12) };
            foreach (var st in new[] { s.normal, s.hover, s.active, s.focused, s.onNormal, s.onHover, s.onActive })
            { st.background = tRound; st.textColor = Color.white; }
            return s;
        }

        void Styles()
        {
            if (stylesFor == Screen.height && sTitle != null) return;
            stylesFor = Screen.height;
            sTitle = St(fAnton, 58, TextAnchor.UpperLeft, Gold);
            sTag = St(fBarlow, 15, TextAnchor.UpperLeft, Mat.Hex(0xff7565));
            sBody = St(fBarlow, 14.5f, TextAnchor.UpperLeft, Mat.Hex(0xeadcc8), true);
            sLabel = St(fBarlow, 13, TextAnchor.UpperLeft, Muted, true);
            sBtn = BtnStyle(15, fBarlow); sBtnBig = BtnStyle(26, fAnton);
            sName = St(fAnton, 17, TextAnchor.UpperLeft, Ink); sNameR = St(fAnton, 17, TextAnchor.UpperRight, Ink);
            sClock = St(fAnton, 38, TextAnchor.UpperCenter, Ink);
            sSmallC = St(fBarlow, 13, TextAnchor.UpperCenter, Mat.Hex(0xffd98a));
            sBanner = St(fAnton, 110, TextAnchor.MiddleCenter, Gold);
            sPop = St(fAnton, 36, TextAnchor.MiddleCenter, Color.white);
            sBtnLbl = St(fAnton, 14, TextAnchor.MiddleCenter, Color.white);
            sCardT = St(fAnton, 52, TextAnchor.UpperCenter, Gold);
            sStat = St(fAnton, 26, TextAnchor.UpperCenter, Color.white);
            sStatL = St(fBarlow, 12.5f, TextAnchor.UpperCenter, Muted);
        }

        void Banner(string t, bool ko = false) { bannerTxt = t; bannerT0 = clock; bannerKO = ko; }
        void Pop(string t) { popTxt = t; popT0 = clock; }

        // ------------------------------------------------------------ drawing helpers
        void Fill(Rect v, Color c) { var o = GUI.color; GUI.color = c; GUI.DrawTexture(R(v), tWhite); GUI.color = o; }
        void Img(Rect v, Texture t, Color c) { var o = GUI.color; GUI.color = c; GUI.DrawTexture(R(v), t); GUI.color = o; }

        void Text(Rect v, string s, GUIStyle st, Color? col = null, float shadow = 2f, Color? shadowCol = null)
        {
            var c = col ?? st.normal.textColor;
            var o = st.normal.textColor;
            if (shadow > 0)
            {
                st.normal.textColor = shadowCol ?? new Color(0, 0, 0, .75f * c.a);
                GUI.Label(R(v.x, v.y + shadow, v.width, v.height), s, st);
            }
            st.normal.textColor = c;
            GUI.Label(R(v), s, st);
            st.normal.textColor = o;
        }

        bool Button(Rect v, string s, Color bg, GUIStyle st = null)
        {
            var o = GUI.backgroundColor; GUI.backgroundColor = bg;
            bool hit = GUI.Button(R(v), s, st ?? sBtn);
            GUI.backgroundColor = o;
            return hit;
        }

        // ------------------------------------------------------------ OnGUI
        void OnGUI()
        {
            Styles();
            var sa = Screen.safeArea;
            safe = new Rect(sa.x / Sc, (Screen.height - sa.yMax) / Sc, sa.width / Sc, sa.height / Sc);

            switch (state)
            {
                case GState.Menu: DrawMenu(); break;
                case GState.Over: if (clock >= overShowAt) DrawResult(); break;
                case GState.Paused: DrawHUD(); DrawPause(); break;
                default: DrawHUD(); if (touchUI && state == GState.Fight) DrawTouch(); break;
            }
            DrawBanner();
        }

        void DrawMenu()
        {
            bool port = Screen.height > Screen.width;
            if (port) Img(new Rect(0, VH * .25f, VW, VH * .75f), tFadeV, Color.white);
            else Img(new Rect(0, 0, Mathf.Min(VW * .72f, 640), VH), tFadeH, Color.white);
            float x = safe.x + 24, pw = Mathf.Min(420, VW - x - 24), y = port ? VH * .3f : Mathf.Max(safe.y + 16, 18);
            Text(new Rect(x, y, pw, 20), "Fight night at the stadium", sTag, null, 1); y += 22;
            Text(new Rect(x, y, pw, 66), "Eight Limbs", sTitle, null, 4, Mat.Hex(0x5a0810)); y += 68;
            Text(new Rect(x, y, pw, 40), "3D Muay Thai. Punch, kick, knee and elbow your way through three rounds against the blue corner.", sBody, null, 1); y += 44;
            Text(new Rect(x, y, pw, 16), "Opponent", sLabel, null, 0); y += 18;
            float bw = (pw - 12) / 3;
            for (int i = 0; i < 3; i++)
            {
                bool on = i == diff;
                if (Button(new Rect(x + i * (bw + 6), y, bw, 42), DIFF[i].label, on ? new Color(.95f, .7f, .16f, .55f) : new Color(1, 1, 1, .12f)))
                { diff = i; SavePrefs(); SetCpu(diff); }
            }
            y += 50;
            if (Button(new Rect(x, y, pw, 54), "Fight", Red, sBtnBig)) NewMatch();
            y += 62;
            if (Button(new Rect(x, y, 130, 40), "Sound: " + (soundOn ? "on" : "off"), new Color(0, 0, 0, .45f))) ToggleSound();
            if (Button(new Rect(x + 138, y, 140, 40), showHelp ? "Close help" : "How to fight", new Color(0, 0, 0, .45f))) showHelp = !showHelp;
            y += 46;
            int n = recW + recL + recD;
            string rec = n > 0 ? "Your record: " + recW + " wins, " + recL + " losses" + (recD > 0 ? ", " + recD + " draws" : "") + "." : "Best played with your phone held sideways.";
            Text(new Rect(x, y, pw, 18), rec, sLabel, null, 0);
            if (showHelp) DrawHelp();
        }

        void DrawHelp()
        {
            float w = Mathf.Min(430, VW - 40), h = 300, x = Mathf.Max(VW * .5f + 10, VW - w - 20), y = (VH - h) / 2;
            if (Screen.height > Screen.width) { x = (VW - w) / 2; y = 20; }
            Img(new Rect(x, y, w, h), tRound, new Color(.11f, .075f, .06f, .96f));
            string[,] rows =
            {
                { "Joystick", "Right steps in, left steps back, up and down circle around" },
                { "Punch", "Tap for jab, tap again for the cross" },
                { "Kicks", "Lead: fast, front leg. Rear: slow, heavy, back leg" },
                { "Teep", "Push kick that shoves them away" },
                { "Knee, Elbow", "Close range, big damage" },
                { "Block", "Hold to guard; costs stamina" },
                { "Keyboard", "A D move, W S circle, J punch, H K lead/rear kick, L teep, U knee, I elbow, Space block, P pause" },
            };
            float yy = y + 16;
            for (int i = 0; i < rows.GetLength(0); i++)
            {
                Text(new Rect(x + 16, yy, 96, 36), rows[i, 0], sName, Ink, 0);
                Text(new Rect(x + 114, yy + 2, w - 130, 36), rows[i, 1], sBody, null, 0);
                yy += i == 6 ? 40 : 30;
            }
            Text(new Rect(x + 16, yy + 2, w - 32, 40), "Hitting them while they throw is a counter for extra damage. Strikes are weak when your blue stamina bar is empty.", sLabel, null, 0);
        }

        void DrawHUD()
        {
            float top = safe.y + 8, L = safe.x + 14, Rr = safe.xMax - 14, mid = VW / 2, bw = mid - 58 - L;
            string cpuName = DIFF[diff].name;
            Text(new Rect(L, top, bw, 22), "You", sName);
            Pips(L + sName.CalcSize(new GUIContent("You")).x / Sc + 10, top + 6, wins[0]);
            Text(new Rect(Rr - bw, top, bw, 22), cpuName, sNameR);
            Pips(Rr - sNameR.CalcSize(new GUIContent(cpuName)).x / Sc - 10 - 28, top + 6, wins[1]);
            Bar(new Rect(L, top + 26, bw, 14), P1, false);
            Bar(new Rect(Rr - bw, top + 26, bw, 14), P2, true);
            Stam(new Rect(L, top + 45, bw * .78f, 5), P1, false);
            Stam(new Rect(Rr - bw * .78f, top + 45, bw * .78f, 5), P2, true);
            bool hot = timer < 10 && state == GState.Fight;
            Text(new Rect(mid - 50, top - 4, 100, 44), Mathf.CeilToInt(timer).ToString(), sClock, hot ? Mat.Hex(0xff5a4a) : Ink, 2);
            Text(new Rect(mid - 70, top + 38, 140, 18), "Round " + round + " of 3", sSmallC, null, 1);
            if (state != GState.Paused && Button(new Rect(mid - 22, top + 60, 44, 34), "II", new Color(0, 0, 0, .45f))) Pause();
        }

        void Pips(float x, float y, int n)
        {
            for (int i = 0; i < 2; i++)
            {
                var r = new Rect(x + i * 14, y, 10, 10);
                Img(r, i < n ? tDisc : tRing, i < n ? Gold : Color.white);
            }
        }

        void Bar(Rect r, Fighter f, bool right)
        {
            Fill(new Rect(r.x - 2, r.y - 2, r.width + 4, r.height + 4), new Color(1, 1, 1, .9f));
            Fill(r, new Color(0, 0, 0, .75f));
            float lw = r.width * f.lag / 100f, hw = r.width * Mathf.Max(0, f.hp) / 100f;
            Fill(right ? new Rect(r.xMax - lw, r.y, lw, r.height) : new Rect(r.x, r.y, lw, r.height), Color.white);
            var hr = right ? new Rect(r.xMax - hw, r.y, hw, r.height) : new Rect(r.x, r.y, hw, r.height);
            bool low = f.hp < 30;
            Fill(hr, low ? Mat.Hex(0xe2352b) : Mat.Hex(0xf5a623));
            Fill(new Rect(hr.x, hr.y, hr.width, hr.height * .45f), low ? new Color(1, .55f, .5f, .6f) : new Color(1, .9f, .5f, .7f));
        }

        void Stam(Rect r, Fighter f, bool right)
        {
            Fill(r, new Color(0, 0, 0, .6f));
            float w = r.width * f.st / 100f;
            Fill(right ? new Rect(r.xMax - w, r.y, w, r.height) : new Rect(r.x, r.y, w, r.height), f.st < 12 ? Mat.Hex(0x8a6b62) : Mat.Hex(0x59d1ff));
        }

        void DrawBanner()
        {
            float bt = clock - bannerT0;
            if (bt >= 0 && bt < 1.4f && bannerTxt.Length > 0)
            {
                float u = bt / 1.4f, k, a;
                if (u < .14f) { float q = u / .14f; k = Mathf.Lerp(1.7f, 1f, q); a = q; }
                else if (u < .78f) { k = Mathf.Lerp(1f, 1.04f, (u - .14f) / .64f); a = 1; }
                else { float q = (u - .78f) / .22f; k = Mathf.Lerp(1.04f, 1.08f, q); a = 1 - q; }
                var m = GUI.matrix;
                GUIUtility.ScaleAroundPivot(new Vector2(k, k), new Vector2(Screen.width / 2f, Screen.height / 2f));
                var c = bannerKO ? Mat.Hex(0xff3b3b) : Gold; c.a = a;
                var sh = bannerKO ? Mat.Hex(0x3a0006) : Mat.Hex(0x6b0a14); sh.a = a;
                Text(new Rect(0, 0, VW, VH), bannerTxt, sBanner, c, 6, sh);
                GUI.matrix = m;
            }
            float pt = clock - popT0;
            if (pt >= 0 && pt < .9f && popTxt.Length > 0)
            {
                float u = pt / .9f, a = u < .2f ? u / .2f : u > .75f ? 1 - (u - .75f) / .25f : 1, dy = u < .2f ? (1 - u / .2f) * 14 : u > .75f ? -(u - .75f) / .25f * 16 : 0;
                var c = Color.white; c.a = a; var sh = Red; sh.a = a;
                Text(new Rect(0, VH * .26f + dy - 20, VW, 40), popTxt, sPop, c, 3, sh);
            }
        }

        void DrawResult()
        {
            float w = Mathf.Min(440, VW - 32), h = 290, x = (VW - w) / 2, y = (VH - h) / 2;
            Fill(new Rect(0, 0, VW, VH), new Color(.055f, .035f, .03f, .55f));
            Img(new Rect(x, y, w, h), tRound, new Color(.11f, .075f, .06f, .95f));
            Text(new Rect(x, y + 16, w, 56), resultTitle, sCardT, resultLose ? Mat.Hex(0xff6a5a) : Gold, 3);
            var c = new GUIStyle(sBody) { alignment = TextAnchor.UpperCenter };
            Text(new Rect(x + 16, y + 78, w - 32, 36), resultLine, c, null, 0);
            float sw = (w - 48) / 3;
            string[] vals = { P1.landed + "/" + P1.thrown, P1.best.ToString(), Mathf.RoundToInt(P1.dmg).ToString() };
            string[] labs = { "Strikes landed", "Best combo", "Damage dealt" };
            for (int i = 0; i < 3; i++)
            {
                var r = new Rect(x + 16 + i * (sw + 8), y + 112, sw, 62);
                Img(r, tRound, new Color(1, 1, 1, .07f));
                Text(new Rect(r.x, r.y + 6, r.width, 30), vals[i], sStat, null, 0);
                Text(new Rect(r.x, r.y + 38, r.width, 18), labs[i], sStatL, null, 0);
            }
            if (Button(new Rect(x + 16, y + 186, w - 32, 50), "Rematch", Red, sBtnBig)) NewMatch();
            if (Button(new Rect(x + w / 2 - 80, y + 242, 160, 38), "Change opponent", new Color(0, 0, 0, .45f))) ToMenu();
        }

        void DrawPause()
        {
            float w = Mathf.Min(360, VW - 32), h = 200, x = (VW - w) / 2, y = (VH - h) / 2;
            Fill(new Rect(0, 0, VW, VH), new Color(.055f, .035f, .03f, .55f));
            Img(new Rect(x, y, w, h), tRound, new Color(.11f, .075f, .06f, .95f));
            Text(new Rect(x, y + 14, w, 56), "Paused", sCardT, null, 3);
            if (Button(new Rect(x + 20, y + 80, w - 40, 50), "Resume", Red, sBtnBig)) Resume();
            if (Button(new Rect(x + 20, y + 142, (w - 48) / 2, 40), "Sound: " + (soundOn ? "on" : "off"), new Color(0, 0, 0, .45f))) ToggleSound();
            if (Button(new Rect(x + 28 + (w - 48) / 2, y + 142, (w - 48) / 2, 40), "Quit fight", new Color(0, 0, 0, .45f))) ToMenu();
        }

        // ------------------------------------------------------------ touch controls
        Vector2 JoyHome => new Vector2(safe.x + 30 + 64, VH - 26 - 64);

        void LayoutButtons()
        {
            btns.Clear();
            float right = safe.xMax - 12, c3 = right - 40, c2 = c3 - 90, c1 = c2 - 88, c0 = c1 - 88, row2 = VH - 14 - 40, row1 = row2 - 86;
            btns.Add(new Btn { act = "elbow", label = "Elbow", c = new Vector2(c0, row1), r = 31, col = new Color(.47f, .08f, .16f, .78f) });
            btns.Add(new Btn { act = "knee", label = "Knee", c = new Vector2(c1, row1), r = 31, col = new Color(.47f, .08f, .16f, .78f) });
            btns.Add(new Btn { act = "teep", label = "Teep", c = new Vector2(c2, row1), r = 31, col = new Color(.75f, .35f, .12f, .75f) });
            btns.Add(new Btn { act = "block", label = "Block", c = new Vector2(c1, row2), r = 31, col = new Color(.16f, .39f, .85f, .75f) });
            btns.Add(new Btn { act = "punch", label = "Punch", c = new Vector2(c2, row2), r = 40, col = new Color(.84f, .1f, .18f, .8f) });
            btns.Add(new Btn { act = "kickl", label = "Lead Kick", c = new Vector2(c3, row1), r = 31, col = new Color(.84f, .54f, .07f, .78f) });
            btns.Add(new Btn { act = "kick", label = "Rear Kick", c = new Vector2(c3, row2), r = 40, col = new Color(.84f, .54f, .07f, .82f) });
        }

        void DrawTouch()
        {
            LayoutButtons();
            Vector2 jc = joyId >= 0 ? joyO : JoyHome;
            Img(new Rect(jc.x - 64, jc.y - 64, 128, 128), tDisc, new Color(0, 0, 0, .28f));
            Img(new Rect(jc.x - 64, jc.y - 64, 128, 128), tRing, joyId >= 0 ? new Color(.96f, .7f, .16f, .85f) : new Color(1, 1, 1, .35f));
            Vector2 kc = jc + (joyId >= 0 ? joyKnob : Vector2.zero);
            Img(new Rect(kc.x - 29, kc.y - 29, 58, 58), tDisc, new Color(1f, .96f, .91f, .88f));
            foreach (var b in btns)
            {
                bool on = (b.act == "block" && btnBlock) || (btnFlash.TryGetValue(b.act, out float t) && clock - t < .12f);
                float r = b.r * (on ? .94f : 1f);
                var col = b.col; if (on) col = Color.Lerp(col, Color.white, .3f);
                Img(new Rect(b.c.x - r, b.c.y - r + 4, r * 2, r * 2), tDisc, new Color(0, 0, 0, .35f));
                Img(new Rect(b.c.x - r, b.c.y - r, r * 2, r * 2), tDisc, col);
                Img(new Rect(b.c.x - r, b.c.y - r, r * 2, r * 2), tRing, new Color(1, 1, 1, .55f));
                sBtnLbl.fontSize = FS(b.r > 35 ? 18 : 14);
                Text(new Rect(b.c.x - r, b.c.y - r, r * 2, r * 2), b.label, sBtnLbl, null, 1);
            }
        }

        Vector2 ToGui(Vector2 screen) => new Vector2(screen.x / Sc, (Screen.height - screen.y) / Sc);

        void HandlePointers()
        {
            if (state != GState.Fight) { joyId = -1; joyX = joyY = 0; btnBlock = false; blockId = -1; return; }
            LayoutButtons();
            if (Input.touchCount > 0)
            {
                touchUI = true;
                for (int i = 0; i < Input.touchCount; i++)
                {
                    var t = Input.GetTouch(i);
                    var p = ToGui(t.position);
                    switch (t.phase)
                    {
                        case TouchPhase.Began: Press(t.fingerId, p); break;
                        case TouchPhase.Moved: case TouchPhase.Stationary: Drag(t.fingerId, p); break;
                        default: Release(t.fingerId); break;
                    }
                }
            }
            else if (!Application.isMobilePlatform && touchUI)
            {
                var p = ToGui(Input.mousePosition);
                if (Input.GetMouseButtonDown(0)) Press(99, p);
                else if (Input.GetMouseButton(0)) Drag(99, p);
                else if (Input.GetMouseButtonUp(0)) Release(99);
            }
        }

        void Press(int id, Vector2 p)
        {
            if (p.y < VH * .3f) return; // top strip belongs to the HUD and pause button
            foreach (var b in btns)
                if (Vector2.Distance(p, b.c) <= b.r + 8)
                {
                    if (b.act == "block") { btnBlock = true; blockId = id; }
                    else { Act(b.act); btnFlash[b.act] = clock; }
                    return;
                }
            if (joyId < 0 && p.x < VW * .48f) { joyId = id; joyO = p; joyKnob = Vector2.zero; joyX = joyY = 0; }
        }

        void Drag(int id, Vector2 p)
        {
            if (id != joyId) return;
            const float JR = 52f;
            Vector2 d = p - joyO;
            if (d.magnitude > JR) d = d.normalized * JR;
            joyKnob = d;
            joyX = d.x / JR; joyY = -d.y / JR;
            if (Mathf.Abs(joyX) < .18f) joyX = 0;
            if (Mathf.Abs(joyY) < .25f) joyY = 0;
        }

        void Release(int id)
        {
            if (id == joyId) { joyId = -1; joyX = joyY = 0; joyKnob = Vector2.zero; }
            if (id == blockId) { btnBlock = false; blockId = -1; }
        }
    }
}
