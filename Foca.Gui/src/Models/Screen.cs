namespace Foca.Models;

/// <summary>A connected screen.</summary>
/// <param name="Id">The same each time the screen is connected. The overlay must find the same id.</param>
/// <param name="Name">The model, such as "DELL U2720Q", or null if it is unknown.</param>
public sealed record Screen(string Id, string? Name, bool IsBuiltIn, bool IsMain, int Width, int Height);
