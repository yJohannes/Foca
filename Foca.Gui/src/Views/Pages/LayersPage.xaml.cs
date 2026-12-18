using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Diagnostics;
using System.Linq;
using System.Threading.Tasks;
using Foca.Core;
using Foca.Ipc;
using Foca.Models;
using Foca.Services;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Navigation;
using Windows.ApplicationModel.DataTransfer;
using WinUI3Localizer;

namespace Foca.Views.Pages;

/// <summary>Picks the accent-filled card for the focused window.</summary>
public sealed class WindowChipTemplateSelector : DataTemplateSelector
{
    public DataTemplate? Normal { get; set; }
    public DataTemplate? Focused { get; set; }

    protected override DataTemplate SelectTemplateCore(object item)
        => (item is WindowItem { IsFocused: true } ? Focused : Normal)!;

    protected override DataTemplate SelectTemplateCore(object item, DependencyObject container)
        => SelectTemplateCore(item);
}

public sealed partial class LayersPage : Page
{
    /// <summary>Running apps that are not part of a layer you created.</summary>
    public ObservableCollection<WindowItem> Pool { get; } = new();

    /// <summary>Layers you created (or that have several windows).</summary>
    public ObservableCollection<LayerItem> Layers { get; } = new();

    // Layers the user created in this GUI: layer id -> snapshot rev when it was created.
    // Static so it survives navigating away from the page (the page is recreated each time).
    private static readonly Dictionary<uint, long> UserLayers = new();

    private readonly Dictionary<IntPtr, WindowItem> _windows = new();
    private LayerSnapshot? _lastSnapshot;
    private string _lastSignature = "";

    private int _applyVersion;
    private bool _hasPending;
    private LayerSnapshot? _pendingSnapshot;

    private WindowItem? _dragWindow;
    private LayerItem? _dragSource;   // null when the window is dragged from the pool

    // The overlay doesn't report title changes (browser tabs, documents), so poll while the page is open.
    private readonly DispatcherTimer _titleTimer = new() { Interval = TimeSpan.FromSeconds(1) };

    public LayersPage()
    {
        InitializeComponent();
        _titleTimer.Tick += (_, _) => RefreshTitles();
    }

    // ------------------------------------------------------------------
    // Navigation / live state
    // ------------------------------------------------------------------

    protected override async void OnNavigatedTo(NavigationEventArgs e)
    {
        base.OnNavigatedTo(e);

        var state = ServiceLocator.LayerState;
        state.Changed += OnSnapshotChanged;
        _titleTimer.Start();

        await ApplySnapshotAsync(state.Current);
    }

    protected override void OnNavigatedFrom(NavigationEventArgs e)
    {
        base.OnNavigatedFrom(e);
        ServiceLocator.LayerState.Changed -= OnSnapshotChanged;
        _titleTimer.Stop();
    }

    private void RefreshTitles()
    {
        foreach (var window in _windows.Values)
        {
            string title = AppInfoService.GetTitle(window.Hwnd);

            // Empty while a window is closing: keep the last title until it is removed.
            if (title.Length > 0)
                window.Title = title;
        }
    }

    // Raised on a background thread: hop to the UI thread.
    private void OnSnapshotChanged(LayerSnapshot? snapshot)
        => DispatcherQueue.TryEnqueue(async () => await ApplySnapshotAsync(snapshot));

