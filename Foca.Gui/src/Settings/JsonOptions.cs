using System.Text.Json;
using System.Text.Json.Serialization;

namespace Foca.Settings;

/// <summary>How settings are written to the file and sent to the overlay.</summary>
public static class JsonOptions
{
    public static readonly JsonSerializerOptions Options = new()
    {
        PropertyNamingPolicy = JsonNamingPolicy.SnakeCaseLower,
        DefaultIgnoreCondition = JsonIgnoreCondition.WhenWritingNull,
        WriteIndented = true,
        Converters =
        {
            new JsonStringEnumConverter(JsonNamingPolicy.SnakeCaseLower)
        }
    };
}
