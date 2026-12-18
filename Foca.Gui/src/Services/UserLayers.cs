using System.Collections.Generic;
using System.Linq;

using Foca.Ipc;

namespace Foca.Services;

/// <summary>
/// The layers the user created in this app. The overlay doesn't know the difference, but the
/// Layers page shows these as layers even when they have only one window.
/// It must see every snapshot, also while the page is closed, because the overlay gives
/// the id of a removed layer to the next new one.
/// </summary>
public sealed class UserLayers
{
    // Snapshots arrive on a background thread.
    private readonly object _gate = new();
    private readonly HashSet<uint> _ids = [];

    public bool Contains(uint id) { lock (_gate) return _ids.Contains(id); }

    public void Add(uint id) { lock (_gate) _ids.Add(id); }

    public void Remove(uint id) { lock (_gate) _ids.Remove(id); }

    /// <summary>Forgets the layers that no longer exist. Null means that the overlay isn't connected.</summary>
    public void Update(LayerSnapshot? snapshot)
    {
        lock (_gate)
            _ids.IntersectWith(snapshot?.Layers.Select(layer => layer.Id) ?? []);
    }
}
