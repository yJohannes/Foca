#pragma once

// Detection of the current Windows system theme. Kept separate from the
// backdrop/window code so the registry-reading logic can be tested, reused,
// or swapped out (e.g. for a live-updating theme watcher) independently.
namespace Foca::Theme::SystemTheme
{
    // Reads HKCU\...\Personalize\AppsUseLightTheme — the same signal
    // Explorer itself uses to decide dark vs. light mode.
    bool PrefersDarkMode();
}
