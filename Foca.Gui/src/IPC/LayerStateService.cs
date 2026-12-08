using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using System.Text.Json;

using StreamJsonRpc;


namespace Foca.IPC;

/// <summary>Layer snapshot as sent by the overlay. HWNDs are plain integers.</summary>
public sealed record LayerSnapshot(
    long Rev,
    long FocusedWindowHwnd,       // 0 = none
    uint? FocusedLayerId,
    IReadOnlyList<LayerDto> Layers);

public sealed record LayerDto(
    uint Id,
    IReadOnlyList<long> Windows);

/// <summary>
/// The object the overlay's notifications are dispatched to. Deliberately has no events and
/// only RPC methods, because StreamJsonRpc inspects every public member of a registered target.
/// </summary>
public sealed class LayerNotifications
{
    private readonly LayerStateService _owner;

    internal LayerNotifications(LayerStateService owner) => _owner = owner;

    [JsonRpcMethod("layers.changed")]
    public void OnLayersChanged(LayerSnapshot snapshot) => _owner.OnLayersChanged(snapshot);

    //public void OnLayersChanged(LayerSnapshot snapshot)
    //{
    //    _owner.OnLayersChanged(snapshot);
    //}

}

/// <summary>
/// Latest layer state from the overlay.
///  * On every (re)connect it pulls a fresh snapshot with "layers.get".
///  * After that the overlay pushes "layers.changed" notifications.
/// <see cref="Changed"/> passes null when the overlay is not connected. It is raised on a thread-pool thread.
/// </summary>
public sealed class LayerStateService
{
    private readonly OverlayConnection _connection;
    private readonly object _gate = new();
    private LayerSnapshot? _current;

    public LayerStateService(OverlayConnection connection)
    {
        _connection = connection;
        // Do NOT register `this`: StreamJsonRpc rejects public events that aren't EventHandler<T>.
        _connection.AddTarget(new LayerNotifications(this));
        _connection.ConnectionChanged += OnConnectionChanged;
    }

    public LayerSnapshot? Current { get { lock (_gate) return _current; } }

    public event Action<LayerSnapshot?>? Changed;

    internal void OnLayersChanged(LayerSnapshot snapshot) => Apply(snapshot);

    private async void OnConnectionChanged(bool connected)
    {
        if (!connected)
        {
            lock (_gate) _current = null;
            Changed?.Invoke(null);
            return;
        }

        try
        {
            var snapshot = await _connection.InvokeAsync<LayerSnapshot>("layers.get");
            Foca.Core.Log.Info($"LayerState: layers.get returned rev={snapshot.Rev}, layers={snapshot.Layers.Count}");
            Apply(snapshot);
        }
        catch (Exception ex)
        {
            Foca.Core.Log.Info($"LayerStateService: initial fetch failed: {ex.Message}");
            // The next "layers.changed" will bring us up to date.
        }
    }

    private void Apply(LayerSnapshot snapshot)
    {
        Foca.Core.Log.Info($"LayerState: Apply rev={snapshot.Rev}, layers={snapshot.Layers.Count}");

        lock (_gate)
        {
            // Ignore stale snapshots (e.g. the pull answered after a newer push).
            if (_current is { } cur && snapshot.Rev < cur.Rev) return;
            _current = snapshot;
        }
        Changed?.Invoke(snapshot);
    }
}
