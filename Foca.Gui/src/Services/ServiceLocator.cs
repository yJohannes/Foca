using Foca.Ipc;
using Foca.Settings;


namespace Foca.Services;

public static class ServiceLocator
{
    public static AppSettings Settings { get; set; } = new();

    public static OverlayController OverlayController { get; private set; } = null!;
    public static LayerStateService LayerState { get; private set; } = null!;
    public static UserLayers UserLayers { get; } = new();

    public static void InitOverlayIpc()
    {
        var connection = new OverlayConnection("Foca");          // use the same pipe name you use today
        LayerState = new LayerStateService(connection);                 // must be created before Start()
        LayerState.Changed += UserLayers.Update;
        OverlayController = new OverlayController(connection);
        connection.Start();                                             // connects in the background, retries forever
    }

}