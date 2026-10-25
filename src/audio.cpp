// audio.cpp
// Positional audio implementation using miniaudio.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "audio.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

#if defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable: 4244 4245 4456 4457 4701 4702 4703 4706 4100 4127)
#endif
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#if defined(_MSC_VER)
#pragma warning(pop)
#endif

namespace {

std::string combinePath(const std::string& dir, const std::string& file) {
    if (dir.empty()) {
        return file;
    }
    const char last = dir.back();
    if (last == '/' || last == '\\') {
        return dir + file;
    }
    return dir + "/" + file;
}

}  // namespace

struct AudioManager::Impl {
    ma_engine engine{};
    bool engineStarted = false;

    // Fallback square-wave data source in case a sound file is missing
    ma_waveform fallbackWaveform{};
    bool fallbackInitialized = false;

    // Prototypes for looping / shared sounds
    ma_sound protoBackupBeep{};
    ma_sound protoMotorHum{};
    ma_sound protoLiftWhir{};
    ma_sound protoPickClick{};
    ma_sound protoBoxThud{};

    bool hasProtoBackupBeep = false;
    bool hasProtoMotorHum = false;
    bool hasProtoLiftWhir = false;
    bool hasProtoPickClick = false;
    bool hasProtoBoxThud = false;

    // Global ambient and environmental sounds
    ma_sound ambientHum{};
    ma_sound alarmSiren{};
    ma_sound conveyorLoop{};
    ma_sound uiClick{};
    ma_sound chargeHum{};

    bool hasAmbientHum = false;
    bool hasAlarmSiren = false;
    bool hasConveyorLoop = false;
    bool hasUIClick = false;
    bool hasChargeHum = false;

    // Voice pool for nearest 8 robots
    struct RobotVoice {
        int robotId = -1;
        ma_sound backupBeep{};
        ma_sound motorHum{};
        ma_sound liftWhir{};
        bool hasBeep = false;
        bool hasMotor = false;
        bool hasLift = false;
    };
    std::array<RobotVoice, cfg::kAudioMaxRobotVoices> voices{};

    // One-shot pools
    static constexpr int kPoolSize = 4;
    ma_sound pickPool[kPoolSize]{};
    ma_sound dropPool[kPoolSize]{};
    bool pickPoolInit[kPoolSize]{};
    bool dropPoolInit[kPoolSize]{};
    int nextPickIdx = 0;
    int nextDropIdx = 0;

    bool initFallbackWaveform() {
        ma_waveform_config wfConfig = ma_waveform_config_init(
            ma_format_f32, 1, 44100, ma_waveform_type_square, 0.25, 880.0);
        ma_result res = ma_waveform_init(&wfConfig, &fallbackWaveform);
        fallbackInitialized = (res == MA_SUCCESS);
        return fallbackInitialized;
    }

    bool initSoundFile(const std::string& path, ma_sound* pSound, ma_uint32 flags = MA_SOUND_FLAG_DECODE) {
        ma_result res = ma_sound_init_from_file(&engine, path.c_str(), flags, NULL, NULL, pSound);
        if (res == MA_SUCCESS) {
            return true;
        }

        // If file missing or decode failed, fallback to waveform so project never crashes
        if (fallbackInitialized) {
            res = ma_sound_init_from_data_source(&engine, &fallbackWaveform, flags, NULL, pSound);
            if (res == MA_SUCCESS) {
                std::printf("[audio] using fallback waveform for missing asset: %s\n", path.c_str());
                return true;
            }
        }
        std::printf("[audio] failed to load or synthesize sound: %s (code %d)\n", path.c_str(), res);
        return false;
    }

    void setup3D(ma_sound* pSound, float minDistance, float maxDistance, float rolloff, float volume) {
        ma_sound_set_spatialization_enabled(pSound, MA_TRUE);
        ma_sound_set_attenuation_model(pSound, ma_attenuation_model_inverse);
        ma_sound_set_min_distance(pSound, minDistance);
        ma_sound_set_max_distance(pSound, maxDistance);
        ma_sound_set_rolloff(pSound, rolloff);
        ma_sound_set_volume(pSound, volume);
    }
};

AudioManager::AudioManager() = default;

AudioManager::~AudioManager() {
    shutdown();
}

