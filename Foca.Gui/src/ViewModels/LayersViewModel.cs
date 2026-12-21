using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;
using System.Threading.Tasks;
using CommunityToolkit.Mvvm.ComponentModel;

using Foca.Core;
using Foca.Ipc;
using Foca.Models;
using Foca.Services;

namespace Foca.ViewModels;

/// <summary>
/// Shows the overlay's layers and lets the user change them by dragging windows.
/// A change is only sent to the overlay: the page updates when the new snapshot arrives.
/// Use it from the UI thread.
/// </summary>
public sealed partial class LayersViewModel : ObservableObject
{
    private readonly UserLayers _userLayers;
    private readonly ILayerCommands _commands;
    private readonly IAppInfoService _appInfo;

    private readonly Dictionary<IntPtr, WindowItem> _windows = [];
    private LayerSnapshot? _lastSnapshot;
    private int _applyVersion;

    // The snapshot that arrived during a drag, if any. Null is also a snapshot: "not connected".
    private bool _hasPending;
    private LayerSnapshot? _pendingSnapshot;

    private WindowItem? _dragWindow;
    private LayerItem? _dragSource;   // null when the window is dragged from the pool

    public LayersViewModel(UserLayers userLayers, ILayerCommands commands, IAppInfoService appInfo)
    {
        _userLayers = userLayers;
        _commands = commands;
        _appInfo = appInfo;
    }

    /// <summary>Running apps that are not part of a layer the user created.</summary>
    public ObservableCollection<WindowItem> Pool { get; } = [];

    /// <summary>Layers the user created, or that have several windows.</summary>
    public ObservableCollection<LayerItem> Layers { get; } = [];

    [ObservableProperty]
    private bool _isOffline;

    [ObservableProperty]
    private bool _isPoolEmpty;

    [ObservableProperty]
    private bool _hasNoLayers = true;

    [ObservableProperty]
    private bool _isPoolDropTarget;

    [ObservableProperty]
    private bool _isNewLayerDropTarget;

    // ------------------------------------------------------------------
    // Showing the overlay's state
    // ------------------------------------------------------------------

    /// <param name="snapshot">Null if the overlay isn't connected.</param>
    public async Task ApplySnapshotAsync(LayerSnapshot? snapshot)
    {
        if (PostponeWhileDragging(snapshot))
            return;

        int version = ++_applyVersion;
        _lastSnapshot = snapshot;
        IsOffline = snapshot is null;

        if (snapshot is null)
        {
            _windows.Clear();
            Pool.Clear();
            Layers.Clear();
            UpdateEmptyStates();
            return;
        }

        await LoadNewWindowsAsync(snapshot);

        // A newer snapshot superseded this one while the windows were loading, or a drag started.
        if (version != _applyVersion || PostponeWhileDragging(snapshot))
            return;

        var live = snapshot.Layers.SelectMany(layer => layer.Windows).Select(raw => new IntPtr(raw)).ToHashSet();
        foreach (var closed in _windows.Keys.Where(hwnd => !live.Contains(hwnd)).ToList())
            _windows.Remove(closed);

        BuildView(snapshot);
    }

    // Never rebuild while the user is dragging: the snapshot is applied when the drag ends.
    private bool PostponeWhileDragging(LayerSnapshot? snapshot)
    {
        if (!IsDragging)
            return false;

        _pendingSnapshot = snapshot;
        _hasPending = true;
        return true;
    }

    /// <summary>Makes sure there is a WindowItem (name, title, icon) for every window in the snapshot.</summary>
    private async Task LoadNewWindowsAsync(LayerSnapshot snapshot)
    {
        foreach (long raw in snapshot.Layers.SelectMany(layer => layer.Windows))
        {
            var hwnd = new IntPtr(raw);
            if (_windows.ContainsKey(hwnd))
                continue;

            var info = await _appInfo.GetAsync(hwnd);
            if (info is null)
            {
                Log.Debug($"LayersViewModel: no app info for hwnd {raw}");
                continue;
            }

            _windows[hwnd] = new WindowItem
            {
                Hwnd = hwnd,
                AppName = info.AppName,
                Title = info.WindowTitle,
                Icon = info.Icon,
                IsAdmin = info.IsAdmin
            };
        }
    }

    private void BuildView(LayerSnapshot snapshot)
    {
        foreach (var window in _windows.Values)
            window.IsFocused = snapshot.FocusedWindowHwnd != 0 && window.Hwnd.ToInt64() == snapshot.FocusedWindowHwnd;

        var pool = new List<WindowItem>();
        var layers = new List<LayerItem>();

        // Layers ordered by id: stable, does not jump around when focus changes.
        foreach (var dto in snapshot.Layers.OrderBy(layer => layer.Id))
        {
            var items = new List<WindowItem>();
            foreach (long raw in dto.Windows)
                if (_windows.TryGetValue(new IntPtr(raw), out var item))
                    items.Add(item);

            if (items.Count == 0)
                continue;

            // A layer is shown as a layer if it has several windows or the user created it.
            if (items.Count > 1 || _userLayers.Contains(dto.Id))
            {
                var layer = Layers.FirstOrDefault(l => l.LayerId == dto.Id) ?? new LayerItem { LayerId = dto.Id };
                layer.Number = layers.Count + 1;
                items.Sort(CompareWindows);
                Synchronize(layer.Windows, items);
                layers.Add(layer);
            }
            else
            {
                pool.AddRange(items);
            }
        }

        pool.Sort(CompareWindows);

        Synchronize(Pool, pool);
        Synchronize(Layers, layers);
        UpdateEmptyStates();
    }

