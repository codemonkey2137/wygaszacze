#pragma once
#include <windows.h>
#include <mmsystem.h>
#include <array>
#include <cstdint>

namespace mb {
class AudioSynth {
public:
    ~AudioSynth(){shutdown();}
    bool initialize();
    void shutdown();
    void triggerImpact(float impulse,float speed);
private:
    static constexpr int kBuffers=4,kSamples=2048,kRate=22050;
    HWAVEOUT out_{};
    std::array<std::array<int16_t,kSamples>,kBuffers> data_{};
    std::array<WAVEHDR,kBuffers> hdr_{};
    int cursor_{};
};
}
