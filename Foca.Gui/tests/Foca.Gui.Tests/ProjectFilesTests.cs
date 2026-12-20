using System;
using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text.RegularExpressions;
using System.Xml.Linq;
using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

/// <summary>Checks on files the compiler can't verify.</summary>
public class ProjectFilesTests
{
    private static string RepoRoot([CallerFilePath] string thisFile = "")
        => Path.GetFullPath(Path.Combine(Path.GetDirectoryName(thisFile)!, "..", ".."));

    // Navigation looks pages up by name, so a wrong tag silently does nothing.
    [Theory]
    [InlineData("MainWindow.xaml")]
    [InlineData("Pages/HomePage.xaml")]
    public void Navigation_tags_point_to_existing_pages(string xamlFile)
    {
        string views = Path.Combine(RepoRoot(), "src", "Views");
        string xaml = File.ReadAllText(Path.Combine(views, xamlFile));
        var tags = Regex.Matches(xaml, "Tag=\"(Foca\\.[^\"]+)\"").Select(m => m.Groups[1].Value).ToList();

        Assert.NotEmpty(tags);
        Assert.All(tags, tag =>
        {
            Assert.StartsWith("Foca.Views.Pages.", tag);
            Assert.True(File.Exists(Path.Combine(views, "Pages", tag.Split('.')[^1] + ".xaml")), tag);
        });
    }

    // The pages parse the tags of the theme and material buttons, so a typo would crash on click.
    [Theory]
    [InlineData("OverlayPage.xaml", "BackdropMaterialButtons", typeof(BackdropMaterial))]
    [InlineData("OverlayPage.xaml", "ThemeButtons", typeof(Mode))]
    [InlineData("SystemPage.xaml", "AppThemeButtons", typeof(Mode))]
    public void Button_rows_offer_every_option(string page, string rowName, Type options)
    {
        XNamespace x = "http://schemas.microsoft.com/winfx/2006/xaml";
        var row = XDocument.Load(Path.Combine(RepoRoot(), "src", "Views", "Pages", page))
            .Descendants().Single(element => (string?)element.Attribute(x + "Name") == rowName);
        var tags = row.Elements().Select(button => (string?)button.Attribute("Tag"));

        Assert.Equal(Enum.GetNames(options).Order(), tags.Order());
    }

    // A file missing from the list is never copied, so all its texts would be blank.
    [Fact]
    public void Every_string_file_is_loaded()
    {
        string service = File.ReadAllText(Path.Combine(RepoRoot(), "src", "Services", "LocalizationService.cs"));
        var files = Directory.GetFiles(Path.Combine(RepoRoot(), "Strings", "en-US"), "*.resw").Select(Path.GetFileName);

        Assert.All(files, file => Assert.Contains($"\"{file}\"", service));
    }

    // The package gets its list of languages from these files, so an empty one would remove the language.
    [Fact]
    public void Every_language_is_visible_to_Windows()
    {
        Assert.All(AppLanguage.Supported, language => Assert.NotEmpty(
            XDocument.Load(Path.Combine(RepoRoot(), "Strings", language, "Resources.resw")).Root!.Elements("data")));
    }

    // The build leaves out languages that the package doesn't list.
    [Fact]
    public void Every_translation_is_in_the_app_and_the_package()
    {
        var folders = Directory.GetDirectories(Path.Combine(RepoRoot(), "Strings")).Select(folder => Path.GetFileName(folder)).Order();
        var package = XDocument.Load(Path.Combine(RepoRoot(), "..", "Foca.Package", "Package.appxmanifest"))
            .Descendants().Where(element => element.Name.LocalName == "Resource")
            .Select(resource => (string?)resource.Attribute("Language")).OfType<string>().Order();

        Assert.Equal(folders, AppLanguage.Supported.Order());
        Assert.Equal(folders, package);
    }

    [Fact]
    public void The_overlay_has_the_version_of_the_package()
    {
        string repo = Path.Combine(RepoRoot(), "..");
        string version = XDocument.Load(Path.Combine(repo, "Foca.Package", "Package.appxmanifest"))
            .Descendants().Single(element => element.Name.LocalName == "Identity").Attribute("Version")!.Value;
        string resources = File.ReadAllText(Path.Combine(repo, "Foca.Overlay", "Foca.Overlay.rc"));
        string numbers = version.Replace('.', ',');

        Assert.Contains($" FILEVERSION {numbers}", resources);
        Assert.Contains($" PRODUCTVERSION {numbers}", resources);
        Assert.Contains($"\"FileVersion\", \"{version}\"", resources);
        Assert.Contains($"\"ProductVersion\", \"{version}\"", resources);
    }

