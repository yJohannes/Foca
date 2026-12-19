using Foca.Ipc;
using Foca.Settings;

namespace Foca.Services;

/// <summary>The objects that exist once and live as long as the app. Only the window and the pages use this.</summary>
public static class ServiceLocator
{
    /// <summary>Set when the app starts, before anything else here is used.</summary>
    public static SettingsService Settings { get; set; } = null!;

    public static OverlayController OverlayController { get; private set; } = null!;
    public static LayerStateService LayerState { get; private set; } = null!;
    public static UserLayers UserLayers { get; } = new();

    public static void InitOverlayIpc()
    {
        // Must match the pipe name in the overlay.
        var connection = new OverlayConnection("Foca");

        // These listen to the connection, so create them before starting it.
        LayerState = new LayerStateService(connection);
        LayerState.Changed += UserLayers.Update;
        OverlayController = new OverlayController(connection, Settings);

        connection.Start(); // connects in the background, retries forever
    }
}
