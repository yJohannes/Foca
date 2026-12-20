using Microsoft.UI.Xaml;
using Microsoft.UI.Xaml.Controls;

namespace Foca.Views.Controls;

/// <summary>Shows a shortcut as keyboard keys next to each other.</summary>
public sealed partial class KeyCaps : StackPanel
{
    public KeyCaps()
    {
        Orientation = Orientation.Horizontal;
        Spacing = 4;
        VerticalAlignment = VerticalAlignment.Center;
    }

    public void Show(params string[] keys)
    {
        Children.Clear();

        foreach (string key in keys)
        {
            Children.Add(new Border
            {
                Style = (Style)Application.Current.Resources["FocaKeyCapStyle"],
                Child = new TextBlock { Text = key, FontSize = 12, HorizontalAlignment = HorizontalAlignment.Center }
            });
        }
    }
}
