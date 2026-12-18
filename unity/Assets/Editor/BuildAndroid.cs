using System.IO;
using UnityEditor;
using UnityEditor.Build;
using UnityEditor.Build.Reporting;
using UnityEditor.SceneManagement;
using UnityEngine;

namespace EightLimbs.EditorTools
{
    /// <summary>
    /// Creates the assets the game needs (base materials so their shaders ship, the scene, the icon)
    /// the first time the project opens, and builds the Android APK.
    /// Menu: Eight Limbs > Build Android APK.
    /// Command line: Unity.exe -batchmode -quit -projectPath . -buildTarget Android -executeMethod EightLimbs.EditorTools.BuildAndroid.BuildCLI
    /// </summary>
    [InitializeOnLoad]
    public static class ProjectSetup
    {
        public const string ScenePath = "Assets/Scenes/Main.unity";
        const string IconPath = "Assets/Art/Icon.png";

        static ProjectSetup()
        {
            EditorApplication.delayCall += () =>
            {
                Ensure();
                if (!Application.isBatchMode && string.IsNullOrEmpty(EditorSceneManager.GetActiveScene().path))
                    EditorSceneManager.OpenScene(ScenePath);
            };
        }

        public static void Ensure()
        {
            Directory.CreateDirectory("Assets/Resources");
            Directory.CreateDirectory("Assets/Scenes");
            Directory.CreateDirectory("Assets/Art");
            MakeMat("Assets/Resources/EL_Standard.mat", "Standard", true);
            MakeMat("Assets/Resources/EL_Additive.mat", "Legacy Shaders/Particles/Additive", false);
            MakeMat("Assets/Resources/EL_Unlit.mat", "Unlit/Color", false);

            if (!File.Exists(ScenePath))
            {
                var prev = EditorSceneManager.GetActiveScene().path;
                var sc = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, NewSceneMode.Single);
                // Fog is switched on at runtime; enabling it here keeps the fog shader variants in the build.
                RenderSettings.fog = true;
                RenderSettings.fogMode = FogMode.Linear;
                RenderSettings.fogStartDistance = 13f;
                RenderSettings.fogEndDistance = 34f;
                RenderSettings.skybox = null;
                EditorSceneManager.SaveScene(sc, ScenePath);
                if (!string.IsNullOrEmpty(prev)) EditorSceneManager.OpenScene(prev);
            }
            var scenes = EditorBuildSettings.scenes;
            if (scenes.Length != 1 || scenes[0].path != ScenePath)
                EditorBuildSettings.scenes = new[] { new EditorBuildSettingsScene(ScenePath, true) };

            if (!File.Exists(IconPath))
            {
                File.WriteAllBytes(IconPath, Tex.Icon(512).EncodeToPNG());
                AssetDatabase.ImportAsset(IconPath);
            }
            AssetDatabase.SaveAssets();
        }

        static void MakeMat(string path, string shader, bool instancing)
        {
            if (AssetDatabase.LoadAssetAtPath<Material>(path) != null) return;
            var sh = Shader.Find(shader);
            if (sh == null) { Debug.LogError("Shader not found: " + shader); return; }
            AssetDatabase.CreateAsset(new Material(sh) { enableInstancing = instancing }, path);
        }

