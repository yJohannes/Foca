using System;
using Microsoft.UI.Dispatching;
using Microsoft.UI.Windowing;
using Windows.Graphics;

using Foca.Interop;
using Foca.Settings;

namespace Foca.Views;

/// <summary>Opens a window where it was the last time, and remembers where the user moves it.</summary>
public sealed class WindowPlacement
{
    private readonly AppWindow _window;
    private readonly SettingsService _settings;

    // Moving and resizing raise many events, so wait until they stop.
    private readonly DispatcherQueueTimer _rememberTimer;

    public WindowPlacement(AppWindow window, SettingsService settings)
    {
        _window = window;
        _settings = settings;

        _rememberTimer = DispatcherQueue.GetForCurrentThread().CreateTimer();
        _rememberTimer.Interval = TimeSpan.FromSeconds(1);
        _rememberTimer.IsRepeating = false;
        _rememberTimer.Tick += (_, _) => Remember();
    }

    /// <summary>Moves the window to its saved place, then starts following it.</summary>
    public void Restore()
    {
        var saved = _settings.Current.Window;
        var rect = new RectInt32(saved.X, saved.Y, saved.Width, saved.Height);

        // Center if there is no saved position, or if it is on a monitor that is gone.
        bool center = saved.X == -1 || saved.Y == -1 ||
            DisplayArea.GetFromRect(rect, DisplayAreaFallback.None) is null;

        _window.Move(center
            ? new PointInt32(
                (Win32.GetSystemMetrics(Win32.SM_CXSCREEN) - rect.Width) / 2,
                (Win32.GetSystemMetrics(Win32.SM_CYSCREEN) - rect.Height) / 2)
            : new PointInt32(rect.X, rect.Y));

        // Resize after moving: crossing to a monitor with another DPI rescales the window.
        _window.Resize(new SizeInt32(rect.Width, rect.Height));

        _window.Changed += Window_Changed;
    }

    /// <summary>Call this when the window closes. Remembers a move or resize that just happened.</summary>
    public void Stop()
    {
        _window.Changed -= Window_Changed;

        if (_rememberTimer.IsRunning)
        {
            _rememberTimer.Stop();
            Remember();
        }
    }

    private void Window_Changed(AppWindow sender, AppWindowChangedEventArgs args)
    {
        if (!args.DidPositionChange && !args.DidSizeChange)
            return;

        _rememberTimer.Stop();
        _rememberTimer.Start();
    }

    private void Remember()
    {
        // Minimized windows report a position of -32000, and a maximized size
        // shouldn't replace the normal one.
        if (_window.Presenter is OverlappedPresenter { State: not OverlappedPresenterState.Restored })
            return;

        // Outer size, because that is what AppWindow.Resize expects.
        var position = _window.Position;
        var size = _window.Size;

        if (size.Width < 100 || size.Height < 100)
            return;

        _settings.Update(new SettingsPatch
        {
            Window = new WindowSettingsPatch
            {
                X = position.X,
                Y = position.Y,
                Width = size.Width,
                Height = size.Height
            }
        });
    }
}
