namespace Foca.Models;

/// <summary>A library that Foca contains.</summary>
/// <param name="Version">"" if it is unknown.</param>
/// <param name="License">The name of the license, such as "MIT License".</param>
/// <param name="Website">null if the notices have no address for it.</param>
/// <param name="LicenseText">The copyright and the license, also of the code inside the library.</param>
public sealed record Library(string Name, string Version, string License, string? Website, string LicenseText);