    private async Task ApplySnapshotAsync(LayerSnapshot? snapshot)
    {
        // Never rebuild while the user is dragging; apply it when the drag ends.
        if (_dragWindow != null)
        {
            _pendingSnapshot = snapshot;
            _hasPending = true;
            return;
        }

        int version = ++_applyVersion;
        OfflineBar.IsOpen = snapshot is null;

        if (snapshot is null)
        {
            _lastSnapshot = null;
            _lastSignature = "";
            UserLayers.Clear();
            _windows.Clear();
            Pool.Clear();
            Layers.Clear();
            UpdateEmptyStates();
            return;
        }

        _lastSnapshot = snapshot;
        PruneUserLayers(snapshot);

        // Make sure there is a WindowItem (name, title, icon) for every window in the snapshot.
        var live = new HashSet<IntPtr>();
        foreach (var dto in snapshot.Layers)
        {
            foreach (long raw in dto.Windows)
            {
                var hwnd = new IntPtr(raw);
                live.Add(hwnd);
                if (_windows.ContainsKey(hwnd)) continue;

                var info = await AppInfoService.GetAsync(hwnd);
                if (info is null)
                {
                    Debug.WriteLine($"LayersPage: no app info for hwnd {raw}");
                    continue;
                }

                _windows[hwnd] = new WindowItem
                {
                    Hwnd = hwnd,
                    AppName = info.AppName,
                    Title = info.WindowTitle,
                    Icon = info.Icon
                };
            }
        }

        // A newer snapshot superseded this one while we were loading, or a drag started.
        if (version != _applyVersion) return;
        if (_dragWindow != null)
        {
            _pendingSnapshot = snapshot;
            _hasPending = true;
            return;
        }

        foreach (var stale in _windows.Keys.Where(k => !live.Contains(k)).ToList())
            _windows.Remove(stale);

        BuildView(snapshot);
    }

    /// <summary>Forget user layers that no longer exist in the overlay.</summary>
    private static void PruneUserLayers(LayerSnapshot snapshot)
    {
        var present = snapshot.Layers.Select(l => l.Id).ToHashSet();

        foreach (var (id, addedAtRev) in UserLayers.ToList())
        {
            // Same rev = the snapshot from before the layer was created: keep waiting for it.
            if (!present.Contains(id) && snapshot.Rev != addedAtRev)
                UserLayers.Remove(id);
        }
    }

    private void BuildView(LayerSnapshot snapshot)
    {
        foreach (var w in _windows.Values)
            w.IsFocused = snapshot.FocusedWindowHwnd != 0 && w.Hwnd.ToInt64() == snapshot.FocusedWindowHwnd;

        var pool = new List<WindowItem>();
        var layers = new List<LayerItem>();

        // Layers ordered by id: stable, does not jump around when focus changes.
        foreach (var dto in snapshot.Layers.OrderBy(l => l.Id))
        {
            var items = new List<WindowItem>();
            foreach (long raw in dto.Windows)
                if (_windows.TryGetValue(new IntPtr(raw), out var item))
                    items.Add(item);

            if (items.Count == 0) continue;

            // A layer is shown as a layer if it has several windows or the user created it.
            if (items.Count > 1 || UserLayers.ContainsKey(dto.Id))
            {
                items.Sort(CompareWindows);
                var layer = new LayerItem { LayerId = dto.Id };
                foreach (var w in items) layer.Windows.Add(w);
                layers.Add(layer);
            }
            else
            {
                pool.AddRange(items);
            }
        }

        pool.Sort(CompareWindows);

        // Skip the rebuild if nothing visible changed.
        string signature =
            string.Join(";", pool.Select(w => w.Hwnd)) + "|" +
            string.Join(";", layers.Select(l => $"{l.LayerId}:{string.Join(",", l.Windows.Select(w => w.Hwnd))}")) + "|" +
            snapshot.FocusedWindowHwnd;

        if (signature == _lastSignature) return;
        _lastSignature = signature;

        Pool.Clear();
        foreach (var w in pool) Pool.Add(w);

        Layers.Clear();
        foreach (var l in layers) Layers.Add(l);
        for (int i = 0; i < Layers.Count; i++) Layers[i].Number = i + 1;

        UpdateEmptyStates();
    }

    // App name, then window handle: titles change constantly (browser tabs), handles never do.
    private static int CompareWindows(WindowItem a, WindowItem b)
    {
        int c = string.Compare(a.AppName, b.AppName, StringComparison.CurrentCultureIgnoreCase);
        return c != 0 ? c : a.Hwnd.ToInt64().CompareTo(b.Hwnd.ToInt64());
    }

    private void UpdateEmptyStates()
    {
        PoolEmptyText.Visibility = Pool.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
        NoLayersText.Visibility = Layers.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
    }

    /// <summary>Re-run the last snapshot through the view logic (after UserLayers changed).</summary>
    private async Task ReapplyAsync()
    {
        if (_lastSnapshot != null)
            await ApplySnapshotAsync(_lastSnapshot);
    }

