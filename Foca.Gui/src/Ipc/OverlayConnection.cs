using System;
using System.Collections.Generic;
using System.IO.Pipes;
using System.Text.Json;
using System.Threading;
using System.Threading.Tasks;
using StreamJsonRpc;

using Foca.Core;

namespace Foca.Ipc;

/// <summary>
/// The single connection to the overlay: one duplex named pipe speaking JSON-RPC 2.0
/// (Content-Length framed, same as LSP) via StreamJsonRpc.
///
///  * Connects in the background and reconnects forever (overlay started late / crashed / restarted).
///  * Pings the overlay every <see cref="PingInterval"/>; a missed ping drops and re-establishes the connection.
///  * GUI -> overlay: <see cref="InvokeAsync{T}"/> / <see cref="TryCallAsync"/>.
///  * Overlay -> GUI: objects registered with <see cref="AddTarget"/> receive its notifications.
///    Mark their public methods with [JsonRpcMethod("name")]. They run on a thread-pool thread.
/// </summary>
public sealed class OverlayConnection : IAsyncDisposable
{
    public static readonly TimeSpan PingInterval = TimeSpan.FromSeconds(1);
    public static readonly TimeSpan PingTimeout = TimeSpan.FromSeconds(2);
    public static readonly TimeSpan CallTimeout = TimeSpan.FromSeconds(3);

    private readonly string _pipeName;
    private readonly List<object> _targets = new();
    private readonly CancellationTokenSource _cts = new();
    private Task? _loop;
    private volatile JsonRpc? _rpc;

    public OverlayConnection(string pipeName) => _pipeName = pipeName;

    public bool IsConnected => _rpc is not null;

    /// <summary>Raised (thread-pool thread) when the connection is established or lost.</summary>
    public event Action<bool>? ConnectionChanged;

    /// <summary>Register an object that receives overlay notifications. Call before <see cref="Start"/>.</summary>
    public void AddTarget(object target) => _targets.Add(target);

    public void Start() => _loop ??= Task.Run(() => RunAsync(_cts.Token));

    // ------------------------------------------------------------------
    // Calling the overlay
    // ------------------------------------------------------------------

    /// <summary>Throws if not connected, on timeout, or if the overlay returns an error.</summary>
    public async Task<T> InvokeAsync<T>(string method, params object?[] args)
    {
        var rpc = _rpc ?? throw new InvalidOperationException("The overlay is not connected.");

        using var cts = CancellationTokenSource.CreateLinkedTokenSource(_cts.Token);
        cts.CancelAfter(CallTimeout);

        return await rpc.InvokeWithCancellationAsync<T>(method, args, cts.Token);
    }

    /// <summary>For commands whose remote method returns true on success. Never throws.</summary>
    public async Task<bool> TryCallAsync(string method, params object?[] args)
    {
        // Normal while the overlay isn't running, so not worth a log line per call.
        if (!IsConnected)
            return false;

        try
        {
            return await InvokeAsync<bool>(method, args);
        }
        catch (Exception ex)
        {
            Log.Warning($"OverlayConnection: '{method}' failed: {ex.Message}");
            return false;
        }
    }

    public async Task<bool> PingAsync(CancellationToken ct = default)
    {
        var rpc = _rpc;
        if (rpc is null) return false;

        try
        {
            using var cts = CancellationTokenSource.CreateLinkedTokenSource(ct, _cts.Token);
            cts.CancelAfter(PingTimeout);
            return await rpc.InvokeWithCancellationAsync<string>("ping", null, cts.Token) == "pong";
        }
        catch
        {
            return false;
        }
    }

    // ------------------------------------------------------------------
    // Connection loop
    // ------------------------------------------------------------------

    private async Task RunAsync(CancellationToken ct)
    {
        // Logged once, not per attempt: without an overlay this retries forever.
        Log.Debug("OverlayConnection: waiting for overlay on pipe " + _pipeName);

        while (!ct.IsCancellationRequested)
        {
            NamedPipeClientStream? pipe = null;
            JsonRpc? rpc = null;
            bool announced = false;

            try
            {
                pipe = new NamedPipeClientStream(".", _pipeName, PipeDirection.InOut, PipeOptions.Asynchronous);
                await pipe.ConnectAsync(1000, ct);

                var formatter = new SystemTextJsonFormatter();
                formatter.JsonSerializerOptions.PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower;   // was CamelCase
                formatter.JsonSerializerOptions.PropertyNameCaseInsensitive = true;

                rpc = new JsonRpc(new HeaderDelimitedMessageHandler(pipe, formatter));

                // NotifyClientOfEvents = false: don't forward the targets' C# events to the overlay.
                var options = new JsonRpcTargetOptions { NotifyClientOfEvents = false };
                foreach (var target in _targets)
                    rpc.AddLocalRpcTarget(target, options);

                rpc.StartListening();

                _rpc = rpc;
                announced = true;
                RaiseConnectionChanged(true);

                await MonitorAsync(rpc, ct);
            }
            catch (OperationCanceledException) when (ct.IsCancellationRequested)
            {
                break;
            }
            catch (TimeoutException)
            {
                // overlay not running yet
            }
            catch (Exception ex)
            {
                Log.Warning($"OverlayConnection: {ex.Message}");
            }
            finally
            {
                _rpc = null;
                rpc?.Dispose();
                pipe?.Dispose();
                if (announced) RaiseConnectionChanged(false);
            }

            try { await Task.Delay(500, ct); }
            catch (OperationCanceledException) { break; }
        }
    }

    /// <summary>Returns when the connection is dead (pipe closed, or a ping went unanswered).</summary>
    private async Task MonitorAsync(JsonRpc rpc, CancellationToken ct)
    {
        while (!ct.IsCancellationRequested)
        {
            var wait = Task.Delay(PingInterval, ct);
            if (await Task.WhenAny(rpc.Completion, wait) == rpc.Completion)
                return; // pipe closed

            ct.ThrowIfCancellationRequested();

            if (!await PingAsync(ct))
            {
                Log.Warning("OverlayConnection: ping failed, reconnecting.");
                return;
            }
        }
    }

    private void RaiseConnectionChanged(bool connected)
    {
        Log.Info("OverlayConnection: " + (connected ? "connected" : "disconnected"));

        try { ConnectionChanged?.Invoke(connected); }
        catch (Exception ex) { Log.Error("OverlayConnection handler threw", ex); }
    }

    public async ValueTask DisposeAsync()
    {
        _cts.Cancel();
        if (_loop != null)
        {
            try { await _loop; } catch { /* shutting down */ }
        }
        _cts.Dispose();
    }
}