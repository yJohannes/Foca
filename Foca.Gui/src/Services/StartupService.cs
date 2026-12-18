using System;
using System.Threading.Tasks;
using Windows.ApplicationModel;

using Foca.Core;
using Foca.Helpers;

namespace Foca.Services;

/// <param name="IsEnabled">True if the overlay starts when the user logs in.</param>
/// <param name="CanChange">False if the app isn't allowed to change it.</param>
public sealed record StartupState(bool IsEnabled, bool CanChange);

/// <summary>
/// Launch on startup, through the startup task of the installed package.
/// Windows owns this setting: the user can also change it in Startup Apps.
/// </summary>
public sealed class StartupService
{
    // Must match the TaskId in Foca.Package/Package.appxmanifest.
    private const string TaskId = "FocaStartup";

    private static readonly StartupState Unavailable = new(IsEnabled: false, CanChange: false);

    public async Task<StartupState> GetStateAsync()
    {
        // Startup tasks only exist for the installed package.
        if (!RuntimeHelper.IsPackaged)
            return Unavailable;

        try
        {
            return ToState(await StartupTask.GetAsync(TaskId));
        }
        catch (Exception ex)
        {
            Log.Error("Failed to read the startup task", ex);
            return Unavailable;
        }
    }

    /// <summary>
    /// Returns the state afterwards. It can differ from the requested one: Windows refuses
    /// to enable a task that the user turned off in Startup Apps.
    /// </summary>
    public async Task<StartupState> SetEnabledAsync(bool enable)
    {
        try
        {
            var task = await StartupTask.GetAsync(TaskId);

            if (enable)
                await task.RequestEnableAsync();
            else
                task.Disable();
        }
        catch (Exception ex)
        {
            Log.Error("Failed to change launch on startup", ex);
        }

        var state = await GetStateAsync();

        if (state.IsEnabled != enable)
            Log.Warning($"Launch on startup is still {(state.IsEnabled ? "on" : "off")}.");

        return state;
    }

    private static StartupState ToState(StartupTask task) => new(
        IsEnabled: task.State is StartupTaskState.Enabled or StartupTaskState.EnabledByPolicy,
        CanChange: task.State is not (StartupTaskState.DisabledByPolicy or StartupTaskState.EnabledByPolicy));
}
