using System;
using System.Collections.Generic;
using System.Linq;
using System.Threading.Tasks;
using Foca.Ipc;
using Foca.Services;
using Foca.ViewModels;
using Xunit;

namespace Foca.Gui.Tests;

public class LayersViewModelTests
{
    // Window handles.
    private const long Word = 1, Edge = 2, Excel = 3, Paint = 4;

    private readonly FakeOverlay _overlay = new();
    private readonly UserLayers _userLayers = new();
    private readonly LayersViewModel _viewModel;
    private long _rev;

    public LayersViewModelTests() => _viewModel = CreatePage();

    private LayersViewModel CreatePage() => new(_userLayers, _overlay, _overlay);

    private LayerSnapshot Snapshot(params (uint Id, long[] Windows)[] layers)
        => new(++_rev, FocusedWindowHwnd: 0, FocusedLayerId: null,
            layers.Select(layer => new LayerDto(layer.Id, layer.Windows)).ToList());

    /// <summary>What happens when the overlay publishes a snapshot while the page is open.</summary>
    private Task Publish(params (uint Id, long[] Windows)[] layers) => Publish(Snapshot(layers));

    private Task Publish(LayerSnapshot? snapshot)
    {
        _userLayers.Update(snapshot);
        return _viewModel.ApplySnapshotAsync(snapshot);
    }

    /// <summary>The page as text, such as "Edge, Word | 1: Excel + Paint".</summary>
    private static string View(LayersViewModel viewModel)
        => string.Join(", ", viewModel.Pool.Select(w => w.AppName)) + " | "
         + string.Join("; ", viewModel.Layers.Select(l => $"{l.Number}: {string.Join(" + ", l.Windows.Select(w => w.AppName))}"));

    private string View() => View(_viewModel);

    private void Drag(string app) => _viewModel.BeginDrag(
        _viewModel.Pool.Concat(_viewModel.Layers.SelectMany(l => l.Windows)).Single(w => w.AppName == app));

    /// <summary>Creates a layer with one window, the way the user does it.</summary>
    private async Task CreateLayer(string app, uint id)
    {
        _overlay.NewLayerId = id;
        Drag(app);
        await _viewModel.DropOnNewLayerAsync();
        _overlay.Commands.Clear();
    }

    // ---------- Showing the state ----------

    [Fact]
    public async Task Single_windows_are_in_the_pool_and_groups_are_layers()
    {
        await Publish((9, [Paint, Excel]), (1, [Word]), (2, [Edge]), (3, []));

        Assert.Equal("Edge, Word | 1: Excel + Paint", View());
        Assert.False(_viewModel.IsPoolEmpty);
        Assert.False(_viewModel.HasNoLayers);
        Assert.Equal(2, _viewModel.Layers[0].WindowCount);
    }

    [Fact]
    public async Task Windows_of_admin_programs_are_marked()
    {
        _overlay.Admins.Add(Edge);
        await Publish((1, [Word]), (2, [Edge]));

        Assert.True(_viewModel.Pool.Single(w => w.AppName == "Edge").IsAdmin);
        Assert.False(_viewModel.Pool.Single(w => w.AppName == "Word").IsAdmin);
    }

    [Fact]
    public async Task Admin_windows_cannot_join_a_layer_or_have_others_join_theirs()
    {
        _overlay.Admins.Add(Edge);
        await Publish((1, [Word]), (2, [Edge]), (3, [Excel, Paint]));
        var layer = _viewModel.Layers.Single();

        Drag("Edge");
        Assert.False(_viewModel.CanDropOnLayer(layer));
        Assert.False(_viewModel.CanDropOnNewLayer);
        _viewModel.EndDrag();

        Drag("Word");
        Assert.True(_viewModel.CanDropOnLayer(layer));
        _viewModel.EndDrag();
    }

    [Fact]
    public async Task An_admin_window_already_in_a_layer_can_be_taken_out_but_nothing_added()
    {
        _overlay.Admins.Add(Edge);
        await Publish((1, [Word]), (3, [Edge, Paint]));
        var layer = _viewModel.Layers.Single();

        Drag("Word");
        Assert.False(_viewModel.CanDropOnLayer(layer));
        _viewModel.EndDrag();

        Drag("Edge");
        Assert.True(_viewModel.CanDropOnPool);
        _viewModel.EndDrag();
    }