    private static async Task SendAsync(Task<bool> command)
    {
        if (!await command)
            Debug.WriteLine("LayersPage: the overlay did not accept the command.");
    }

    // ------------------------------------------------------------------
    // Drag source (window cards, in the pool and in layers)
    // ------------------------------------------------------------------

    private void Chip_DragStarting(UIElement sender, DragStartingEventArgs args)
    {
        if (sender is FrameworkElement { Tag: WindowItem window })
        {
            _dragWindow = window;
            _dragSource = Layers.FirstOrDefault(l => l.Windows.Contains(window));
            args.Data.RequestedOperation = DataPackageOperation.Move;
            args.Data.SetText(window.AppName);
        }
        else
        {
            args.Cancel = true;
        }
    }

    private void Chip_DropCompleted(UIElement sender, DropCompletedEventArgs args) => EndDrag();

    private void EndDrag()
    {
        _dragWindow = null;
        _dragSource = null;

        foreach (var l in Layers)
        {
            l.IsDropTarget = false;
            l.IsHovered = false;
        }
        NewLayerHighlight.Visibility = Visibility.Collapsed;
        PoolHighlight.Visibility = Visibility.Collapsed;

        if (_hasPending)
        {
            var snapshot = _pendingSnapshot;
            _pendingSnapshot = null;
            _hasPending = false;
            _ = ApplySnapshotAsync(snapshot);
        }
    }

    // ------------------------------------------------------------------
    // Drop target: an existing layer
    // ------------------------------------------------------------------

    private bool CanDropOn(LayerItem target) => _dragWindow != null && _dragSource != target;

