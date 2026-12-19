using Foca.Settings;
using Xunit;

namespace Foca.Gui.Tests;

public class AppLanguageTests
{
    [Theory]
    [InlineData("system", "fi-FI", "fi-FI")]
    [InlineData("system", "fi", "fi-FI")]
    [InlineData("system", "en-GB", "en-US")]
    [InlineData("system", "sv-SE,fi-FI,en-US", "fi-FI")] // the first one the app supports
    [InlineData("system", "sv-SE", "en-US")]
    [InlineData("system", "", "en-US")]
    [InlineData("fi-FI", "en-US", "fi-FI")]              // an explicit choice beats Windows
    [InlineData("sv-SE", "fi-FI", "en-US")]              // saved by older versions
    [InlineData(null, "fi-FI", "en-US")]
    public void Resolves_to_a_supported_language(string? setting, string windowsLanguages, string expected)
        => Assert.Equal(expected, AppLanguage.Resolve(setting, windowsLanguages.Split(',')));
}
