using Foca.Core;
using Foca.IPC;
using Foca.Models;
using Foca.Services;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Navigation;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Diagnostics;
using System.Linq;
using System.Threading.Tasks;
using Windows.ApplicationModel.DataTransfer;
using WinUI3Localizer;

namespace Foca.Pages;

public sealed partial class LayersPage : Page
{
    public ObservableCollection<LayerItem> Layers { get; } = new();

    private WindowItem? _dragWindow;
    private LayerItem? _dragSource;

    // Snapshot handling: the overlay is the source of truth.
    private int _applyVersion;
    private bool _hasPending;
    private LayerSnapshot? _pendingSnapshot;

    public LayersPage()
    {
        InitializeComponent();
    }

    // ------------------------------------------------------------------
    // Navigation / live state
    // ------------------------------------------------------------------

    protected override async void OnNavigatedTo(NavigationEventArgs e)
    {
        base.OnNavigatedTo(e);

        var state = ServiceLocator.LayerState;
        state.Changed += OnSnapshotChanged;

        await ApplySnapshotAsync(state.Current);
    }

    protected override void OnNavigatedFrom(NavigationEventArgs e)
    {
        base.OnNavigatedFrom(e);
        ServiceLocator.LayerState.Changed -= OnSnapshotChanged;
    }

    // Raised on a thread-pool thread.
    private void OnSnapshotChanged(LayerSnapshot? snapshot)
        => DispatcherQueue.TryEnqueue(async () => await ApplySnapshotAsync(snapshot));

    private async Task ApplySnapshotAsync(LayerSnapshot? snapshot)
    {
        Foca.Core.Log.Info($"LayersPage: applying {snapshot?.Layers.Count.ToString() ?? "null"} layers");

        // Never rebuild the list while the user is dragging; apply it when the drag ends.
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
            Layers.Clear();
            return;
        }

        // Reuse window items we already know (keeps icons, avoids reloading them).
        var known = new Dictionary<IntPtr, WindowItem>();
        foreach (var w in Layers.SelectMany(l => l.Windows))
            known.TryAdd(w.Hwnd, w);

        var built = new List<LayerItem>();
        foreach (var dto in snapshot.Layers)
        {
            var layer = new LayerItem
            {
                LayerId = dto.Id,
                IsFocused = dto.Id == snapshot.FocusedLayerId
            };

            foreach (long raw in dto.Windows)
            {
                var hwnd = new IntPtr(raw);

                if (!known.TryGetValue(hwnd, out var item))
                {
                    var info = await AppInfoService.GetAsync(hwnd);
                    if (info is null)
                    {
                        Foca.Core.Log.Info($"LayersPage: no app info for hwnd {raw}");
                        continue; // window is gone
                    }
                        

                    item = new WindowItem
                    {
                        Hwnd = hwnd,
                        AppName = info.AppName,
                        Title = info.WindowTitle,
                        Icon = info.Icon
                    };
                }
                layer.Windows.Add(item);
            }

            if (layer.Windows.Count > 0) built.Add(layer);
        }

        // A newer snapshot arrived while we were loading icons, or a drag started.
        if (version != _applyVersion) return;
        if (_dragWindow != null)
        {
            _pendingSnapshot = snapshot;
            _hasPending = true;
            return;
        }

        Layers.Clear();
        foreach (var l in built) Layers.Add(l);
        Renumber();
    }

    private void Renumber()
    {
        for (int i = 0; i < Layers.Count; i++) Layers[i].Number = i + 1;
    }

    private static async Task SendAsync(Task<bool> command)
    {
        if (!await command)
            Debug.WriteLine("LayersPage: the overlay did not accept the command.");
    }

    // ------------------------------------------------------------------
    // Drag source (window chips)
    // ------------------------------------------------------------------

    private void Chip_DragStarting(UIElement sender, DragStartingEventArgs args)
    {
        if (sender is FrameworkElement { Tag: WindowItem window })
        {
            _dragWindow = window;
            _dragSource = Layers.FirstOrDefault(l => l.Windows.Contains(window));
            args.Data.RequestedOperation = DataPackageOperation.Move;
            args.Data.SetText(window.Title);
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
        foreach (var l in Layers) l.IsDropTarget = false;
        NewLayerHighlight.Visibility = Visibility.Collapsed;

        if (_hasPending)
        {
            var snapshot = _pendingSnapshot;
            _pendingSnapshot = null;
            _hasPending = false;
            _ = ApplySnapshotAsync(snapshot);
        }
    }

    // ------------------------------------------------------------------
    // Drop target: existing layer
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
            && _dragSource is { } source
            && target != source)
        {
            long hwnd = window.Hwnd.ToInt64();
            uint layerId = target.LayerId;
            EndDrag();

            // The UI updates when the overlay publishes the new snapshot.
            await SendAsync(ServiceLocator.OverlayController.MoveWindowToLayerAsync(hwnd, layerId));
            return;
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Drop target: "new layer" zone
    // ------------------------------------------------------------------

    private bool CanDropOnNewLayer() => _dragWindow != null && _dragSource?.Windows.Count > 1;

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
            await SendAsync(ServiceLocator.OverlayController.MoveWindowToNewLayerAsync(hwnd));
            return;
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Split a layer into independent windows
    // ------------------------------------------------------------------

    private async void Split_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem layer })
            await SendAsync(ServiceLocator.OverlayController.BreakLayerAsync(layer.LayerId));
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

    public static string FocusedLabel => L("Focused", "Focused");
    public static string SplitLabel => L("Split", "Split");
    public static string SplitTooltip => L("SplitTooltip", "Put every window of this layer back into its own layer");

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