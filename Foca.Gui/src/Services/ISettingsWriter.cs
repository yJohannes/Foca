using System;
using System.Threading.Tasks;

using Foca.Settings;

namespace Foca.Services;

/// <summary>Changes the settings: saves them and sends the change to the overlay.</summary>
public interface ISettingsWriter
{
    /// <summary>Returns false if the overlay didn't receive the change.</summary>
    Task<bool> SaveAndSendOverlayPatch(Action<OverlaySettingsPatch> patch);

    /// <inheritdoc cref="SaveAndSendOverlayPatch"/>
    Task<bool> SaveAndSendSystemPatch(Action<SystemSettingsPatch> patch);

    /// <summary>Sends everything the overlay uses, after the settings were replaced as a whole.</summary>
    Task<bool> ReapplySettingsAsync();
}
