using System;
using Microsoft.UI.Xaml.Data;

namespace Foca.Views.Converters;

/// <summary>Binds an enum to a control that works with names, such as ToggleButtonRow.SelectedValue.</summary>
public sealed partial class EnumToStringConverter : IValueConverter
{
    public object? Convert(object value, Type targetType, object parameter, string language)
        => value.ToString();

    public object ConvertBack(object value, Type targetType, object parameter, string language)
        => Enum.Parse(targetType, (string)value);
}
