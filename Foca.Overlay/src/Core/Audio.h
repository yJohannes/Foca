#pragma once

#include <string>
#include <memory>
#include <unordered_map>
#include <filesystem>

#include <miniaudio/miniaudio.h>


namespace Foca
{
    class Audio
    {
    public:
        Audio() = default;
        ~Audio();

        Audio(const Audio&) = delete;
        Audio& operator=(const Audio&) = delete;

        bool Initialize();
        void Shutdown();

        bool LoadSound(
            const std::string& name,
            const std::filesystem::path& path);

        void Play(const std::string& name);
        void SetVolume(float volume);

    private:
        ma_engine engine_{};
        bool initialized_ = false;

        struct Sound
        {
            ma_sound sound{};
            bool loaded = false;
        };

        std::unordered_map<std::string, std::unique_ptr<Sound>> sounds_;
    };

} // namespace Foca
