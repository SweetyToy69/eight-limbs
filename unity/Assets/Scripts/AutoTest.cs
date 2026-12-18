using System.Collections;
using System.IO;
using UnityEngine;

namespace EightLimbs
{
    /// <summary>
    /// Scripted smoke test. Launch the player with  -autotest &lt;folder&gt;  and it will screenshot the menu,
    /// start a fight against the Champion, walk in, throw strikes, capture frames and quit.
    /// Does nothing in normal play.
    /// </summary>
    public partial class GameManager
    {
        string testDir;

        void StartAutoTestIfRequested()
        {
            var args = System.Environment.GetCommandLineArgs();
            for (int i = 0; i < args.Length - 1; i++)
                if (args[i] == "-autotest") testDir = args[i + 1];
            if (testDir == null) return;
            Directory.CreateDirectory(testDir);
            StartCoroutine(AutoTest());
        }

        IEnumerator Shot(string name)
        {
            yield return new WaitForEndOfFrame();
            var tex = ScreenCapture.CaptureScreenshotAsTexture();
            File.WriteAllBytes(Path.Combine(testDir, name + ".png"), tex.EncodeToPNG());
            Destroy(tex);
            Debug.Log("[AutoTest] shot " + name + " state=" + state + " P1=" + P1.hp.ToString("F0") + " P2=" + P2.hp.ToString("F0"));
        }

        IEnumerator Hold(float secs, float mx, float my)
        {
            float t = 0;
            while (t < secs) { joyX = mx; joyY = my; t += Time.unscaledDeltaTime; yield return null; }
            joyX = joyY = 0;
        }

        IEnumerator AutoTest()
        {
            Debug.Log("[AutoTest] start " + Screen.width + "x" + Screen.height);
            yield return new WaitForSecondsRealtime(2.5f);
            yield return Shot("01-menu");
            diff = 2; SetCpu(2);
            NewMatch();
            yield return new WaitForSecondsRealtime(.6f);
            yield return Shot("02-round-banner");
            yield return new WaitForSecondsRealtime(1.3f);
            yield return Hold(.5f, 1, 0);
            Act("punch"); yield return new WaitForSecondsRealtime(.35f);
            Act("punch"); yield return new WaitForSecondsRealtime(.15f);
            yield return Shot("03-cross");
            yield return new WaitForSecondsRealtime(.45f);
            Act("kick"); yield return new WaitForSecondsRealtime(.3f);
            yield return Shot("04-kick");
            yield return new WaitForSecondsRealtime(.7f);
            yield return Hold(.4f, 1, 0);
            Act("knee"); yield return new WaitForSecondsRealtime(.24f);
            yield return Shot("05-knee");
            yield return new WaitForSecondsRealtime(.6f);
            Act("elbow"); yield return new WaitForSecondsRealtime(.2f);
            yield return Shot("06-elbow");
            yield return new WaitForSecondsRealtime(.6f);
            Act("teep"); yield return new WaitForSecondsRealtime(.27f);
            yield return Shot("07-teep");
            yield return new WaitForSecondsRealtime(.6f);
            Act("kickl"); yield return new WaitForSecondsRealtime(.23f);
            yield return Shot("07b-left-kick");
            yield return Hold(1.2f, 0, 1);
            yield return Shot("08-circle");
            btnBlock = true; yield return new WaitForSecondsRealtime(1.2f); yield return Shot("09-block"); btnBlock = false;
            // close-up of the fighters for a look at the models
            state = GState.Over; P1.win = true; overShowAt = clock + 999;
            yield return new WaitForSecondsRealtime(3f);
            yield return Shot("10-closeup");
            P2.hp = 0; DoKO(P2, P1);
            Debug.Log("[AutoTest] done");
            yield return new WaitForSecondsRealtime(.5f);
            Application.Quit();
        }
    }
}
