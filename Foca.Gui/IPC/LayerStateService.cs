using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Threading;
using StreamJsonRpc;

namespace Foca.IPC;

/// <summary>Layer snapshot as sent by the overlay. HWNDs are plain integers.</summary>
public sealed record LayerSnapshot(
    long Rev,
    uint FocusedLayerId,
    IReadOnlyList<LayerDto> Layers);

public sealed record LayerDto(
    uint Id,
    IReadOnlyList<long> Windows);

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
        _connection.AddTarget(this);   // lets the overlay call [JsonRpcMethod] methods below
        _connection.ConnectionChanged += OnConnectionChanged;
    }

    public LayerSnapshot? Current { get { lock (_gate) return _current; } }

    public event Action<LayerSnapshot?>? Changed;

    /// <summary>Called by the overlay (JSON-RPC notification).</summary>
    [JsonRpcMethod("layers.changed")]
    public void OnLayersChanged(LayerSnapshot snapshot) => Apply(snapshot);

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
            Apply(await _connection.InvokeAsync<LayerSnapshot>("layers.get"));
        }
        catch (Exception ex)
        {
            Debug.WriteLine($"LayerStateService: initial fetch failed: {ex.Message}");
            // The next "layers.changed" will bring us up to date.
        }
    }

    private void Apply(LayerSnapshot snapshot)
    {
        lock (_gate)
        {
            // Ignore stale snapshots (e.g. the pull answered after a newer push).
            if (_current is { } cur && snapshot.Rev < cur.Rev) return;
            _current = snapshot;
        }
        Changed?.Invoke(snapshot);
    }
}