bool AudioManager::init(const std::string& soundDir) {
    if (initialized_) {
        return true;
    }

    impl_ = new Impl();
    ma_result result = ma_engine_init(NULL, &impl_->engine);
    if (result != MA_SUCCESS) {
        std::printf("[audio] no audio hardware available (code %d); operating in silent mode\n", result);
        delete impl_;
        impl_ = nullptr;
        initialized_ = false;
        return false;
    }
    impl_->engineStarted = true;
    impl_->initFallbackWaveform();

    // 1. Ambient warehouse hum (2D loop)
    impl_->hasAmbientHum = impl_->initSoundFile(
        combinePath(soundDir, "ambient_hum.wav"), &impl_->ambientHum,
        MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION);
    if (impl_->hasAmbientHum) {
        ma_sound_set_looping(&impl_->ambientHum, MA_TRUE);
        ma_sound_set_volume(&impl_->ambientHum, cfg::kAudioAmbientVolume);
        ma_sound_start(&impl_->ambientHum);
    }

    // 2. Emergency siren (2D loop)
    impl_->hasAlarmSiren = impl_->initSoundFile(
        combinePath(soundDir, "alarm_siren.wav"), &impl_->alarmSiren,
        MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION);
    if (impl_->hasAlarmSiren) {
        ma_sound_set_looping(&impl_->alarmSiren, MA_TRUE);
        ma_sound_set_volume(&impl_->alarmSiren, cfg::kAudioAlarmVolume);
    }

    // 3. Conveyor loop (3D loop at bay)
    impl_->hasConveyorLoop = impl_->initSoundFile(
        combinePath(soundDir, "conveyor_loop.wav"), &impl_->conveyorLoop,
        MA_SOUND_FLAG_DECODE);
    if (impl_->hasConveyorLoop) {
        ma_sound_set_looping(&impl_->conveyorLoop, MA_TRUE);
        impl_->setup3D(&impl_->conveyorLoop, cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                       cfg::kAudioRolloff, cfg::kAudioConveyorVolume);
        ma_sound_set_position(&impl_->conveyorLoop,
                              cfg::kAudioConveyorPos[0],
                              cfg::kAudioConveyorPos[1],
                              cfg::kAudioConveyorPos[2]);
        ma_sound_start(&impl_->conveyorLoop);
    }

    // 4. UI Click (2D one-shot)
    impl_->hasUIClick = impl_->initSoundFile(
        combinePath(soundDir, "ui_click.wav"), &impl_->uiClick,
        MA_SOUND_FLAG_DECODE | MA_SOUND_FLAG_NO_SPATIALIZATION);
    if (impl_->hasUIClick) {
        ma_sound_set_volume(&impl_->uiClick, 0.75f);
    }

    // 4b. Charger hum (3D loop for charging robots)
    impl_->hasChargeHum = impl_->initSoundFile(
        combinePath(soundDir, "charge_hum.wav"), &impl_->chargeHum,
        MA_SOUND_FLAG_DECODE);
    if (impl_->hasChargeHum) {
        ma_sound_set_looping(&impl_->chargeHum, MA_TRUE);
        impl_->setup3D(&impl_->chargeHum, cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                       cfg::kAudioRolloff, 0.70f);
    }

    // 5. Prototypes for fleet sounds
    impl_->hasProtoBackupBeep = impl_->initSoundFile(
        combinePath(soundDir, "beep_backup.wav"), &impl_->protoBackupBeep, MA_SOUND_FLAG_DECODE);
    impl_->hasProtoMotorHum = impl_->initSoundFile(
        combinePath(soundDir, "motor_hum.wav"), &impl_->protoMotorHum, MA_SOUND_FLAG_DECODE);
    impl_->hasProtoLiftWhir = impl_->initSoundFile(
        combinePath(soundDir, "lift_whir.wav"), &impl_->protoLiftWhir, MA_SOUND_FLAG_DECODE);
    impl_->hasProtoPickClick = impl_->initSoundFile(
        combinePath(soundDir, "pick_click.wav"), &impl_->protoPickClick, MA_SOUND_FLAG_DECODE);
    impl_->hasProtoBoxThud = impl_->initSoundFile(
        combinePath(soundDir, "box_thud.wav"), &impl_->protoBoxThud, MA_SOUND_FLAG_DECODE);

    // 6. Voice limiting fleet pool (8 instances)
    for (int i = 0; i < cfg::kAudioMaxRobotVoices; ++i) {
        auto& voice = impl_->voices[i];
        voice.robotId = -1;

        if (impl_->hasProtoBackupBeep) {
            if (ma_sound_init_copy(&impl_->engine, &impl_->protoBackupBeep, 0, NULL, &voice.backupBeep) == MA_SUCCESS) {
                voice.hasBeep = true;
                ma_sound_set_looping(&voice.backupBeep, MA_TRUE);
                impl_->setup3D(&voice.backupBeep, cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                               cfg::kAudioRolloff, cfg::kAudioRobotBeepVolume);
            }
        }
        if (impl_->hasProtoMotorHum) {
            if (ma_sound_init_copy(&impl_->engine, &impl_->protoMotorHum, 0, NULL, &voice.motorHum) == MA_SUCCESS) {
                voice.hasMotor = true;
                ma_sound_set_looping(&voice.motorHum, MA_TRUE);
                impl_->setup3D(&voice.motorHum, cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                               cfg::kAudioRolloff, cfg::kAudioRobotMotorVolume);
            }
        }
        if (impl_->hasProtoLiftWhir) {
            if (ma_sound_init_copy(&impl_->engine, &impl_->protoLiftWhir, 0, NULL, &voice.liftWhir) == MA_SUCCESS) {
                voice.hasLift = true;
                ma_sound_set_looping(&voice.liftWhir, MA_TRUE);
                impl_->setup3D(&voice.liftWhir, cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                               cfg::kAudioRolloff, cfg::kAudioRobotLiftVolume);
            }
        }
    }

    // 7. Pick & Drop one-shot pools
    for (int i = 0; i < Impl::kPoolSize; ++i) {
        if (impl_->hasProtoPickClick) {
            if (ma_sound_init_copy(&impl_->engine, &impl_->protoPickClick, 0, NULL, &impl_->pickPool[i]) == MA_SUCCESS) {
                impl_->pickPoolInit[i] = true;
                impl_->setup3D(&impl_->pickPool[i], cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                               cfg::kAudioRolloff, 0.70f);
            }
        }
        if (impl_->hasProtoBoxThud) {
            if (ma_sound_init_copy(&impl_->engine, &impl_->protoBoxThud, 0, NULL, &impl_->dropPool[i]) == MA_SUCCESS) {
                impl_->dropPoolInit[i] = true;
                impl_->setup3D(&impl_->dropPool[i], cfg::kAudioMinDistance, cfg::kAudioMaxDistance,
                               cfg::kAudioRolloff, 0.85f);
            }
        }
    }

    setMasterVolume(masterVolume_);
    initialized_ = true;
    std::printf("[audio] engine initialized; positional 3D soundscape active (8 voices limit)\n");
    std::fflush(stdout);
    return true;
}

