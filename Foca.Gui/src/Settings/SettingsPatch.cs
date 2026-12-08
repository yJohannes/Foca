using System;
using System.Text.Json;
using System.Text.Json.Serialization;

namespace Foca.Settings;


/// <summary>
/// Distinguishes "not in the patch" (null Optional) from "in the patch with
/// a null value" (new Optional(null)), which plain nullable types can't.
/// </summary>
[JsonConverter(typeof(OptionalConverterFactory))]
public readonly record struct Optional<T>(T Value);

public sealed class OptionalConverterFactory : JsonConverterFactory
{
    public override bool CanConvert(Type typeToConvert)
    {
        return typeToConvert.IsGenericType &&
               typeToConvert.GetGenericTypeDefinition() == typeof(Optional<>);
    }

    public override JsonConverter? CreateConverter(Type typeToConvert, JsonSerializerOptions options)
    {
        var valueType = typeToConvert.GetGenericArguments()[0];

        return (JsonConverter)Activator.CreateInstance(
            typeof(OptionalConverter<>).MakeGenericType(valueType))!;
    }
}

public sealed class OptionalConverter<T> : JsonConverter<Optional<T>>
{
    public override bool HandleNull => true;

    public override Optional<T> Read(
        ref Utf8JsonReader reader,
        Type typeToConvert,
        JsonSerializerOptions options)
    {
        return new Optional<T>(JsonSerializer.Deserialize<T>(ref reader, options)!);
    }

    public override void Write(
        Utf8JsonWriter writer,
        Optional<T> value,
        JsonSerializerOptions options)
    {
        if (value.Value is null)
            writer.WriteNullValue();
        else
            JsonSerializer.Serialize(writer, value.Value, options);
    }
}

public sealed class OverlaySettingsPatch
{
    public BackdropMaterial? BackdropMaterial { get; set; }

    public int? AcrylicOpacity { get; set; }
    public int? OverlayOpacity { get; set; }

    public Mode? Theme { get; set; }

    public string? DarkModeColor { get; set; }
    public string? LightModeColor { get; set; }

    public bool? ClickThrough { get; set; }
}

public sealed class HotkeySettingsPatch
{
    // null            = leave unchanged
    // Optional(null)  = remove the hotkey
    // Optional(hk)    = replace the hotkey
    public Optional<Hotkey?>? Quit { get; set; }
    public Optional<Hotkey?>? ToggleOverlay { get; set; }
    public Optional<Hotkey?>? ToggleClickThrough { get; set; }
}

public sealed class SystemSettingsPatch
{
    public HotkeySettingsPatch? Hotkeys { get; set; }

    public string? Language { get; set; }
    public Mode? Theme { get; set; }

    public bool? LaunchOnStartup { get; set; }
    public bool? AutoCheckForUpdates { get; set; }
    public bool? AutoUpdate { get; set; }
}

public sealed class WindowSettingsPatch
{
    public int? X { get; set; }
    public int? Y { get; set; }

    public int? Width { get; set; }
    public int? Height { get; set; }
}

public sealed class SettingsPatch
{
    public OverlaySettingsPatch? Overlay { get; set; }
    public SystemSettingsPatch? System { get; set; }
    public WindowSettingsPatch? Window { get; set; }
}
