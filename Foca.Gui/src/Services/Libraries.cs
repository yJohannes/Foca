using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Text.Json;
using System.Text.RegularExpressions;

using Foca.Core;
using Foca.Models;

namespace Foca.Services;

/// <summary>The libraries that Foca contains, for the About page.</summary>
public static partial class Libraries
{
    // The overlay is a separate program, so these can't be looked up. The tests check them.
    public const string SpdlogVersion = "1.17.0";
    public const string JsonVersion = "3.12.0";

    /// <param name="Notice">What its entry in THIRD-PARTY-NOTICES.txt starts with.</param>
    /// <param name="Package">The NuGet package that has its version.</param>
    private sealed record Source(string Name, string License, string Notice, string? Package = null, string Version = "");

    private const string Mit = "MIT License";

    private static readonly Source[] Sources =
    [
        new(".NET", Mit, ".NET", Version: Environment.Version.ToString()),
        new("C#/WinRT", Mit, "C#/WinRT", Version: GetCsWinRtVersion()),
        new("CommunityToolkit.Mvvm", Mit, "CommunityToolkit.Common", "CommunityToolkit.Mvvm"),
        new("CommunityToolkit.WinUI", Mit, "CommunityToolkit.WinUI", "CommunityToolkit.WinUI.Controls.SettingsControls"),
        new("MessagePack", Mit, "MessagePack", "MessagePack"),
        new("Microsoft Edge WebView2", "BSD 3-Clause License", "Microsoft Edge WebView2", "Microsoft.Web.WebView2"),
        new("Microsoft.NET.StringTools", Mit, "Microsoft.NET.StringTools", "Microsoft.NET.StringTools"),
        new("Microsoft.VisualStudio.Threading", Mit, "Microsoft.VisualStudio.Threading", "Microsoft.VisualStudio.Threading.Only"),
        new("Microsoft.VisualStudio.Validation", Mit, "Microsoft.VisualStudio.Validation", "Microsoft.VisualStudio.Validation"),
        new("Nerdbank.MessagePack", Mit, "Nerdbank.MessagePack", "Nerdbank.MessagePack"),
        new("Nerdbank.Streams", Mit, "Nerdbank.Streams", "Nerdbank.Streams"),
        new("Newtonsoft.Json", Mit, "Newtonsoft.Json", "Newtonsoft.Json"),
        new("nlohmann/json", Mit, "nlohmann/json", Version: JsonVersion),
        new("PolyType", Mit, "PolyType", "PolyType"),
        new("spdlog", Mit, "spdlog", Version: SpdlogVersion),
        new("StreamJsonRpc", Mit, "StreamJsonRpc", "StreamJsonRpc"),
        new("Windows App SDK", "Microsoft Software License", "Windows App SDK", "Microsoft.WindowsAppSDK"),
        new("WinUI3Localizer", Mit, "WinUI3Localizer", "WinUI3Localizer")
    ];

    /// <summary>The libraries in alphabetical order, or none if the notices can't be read.</summary>
    /// <param name="folder">Where the app and its notices are.</param>
    public static IReadOnlyList<Library> Load(string folder)
    {
        try
        {
            var notices = new LicenseNotices(File.ReadAllText(Path.Combine(folder, "Licenses", "THIRD-PARTY-NOTICES.txt")));
            string dotNetNotices = File.ReadAllText(Path.Combine(folder, "Licenses", "THIRD-PARTY-NOTICES-DotNet.txt"));
            var versions = ReadPackageVersions(Path.Combine(folder, "Foca.Gui.deps.json"));

            return Sources.Select(source =>
            {
                string text = notices.GetText(source.Notice);

                return new Library(
                    source.Name,
                    source.Package is null ? source.Version : versions.GetValueOrDefault(source.Package, ""),
                    source.License,
                    Website: FirstAddress().Match(text) is { Success: true } match ? match.Value : null,
                    LicenseText: source.Name == ".NET" ? $"{text}\n\n\n{dotNetNotices.ReplaceLineEndings("\n").Trim()}" : text);
            }).ToArray();
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
        {
            Log.Error("Couldn't read the licenses.", ex);
            return [];
        }
    }

    /// <summary>The build writes this file. Its libraries are named like "spdlog/1.17.0".</summary>
    private static Dictionary<string, string> ReadPackageVersions(string path)
    {
        try
        {
            using var document = JsonDocument.Parse(File.ReadAllText(path));

            return document.RootElement.GetProperty("libraries").EnumerateObject()
                .Select(library => library.Name.Split('/'))
                .Where(parts => parts.Length == 2)
                .ToDictionary(parts => parts[0], parts => parts[1]);
        }
        catch (Exception ex)
        {
            // The licenses matter more than the versions.
            Log.Error("Couldn't read the versions of the libraries.", ex);
            return [];
        }
    }

    private static string GetCsWinRtVersion()
        => typeof(WinRT.ComWrappersSupport).Assembly.GetName().Version?.ToString(3) ?? "";

    [GeneratedRegex("(?<=^|\\n)https?://\\S+")]
    private static partial Regex FirstAddress();
}
