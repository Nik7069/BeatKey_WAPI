#pragma once

#include <windows.h>
#include <mmsystem.h>
#include <cstdint>
#include <string>
#include <vector>

struct WavData {
    WAVEFORMATEX format = {};
    std::vector<uint8_t> pcm;
    bool loaded = false;
};

struct ActiveWave {
    HWAVEOUT hWaveOut = nullptr;
    WAVEHDR header = {};
    std::vector<uint8_t> scaledPcm;
};

class AudioEngine
{
public:
    AudioEngine() = default;
    ~AudioEngine();

    bool loadHitSound(const std::wstring& path);
    bool loadMissSound(const std::wstring& path);
    void playHit();
    void playMiss();

    void setHitVolume(float volume);
    void setMissVolume(float volume);

    bool loadMusic(const std::wstring& path);
    void playMusic();
    void stopMusic();
    void closeMusic();
    void setMusicVolume(float volume);
    bool isMusicPlaying() const;

private:
    bool loadWavFile(const std::wstring& path, WavData& out);
    void playWav(const WavData& wav, float volume);
    void cleanupFinishedWaves();
    void applyMusicVolume();

    WavData m_hitWav;
    WavData m_missWav;
    float m_hitVolume = 0.4f;
    float m_missVolume = 0.4f;
    float m_musicVolume = 0.5f;
    bool m_musicLoaded = false;

    std::vector<ActiveWave*> m_activeWaves;
};