void AudioManager::shutdown() {
    if (!impl_) {
        return;
    }

    for (auto& voice : impl_->voices) {
        if (voice.hasBeep) ma_sound_uninit(&voice.backupBeep);
        if (voice.hasMotor) ma_sound_uninit(&voice.motorHum);
        if (voice.hasLift) ma_sound_uninit(&voice.liftWhir);
    }

    for (int i = 0; i < Impl::kPoolSize; ++i) {
        if (impl_->pickPoolInit[i]) ma_sound_uninit(&impl_->pickPool[i]);
        if (impl_->dropPoolInit[i]) ma_sound_uninit(&impl_->dropPool[i]);
    }

    if (impl_->hasAmbientHum) ma_sound_uninit(&impl_->ambientHum);
    if (impl_->hasAlarmSiren) ma_sound_uninit(&impl_->alarmSiren);
    if (impl_->hasConveyorLoop) ma_sound_uninit(&impl_->conveyorLoop);
    if (impl_->hasUIClick) ma_sound_uninit(&impl_->uiClick);
    if (impl_->hasChargeHum) ma_sound_uninit(&impl_->chargeHum);

    if (impl_->hasProtoBackupBeep) ma_sound_uninit(&impl_->protoBackupBeep);
    if (impl_->hasProtoMotorHum) ma_sound_uninit(&impl_->protoMotorHum);
    if (impl_->hasProtoLiftWhir) ma_sound_uninit(&impl_->protoLiftWhir);
    if (impl_->hasProtoPickClick) ma_sound_uninit(&impl_->protoPickClick);
    if (impl_->hasProtoBoxThud) ma_sound_uninit(&impl_->protoBoxThud);

    if (impl_->fallbackInitialized) {
        ma_waveform_uninit(&impl_->fallbackWaveform);
    }

    if (impl_->engineStarted) {
        ma_engine_uninit(&impl_->engine);
    }

    delete impl_;
    impl_ = nullptr;
    initialized_ = false;
}

