#include "ToneEngine.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include <stdexcept>
#include <vector>

using homekara::ToneEngine;
constexpr double pi = 3.14159265358979323846;
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
std::vector<int16_t> signal(int rate, int channels, double seconds) {
    std::vector<int16_t> pcm(static_cast<size_t>(rate * seconds) * channels);
    for (size_t i = 0; i < pcm.size() / channels; ++i) {
        for (int ch = 0; ch < channels; ++ch) {
            pcm[i * channels + ch] = static_cast<int16_t>(12000 * std::sin(2 * pi * (ch ? 660 : 220) * i / rate));
        }
    }
    return pcm;
}
void drain(ToneEngine& engine, int channels, std::vector<int16_t>& out) {
    int16_t block[1024 * 2];
    while (engine.available()) {
        size_t n = engine.receive(block, 1024);
        require(n > 0, "Processor stalled with available frames");
        out.insert(out.end(), block, block + n * channels);
    }
}
std::vector<int16_t> render(const std::vector<int16_t>& in, int rate, int channels, int tone, bool dynamic = false) {
    ToneEngine engine(rate, channels, tone);
    const auto* bytes = reinterpret_cast<const uint8_t*>(in.data());
    const size_t length = in.size() * 2;
    std::vector<int16_t> out;
    // Odd chunk sizes exercise PCM frames split across decoder buffers.
    const size_t sizes[] = {1, 4093, 8192, 1203, 511, 4096};
    size_t index = 0;
    int lastStep = -1;
    for (size_t pos = 0; pos < length;) {
        if (dynamic) {
            int step = static_cast<int>(pos / (rate * channels * 2 / 4));
            if (step != lastStep) {
                const int tones[] = {0, 3, -3, 0, 6, -6, 1, -1, 0};
                engine.setTone(tones[step % 9]);
                lastStep = step;
            }
        }
        size_t n = std::min(sizes[index++ % 6], length - pos);
        engine.put(bytes + pos, n);
        pos += n;
        drain(engine, channels, out);
        require(out.size() <= in.size(), "Output ran ahead of the input timeline");
    }
    engine.finish();
    engine.finish(); // EOS is idempotent.
    drain(engine, channels, out);
    require(out.size() == in.size(), "Pitch shift changed track duration");
    return out;
}
double frequency(const std::vector<int16_t>& pcm, int rate, int channels, int ch) {
    // Ignore the initial/final time-stretcher windows.
    size_t start = rate / 4;
    size_t end = pcm.size() / channels - rate / 4;
    double first = -1, last = -1;
    size_t crossings = 0;
    for (size_t i = start + 1; i < end; ++i) {
        double a = pcm[(i - 1) * channels + ch];
        double b = pcm[i * channels + ch];
        if (a <= 0 && b > 0) {
            double location = i - 1 - a / (b - a);
            if (first < 0) first = location;
            last = location;
            ++crossings;
        }
    }
    require(crossings > 10, "Missing audio channel");
    return (crossings - 1) * rate / (last - first);
}
int main() {
    try {
        int cases = 0;
        for (int rate : {44100, 48000}) {
            for (int channels : {1, 2}) {
                auto input = signal(rate, channels, 1.5);
                for (int tone = -6; tone <= 6; ++tone) {
                    auto output = render(input, rate, channels, tone);
                    if (tone == 0) require(output == input, "Initial tone 0 must be bit-exact");
                    for (int ch = 0; ch < channels; ++ch) {
                        double expected = (ch ? 660 : 220) * std::pow(2.0, tone / 12.0);
                        double actual = frequency(output, rate, channels, ch);
                        require(std::abs(actual / expected - 1) < .015, "Wrong pitch or stereo crosstalk");
                    }
                    ++cases;
                }
                auto silence = std::vector<int16_t>(rate * channels);
                auto quiet = render(silence, rate, channels, 6);
                require(quiet == silence, "Silence generated noise");
                auto changing = render(signal(rate, channels, 8), rate, channels, 0, true);
                require(std::any_of(changing.begin(), changing.end(), [](auto x) { return x != 0; }), "Dynamic tone muted the stream");
                ++cases;
            }
        }
        // A seek/new stream must not leak previous samples.
        ToneEngine abandoned(48000, 2, 4);
        auto loud = signal(48000, 2, .05);
        abandoned.put(reinterpret_cast<const uint8_t*>(loud.data()), loud.size() * 2);
        auto silent = std::vector<int16_t>(48000 * 2);
        require(render(silent, 48000, 2, -4) == silent, "Previous stream leaked after seek");
        ToneEngine empty(48000, 2, 3);
        empty.finish();
        require(empty.available() == 0, "Empty EOS produced samples");
        // Very short clips must also drain completely.
        for (int n : {1, 5, 128, 1000}) {
            render(std::vector<int16_t>(n * 2, 0), 48000, 2, 3);
        }
        std::cout << "PASS: " << cases << " audio cases; all 13 pitches, mono/stereo, 44.1/48 kHz, "
                  << "exact duration, split frames, dynamic changes, silence, short clips and reset isolation\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "FAIL: " << e.what() << '\n';
        return 1;
    }
}