    [Fact]
    public void Solution_points_to_existing_projects()
    {
        var projects = XDocument.Load(Path.Combine(RepoRoot(), "Foca.Gui.slnx"))
            .Descendants("Project").Select(project => (string)project.Attribute("Path")!).ToList();

        Assert.NotEmpty(projects);
        Assert.All(projects, path => Assert.True(File.Exists(Path.Combine(RepoRoot(), path)), path));
    }

    // The licenses require their texts to be shipped with the app, so a new library needs an entry.
    // Only finds libraries added directly, not the ones they bring along.
    [Fact]
    public void Every_library_has_a_license_notice()
    {
        string repo = Path.Combine(RepoRoot(), "..");
        string notices = File.ReadAllText(Path.Combine(repo, "Foca.Package", "THIRD-PARTY-NOTICES.txt"));
        var packages = XDocument.Load(Path.Combine(RepoRoot(), "Foca.Gui.csproj"))
            .Descendants("PackageReference").Where(package => (string?)package.Attribute("ExcludeAssets") != "all")
            .Select(package => (string)package.Attribute("Include")!)
            .Except(["Microsoft.Windows.SDK.BuildTools"]) // Only used while building.
            .Select(name => name == "Microsoft.WindowsAppSDK" ? "Windows App SDK" : name);
        var overlay = Directory.GetDirectories(Path.Combine(repo, "Foca.Overlay", "external"))
            .Select(folder => Path.GetFileName(folder))
            .Except(["googletest"]); // Only used by the tests.

        Assert.All(packages.Concat(overlay), name => Assert.Contains(name, notices));
    }

    [Fact]
    public void English_and_Finnish_have_the_same_strings()
    {
        string strings = Path.Combine(RepoRoot(), "Strings");

        string[] Keys(string language) => Directory.GetFiles(Path.Combine(strings, language), "*.resw")
            .SelectMany(file => XDocument.Load(file).Root!.Elements("data")
                .Select(data => Path.GetFileName(file) + "/" + data.Attribute("name")!.Value))
            .Order().ToArray();

        Assert.Equal(Keys("en-US"), Keys("fi-FI"));
    }

    [Theory]
    [InlineData("en-US")]
    [InlineData("fi-FI")]
    public void No_text_is_blank(string language)
    {
        var blank = Directory.GetFiles(Path.Combine(RepoRoot(), "Strings", language), "*.resw")
            .SelectMany(file => XDocument.Load(file).Root!.Elements("data")
                .Where(data => string.IsNullOrWhiteSpace(data.Element("value")?.Value))
                .Select(data => Path.GetFileName(file) + "/" + data.Attribute("name")!.Value));

        Assert.Empty(blank);
    }

    [Fact]
    public void Every_string_the_app_asks_for_exists()
    {
        string root = RepoRoot();
        var names = Directory.GetFiles(Path.Combine(root, "Strings", "en-US"), "*.resw")
            .SelectMany(file => XDocument.Load(file).Root!.Elements("data")
                .Select(data => $"/{Path.GetFileNameWithoutExtension(file)}/{data.Attribute("name")!.Value}"))
            .ToHashSet();

        string[] Sources(string pattern) => Directory.GetFiles(Path.Combine(root, "src"), pattern, SearchOption.AllDirectories);
        string[] Find(string pattern, string regex) => Sources(pattern)
            .SelectMany(file => Regex.Matches(File.ReadAllText(file), regex).Select(m => m.Groups[1].Value)).ToArray();

        // A Uid sets properties, so it needs at least one "Key.Property" entry.
        var uids = Find("*.xaml", "Uids\\.Uid=\"([^\"]+)\"");
        var keys = Find("*.cs", "GetLocalizedString\\(\"([^\"]+)\"\\)")
            .Concat(Find("LayersPage.xaml.cs", "\\bL\\(\"([^\"]+)\"").Select(key => "/LayersPage/" + key)).ToList();

        Assert.NotEmpty(uids);
        Assert.NotEmpty(keys);
        Assert.Empty(uids.Where(uid => !names.Any(name => name.StartsWith(uid + "."))).Distinct());
        Assert.Empty(keys.Where(key => !names.Contains(key)).Distinct());
    }
}
