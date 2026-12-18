using System.Threading.Tasks;

namespace Foca.Services;

/// <summary>Changes the layers in the overlay, which then publishes a new snapshot.</summary>
public interface ILayerCommands
{
    Task<bool> MoveWindowToLayerAsync(long hwnd, uint layerId);

    /// <summary>Returns the id of the layer the window is in now, or null if it failed.</summary>
    Task<uint?> MoveWindowToNewLayerAsync(long hwnd);

    /// <summary>Gives every window of the layer a layer of its own.</summary>
    Task<bool> BreakLayerAsync(uint layerId);
}
