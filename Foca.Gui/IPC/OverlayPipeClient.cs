using System;
using System.IO;
using System.IO.Pipes;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Diagnostics;

namespace Foca.IPC;

public sealed class OverlayPipeClient : IAsyncDisposable
{
    private readonly string _pipeName;
    private readonly SemaphoreSlim _sendLock = new(1, 1);

    private NamedPipeClientStream? _pipe;

    public OverlayPipeClient(string pipeName)
    {
        _pipeName = pipeName;
    }

    /// <summary>
    /// Attempts to establish a connection.
    /// Returns false if the server isn't running.
    /// </summary>
    public async Task<bool> TryConnectAsync(CancellationToken cancellationToken = default)
    {
        if (_pipe?.IsConnected == true)
            return true;

        var pipe = new NamedPipeClientStream(
            ".",
            _pipeName,
            PipeDirection.InOut,
            PipeOptions.Asynchronous);

        try
        {
            await pipe.ConnectAsync(500, cancellationToken);
            pipe.ReadMode = PipeTransmissionMode.Message;
            _pipe = pipe;
            return true;
        }
        catch
        {
            pipe.Dispose();
            return false;
        }
    }

    public async Task<bool> TrySendAsync(
        string message,
        CancellationToken cancellationToken = default)
    {
        try
        {
            return await SendAsync(message, cancellationToken) == "OK";
        }
        catch (TimeoutException)
        {
            // Overlay is hung.
            Debug.WriteLine("TrySendAsync: TimeoutException.");
            return false;
        }
        catch (IOException)
        {
            // Overlay isn't running or disconnected.
            Debug.WriteLine("TrySendAsync: IOException.");
            return false;
        }
    }

    public async Task<string> SendAsync(
        string message,
        CancellationToken cancellationToken = default)
    {
        await _sendLock.WaitAsync(cancellationToken);

        try
        {
            if (!await TryConnectAsync(cancellationToken))
                throw new IOException("SendAsync: The overlay is not running.");

            try
            {
                return await SendCoreAsync(message, cancellationToken);
            }
            catch (IOException)
            {
                Debug.WriteLine("SendAsync: IOException.");
                DisposePipe();

                // Retry once after reconnecting.
                if (!await TryConnectAsync(cancellationToken))
                    throw;

                return await SendCoreAsync(message, cancellationToken);
            }
        }
        finally
        {
            _sendLock.Release();
        }
    }

    private async Task<string> SendCoreAsync(
        string message,
        CancellationToken cancellationToken)
    {
        if (_pipe is null)
            throw new InvalidOperationException();

        byte[] payload = Encoding.UTF8.GetBytes(message);

        await _pipe.WriteAsync(payload, cancellationToken);
        await _pipe.FlushAsync(cancellationToken);

        using var timeout =
            CancellationTokenSource.CreateLinkedTokenSource(cancellationToken);

        timeout.CancelAfter(TimeSpan.FromSeconds(2));

        using var ms = new MemoryStream();

        byte[] buffer = new byte[4096];

        while (true)
        {
            int read;

            try
            {
                read = await _pipe.ReadAsync(buffer, timeout.Token);
            }
            catch (OperationCanceledException)
                when (!cancellationToken.IsCancellationRequested)
            {
                DisposePipe();
                throw new TimeoutException("The overlay did not respond.");
            }

            if (read == 0)
            {
                DisposePipe();
                throw new EndOfStreamException("The connection was closed.");
            }

            ms.Write(buffer, 0, read);

            if (_pipe.IsMessageComplete)
                break;
        }

        return Encoding.UTF8.GetString(ms.GetBuffer(), 0, (int)ms.Length);
    }

    private void DisposePipe()
    {
        _pipe?.Dispose();
        _pipe = null;
    }

    public async ValueTask DisposeAsync()
    {
        DisposePipe();
        _sendLock.Dispose();

        await Task.CompletedTask;
    }
}