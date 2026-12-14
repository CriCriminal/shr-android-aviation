#pragma once
#include "rotorwave.hpp"
#include <AL/al.h>
#include <AL/alc.h>
#include <string>

class Vehicle;

namespace aviation {
// One non-positional cockpit stream. All calls run on the game thread.
class RotorAudio {
    using Mixer = heli::RotorMixer;
    Mixer mixer;
    RotorWave waves[4];
    ALuint source = 0;
    ALuint buffers[4]{};
    ALCcontext* context = nullptr;
    bool paused = false;

    bool Queue(ALuint buffer)
    {
        if (!mixer.Active()) return true;
        Mixer::Frame samples[1024];
        mixer.Render(samples, 1024);
        alBufferData(buffer, AL_FORMAT_STEREO16, samples, sizeof(samples), Mixer::SampleRate);
        alSourceQueueBuffers(source, 1, &buffer);
        return alGetError() == AL_NO_ERROR;
    }

public:
    const Vehicle* owner = nullptr;

    void Cut()
    {
        mixer.Cut();
        if (context && context == alcGetCurrentContext()) {
            if (source) {
                alSourceStop(source);
                alDeleteSources(1, &source);
            }
            if (buffers[0]) alDeleteBuffers(4, buffers);
        }
        source = 0;
        for (auto& id : buffers) id = 0;
        for (auto& wave : waves) wave = RotorWave{};
        context = nullptr;
        owner = nullptr;
        paused = false;
    }

    bool Start(const Vehicle* vehicle, const char* root)
    {
        Cut();
        if (!root || !*root || !alcGetCurrentContext()) return false;
        const char* names[] = {"EngineStart", "EngineStop", "LowRPM", "HighRPM"};
        for (int i = 0; i < 4; ++i) {
            const auto path = std::string(root) + "/aviation/audio/cHeli_" + names[i] + ".wav";
            if (!waves[i].Load(path.c_str())) {
                Cut();
                return false;
            }
        }
        context = alcGetCurrentContext();
        alGetError();
        alGenSources(1, &source);
        if (alGetError() != AL_NO_ERROR) { Cut(); return false; }
        alGenBuffers(4, buffers);
        if (alGetError() != AL_NO_ERROR) { Cut(); return false; }
        mixer.Load(waves[0].Clip(), waves[1].Clip(), waves[2].Clip(), waves[3].Clip());
        owner = vehicle;
        return true;
    }

    void SetEngine(bool running, float elapsed, float rpm, bool broken)
    {
        mixer.SetEngine(running, elapsed, rpm, broken);
    }

    void Service(bool pause, float volume)
    {
        if (!owner) return;
        if (alcGetCurrentContext() != context) { Cut(); return; }
        if (pause) {
            if (!paused) alSourcePause(source);
            paused = true;
            return;
        }
        paused = false;
        alGetError();
        alSourcef(source, AL_GAIN, std::clamp(volume, 0.f, 1.f));
        ALint processed = 0, queued = 0, status = 0;
        alGetSourcei(source, AL_BUFFERS_PROCESSED, &processed);
        alGetSourcei(source, AL_BUFFERS_QUEUED, &queued);
        if (alGetError() != AL_NO_ERROR) { Cut(); return; }
        if (!queued) {
            for (auto id : buffers)
                if (!Queue(id)) { Cut(); return; }
        }
        while (processed-- > 0) {
            ALuint id = 0;
            alSourceUnqueueBuffers(source, 1, &id);
            if (alGetError() != AL_NO_ERROR || !Queue(id)) { Cut(); return; }
        }
        alGetSourcei(source, AL_BUFFERS_QUEUED, &queued);
        if (!queued) { Cut(); return; }
        alGetSourcei(source, AL_SOURCE_STATE, &status);
        if (status != AL_PLAYING) alSourcePlay(source);
        if (alGetError() != AL_NO_ERROR) Cut();
    }
};
}
