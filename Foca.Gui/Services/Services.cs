using Foca.IPC;
using Foca.Controls;

namespace Foca.Services;

public static class ServiceLocator
{
    public static OverlayController OverlayController { get; } = new("Foca");
    public static Foca.Settings.Settings Settings { get; set; } = new();

}