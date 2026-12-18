using System;
using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;
using Microsoft.UI.Xaml.Input;
using Microsoft.UI.Xaml.Navigation;
using Windows.ApplicationModel.DataTransfer;
using WinUI3Localizer;

using Foca.Models;
using Foca.Services;
using Foca.ViewModels;

namespace Foca.Views.Pages;

/// <summary>Picks the accent-filled card for the focused window.</summary>
public sealed partial class WindowChipTemplateSelector : DataTemplateSelector
{
    public DataTemplate? Normal { get; set; }
    public DataTemplate? Focused { get; set; }

    protected override DataTemplate SelectTemplateCore(object item)
        => (item is WindowItem { IsFocused: true } ? Focused : Normal)!;

    protected override DataTemplate SelectTemplateCore(object item, DependencyObject container)
        => SelectTemplateCore(item);
}

/// <summary>The part of the Layers page that needs the screen: drag and drop, hovering and scrolling.</summary>
public sealed partial class LayersPage : Page
{
    private readonly DispatcherTimer _titleTimer = new() { Interval = TimeSpan.FromSeconds(1) };

    public LayersViewModel ViewModel { get; } = new(
        ServiceLocator.UserLayers,
        ServiceLocator.OverlayController,
        new AppInfoService());

    public LayersPage()
    {
        InitializeComponent();
        _titleTimer.Tick += (_, _) => ViewModel.RefreshTitles();
    }

    protected override async void OnNavigatedTo(NavigationEventArgs e)
    {
        base.OnNavigatedTo(e);

        var state = ServiceLocator.LayerState;
        state.Changed += OnSnapshotChanged;
        _titleTimer.Start();

        await ViewModel.ApplySnapshotAsync(state.Current);
    }

    protected override void OnNavigatedFrom(NavigationEventArgs e)
    {
        base.OnNavigatedFrom(e);
        ServiceLocator.LayerState.Changed -= OnSnapshotChanged;
        _titleTimer.Stop();
    }

    // Raised on a background thread: hop to the UI thread.
    private void OnSnapshotChanged(LayerSnapshot? snapshot)
        => DispatcherQueue.TryEnqueue(async () => await ViewModel.ApplySnapshotAsync(snapshot));

    // ------------------------------------------------------------------
    // Drag source (window cards, in the pool and in layers)
    // ------------------------------------------------------------------

    private void Chip_DragStarting(UIElement sender, DragStartingEventArgs args)
    {
        if (sender is FrameworkElement { Tag: WindowItem window })
        {
            ViewModel.BeginDrag(window);
            args.Data.RequestedOperation = DataPackageOperation.Move;
            args.Data.SetText(window.AppName);
        }
        else
        {
            args.Cancel = true;
        }
    }

    private void Chip_DropCompleted(UIElement sender, DropCompletedEventArgs args) => ViewModel.EndDrag();

    /// <param name="caption">Shown next to the pointer if the window can be dropped here.</param>
    private static void ShowDropResult(DragEventArgs e, bool canDrop, string caption)
    {
        if (!canDrop)
        {
            e.AcceptedOperation = DataPackageOperation.None;
            return;
        }

        e.AcceptedOperation = DataPackageOperation.Move;
        e.DragUIOverride.Caption = caption;
        e.DragUIOverride.IsGlyphVisible = false;
    }

    // ------------------------------------------------------------------
    // Drop target: an existing layer
    // ------------------------------------------------------------------

    private static LayerItem LayerOf(object sender) => (LayerItem)((FrameworkElement)sender).Tag;

    private void Layer_DragEnter(object sender, DragEventArgs e)
    {
        var layer = LayerOf(sender);
        layer.IsDropTarget = ViewModel.CanDropOnLayer(layer);
    }

    private void Layer_DragOver(object sender, DragEventArgs e)
    {
        var layer = LayerOf(sender);
        ShowDropResult(e, ViewModel.CanDropOnLayer(layer),
            string.Format(L("MoveToLayer", "Move to {0}"), FormatLayerName(layer.Number)));
    }

    private void Layer_DragLeave(object sender, DragEventArgs e) => LayerOf(sender).IsDropTarget = false;

    private async void Layer_Drop(object sender, DragEventArgs e) => await ViewModel.DropOnLayerAsync(LayerOf(sender));

    // ------------------------------------------------------------------
    // Drop target: "new layer" zone
    // ------------------------------------------------------------------

    private void NewLayer_DragEnter(object sender, DragEventArgs e)
        => ViewModel.IsNewLayerDropTarget = ViewModel.CanDropOnNewLayer;

    private void NewLayer_DragOver(object sender, DragEventArgs e)
        => ShowDropResult(e, ViewModel.CanDropOnNewLayer, L("MoveToNewLayer", "Move to a new layer"));

    private void NewLayer_DragLeave(object sender, DragEventArgs e) => ViewModel.IsNewLayerDropTarget = false;

    private async void NewLayer_Drop(object sender, DragEventArgs e) => await ViewModel.DropOnNewLayerAsync();

    // ------------------------------------------------------------------
    // Drop target: the pool (take a window out of its layer)
    // ------------------------------------------------------------------

    private void Pool_DragEnter(object sender, DragEventArgs e)
        => ViewModel.IsPoolDropTarget = ViewModel.CanDropOnPool;

    private void Pool_DragOver(object sender, DragEventArgs e)
        => ShowDropResult(e, ViewModel.CanDropOnPool, L("RemoveFromLayer", "Take out of layer"));

    private void Pool_DragLeave(object sender, DragEventArgs e) => ViewModel.IsPoolDropTarget = false;

    private async void Pool_Drop(object sender, DragEventArgs e) => await ViewModel.DropOnPoolAsync();

    // ------------------------------------------------------------------
    // Layer hover + delete
    // ------------------------------------------------------------------

    private void Layer_PointerEntered(object sender, PointerRoutedEventArgs e) => LayerOf(sender).IsHovered = true;

    private void Layer_PointerExited(object sender, PointerRoutedEventArgs e) => LayerOf(sender).IsHovered = false;

    private async void DeleteLayer_Click(object sender, RoutedEventArgs e)
        => await ViewModel.DeleteLayerAsync(LayerOf(sender));

    // ------------------------------------------------------------------
    // Auto-scroll while dragging near the top/bottom edge
    // ------------------------------------------------------------------

    private void RootScrollViewer_DragOver(object sender, DragEventArgs e)
    {
        if (!ViewModel.IsDragging)
            return;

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
