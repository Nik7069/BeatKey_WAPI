#include "AudioEngine.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>

namespace {
float clamp01(float v)
{
    return (std::max)(0.0f, (std::min)(v, 1.0f));
}
} // namespace

AudioEngine::~AudioEngine()
{
    closeMusic();
    for (ActiveWave* w : m_activeWaves) {
        if (w->hWaveOut) {
            waveOutReset(w->hWaveOut);
            waveOutUnprepareHeader(w->hWaveOut, &w->header, sizeof(WAVEHDR));
            waveOutClose(w->hWaveOut);
        }
        delete w;
    }
    m_activeWaves.clear();
}

bool AudioEngine::loadHitSound(const std::wstring& path)
{
    return loadWavFile(path, m_hitWav);
}

bool AudioEngine::loadMissSound(const std::wstring& path)
{
    return loadWavFile(path, m_missWav);
}

void AudioEngine::playHit()
{
    playWav(m_hitWav, m_hitVolume);
}

void AudioEngine::playMiss()
{
    playWav(m_missWav, m_missVolume);
}

void AudioEngine::setHitVolume(float volume)
{
    m_hitVolume = clamp01(volume);
}

void AudioEngine::setMissVolume(float volume)
{
    m_missVolume = clamp01(volume);
}

bool AudioEngine::loadWavFile(const std::wstring& path, WavData& out)
{
    out = WavData{};
    HANDLE hFile = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER fileSize = {};
    if (!GetFileSizeEx(hFile, &fileSize) || fileSize.QuadPart < 44) {
        CloseHandle(hFile);
        return false;
    }

    std::vector<uint8_t> raw(static_cast<size_t>(fileSize.QuadPart));
    DWORD bytesRead = 0;
    BOOL ok = ReadFile(hFile, raw.data(), static_cast<DWORD>(raw.size()), &bytesRead, nullptr);
    CloseHandle(hFile);
    if (!ok || bytesRead < 44) {
        return false;
    }

    if (std::memcmp(raw.data(), "RIFF", 4) != 0 || std::memcmp(raw.data() + 8, "WAVE", 4) != 0) {
        return false;
    }

    size_t offset = 12;
    bool hasFmt = false;
    bool hasData = false;

    while (offset + 8 <= raw.size()) {
        char chunkId[4];
        std::memcpy(chunkId, raw.data() + offset, 4);
        uint32_t chunkSize = 0;
        std::memcpy(&chunkSize, raw.data() + offset + 4, 4);
        offset += 8;

        if (offset + chunkSize > raw.size()) {
            break;
        }

        if (std::memcmp(chunkId, "fmt ", 4) == 0 && chunkSize >= 16) {
            std::memset(&out.format, 0, sizeof(WAVEFORMATEX));
            size_t copyBytes = (std::min)(static_cast<size_t>(chunkSize), sizeof(WAVEFORMATEX));
            std::memcpy(&out.format, raw.data() + offset, copyBytes);
            if (out.format.wFormatTag == WAVE_FORMAT_PCM) {
                out.format.cbSize = 0;
            }
            hasFmt = true;
        } else if (std::memcmp(chunkId, "data", 4) == 0) {
            out.pcm.assign(raw.data() + offset, raw.data() + offset + chunkSize);
            hasData = true;
        }

        offset += chunkSize + (chunkSize & 1);
    }

    out.loaded = hasFmt && hasData && !out.pcm.empty();
    return out.loaded;
}

void AudioEngine::cleanupFinishedWaves()
{
    for (auto it = m_activeWaves.begin(); it != m_activeWaves.end();) {
        ActiveWave* w = *it;
        if (w->header.dwFlags & WHDR_DONE) {
            waveOutUnprepareHeader(w->hWaveOut, &w->header, sizeof(WAVEHDR));
            waveOutClose(w->hWaveOut);
            delete w;
            it = m_activeWaves.erase(it);
        } else {
            ++it;
        }
    }
}

