#pragma once
// RotorMixer from YoriRitsuko/Aviation, see LICENSE-Aviation-MIT.txt.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace heli {

class RotorMixer {
public:
    static constexpr unsigned SampleRate = 44100;
    static constexpr unsigned Channels = 2;
    using Frame = std::array<std::int16_t, Channels>;

    struct Clip {
        const unsigned char* samples = nullptr;
        unsigned frames = 0;

        float Sample(unsigned frame, unsigned channel) const
        {
            std::int16_t sample;
            std::memcpy(&sample, samples + (frame * Channels + channel) * sizeof(sample), sizeof(sample));
            return sample;
        }
    };

    void Load(Clip start, Clip stop, Clip low, Clip high)
    {
        mStart = start;
        mStop = stop;
        mLow = low;
        mHigh = high;
        Reset();
    }

    void SetEngine(bool powered, float elapsed, float rpm, bool mainRotorBroken)
    {
        mRpm = mainRotorBroken ? 0.0f : rpm;
        mBroken = mainRotorBroken;
        if (mPowered == powered) return;

        mPowered = powered;
        mStopping = !powered;
        if (powered) {
            mStartFrame = TimelineFrame(mStart, elapsed);
        } else {
            mShutdownBed = mBedGain;
            mShutdownHigh = mHighBlend;
            mStopFrame = TimelineFrame(mStop, elapsed);
        }
    }

    void Cut()
    {
        mPowered = false;
        mStopping = false;
    }

    void Reset()
    {
        Cut();
        mStartFrame = mStart.frames;
        mStopFrame = mStop.frames;
        mLowFrame = mHighFrame = 0;
        mStartGain = mStopGain = mBedGain = mHighBlend = 0.0f;
        mShutdownBed = mShutdownHigh = 0.0f;
        mRpm = 0.0f;
        mBroken = false;
    }

    bool Active() const
    {
        return mPowered || mStopping || mStartGain > 0.0f || mStopGain > 0.0f || mBedGain > 0.0f;
    }

    void Render(Frame* output, unsigned frames)
    {
        constexpr unsigned shutdownOverlap = SampleRate * 55 / 100;
        for (unsigned frame = 0; frame < frames; ++frame) {
            if (mStopping && mStopFrame == mStop.frames) mStopping = false;
            const float idleArrival = StartupBed();
            const float shutdownTail = mStopping ? 1.0f - Ramp(mStopFrame, 0, shutdownOverlap) : 0.0f;
            const float bed = mPowered ? std::sqrt(idleArrival) * (mBroken ? .63f : 1.0f) :
                                        mShutdownBed * std::sqrt(shutdownTail);
            mBedGain = Follow(mBedGain, bed, .085f);
            const float shaftLoad = mPowered ? Smooth((mRpm - .50f) / .35f) * idleArrival : mShutdownHigh;
            mHighBlend = Follow(mHighBlend, shaftLoad, .16f);
            const float start = mPowered ? std::sqrt(1.0f - idleArrival) : 0.0f;
            mStartGain = Follow(mStartGain, start, mPowered ? .025f : .18f);
            mStopGain = Follow(mStopGain, mStopping ? 1.0f : 0.0f, mStopping ? .025f : .22f);

            const float startGain = mStartGain * OneShotEdge(mStart, mStartFrame);
            const float stopGain = mStopGain * OneShotEdge(mStop, mStopFrame);
            const float lowGain = mBedGain * std::sqrt(1.0f - mHighBlend);
            const float highGain = mBedGain * std::sqrt(mHighBlend);
            for (unsigned channel = 0; channel < Channels; ++channel) {
                float sample = SideOfLoop(mLow, mLowFrame, channel) * lowGain +
                               SideOfLoop(mHigh, mHighFrame, channel) * highGain;
                if (startGain > 0.0f) sample += mStart.Sample(mStartFrame, channel) * startGain;
                if (stopGain > 0.0f) sample += mStop.Sample(mStopFrame, channel) * stopGain;
                output[frame][channel] = static_cast<std::int16_t>(std::clamp(sample * .86f, -32768.0f, 32767.0f));
            }

            if (mStartFrame < mStart.frames) ++mStartFrame;
            if (mStopFrame < mStop.frames) ++mStopFrame;
            AdvanceLoop(mLow, mLowFrame);
            AdvanceLoop(mHigh, mHighFrame);
        }
    }

private:
    static unsigned TimelineFrame(Clip clip, float seconds)
    {
        return static_cast<unsigned>(std::clamp(seconds * SampleRate, 0.0f, static_cast<float>(clip.frames)));
    }

    static float Smooth(float value)
    {
        const float t = std::clamp(value, 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    static float Ramp(unsigned position, unsigned start, unsigned end)
    {
        if (position <= start) return 0.0f;
        if (position >= end) return 1.0f;
        return Smooth(static_cast<float>(position - start) / static_cast<float>(end - start));
    }

    static float Follow(float current, float target, float seconds)
    {
        const float step = 1.0f / (SampleRate * seconds);
        return current + std::clamp(target - current, -step, step);
    }

    float StartupBed() const
    {
        // The authored start clip reaches its final strong pulse around 2.9 s.
        // Bring in the idle recording as the start's quiet tail fades.
        return Ramp(mStartFrame, mStart.frames * 56 / 100, mStart.frames * 85 / 100);
    }

    static float OneShotEdge(Clip clip, unsigned position)
    {
        if (position >= clip.frames) return 0.0f;
        constexpr unsigned edge = SampleRate * 18 / 1000;
        return Ramp(position, 0, edge) * Ramp(clip.frames - position - 1, 0, edge);
    }

    static unsigned Seam(Clip clip)
    {
        return std::min(SampleRate * 60 / 1000, clip.frames / 3);
    }

    static float SideOfLoop(Clip clip, unsigned position, unsigned channel)
    {
        if (clip.frames == 0) return 0.0f;
        const unsigned seam = Seam(clip);
        const unsigned end = clip.frames - seam;
        const float tail = clip.Sample(position, channel);
        if (position < end) return tail;
        const float blend = Ramp(position - end, 0, seam);
        return tail + (clip.Sample(position - end, channel) - tail) * blend;
    }

    static void AdvanceLoop(Clip clip, unsigned& position)
    {
        if (++position >= clip.frames) position = Seam(clip);
    }

    Clip mStart, mStop, mLow, mHigh;
    unsigned mStartFrame = 0;
    unsigned mStopFrame = 0;
    unsigned mLowFrame = 0;
    unsigned mHighFrame = 0;
    float mRpm = 0.0f;
    float mStartGain = 0.0f;
    float mStopGain = 0.0f;
    float mBedGain = 0.0f;
    float mHighBlend = 0.0f;
    float mShutdownBed = 0.0f;
    float mShutdownHigh = 0.0f;
    bool mPowered = false;
    bool mStopping = false;
    bool mBroken = false;
};

} // namespace heli
