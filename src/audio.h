// audio.h
// Phase 11 3D positional soundscape using miniaudio.
//
// Features:
// - Camera-driven listener position, forward and up vectors.
// - 3D inverse attenuation for robot and conveyor sounds.
// - Voice limiting: up to 8 robots nearest the listener.
// - Speed-dependent pitch scaling for drive motors.
// - State-dependent audio: reversing/turning beeps, scissor lift whir, conveyor loop,
//   emergency alarm wail, cardboard thud and solenoid pick clicks.
// - Safe headless fallback: runs silently if audio output is unavailable.
#pragma once

#include <string>
#include <vector>

#include "config.h"
#include "math_utils.h"
#include "sim/robot.h"

enum class SoundAsset {
    BeepBackup,
    MotorHum,
    LiftWhir,
    PickClick,
    BoxThud,
    ChargeHum,
    AlarmSiren,
    ConveyorLoop,
    AmbientHum,
    UIClick,
    Count
};

class AudioManager {
public:
    AudioManager();
    ~AudioManager();

    // Initializes miniaudio engine and preloads sound assets.
    // Falls back gracefully to silent mode if no audio hardware is present.
    bool init(const std::string& soundDir = cfg::kSoundDir);
    void shutdown();

    bool isInitialized() const { return initialized_; }

    // Listener 3D pose updated from camera view matrix
    void updateListener(const Vec3& eye, const Vec3& forward, const Vec3& up);

    // Frame/tick update managing active voices, speed-pitch scaling, conveyor and emergency alarm
    void update(double dt,
                const Vec3& listenerEye,
                const std::vector<Robot>& robots,
                bool emergencyMode);

    // One-shot triggers
    void playPick(const Vec3& worldPos);
    void playDrop(const Vec3& worldPos);
    void playBackupBeep(const Vec3& worldPos = Vec3{0.0f, 0.0f, 0.0f});
    void playUIClick();

    // Volume & mute controls
    void toggleMute();
    void setMuted(bool muted);
    bool isMuted() const { return muted_; }

    void volumeUp(float step = cfg::kAudioVolumeStep);
    void volumeDown(float step = cfg::kAudioVolumeStep);
    void setMasterVolume(float volume);
    float masterVolume() const { return masterVolume_; }

private:
    struct Impl;
    Impl* impl_ = nullptr;

    bool initialized_ = false;
    bool muted_ = false;
    float masterVolume_ = cfg::kAudioDefaultMasterVolume;
};
