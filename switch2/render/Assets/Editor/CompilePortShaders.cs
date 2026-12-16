using UnityEditor;
using UnityEngine;
using UnityEngine.Rendering;
using System.IO;
using System.Linq;

public static class CompilePortShaders
{
    public static void Build()
    {
        PlayerSettings.SetUseDefaultGraphicsAPIs(BuildTarget.Android, false);
        PlayerSettings.SetGraphicsAPIs(BuildTarget.Android, new[] { GraphicsDeviceType.OpenGLES3 });
        var dir = Path.GetFullPath("../../build/shaders");
        Directory.CreateDirectory(dir);
        var inputs = Directory.GetFiles("Assets", "*.shader").OrderBy(path => path).ToArray();
        if (inputs.Length == 0) throw new System.Exception("Missing shader sources");
        var bundle = new AssetBundleBuild { assetBundleName = "portable", assetNames = inputs };
        var result = BuildPipeline.BuildAssetBundles(dir, new[] {bundle},
            BuildAssetBundleOptions.UncompressedAssetBundle | BuildAssetBundleOptions.StrictMode |
            BuildAssetBundleOptions.ForceRebuildAssetBundle, BuildTarget.Android);
        if (!result) throw new System.Exception("Failed to build Android shaders");
        Debug.Log("Built " + inputs.Length + " port shaders in " + dir);
    }
}
