using System.IO;
using System.Linq;
using System.Runtime.CompilerServices;
using System.Text.RegularExpressions;
using System.Xml.Linq;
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
}
