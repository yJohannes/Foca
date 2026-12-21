using System.Linq;
using System.Text.Json;
using System.Text.Json.Nodes;

namespace Foca.Settings;

/// <summary>
/// Applies a patch by merging its JSON into the settings, the same way the overlay reads it.
/// So a new setting needs no code here: a property in <see cref="AppSettings"/> and in the patch is enough.
/// </summary>
public static class SettingsSync
{
    /// <summary>Returns new settings with the patch applied. The settings given stay as they were.</summary>
    public static AppSettings Apply(AppSettings settings, SettingsPatch patch)
    {
        var merged = JsonSerializer.SerializeToNode(settings, JsonOptions.Options)!.AsObject();
        Merge(merged, JsonSerializer.SerializeToNode(patch, JsonOptions.Options)!.AsObject());

        return merged.Deserialize<AppSettings>(JsonOptions.Options)!;
    }

    // A patch leaves out what it doesn't change. Null is a value: it removes a hotkey.
    // A hotkey is written with all of its fields, so merging one replaces it as a whole.
    private static void Merge(JsonObject settings, JsonObject patch)
    {
        foreach (var (name, value) in patch.ToList())
        {
            if (value is JsonObject section && settings[name] is JsonObject existing)
                Merge(existing, section);
            else
                settings[name] = value?.DeepClone();
        }
    }
}