    private void Layer_DragEnter(object sender, DragEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem t } && CanDropOn(t)) t.IsDropTarget = true;
    }

    private void Layer_DragOver(object sender, DragEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem t } && CanDropOn(t))
        {
            e.AcceptedOperation = DataPackageOperation.Move;
            e.DragUIOverride.Caption = string.Format(L("MoveToLayer", "Move to {0}"), FormatLayerName(t.Number));
            e.DragUIOverride.IsGlyphVisible = false;
        }
        else
        {
            e.AcceptedOperation = DataPackageOperation.None;
        }
    }

    private void Layer_DragLeave(object sender, DragEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem t }) t.IsDropTarget = false;
    }

    private async void Layer_Drop(object sender, DragEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem target }
            && _dragWindow is { } window
            && _dragSource != target)
        {
            long hwnd = window.Hwnd.ToInt64();
            uint layerId = target.LayerId;
            EndDrag();

            // The view updates when the overlay publishes the new snapshot.
            await SendAsync(ServiceLocator.OverlayController.MoveWindowToLayerAsync(hwnd, layerId));
            return;
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Drop target: "new layer" zone
    // ------------------------------------------------------------------

    // From the pool, or out of a layer that has other windows. A window that already
    // sits alone in its own layer would change nothing.
    private bool CanDropOnNewLayer()
        => _dragWindow != null && (_dragSource == null || _dragSource.Windows.Count > 1);

    private void NewLayer_DragEnter(object sender, DragEventArgs e)
    {
        if (CanDropOnNewLayer()) NewLayerHighlight.Visibility = Visibility.Visible;
    }

    private void NewLayer_DragOver(object sender, DragEventArgs e)
    {
        if (CanDropOnNewLayer())
        {
            e.AcceptedOperation = DataPackageOperation.Move;
            e.DragUIOverride.Caption = L("MoveToNewLayer", "Move to a new layer");
            e.DragUIOverride.IsGlyphVisible = false;
        }
        else
        {
            e.AcceptedOperation = DataPackageOperation.None;
        }
    }

    private void NewLayer_DragLeave(object sender, DragEventArgs e)
        => NewLayerHighlight.Visibility = Visibility.Collapsed;

    private async void NewLayer_Drop(object sender, DragEventArgs e)
    {
        if (CanDropOnNewLayer() && _dragWindow is { } window)
        {
            long hwnd = window.Hwnd.ToInt64();
            EndDrag();

            // The overlay answers with the id of the layer the window is in now.
            uint? layerId = await ServiceLocator.OverlayController.MoveWindowToNewLayerAsync(hwnd);
            if (layerId is uint id)
            {
                // Remember it as a layer the user created, so it shows up even with a single window.
                UserLayers[id] = _lastSnapshot?.Rev ?? 0;
                await ReapplyAsync();
            }
            return;
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Drop target: the pool (take a window out of its layer)
    // ------------------------------------------------------------------

    private bool CanDropOnPool() => _dragWindow != null && _dragSource != null;

    private void Pool_DragEnter(object sender, DragEventArgs e)
    {
        if (CanDropOnPool()) PoolHighlight.Visibility = Visibility.Visible;
    }

    private void Pool_DragOver(object sender, DragEventArgs e)
    {
        if (CanDropOnPool())
        {
            e.AcceptedOperation = DataPackageOperation.Move;
            e.DragUIOverride.Caption = L("RemoveFromLayer", "Take out of layer");
            e.DragUIOverride.IsGlyphVisible = false;
        }
        else
        {
            e.AcceptedOperation = DataPackageOperation.None;
        }
    }

    private void Pool_DragLeave(object sender, DragEventArgs e)
        => PoolHighlight.Visibility = Visibility.Collapsed;

    private async void Pool_Drop(object sender, DragEventArgs e)
    {
        if (CanDropOnPool() && _dragWindow is { } window && _dragSource is { } source)
        {
            long hwnd = window.Hwnd.ToInt64();
            uint sourceId = source.LayerId;
            bool aloneInLayer = source.Windows.Count == 1;
            EndDrag();

            if (aloneInLayer)
            {
                // Already its own layer in the overlay: just stop showing it as a layer.
                UserLayers.Remove(sourceId);
                await ReapplyAsync();
            }
            else
            {
                // Split it out; the new single-window layer is not tracked, so it lands in the pool.
                await ServiceLocator.OverlayController.MoveWindowToNewLayerAsync(hwnd);
            }
            return;
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Layer hover + delete
    // ------------------------------------------------------------------

    private void Layer_PointerEntered(object sender, PointerRoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem l }) l.IsHovered = true;
    }

    private void Layer_PointerExited(object sender, PointerRoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem l }) l.IsHovered = false;
    }

    private async void DeleteLayer_Click(object sender, RoutedEventArgs e)
    {
        if (sender is not FrameworkElement { Tag: LayerItem layer }) return;

        uint id = layer.LayerId;
        bool hasSeveralWindows = layer.Windows.Count > 1;

        UserLayers.Remove(id);   // stop showing it as a layer

        if (hasSeveralWindows)
            await SendAsync(ServiceLocator.OverlayController.BreakLayerAsync(id));   // the next snapshot moves its windows to the pool
        else
            await ReapplyAsync();                                                    // already alone: just back to the pool
    }

    // ------------------------------------------------------------------
    // Auto-scroll while dragging near the top/bottom edge
    // ------------------------------------------------------------------

    private void RootScrollViewer_DragOver(object sender, DragEventArgs e)
    {
        if (_dragWindow == null) return;

        const double edge = 70;
        const double maxStep = 28;

        double y = e.GetPosition(RootScrollViewer).Y;
        double height = RootScrollViewer.ActualHeight;
        double step = 0;

        if (y < edge) step = -maxStep * (edge - y) / edge;
        else if (y > height - edge) step = maxStep * (y - (height - edge)) / edge;

        if (step != 0)
            RootScrollViewer.ChangeView(null, RootScrollViewer.VerticalOffset + step, null, true);
    }

    // ------------------------------------------------------------------
    // Text helpers (used by x:Bind in the XAML templates)
    // ------------------------------------------------------------------

    public static string FormatLayerName(int number)
        => string.Format(L("LayerName", "Layer {0}"), number);

    public static string FormatWindowCount(int count)
        => count == 1
            ? L("WindowCountOne", "1 window")
            : string.Format(L("WindowCountMany", "{0} windows"), count);

    public static string DeleteTooltip => L("DeleteLayer", "Delete layer");

    private static string L(string key, string fallback)
    {
        try
        {
            var s = Localizer.Get().GetLocalizedString($"/LayersPage/{key}");
            return string.IsNullOrEmpty(s) ? fallback : s;
        }
        catch { return fallback; }
    }
}
