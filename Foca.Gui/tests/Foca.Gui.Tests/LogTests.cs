using System.IO;
using Foca.Core;
using Xunit;

namespace Foca.Gui.Tests;

public class LogTests
{
    [Fact]
    public void Large_log_is_moved_aside()
    {
        Directory.CreateDirectory(Paths.GetLogDirectory());
        File.WriteAllText(Paths.GetLogFile(), new string('x', 1024 * 1024));

        Log.Info("first line of the new file");

        Assert.Contains("first line of the new file", File.ReadAllText(Paths.GetLogFile()));
        Assert.True(new FileInfo(Paths.GetLogFile()).Length < 1000);
        Assert.True(new FileInfo(Path.Combine(Paths.GetLogDirectory(), "Foca.Gui.1.log")).Length >= 1024 * 1024);
    }

    [Fact]
    public void Locked_log_file_does_not_throw()
    {
        Directory.CreateDirectory(Paths.GetLogDirectory());
        using var locked = File.Open(Paths.GetLogFile(), FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None);

        Log.Info("dropped");
    }
}