        public static Texture2D Icon() => AssetDatabase.LoadAssetAtPath<Texture2D>(IconPath);
    }

    public static class BuildAndroid
    {
        const string ApkPath = "Builds/EightLimbs3D.apk";

        [MenuItem("Eight Limbs/Build Android APK")]
        public static void BuildMenu()
        {
            bool ok = Build();
            EditorUtility.DisplayDialog("Eight Limbs", ok ? "APK built:\n" + Path.GetFullPath(ApkPath) : "Build failed. See the Console for details.", "OK");
            if (ok) EditorUtility.RevealInFinder(ApkPath);
        }

        /// <summary>Entry point for -executeMethod. Exits with 0 on success.</summary>
        public static void BuildCLI()
        {
            bool ok = false;
            try { ok = Build(); }
            catch (System.Exception e) { Debug.LogException(e); }
            EditorApplication.Exit(ok ? 0 : 1);
        }

        /// <summary>Windows build for quick desktop testing (-executeMethod ...BuildWindowsCLI).</summary>
        public static void BuildWindowsCLI()
        {
            bool ok = false;
            try
            {
                ProjectSetup.Ensure();
                PlayerSettings.colorSpace = ColorSpace.Linear;
                PlayerSettings.productName = "Eight Limbs 3D";
                PlayerSettings.fullScreenMode = FullScreenMode.Windowed;
                PlayerSettings.defaultScreenWidth = 1280; PlayerSettings.defaultScreenHeight = 600;
                PlayerSettings.resizableWindow = true;
                var r = BuildPipeline.BuildPlayer(new BuildPlayerOptions
                {
                    scenes = new[] { ProjectSetup.ScenePath },
                    locationPathName = "Builds/Windows/EightLimbs3D.exe",
                    target = BuildTarget.StandaloneWindows64,
                    targetGroup = BuildTargetGroup.Standalone,
                });
                Debug.Log("[EightLimbs] Windows build " + r.summary.result);
                ok = r.summary.result == BuildResult.Succeeded;
            }
            catch (System.Exception e) { Debug.LogException(e); }
            EditorApplication.Exit(ok ? 0 : 1);
        }

        static bool Build()
        {
            ProjectSetup.Ensure();
            Configure();
            if (EditorUserBuildSettings.activeBuildTarget != BuildTarget.Android)
                EditorUserBuildSettings.SwitchActiveBuildTarget(BuildTargetGroup.Android, BuildTarget.Android);
            EditorUserBuildSettings.buildAppBundle = false;
            Directory.CreateDirectory("Builds");
            var report = BuildPipeline.BuildPlayer(new BuildPlayerOptions
            {
                scenes = new[] { ProjectSetup.ScenePath },
                locationPathName = ApkPath,
                target = BuildTarget.Android,
                targetGroup = BuildTargetGroup.Android,
                options = BuildOptions.None,
            });
            var s = report.summary;
            Debug.Log($"[EightLimbs] Build {s.result}: {s.totalSize / 1048576f:F1} MB, {s.totalErrors} errors, {s.totalWarnings} warnings -> {Path.GetFullPath(ApkPath)}");
            return s.result == BuildResult.Succeeded;
        }

        static void Configure()
        {
            var nb = NamedBuildTarget.Android;
            PlayerSettings.companyName = "EightLimbs";
            PlayerSettings.productName = "Eight Limbs 3D";
            PlayerSettings.SetApplicationIdentifier(nb, "com.eightlimbs.muaythai3d");
            PlayerSettings.bundleVersion = "1.4";
            PlayerSettings.Android.bundleVersionCode = 14;
            PlayerSettings.defaultInterfaceOrientation = UIOrientation.AutoRotation;
            PlayerSettings.allowedAutorotateToPortrait = false;
            PlayerSettings.allowedAutorotateToPortraitUpsideDown = false;
            PlayerSettings.allowedAutorotateToLandscapeLeft = true;
            PlayerSettings.allowedAutorotateToLandscapeRight = true;
            PlayerSettings.colorSpace = ColorSpace.Linear;
            PlayerSettings.SetScriptingBackend(nb, ScriptingImplementation.IL2CPP);
            PlayerSettings.Android.targetArchitectures = AndroidArchitecture.ARM64;
            PlayerSettings.Android.minSdkVersion = AndroidSdkVersions.AndroidApiLevel26;
            var icon = ProjectSetup.Icon();
            if (icon) PlayerSettings.SetIcons(NamedBuildTarget.Unknown, new[] { icon }, IconKind.Any);
        }
    }
}
