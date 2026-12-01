#include "ToneEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace homekara {
namespace {
constexpr size_t kBlock = 256;
double clampTone(int value) { return std::clamp(value, -6, 6); }
}

ToneEngine::ToneEngine(int sampleRate, int channels, int semitones)
    : channels_(channels), rampFrames_(sampleRate / 20),
      currentTone_(clampTone(semitones)), targetTone_(currentTone_),
      bypass_(currentTone_ == 0.0), scratch_(kBlock * std::clamp(channels, 1, 2)) {
    if (sampleRate < 8000 || sampleRate > 192000 || channels < 1 || channels > 2) {
        throw std::invalid_argument("Unsupported PCM format");
    }
    dsp_.setSampleRate(sampleRate);
    dsp_.setChannels(channels);
    dsp_.setTempo(1.0);
    dsp_.setRate(1.0);
    dsp_.setSetting(SETTING_USE_QUICKSEEK, 0);
    dsp_.setSetting(SETTING_USE_AA_FILTER, 1);
    dsp_.setSetting(SETTING_AA_FILTER_LENGTH, 64);
    dsp_.setPitchSemiTones(currentTone_);
}

void ToneEngine::setTone(int semitones) {
    targetTone_ = clampTone(semitones);
    // Keep one pipeline after the first change, including when returning to 0.
    // Switching to a dry path here would discard delayed audio.
    if (targetTone_ != 0.0) bypass_ = false;
}

void ToneEngine::put(const uint8_t* bytes, size_t size) {
    if (ended_) throw std::logic_error("PCM after end of stream");
    const size_t frameBytes = channels_ * sizeof(int16_t);
    // Decoder buffers are normally frame-aligned; retain split samples too.
    partial_.insert(partial_.end(), bytes, bytes + size);
    size_t offset = 0;
    int16_t block[kBlock * 2];
    while (partial_.size() - offset >= frameBytes) {
        const size_t frames = std::min(kBlock, (partial_.size() - offset) / frameBytes);
        std::memcpy(block, partial_.data() + offset, frames * frameBytes);
        process(block, frames);
        offset += frames * frameBytes;
    }
    partial_.erase(partial_.begin(), partial_.begin() + offset);
}

void ToneEngine::process(const int16_t* input, size_t frames) {
    inputFrames_ += frames;
    if (bypass_) {
        if (dryRead_ == dry_.size()) { dry_.clear(); dryRead_ = 0; }
        dry_.insert(dry_.end(), input, input + frames * channels_);
        return;
    }
    if (currentTone_ != targetTone_) {
        // 50 ms per semitone, bounded and independent of decoder buffer size.
        const double step = static_cast<double>(frames) / rampFrames_;
        currentTone_ += std::clamp(targetTone_ - currentTone_, -step, step);
        dsp_.setPitchSemiTones(currentTone_);
    }
    for (size_t i = 0; i < frames * channels_; ++i) {
        scratch_[i] = input[i] / 32768.0f;
    }
    dsp_.putSamples(scratch_.data(), static_cast<unsigned>(frames));
}

size_t ToneEngine::available() const {
    const auto ready = (dry_.size() - dryRead_) / channels_ + dsp_.numSamples();
    // Tempo is always unity. Never publish more PCM frames than were submitted.
    return std::min<size_t>(ready, std::max<int64_t>(0, inputFrames_ - outputFrames_));
}

size_t ToneEngine::receive(int16_t* output, size_t maxFrames) {
    size_t frames = std::min(maxFrames, available());
    const size_t dryFrames = std::min(frames, (dry_.size() - dryRead_) / channels_);
    if (dryFrames != 0) {
        std::memcpy(output, dry_.data() + dryRead_, dryFrames * channels_ * sizeof(int16_t));
        dryRead_ += dryFrames * channels_;
    }
    size_t done = dryFrames;
    while (done < frames) {
        size_t count = dsp_.receiveSamples(scratch_.data(),
            static_cast<unsigned>(std::min(kBlock, frames - done)));
        if (count == 0) break;
        for (size_t i = 0; i < count * channels_; ++i) {
            const float sample = std::clamp(scratch_[i] * 32768.0f, -32768.0f, 32767.0f);
            output[done * channels_ + i] = static_cast<int16_t>(std::lrint(sample));
        }
        done += count;
    }
    outputFrames_ += done;
    return done;
}

void ToneEngine::finish() {
    if (ended_) return;
    if (!partial_.empty()) throw std::invalid_argument("Incomplete PCM frame at EOS");
    ended_ = true;
    if (!bypass_) dsp_.flush();
}
}