    [Fact]
    public async Task Layers_keep_the_order_of_their_ids()
    {
        await Publish((5, [Word, Edge]), (2, [Excel, Paint]));

        Assert.Equal(" | 1: Excel + Paint; 2: Edge + Word", View());
        Assert.True(_viewModel.IsPoolEmpty);
    }

    [Fact]
    public async Task Focused_window_is_marked()
    {
        var snapshot = Snapshot((1, [Word]), (2, [Edge]));

        await Publish(snapshot with { FocusedWindowHwnd = Edge });
        Assert.Equal(["Edge"], _viewModel.Pool.Where(w => w.IsFocused).Select(w => w.AppName));

        await Publish(snapshot with { FocusedWindowHwnd = Word });
        Assert.Equal(["Word"], _viewModel.Pool.Where(w => w.IsFocused).Select(w => w.AppName));
    }

    [Fact]
    public async Task Windows_without_app_info_are_left_out()
    {
        await Publish((1, [Word]), (2, [999]));

        Assert.Equal("Word | ", View());
    }

    [Fact]
    public async Task Offline_empties_the_page_and_reconnecting_fills_it()
    {
        await Publish((1, [Word]));
        await Publish(snapshot: null);

        Assert.True(_viewModel.IsOffline);
        Assert.True(_viewModel.IsPoolEmpty);
        Assert.Equal(" | ", View());

        await Publish((1, [Word]));

        Assert.False(_viewModel.IsOffline);
        Assert.Equal("Word | ", View());
    }

    [Fact]
    public async Task Newer_snapshot_wins_over_one_that_is_still_loading()
    {
        var slow = new TaskCompletionSource();
        _overlay.BeforeInfo = slow.Task;
        var first = Publish((1, [Word]), (2, [Edge]));
        _overlay.BeforeInfo = Task.CompletedTask;

        await Publish((2, [Edge]));
        slow.SetResult();
        await first;

        Assert.Equal("Edge | ", View());
    }

    [Fact]
    public async Task Titles_are_refreshed_but_not_blanked()
    {
        await Publish((1, [Word]));
        var window = _viewModel.Pool[0];

        _overlay.Title = "Letter";
        _viewModel.RefreshTitles();
        Assert.Equal("Letter", window.Title);

        _overlay.Title = "";
        _viewModel.RefreshTitles();
        Assert.Equal("Letter", window.Title);
    }

    // ---------- Changing only what differs ----------

    [Fact]
    public async Task Focus_change_leaves_the_lists_alone()
    {
        var snapshot = Snapshot((1, [Word]), (2, [Edge]), (3, [Excel, Paint]));
        await Publish(snapshot with { FocusedWindowHwnd = Edge });

        int changes = 0;
        _viewModel.Pool.CollectionChanged += (_, _) => changes++;
        _viewModel.Layers.CollectionChanged += (_, _) => changes++;
        _viewModel.Layers[0].Windows.CollectionChanged += (_, _) => changes++;
        await Publish(snapshot with { FocusedWindowHwnd = Paint });

        Assert.Equal(0, changes);
        Assert.True(_viewModel.Layers[0].Windows.Single(w => w.AppName == "Paint").IsFocused);
    }

    [Fact]
    public async Task Moving_a_window_keeps_the_other_cards()
    {
        await Publish((1, [Word]), (2, [Edge]), (3, [Excel, Paint]));
        var layer = _viewModel.Layers[0];
        var edge = _viewModel.Pool[0];
        var (excel, paint) = (layer.Windows[0], layer.Windows[1]);

        var changes = new List<string>();
        _viewModel.Pool.CollectionChanged += (_, e) => changes.Add($"pool {e.Action}");
        layer.Windows.CollectionChanged += (_, e) => changes.Add($"layer {e.Action} at {e.NewStartingIndex}");
        await Publish((2, [Edge]), (3, [Excel, Paint, Word]));

        Assert.Equal(["layer Add at 2", "pool Remove"], changes);
        Assert.Same(layer, Assert.Single(_viewModel.Layers));
        Assert.Same(edge, Assert.Single(_viewModel.Pool));
        Assert.Same(excel, layer.Windows[0]);
        Assert.Same(paint, layer.Windows[1]);
        Assert.Equal(3, layer.WindowCount);
    }

