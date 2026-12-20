using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text.Json;
using System.Text.RegularExpressions;
using Foca.Models;
using Foca.Services;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>The licenses on the About page, read from the real notices.</summary>
public sealed class LibrariesTests : IDisposable
{
    private static readonly string Repo = GetRepo();

    private readonly string _folder = Directory.CreateTempSubdirectory("Foca.Gui.Tests.").FullName;

    public LibrariesTests()
    {
        Directory.CreateDirectory(Path.Combine(_folder, "Licenses"));

        foreach (string file in Directory.GetFiles(Path.Combine(Repo, "Foca.Package"), "THIRD-PARTY-NOTICES*.txt"))
            File.Copy(file, Path.Combine(_folder, "Licenses", Path.GetFileName(file)));
    }

    public void Dispose() => Directory.Delete(_folder, recursive: true);

    private static string GetRepo([CallerFilePath] string thisFile = "")
        => Path.GetFullPath(Path.Combine(Path.GetDirectoryName(thisFile)!, "..", "..", ".."));

    private static string Read(params string[] path) => File.ReadAllText(Path.Combine([Repo, .. path]));

    private Library Load(string name) => Libraries.Load(_folder).Single(library => library.Name == name);

    [Fact]
    public void Every_library_has_a_license_and_a_website()
    {
        var libraries = Libraries.Load(_folder);

        Assert.NotEmpty(libraries);
        Assert.All(libraries, library =>
        {
            Assert.Contains("Copyright", library.LicenseText);
            Assert.True(Uri.IsWellFormedUriString(library.Website, UriKind.Absolute), library.Name);

            if (library.License == "MIT License")
                Assert.Contains("Permission is hereby granted, free of charge", library.LicenseText);
        });
    }

    // Otherwise the license of a library added to the notices would never be shown.
    [Fact]
    public void Every_notice_is_shown()
    {
        var notices = new LicenseNotices(Read("Foca.Package", "THIRD-PARTY-NOTICES.txt"));
        var shown = Libraries.Load(_folder).Select(library => library.LicenseText).ToList();

        Assert.True(notices.Entries.Count > 20, $"Only {notices.Entries.Count} entries were found.");
        Assert.All(notices.Entries, entry => Assert.Contains(shown, text => text.Contains(entry.Text)));
    }

    [Fact]
    public void A_license_includes_the_code_of_others_but_not_other_libraries()
    {
        string json = Load("nlohmann/json").LicenseText;

        Assert.Contains("Niels Lohmann", json);
        Assert.Contains("Florian Loitsch", json);
        Assert.Contains("Apache License", json);
        Assert.DoesNotContain("Gabi Melman", json);

        Assert.Contains("lz4net", Load("MessagePack").LicenseText);
        Assert.Contains("Slicing-by-8", Load(".NET").LicenseText);
    }

    [Fact]
    public void Versions_come_from_the_build()
    {
        File.WriteAllText(
            Path.Combine(_folder, "Foca.Gui.deps.json"),
            """{ "libraries": { "Foca.Gui/1.0.0": {}, "PolyType/1.2.3": {} } }""");

        Assert.Equal("1.2.3", Load("PolyType").Version);
        Assert.Equal("", Load("Newtonsoft.Json").Version);
        Assert.NotEqual("", Load(".NET").Version);
    }

    // A misspelled package would have no version. This file lists the packages of the last build.
    [Fact]
    public void Every_package_exists()
    {
        string assets = Path.Combine(Repo, "Foca.Gui", "obj", "project.assets.json");

        if (!File.Exists(assets))
            return; // The app hasn't been built here.

        using var document = JsonDocument.Parse(File.ReadAllText(assets));
        var packages = document.RootElement.GetProperty("libraries").EnumerateObject()
            .ToDictionary(library => library.Name, _ => new object());

        File.WriteAllText(
            Path.Combine(_folder, "Foca.Gui.deps.json"),
            JsonSerializer.Serialize(new Dictionary<string, object> { ["libraries"] = packages }));

        Assert.All(Libraries.Load(_folder), library => Assert.True(library.Version != "", library.Name));
    }

    [Fact]
    public void The_overlays_libraries_have_the_right_version()
    {
        static string Find(string text, string prefix)
            => string.Join(".", new[] { "MAJOR", "MINOR", "PATCH" }
                .Select(part => Regex.Match(text, $@"#define {prefix}_{part} +(\d+)").Groups[1].Value));

        Assert.Equal(Libraries.JsonVersion, Find(
            Read("Foca.Overlay", "external", "nlohmann", "json.hpp"), "NLOHMANN_JSON_VERSION"));

        // A submodule, so it can be missing.
        string spdlog = Path.Combine(Repo, "Foca.Overlay", "external", "spdlog", "include", "spdlog", "version.h");

        if (File.Exists(spdlog))
            Assert.Equal(Libraries.SpdlogVersion, Find(File.ReadAllText(spdlog), "SPDLOG_VER"));
    }

    [Fact]
    public void Missing_files_are_not_an_error()
    {
        Directory.Delete(Path.Combine(_folder, "Licenses"), recursive: true);

        Assert.Empty(Libraries.Load(_folder));
    }
}
