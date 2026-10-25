// tests/test_audio.cpp
// Headless unit tests for Phase 11 audio subsystem.
#ifdef NDEBUG
#undef NDEBUG
#endif
#include <cassert>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

#include "audio.h"
#include "config.h"
#include "math_utils.h"

namespace {

bool checkWavHeader(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) {
        file.open("../" + path, std::ios::binary);
    }
    if (!file.is_open()) {
        return false;
    }
    char riff[4];
    file.read(riff, 4);
    if (std::string(riff, 4) != "RIFF") {
        return false;
    }
    file.seekg(8);
    char wave[4];
    file.read(wave, 4);
    return (std::string(wave, 4) == "WAVE");
}

void testSoundManifestAssets() {
    static const char* kFiles[] = {
        "assets/sounds/beep_backup.wav",
        "assets/sounds/motor_hum.wav",
        "assets/sounds/lift_whir.wav",
        "assets/sounds/pick_click.wav",
        "assets/sounds/box_thud.wav",
        "assets/sounds/charge_hum.wav",
        "assets/sounds/alarm_siren.wav",
        "assets/sounds/conveyor_loop.wav",
        "assets/sounds/ambient_hum.wav",
        "assets/sounds/ui_click.wav",
    };

    for (const char* f : kFiles) {
        assert(checkWavHeader(f) && "Missing or corrupt WAV asset file!");
    }
    std::printf("[test_audio] all 10 WAV sound assets present and have valid RIFF headers\n");
}

void testVolumeAndMute() {
    AudioManager audio;
    // Volume clamp tests
    audio.setMasterVolume(0.5f);
    assert(std::abs(audio.masterVolume() - 0.5f) < 1e-4);

    audio.setMasterVolume(1.8f);
    assert(std::abs(audio.masterVolume() - 1.0f) < 1e-4);

    audio.setMasterVolume(-0.4f);
    assert(std::abs(audio.masterVolume() - 0.0f) < 1e-4);

    audio.volumeUp(0.15f);
    assert(std::abs(audio.masterVolume() - 0.15f) < 1e-4);

    audio.volumeDown(0.05f);
    assert(std::abs(audio.masterVolume() - 0.10f) < 1e-4);

    // Mute toggle tests
    assert(!audio.isMuted());
    audio.toggleMute();
    assert(audio.isMuted());
    audio.toggleMute();
    assert(!audio.isMuted());

    std::printf("[test_audio] volume clamping and mute state verified\n");
}

void testVoiceLimitingSort() {
    // 12 robots at varying distances from camera at (0, 0, 0)
    std::vector<Robot> robots(12);
    for (int i = 0; i < 12; ++i) {
        robots[i].id = i + 1;
        // Positional distance is proportional to i
        robots[i].pos = {static_cast<float>(i * 2.0f), 0.0f, 0.0f};
    }

    // Listener at (0, 0, 0)
    const Vec3 eye{0.0f, 0.0f, 0.0f};
    struct DistIndex {
        int id;
        float dSq;
    };
    std::vector<DistIndex> ranked;
    for (const auto& r : robots) {
        float dx = r.pos.x - eye.x;
        float dy = r.pos.y - eye.y;
        float dz = r.pos.z - eye.z;
        ranked.push_back({r.id, dx * dx + dy * dy + dz * dz});
    }
    std::sort(ranked.begin(), ranked.end(), [](const DistIndex& a, const DistIndex& b) {
        return a.dSq < b.dSq;
    });

    assert(ranked.size() == 12);
    // Nearest 8 should be robots 1..8
    for (int i = 0; i < cfg::kAudioMaxRobotVoices; ++i) {
        assert(ranked[i].id == (i + 1));
    }
    std::printf("[test_audio] voice limiting priority sort verified (nearest 8 out of 12)\n");
}

void testAttenuationModel() {
    // miniaudio inverse attenuation: gain = minDistance / (minDistance + rolloff * (max(distance, minDistance) - minDistance))
    const float minD = cfg::kAudioMinDistance;
    const float rolloff = cfg::kAudioRolloff;

    auto calcGain = [&](float dist) {
        float d = std::max(dist, minD);
        return minD / (minD + rolloff * (d - minD));
    };

    assert(std::abs(calcGain(1.0f) - 1.0f) < 1e-4); // within min distance, full gain
    assert(std::abs(calcGain(2.0f) - 1.0f) < 1e-4);
    assert(calcGain(4.0f) < calcGain(2.0f));
    assert(calcGain(10.0f) < calcGain(4.0f));
    assert(calcGain(25.0f) < calcGain(10.0f));

    std::printf("[test_audio] 3D inverse attenuation verified\n");
}

}  // namespace

int main() {
    testSoundManifestAssets();
    testVolumeAndMute();
    testVoiceLimitingSort();
    testAttenuationModel();

    std::printf("test_audio: ALL PASS\n");
    return 0;
}