    // Updating step by step must end up the same as opening the page fresh.
    [Fact]
    public async Task Many_random_updates_give_the_same_page_as_opening_it()
    {
        var random = new Random(1);

        for (int round = 0; round < 500; round++)
        {
            var layers = new[] { Word, Edge, Excel, Paint }
                .Where(_ => random.Next(5) > 0)
                .GroupBy(_ => (uint)random.Next(4))
                .Select(group => (group.Key, group.ToArray()))
                .ToArray();

            if (random.Next(3) == 0) _userLayers.Add((uint)random.Next(4));
            var snapshot = Snapshot(layers);
            await Publish(snapshot);

            var fresh = CreatePage();
            await fresh.ApplySnapshotAsync(snapshot);

            Assert.Equal(View(fresh), View());
            Assert.Equal(fresh.IsPoolEmpty, _viewModel.IsPoolEmpty);
            Assert.Equal(fresh.HasNoLayers, _viewModel.HasNoLayers);
        }
    }

    // ---------- Dragging ----------

    [Fact]
    public async Task Window_from_the_pool_can_go_to_any_layer()
    {
        await Publish((1, [Word]), (2, [Excel, Paint]));
        Assert.False(_viewModel.CanDropOnNewLayer); // nothing is being dragged
        Drag("Word");

        Assert.True(_viewModel.CanDropOnLayer(_viewModel.Layers[0]));
        Assert.True(_viewModel.CanDropOnNewLayer);
        Assert.False(_viewModel.CanDropOnPool);

        await _viewModel.DropOnLayerAsync(_viewModel.Layers[0]);

        Assert.Equal(["move 1 to 2"], _overlay.Commands);
        Assert.False(_viewModel.IsDragging);
    }

    [Fact]
    public async Task Window_cannot_be_dropped_on_its_own_layer()
    {
        await Publish((2, [Excel, Paint]));
        Drag("Excel");

        Assert.False(_viewModel.CanDropOnLayer(_viewModel.Layers[0]));
        Assert.True(_viewModel.CanDropOnNewLayer);
        Assert.True(_viewModel.CanDropOnPool);

        await _viewModel.DropOnLayerAsync(_viewModel.Layers[0]);

        Assert.Empty(_overlay.Commands);
        Assert.False(_viewModel.IsDragging);
    }

    // The answer and the new snapshot can arrive in either order.
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task New_layer_stays_a_layer_with_one_window(bool snapshotFirst)
    {
        await Publish((1, [Word]), (2, [Excel, Paint]));
        _overlay.NewLayerId = 3;
        _overlay.BeforeAnswer = () => snapshotFirst ? Publish((1, [Word]), (2, [Paint]), (3, [Excel])) : Task.CompletedTask;

        Drag("Excel");
        await _viewModel.DropOnNewLayerAsync();
        if (!snapshotFirst)
            await Publish((1, [Word]), (2, [Paint]), (3, [Excel]));

        Assert.Equal(["new layer for 3"], _overlay.Commands);
        Assert.Equal("Paint, Word | 1: Excel", View());
    }

    [Fact]
    public async Task Window_alone_in_its_layer_goes_back_to_the_pool_without_a_command()
    {
        await Publish((1, [Word]));
        await CreateLayer("Word", id: 1);
        Assert.Equal(" | 1: Word", View());

        Drag("Word");
        Assert.False(_viewModel.CanDropOnNewLayer);
        await _viewModel.DropOnPoolAsync();

        Assert.Equal("Word | ", View());
        Assert.Empty(_overlay.Commands);
    }

    [Fact]
    public async Task Window_taken_out_of_a_group_lands_in_the_pool()
    {
        await Publish((1, [Word, Edge, Excel]));
        _overlay.NewLayerId = 2;
        Drag("Word");
        await _viewModel.DropOnPoolAsync();
        await Publish((1, [Edge, Excel]), (2, [Word]));

        Assert.Equal(["new layer for 1"], _overlay.Commands);
        Assert.Equal("Word | 1: Edge + Excel", View());
    }

