#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "SoundTouch.h"

namespace homekara {

// All methods belong to ExoPlayer's playback thread, including destruction.
class ToneEngine {
public:
    ToneEngine(int sampleRate, int channels, int semitones);
    void setTone(int semitones);
    void put(const uint8_t* bytes, size_t size);
    size_t available() const;
    size_t receive(int16_t* output, size_t maxFrames);
    void finish();

private:
    void process(const int16_t* input, size_t frames);
    int channels_;
    int rampFrames_;
    double currentTone_;
    double targetTone_;
    bool bypass_;
    bool ended_ = false;
    int64_t inputFrames_ = 0;
    int64_t outputFrames_ = 0;
    soundtouch::SoundTouch dsp_;
    std::vector<float> scratch_;
    std::vector<int16_t> dry_;
    size_t dryRead_ = 0;
    std::vector<uint8_t> partial_;
};
}

