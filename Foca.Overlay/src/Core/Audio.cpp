#include "pch.h"
#include "Audio.h"

#define MINIAUDIO_IMPLEMENTATION
#include <miniaudio/miniaudio.h>


namespace Foca
{
    Audio::~Audio()
    {
        Shutdown();
    }

    bool Audio::Initialize()
    {
        if (ma_engine_init(nullptr, &engine_) != MA_SUCCESS)
            return false;

        initialized_ = true;
        return true;
    }

    bool Audio::LoadSound(
        const std::string& name,
        const std::filesystem::path& path)
    {
        if (!initialized_)
            return false;

        auto sound = std::make_unique<Sound>();

        ma_result result = ma_sound_init_from_file(
            &engine_,
            path.string().c_str(),
            MA_SOUND_FLAG_DECODE,
            nullptr,
            nullptr,
            &sound->sound
        );

        if (result != MA_SUCCESS)
            return false;

        sound->loaded = true;
        sounds_.emplace(name, std::move(sound));

        return true;
    }

    void Audio::Play(const std::string& name)
    {
        auto it = sounds_.find(name);

        if (it == sounds_.end())
            return;

        ma_sound_seek_to_pcm_frame(
            &it->second->sound, 0
        );

        ma_sound_start(&it->second->sound);
    }

    void Audio::SetVolume(float volume)
    {
        if (initialized_)
            ma_engine_set_volume(&engine_, volume);
    }

    void Audio::Shutdown()
    {
        for (auto& [name, sound] : sounds_)
        {
            if (sound->loaded)
                ma_sound_uninit(&sound->sound);
        }

        sounds_.clear();

        if (initialized_)
        {
            ma_engine_uninit(&engine_);
            initialized_ = false;
        }
    }
} // namespace Foca