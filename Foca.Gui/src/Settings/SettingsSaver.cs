using System;
using System.Threading;
using System.Threading.Tasks;

using Foca.Core;
using Foca.Services;

namespace Foca.Settings;

/// <summary>
/// Decides when the current settings are written to disk. Call from the UI thread,
/// because that is where the settings are modified.
/// </summary>
public static class SettingsSaver
{
    private static readonly TimeSpan Delay = TimeSpan.FromMilliseconds(500);

    private static CancellationTokenSource? _pending;

    /// <summary>Saves once no further change has been scheduled for <see cref="Delay"/>.</summary>
    public static void Schedule()
    {
        _pending?.Cancel();
        _pending = new CancellationTokenSource();
        _ = SaveAfterDelayAsync(_pending.Token);
    }

    /// <summary>Saves immediately, replacing any scheduled save. Throws if the file can't be written.</summary>
    public static Task SaveNowAsync()
    {
        _pending?.Cancel();
        return SettingsManager.SaveAsync(ServiceLocator.Settings, Paths.GetSettingsFile());
    }

    private static async Task SaveAfterDelayAsync(CancellationToken token)
    {
        try
        {
            await Task.Delay(Delay, token);
            await SaveNowAsync();
        }
        catch (OperationCanceledException)
        {
            // Replaced by a newer save.
        }
        catch (Exception)
        {
            // Already logged by SettingsManager. The settings are still in memory,
            // so the next change or app shutdown saves them.
        }
    }
}
