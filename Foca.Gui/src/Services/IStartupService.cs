using System.Threading.Tasks;

namespace Foca.Services;

/// <param name="IsEnabled">True if the overlay starts when the user logs in.</param>
/// <param name="CanChange">False if the app isn't allowed to change it.</param>
public sealed record StartupState(bool IsEnabled, bool CanChange);

/// <summary>Launch on startup.</summary>
public interface IStartupService
{
    Task<StartupState> GetStateAsync();

    /// <summary>Returns the state afterwards, which can differ from the requested one.</summary>
    Task<StartupState> SetEnabledAsync(bool enable);
}
