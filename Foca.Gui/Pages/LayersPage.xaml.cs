using Foca.Models;
using Foca.Services;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Navigation;
using System;
using System.Collections.Generic;
using System.Collections.ObjectModel;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading.Tasks;
using System.Xml.Linq;
using Windows.ApplicationModel.DataTransfer;
using WinUI3Localizer;

namespace Foca.Pages;

public sealed partial class LayersPage : Page
{
    public ObservableCollection<LayerItem> Layers { get; } = new();

    private WindowItem? _dragWindow;
    private LayerItem? _dragSource;
    private IntPtr _focusedHwnd;

    public LayersPage()
    {
        InitializeComponent();
    }

    // ------------------------------------------------------------------
    // Navigation / loading
    // ------------------------------------------------------------------

    protected override async void OnNavigatedTo(NavigationEventArgs e)
    {
        base.OnNavigatedTo(e);
        await LoadLayersAsync();

        // PLACEHOLDER: keep the view live while the page is open, e.g.
        // LayerService.LayersChanged += OnLayersChanged;
        // LayerService.FocusedLayerChanged += OnFocusChanged;
    }

    protected override void OnNavigatedFrom(NavigationEventArgs e)
    {
        base.OnNavigatedFrom(e);
        // PLACEHOLDER: unsubscribe from the events above.
    }

    // Marshal to the UI thread, then call this from your layering system's events.
    private async void OnLayersChanged() => await LoadLayersAsync();

    private async Task LoadLayersAsync()
    {
        _focusedHwnd = LayerService_GetFocusedWindow();
        var snapshot = LayerService_GetLayers();

        var loaded = new List<LayerItem>();
        foreach (var hwnds in snapshot)
        {
            var layer = new LayerItem(); // layer.LayerId = <id from your layering system>;
            foreach (var hwnd in hwnds)
            {
                var info = await AppInfoService.GetAsync(hwnd);
                if (info is null) continue;

                layer.Windows.Add(new WindowItem
                {
                    Hwnd = hwnd,
                    AppName = info.AppName,
                    Title = info.WindowTitle,
                    Icon = info.Icon
                });
            }
            if (layer.Windows.Count > 0) loaded.Add(layer);
        }

        Layers.Clear();
        foreach (var l in loaded) Layers.Add(l);
        Renumber();
        RefreshFocus();
    }

    private void Renumber()
    {
        for (int i = 0; i < Layers.Count; i++) Layers[i].Number = i + 1;
    }

    private void RefreshFocus()
    {
        foreach (var layer in Layers)
            layer.IsFocused = layer.Windows.Any(w => w.Hwnd == _focusedHwnd);
    }

    private void RemoveIfEmpty(LayerItem? layer)
    {
        if (layer is { Windows.Count: 0 }) Layers.Remove(layer);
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
            args.Data.SetText(window.Title); // required so the drag has a payload; we use the fields above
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

    private void Layer_Drop(object sender, DragEventArgs e)
    {
        if (sender is FrameworkElement { Tag: LayerItem target }
            && _dragWindow is { } window
            && _dragSource is { } source
            && target != source)
        {
            source.Windows.Remove(window);
            target.Windows.Add(window);

            // PLACEHOLDER: tell the layering system.
            LayerService_MoveWindowToLayer(window.Hwnd, target);

            RemoveIfEmpty(source);
            Renumber();
            RefreshFocus();
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Drop target: "new layer" zone
    // ------------------------------------------------------------------

    // Moving the only window of a layer into a new layer would change nothing.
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

    private void NewLayer_Drop(object sender, DragEventArgs e)
    {
        if (CanDropOnNewLayer() && _dragWindow is { } window && _dragSource is { } source)
        {
            var newLayer = new LayerItem();
            source.Windows.Remove(window);
            newLayer.Windows.Add(window);
            Layers.Add(newLayer);

            // PLACEHOLDER: tell the layering system (and store the id it returns in newLayer.LayerId).
            LayerService_MoveWindowToNewLayer(window.Hwnd);

            Renumber();
            RefreshFocus();
        }
        EndDrag();
    }

    // ------------------------------------------------------------------
    // Split a layer into independent windows
    // ------------------------------------------------------------------

    private void Split_Click(object sender, RoutedEventArgs e)
    {
        if (sender is not FrameworkElement { Tag: LayerItem layer }) return;

        int index = Layers.IndexOf(layer);
        if (index < 0) return;

        // PLACEHOLDER: tell the layering system.
        LayerService_BreakLayer(layer);

        Layers.RemoveAt(index);
        foreach (var window in layer.Windows.ToList())
        {
            var single = new LayerItem();
            single.Windows.Add(window);
            Layers.Insert(index++, single);
        }

        Renumber();
        RefreshFocus();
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

    // ==================================================================
    // PLACEHOLDERS: replace with calls into your layering system
    // ==================================================================

    /// <summary>Return every layer as a list of window handles, in display order.</summary>
    private static IReadOnlyList<IReadOnlyList<IntPtr>> LayerService_GetLayers()
    {
        // TODO: return your real layers, e.g. LayerManager.Instance.GetLayers().
        // Demo only: show the current foreground window as a single layer.
        return new[] { new[] { GetForegroundWindow() } };
    }

    /// <summary>Return the window that currently has focus (its layer is shown as "Focused").</summary>
    private static IntPtr LayerService_GetFocusedWindow()
    {
        // TODO: return the focused window as tracked by your layering system.
        return GetForegroundWindow();
    }

    private static void LayerService_MoveWindowToLayer(IntPtr hwnd, LayerItem targetLayer)
    {
        // TODO: LayerManager.Instance.MoveWindow(hwnd, targetLayer.LayerId);
    }

    private static void LayerService_MoveWindowToNewLayer(IntPtr hwnd)
    {
        // TODO: LayerManager.Instance.MoveWindowToNewLayer(hwnd);
    }

    private static void LayerService_BreakLayer(LayerItem layer)
    {
        // TODO: LayerManager.Instance.BreakLayer(layer.LayerId);
    }

    [DllImport("user32.dll")]
    private static extern IntPtr GetForegroundWindow();
}