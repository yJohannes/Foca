using Foca.IPC;
using Foca.Views.Controls;

namespace Foca.Services;

public static class ServiceLocator
{
    //public static OverlayController OverlayController { get; } = new("Foca");
    public static Foca.Settings.AppSettings Settings { get; set; } = new();

    public static OverlayController OverlayController { get; private set; } = null!;
    public static LayerStateService LayerState { get; private set; } = null!;

    public static void InitOverlayIpc()
    {
        var connection = new OverlayConnection("Foca");          // use the same pipe name you use today
        LayerState = new LayerStateService(connection);                 // must be created before Start()
        OverlayController = new OverlayController(connection);
        connection.Start();                                             // connects in the background, retries forever
    }

}