    [Fact]
    public async Task Updates_wait_until_the_drag_ends()
    {
        await Publish((1, [Word]), (2, [Edge, Excel]));
        Drag("Word");
        _viewModel.IsNewLayerDropTarget = true;
        _viewModel.Layers[0].IsDropTarget = true;

        await Publish((1, [Word]), (3, [Paint]));
        Assert.Equal("Word | 1: Edge + Excel", View());

        _viewModel.EndDrag();
        Assert.Equal("Paint, Word | ", View());
        Assert.False(_viewModel.IsNewLayerDropTarget);

        Drag("Word");
        await Publish(snapshot: null);
        Assert.False(_viewModel.IsOffline);
        _viewModel.EndDrag();
        Assert.True(_viewModel.IsOffline);
    }

    // ---------- Deleting ----------

    [Fact]
    public async Task Deleting_a_group_breaks_it_up()
    {
        await Publish((2, [Excel, Paint]));
        await _viewModel.DeleteLayerAsync(_viewModel.Layers[0]);
        await Publish((2, [Excel]), (3, [Paint]));

        Assert.Equal(["break 2"], _overlay.Commands);
        Assert.Equal("Excel, Paint | ", View());
    }

    [Fact]
    public async Task Deleting_a_layer_with_one_window_needs_no_command()
    {
        await Publish((1, [Word]));
        await CreateLayer("Word", id: 1);
        await _viewModel.DeleteLayerAsync(_viewModel.Layers[0]);

        Assert.Equal("Word | ", View());
        Assert.Empty(_overlay.Commands);
    }

    // ---------- Remembering the user's layers ----------

    [Fact]
    public async Task Layer_is_remembered_when_the_page_is_opened_again()
    {
        var snapshot = Snapshot((1, [Word]));
        await Publish(snapshot);
        await CreateLayer("Word", id: 1);

        var reopened = CreatePage();
        await reopened.ApplySnapshotAsync(snapshot);

        Assert.Equal(" | 1: Word", View(reopened));
    }

    // The overlay gives the id of a removed layer to the next new one, and starts over when it restarts.
    [Theory]
    [InlineData(true)]
    [InlineData(false)]
    public async Task Reused_id_is_not_mistaken_for_a_layer_the_user_created(bool overlayRestarts)
    {
        await Publish((1, [Word]));
        await CreateLayer("Word", id: 1);

        // While the page is closed: the layer goes away, then another window gets its id.
        _userLayers.Update(overlayRestarts ? null : Snapshot((2, [Edge])));
        var later = Snapshot((1, [Paint]), (2, [Edge]));
        _userLayers.Update(later);

        var reopened = CreatePage();
        await reopened.ApplySnapshotAsync(later);

        Assert.Equal("Edge, Paint | ", View(reopened));
    }

    private sealed class FakeOverlay : ILayerCommands, IAppInfoService
    {
        private static readonly Dictionary<long, string> Names = new()
        {
            [Word] = "Word", [Edge] = "Edge", [Excel] = "Excel", [Paint] = "Paint"
        };

        public List<string> Commands { get; } = [];
        public uint? NewLayerId { get; set; }
        public Func<Task> BeforeAnswer { get; set; } = () => Task.CompletedTask;
        public Task BeforeInfo { get; set; } = Task.CompletedTask;
        public string Title { get; set; } = "Title";
        public HashSet<long> Admins { get; } = [];

        public Task<bool> MoveWindowToLayerAsync(long hwnd, uint layerId)
        {
            Commands.Add($"move {hwnd} to {layerId}");
            return Task.FromResult(true);
        }

        public async Task<uint?> MoveWindowToNewLayerAsync(long hwnd)
        {
            Commands.Add($"new layer for {hwnd}");
            await BeforeAnswer();
            return NewLayerId;
        }

        public Task<bool> BreakLayerAsync(uint layerId)
        {
            Commands.Add($"break {layerId}");
            return Task.FromResult(true);
        }

        public async Task<WindowAppInfo?> GetAsync(IntPtr hwnd)
        {
            await BeforeInfo;
            return Names.TryGetValue(hwnd.ToInt64(), out var name)
                ? new WindowAppInfo(hwnd, 0, "", name, Title, Icon: null, IsAdmin: Admins.Contains(hwnd.ToInt64()))
                : null;
        }

        public string GetTitle(IntPtr hwnd) => Title;
    }
}
