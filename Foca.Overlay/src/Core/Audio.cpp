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
        if (ma_engine_init(nullptr, &engine) != MA_SUCCESS)
            return false;

        initialized = true;
        return true;
    }

    bool Audio::LoadSound(
        const std::string& name,
        const std::filesystem::path& path)
    {
        if (!initialized)
            return false;

        auto sound = std::make_unique<Sound>();

        ma_result result = ma_sound_init_from_file(
            &engine,
            path.string().c_str(),
            MA_SOUND_FLAG_DECODE,
            nullptr,
            nullptr,
            &sound->sound
        );

        if (result != MA_SUCCESS)
            return false;

        sound->loaded = true;
        sounds.emplace(name, std::move(sound));

        return true;
    }

    void Audio::Play(const std::string& name)
    {
        auto it = sounds.find(name);

        if (it == sounds.end())
            return;

        ma_sound_seek_to_pcm_frame(
            &it->second->sound, 0
        );

        ma_sound_start(&it->second->sound);
    }

    void Audio::SetVolume(float volume)
    {
        if (initialized)
            ma_engine_set_volume(&engine, volume);
    }

    void Audio::Shutdown()
    {
        for (auto& [name, sound] : sounds)
        {
            if (sound->loaded)
                ma_sound_uninit(&sound->sound);
        }

        sounds.clear();

        if (initialized)
        {
            ma_engine_uninit(&engine);
            initialized = false;
        }
    }
} // namespace Foca