    /// <summary>
    /// Makes the list equal to the wanted one by changing only what differs, so the
    /// other cards stay as they are on the screen.
    /// </summary>
    private static void Synchronize<T>(ObservableCollection<T> list, IReadOnlyList<T> wanted)
    {
        for (int i = list.Count - 1; i >= 0; i--)
            if (!wanted.Contains(list[i]))
                list.RemoveAt(i);

        for (int i = 0; i < wanted.Count; i++)
        {
            int current = list.IndexOf(wanted[i]);

            if (current < 0)
                list.Insert(i, wanted[i]);
            else if (current != i)
                list.Move(current, i);
        }
    }

    // App name, then window handle: titles change constantly (browser tabs), handles never do.
    private static int CompareWindows(WindowItem a, WindowItem b)
    {
        int c = string.Compare(a.AppName, b.AppName, StringComparison.CurrentCultureIgnoreCase);
        return c != 0 ? c : a.Hwnd.ToInt64().CompareTo(b.Hwnd.ToInt64());
    }

    private void UpdateEmptyStates()
    {
        IsPoolEmpty = Pool.Count == 0;
        HasNoLayers = Layers.Count == 0;
    }

    /// <summary>Shows the last snapshot again, after the user layers changed.</summary>
    private Task ReapplyAsync()
        => _lastSnapshot is null ? Task.CompletedTask : ApplySnapshotAsync(_lastSnapshot);

    /// <summary>The overlay doesn't report title changes (browser tabs, documents), so call this regularly.</summary>
    public void RefreshTitles()
    {
        foreach (var window in _windows.Values)
        {
            string title = _appInfo.GetTitle(window.Hwnd);

            // Empty while a window is closing: keep the last title until it is removed.
            if (title.Length > 0)
                window.Title = title;
        }
    }

    // ------------------------------------------------------------------
    // Dragging a window
    // ------------------------------------------------------------------

    public bool IsDragging => _dragWindow is not null;

    public void BeginDrag(WindowItem window)
    {
        _dragWindow = window;
        _dragSource = Layers.FirstOrDefault(layer => layer.Windows.Contains(window));
    }

    /// <summary>Call this when a drag ends in any way. Calling it again is harmless.</summary>
    public void EndDrag()
    {
        _dragWindow = null;
        _dragSource = null;

        foreach (var layer in Layers)
        {
            layer.IsDropTarget = false;
            layer.IsHovered = false;
        }
        IsNewLayerDropTarget = false;
        IsPoolDropTarget = false;

        if (_hasPending)
        {
            var snapshot = _pendingSnapshot;
            _pendingSnapshot = null;
            _hasPending = false;
            _ = ApplySnapshotAsync(snapshot);
        }
    }

    // The overlay can't move the windows of a program that runs as administrator, so a layer
    // with one couldn't come forward together. They can still be taken out of a layer.
    public bool CanDropOnLayer(LayerItem target)
        => IsDragging && _dragSource != target && !_dragWindow!.IsAdmin && !target.Windows.Any(w => w.IsAdmin);

    // From the pool, or out of a layer that has other windows. A window that already
    // sits alone in its own layer would change nothing.
    public bool CanDropOnNewLayer
        => IsDragging && !_dragWindow!.IsAdmin && (_dragSource is null || _dragSource.Windows.Count > 1);

    /// <summary>Only a window that is in a layer can be taken out of it.</summary>
    public bool CanDropOnPool => IsDragging && _dragSource is not null;

    public async Task DropOnLayerAsync(LayerItem target)
    {
        bool canDrop = CanDropOnLayer(target);
        var window = _dragWindow;
        EndDrag();

        if (canDrop && window is not null)
            await SendAsync(_commands.MoveWindowToLayerAsync(window.Hwnd.ToInt64(), target.LayerId));
    }

    public async Task DropOnNewLayerAsync()
    {
        bool canDrop = CanDropOnNewLayer;
        var window = _dragWindow;
        EndDrag();

        if (!canDrop || window is null)
            return;

        if (await _commands.MoveWindowToNewLayerAsync(window.Hwnd.ToInt64()) is uint id)
        {
            _userLayers.Add(id);
            await ReapplyAsync();
        }
    }

    public async Task DropOnPoolAsync()
    {
        var window = _dragWindow;
        var source = _dragSource;
        EndDrag();

        if (window is null || source is null)
            return;

        if (source.Windows.Count == 1)
        {
            // Already alone in the overlay: just stop showing it as a layer.
            _userLayers.Remove(source.LayerId);
            await ReapplyAsync();
        }
        else
        {
            // Split it out. The new layer isn't added to the user layers, so the window lands in the pool.
            await _commands.MoveWindowToNewLayerAsync(window.Hwnd.ToInt64());
        }
    }

    // ------------------------------------------------------------------
    // Deleting a layer
    // ------------------------------------------------------------------

    /// <summary>Moves the windows of the layer back to the pool.</summary>
    public async Task DeleteLayerAsync(LayerItem layer)
    {
        _userLayers.Remove(layer.LayerId);

        if (layer.Windows.Count > 1)
            await SendAsync(_commands.BreakLayerAsync(layer.LayerId));
        else
            await ReapplyAsync();   // already alone in the overlay
    }

    private static async Task SendAsync(Task<bool> command)
    {
        if (!await command)
            Log.Warning("LayersViewModel: the overlay did not accept the command.");
    }
}
