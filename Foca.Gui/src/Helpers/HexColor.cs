using System;
using Windows.UI;

namespace Foca.Helpers;

/// <summary>Converts between colors and the #RRGGBB texts used in the settings.</summary>
public static class HexColor
{
    /// <summary>Accepts #RRGGBB and #AARRGGBB.</summary>
    public static Color Parse(string hex)
    {
        hex = hex.TrimStart('#');

        return hex.Length switch
        {
            6 => Color.FromArgb(255, ByteAt(hex, 0), ByteAt(hex, 2), ByteAt(hex, 4)),
            8 => Color.FromArgb(ByteAt(hex, 0), ByteAt(hex, 2), ByteAt(hex, 4), ByteAt(hex, 6)),
            _ => throw new FormatException("Color must be #RRGGBB or #AARRGGBB.")
        };
    }

    /// <summary>Returns #RRGGBB, without the alpha.</summary>
    public static string Format(Color color) => $"#{color.R:X2}{color.G:X2}{color.B:X2}";

    private static byte ByteAt(string hex, int index) => Convert.ToByte(hex.Substring(index, 2), 16);
}