void AudioManager::updateListener(const Vec3& eye, const Vec3& forward, const Vec3& up) {
    if (!initialized_ || !impl_) {
        return;
    }
    ma_engine_listener_set_position(&impl_->engine, 0, eye.x, eye.y, eye.z);
    ma_engine_listener_set_direction(&impl_->engine, 0, forward.x, forward.y, forward.z);
    ma_engine_listener_set_world_up(&impl_->engine, 0, up.x, up.y, up.z);
}

void AudioManager::update(double /*dt*/,
                          const Vec3& listenerEye,
                          const std::vector<Robot>& robots,
                          bool emergencyMode) {
    if (!initialized_ || !impl_) {
        return;
    }

    // 1. Emergency siren toggle
    if (impl_->hasAlarmSiren) {
        const ma_bool32 isPlaying = ma_sound_is_playing(&impl_->alarmSiren);
        if (emergencyMode && !isPlaying) {
            ma_sound_start(&impl_->alarmSiren);
        } else if (!emergencyMode && isPlaying) {
            ma_sound_stop(&impl_->alarmSiren);
        }
    }

    // 2. Voice limiting: rank robots by distance to listener
    struct RobotDist {
        std::size_t index;
        float distSq;
    };
    std::vector<RobotDist> rankedRobots;
    rankedRobots.reserve(robots.size());

    for (std::size_t i = 0; i < robots.size(); ++i) {
        const float dx = robots[i].pos.x - listenerEye.x;
        const float dy = robots[i].pos.y - listenerEye.y;
        const float dz = robots[i].pos.z - listenerEye.z;
        rankedRobots.push_back({i, dx * dx + dy * dy + dz * dz});
    }

    std::sort(rankedRobots.begin(), rankedRobots.end(),
              [](const RobotDist& a, const RobotDist& b) {
                  return a.distSq < b.distSq;
              });

    const int activeCount = (std::min)(static_cast<int>(rankedRobots.size()), cfg::kAudioMaxRobotVoices);

    // Map the nearest robots to voice slots
    for (int slot = 0; slot < cfg::kAudioMaxRobotVoices; ++slot) {
        auto& voice = impl_->voices[slot];
        if (slot >= activeCount) {
            // Inactive voice slot: stop sounds
            if (voice.hasBeep && ma_sound_is_playing(&voice.backupBeep)) ma_sound_stop(&voice.backupBeep);
            if (voice.hasMotor && ma_sound_is_playing(&voice.motorHum)) ma_sound_stop(&voice.motorHum);
            if (voice.hasLift && ma_sound_is_playing(&voice.liftWhir)) ma_sound_stop(&voice.liftWhir);
            voice.robotId = -1;
            continue;
        }

        const Robot& robot = robots[rankedRobots[slot].index];
        voice.robotId = robot.id;

        // Update 3D position
        if (voice.hasBeep) ma_sound_set_position(&voice.backupBeep, robot.pos.x, robot.pos.y, robot.pos.z);
        if (voice.hasMotor) ma_sound_set_position(&voice.motorHum, robot.pos.x, robot.pos.y, robot.pos.z);
        if (voice.hasLift) ma_sound_set_position(&voice.liftWhir, robot.pos.x, robot.pos.y, robot.pos.z);

        const bool isMoving = robot.speed > 0.05f;
        const bool isTurning = std::abs(robot.heading - robot.targetHeading) > 0.05f;
        const bool isLifting = (robot.state == RobotState::LiftUp || robot.state == RobotState::LiftDown ||
                                robot.state == RobotState::LiftUpRestock || robot.state == RobotState::LiftDownRestock);

        // Motor hum: pitch scales with speed
        if (voice.hasMotor) {
            if (isMoving) {
                const float speedNorm = (std::min)(1.0f, robot.speed / cfg::kRobotMaxSpeed);
                const float pitch = 0.85f + speedNorm * 0.45f;
                ma_sound_set_pitch(&voice.motorHum, pitch);
                if (!ma_sound_is_playing(&voice.motorHum)) {
                    ma_sound_start(&voice.motorHum);
                }
            } else {
                if (ma_sound_is_playing(&voice.motorHum)) {
                    ma_sound_stop(&voice.motorHum);
                }
            }
        }

        // Backup beep: active while moving, turning or reversing
        if (voice.hasBeep) {
            if ((isMoving || isTurning) && robot.state != RobotState::Idle && robot.state != RobotState::Broken) {
                if (!ma_sound_is_playing(&voice.backupBeep)) {
                    ma_sound_start(&voice.backupBeep);
                }
            } else {
                if (ma_sound_is_playing(&voice.backupBeep)) {
                    ma_sound_stop(&voice.backupBeep);
                }
            }
        }

        // Lift whir: active during LiftUp / LiftDown
        if (voice.hasLift) {
            if (isLifting) {
                if (!ma_sound_is_playing(&voice.liftWhir)) {
                    ma_sound_start(&voice.liftWhir);
                }
            } else {
                if (ma_sound_is_playing(&voice.liftWhir)) {
                    ma_sound_stop(&voice.liftWhir);
                }
            }
        }
    }

    // Charging station 3D sound
    if (impl_->hasChargeHum) {
        const Robot* chargingRobot = nullptr;
        for (const auto& entry : rankedRobots) {
            const Robot& r = robots[entry.index];
            if (r.state == RobotState::Charging) {
                chargingRobot = &r;
                break;
            }
        }
        if (chargingRobot != nullptr) {
            ma_sound_set_position(&impl_->chargeHum, chargingRobot->pos.x, chargingRobot->pos.y, chargingRobot->pos.z);
            if (!ma_sound_is_playing(&impl_->chargeHum)) {
                ma_sound_start(&impl_->chargeHum);
            }
        } else {
            if (ma_sound_is_playing(&impl_->chargeHum)) {
                ma_sound_stop(&impl_->chargeHum);
            }
        }
    }
}

