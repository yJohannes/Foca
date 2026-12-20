using System;
using System.Collections.Generic;
using System.Linq;
using System.Text.RegularExpressions;

namespace Foca.Services;

/// <summary>Finds the license of a library in THIRD-PARTY-NOTICES.txt.</summary>
public sealed partial class LicenseNotices
{
    private const string SharedLicense = "--- License text for all of the above ---";

    public sealed record Entry(string Heading, string Text, string SharedLicenseText);

    public IReadOnlyList<Entry> Entries { get; }

    public LicenseNotices(string notices)
    {
        // The first part is the list of contents. After it come a title and a text for each section.
        string[] parts = SectionLine().Split(notices.ReplaceLineEndings("\n"));

        Entries = parts.Skip(1).Where((_, i) => i % 2 == 1).SelectMany(ReadSection).ToArray();
    }

    /// <summary>The entries of a library, and of the code of others inside it.</summary>
    /// <param name="name">What the entry starts with.</param>
    public IEnumerable<Entry> Find(string name)
        => Entries.Where(entry =>
            entry.Heading.StartsWith(name, StringComparison.Ordinal) ||
            entry.Heading.Contains($"(part of {name}", StringComparison.Ordinal));

    public string GetText(string name)
        => string.Join("\n\n\n", Find(name)
            .GroupBy(entry => entry.SharedLicenseText)
            .Select(group => string.Join("\n\n", group.Select(entry => entry.Text).Append(group.Key)).Trim()));

    private static IEnumerable<Entry> ReadSection(string section)
    {
        int shared = section.IndexOf(SharedLicense, StringComparison.Ordinal);

        // Either many short entries with the same license, or entries with their own.
        return shared >= 0
            ? section[..shared].Split("\n\n")
                .Select(text => text.Trim())
                .Where(text => text != "" && !text.StartsWith("---"))
                .Select(text => new Entry(GetHeading(text), text, section[(shared + SharedLicense.Length)..].Trim()))
            : EntryLine().Split(section)
                .Select(text => text.Trim())
                .Select(text => new Entry(GetHeading(text), text, ""));
    }

    /// <summary>The names, which can take several lines. They end at the address or at an empty line.</summary>
    private static string GetHeading(string text)
        => string.Join(" ", text.Split('\n').TakeWhile(line => line != "" && !line.StartsWith("http")));

    [GeneratedRegex("^={80}\\n", RegexOptions.Multiline)]
    private static partial Regex SectionLine();

    [GeneratedRegex("^-{80}\\n", RegexOptions.Multiline)]
    private static partial Regex EntryLine();
}
