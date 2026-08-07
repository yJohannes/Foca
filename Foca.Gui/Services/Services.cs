using Foca.IPC;
using Foca.Controls;

namespace Foca.Services;

public static class ServiceLocator
{
    public static OverlayController OverlayController { get; } = new("Foca");
}