void AudioManager::playPick(const Vec3& worldPos) {
    if (!initialized_ || !impl_) {
        return;
    }
    const int idx = impl_->nextPickIdx;
    impl_->nextPickIdx = (impl_->nextPickIdx + 1) % Impl::kPoolSize;

    if (impl_->pickPoolInit[idx]) {
        ma_sound_set_position(&impl_->pickPool[idx], worldPos.x, worldPos.y, worldPos.z);
        ma_sound_seek_to_pcm_frame(&impl_->pickPool[idx], 0);
        ma_sound_start(&impl_->pickPool[idx]);
    }
}

void AudioManager::playDrop(const Vec3& worldPos) {
    if (!initialized_ || !impl_) {
        return;
    }
    const int idx = impl_->nextDropIdx;
    impl_->nextDropIdx = (impl_->nextDropIdx + 1) % Impl::kPoolSize;

    if (impl_->dropPoolInit[idx]) {
        ma_sound_set_position(&impl_->dropPool[idx], worldPos.x, worldPos.y, worldPos.z);
        ma_sound_seek_to_pcm_frame(&impl_->dropPool[idx], 0);
        ma_sound_start(&impl_->dropPool[idx]);
    }
}

void AudioManager::playBackupBeep(const Vec3& worldPos) {
    if (!initialized_ || !impl_ || !impl_->hasProtoBackupBeep) {
        return;
    }
    ma_sound_set_position(&impl_->protoBackupBeep, worldPos.x, worldPos.y, worldPos.z);
    ma_sound_seek_to_pcm_frame(&impl_->protoBackupBeep, 0);
    ma_sound_start(&impl_->protoBackupBeep);
}

void AudioManager::playUIClick() {
    if (!initialized_ || !impl_ || !impl_->hasUIClick) {
        return;
    }
    ma_sound_seek_to_pcm_frame(&impl_->uiClick, 0);
    ma_sound_start(&impl_->uiClick);
}

void AudioManager::toggleMute() {
    setMuted(!muted_);
}

void AudioManager::setMuted(bool muted) {
    muted_ = muted;
    if (initialized_ && impl_) {
        ma_engine_set_volume(&impl_->engine, muted_ ? 0.0f : masterVolume_);
    }
    std::printf("[audio] mute: %s\n", muted_ ? "ON" : "OFF");
    std::fflush(stdout);
}

void AudioManager::volumeUp(float step) {
    setMasterVolume(masterVolume_ + step);
}

void AudioManager::volumeDown(float step) {
    setMasterVolume(masterVolume_ - step);
}

void AudioManager::setMasterVolume(float volume) {
    masterVolume_ = (std::max)(0.0f, (std::min)(1.0f, volume));
    if (initialized_ && impl_) {
        ma_engine_set_volume(&impl_->engine, muted_ ? 0.0f : masterVolume_);
    }
    std::printf("[audio] master volume: %.0f%%\n", masterVolume_ * 100.0f);
    std::fflush(stdout);
}
