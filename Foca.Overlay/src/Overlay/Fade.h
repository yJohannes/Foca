#pragma once

#include <algorithm>
#include <chrono>


namespace Foca::Overlay
{
    /// How visible something is while it fades in or out: 0 is hidden and 1 is fully visible.
    class Fade
    {
    public:
        using Clock = std::chrono::steady_clock;

        static constexpr std::chrono::milliseconds duration{ 100 }; // from hidden to fully visible

        /// Goes on from the current level, so it doesn't jump if the last fade hasn't ended.
        void Start(bool visible, Clock::time_point now)
        {
            from_ = GetLevel(now);
            to_ = visible ? 1.0 : 0.0;
            start_ = now;
        }

        void SkipToEnd() { from_ = to_; }

        double GetLevel(Clock::time_point now) const
        {
            const double change = std::chrono::duration<double>(now - start_) / duration;

            return to_ > from_
                ? std::clamp(from_ + change, from_, to_)
                : std::clamp(from_ - change, to_, from_);
        }

        bool HasEnded(Clock::time_point now) const { return GetLevel(now) == to_; }

    private:
        double from_ = 0.0;
        double to_ = 0.0;
        Clock::time_point start_{};
    };
}