void AudioEngine::playWav(const WavData& wav, float volume)
{
    cleanupFinishedWaves();

    if (!wav.loaded || volume <= 0.001f) {
        return;
    }

    auto* w = new ActiveWave();
    w->scaledPcm = wav.pcm;

    if (wav.format.wFormatTag == WAVE_FORMAT_PCM && wav.format.wBitsPerSample == 16) {
        size_t sampleCount = w->scaledPcm.size() / 2;
        int16_t* samples = reinterpret_cast<int16_t*>(w->scaledPcm.data());
        for (size_t i = 0; i < sampleCount; ++i) {
            float scaled = static_cast<float>(samples[i]) * volume;
            scaled = (std::max)(-32768.0f, (std::min)(scaled, 32767.0f));
            samples[i] = static_cast<int16_t>(scaled);
        }
    } else if (wav.format.wFormatTag == WAVE_FORMAT_PCM && wav.format.wBitsPerSample == 8) {
        for (uint8_t& s : w->scaledPcm) {
            float centered = (static_cast<float>(s) - 128.0f) * volume + 128.0f;
            centered = (std::max)(0.0f, (std::min)(centered, 255.0f));
            s = static_cast<uint8_t>(centered);
        }
    }

    MMRESULT res = waveOutOpen(&w->hWaveOut, WAVE_MAPPER, &wav.format, 0, 0, CALLBACK_NULL);
    if (res != MMSYSERR_NOERROR) {
        delete w;
        return;
    }

    std::memset(&w->header, 0, sizeof(WAVEHDR));
    w->header.lpData = reinterpret_cast<LPSTR>(w->scaledPcm.data());
    w->header.dwBufferLength = static_cast<DWORD>(w->scaledPcm.size());

    if (waveOutPrepareHeader(w->hWaveOut, &w->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR ||
        waveOutWrite(w->hWaveOut, &w->header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR) {
        waveOutClose(w->hWaveOut);
        delete w;
        return;
    }

    m_activeWaves.push_back(w);
}

bool AudioEngine::loadMusic(const std::wstring& path)
{
    closeMusic();

    std::wstring cmd = L"open \"" + path + L"\" type mpegvideo alias bgm";
    MCIERROR err = mciSendStringW(cmd.c_str(), nullptr, 0, nullptr);
    if (err != 0) {
        // Fallback without explicit type
        cmd = L"open \"" + path + L"\" alias bgm";
        err = mciSendStringW(cmd.c_str(), nullptr, 0, nullptr);
    }

    m_musicLoaded = (err == 0);
    if (m_musicLoaded) {
        applyMusicVolume();
    }
    return m_musicLoaded;
}

void AudioEngine::playMusic()
{
    if (!m_musicLoaded) {
        return;
    }
    mciSendStringW(L"play bgm from 0", nullptr, 0, nullptr);
    applyMusicVolume();
}

void AudioEngine::stopMusic()
{
    if (!m_musicLoaded) {
        return;
    }
    mciSendStringW(L"stop bgm", nullptr, 0, nullptr);
    mciSendStringW(L"seek bgm to start", nullptr, 0, nullptr);
}

void AudioEngine::closeMusic()
{
    if (m_musicLoaded) {
        mciSendStringW(L"stop bgm", nullptr, 0, nullptr);
        mciSendStringW(L"close bgm", nullptr, 0, nullptr);
        m_musicLoaded = false;
    }
}

void AudioEngine::setMusicVolume(float volume)
{
    m_musicVolume = clamp01(volume);
    applyMusicVolume();
}

void AudioEngine::applyMusicVolume()
{
    if (!m_musicLoaded) {
        return;
    }
    int vol = static_cast<int>(m_musicVolume * 1000.0f);
    wchar_t cmd[64] = {};
    swprintf_s(cmd, L"setaudio bgm volume to %d", vol);
    mciSendStringW(cmd, nullptr, 0, nullptr);
}

bool AudioEngine::isMusicPlaying() const
{
    if (!m_musicLoaded) {
        return false;
    }
    wchar_t status[64] = {};
    if (mciSendStringW(L"status bgm mode", status, 64, nullptr) != 0) {
        return false;
    }
    return _wcsicmp(status, L"playing") == 0;
}
