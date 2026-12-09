#include "GameConfig.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {
float clampFloat(float v, float lo, float hi)
{
    return (std::max)(lo, (std::min)(v, hi));
}

std::wstring getExeDir()
{
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring path(buf, len);
    size_t pos = path.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? path.substr(0, pos) : L".";
}
} // namespace

GameConfig& GameConfig::instance()
{
    static GameConfig config;
    return config;
}

GameConfig::GameConfig()
{
    m_iniPath = getExeDir() + L"\\settings.ini";
    loadSettings();
}

void GameConfig::loadSettings()
{
    wchar_t buf[64] = {};

    GetPrivateProfileStringW(L"Sound", L"hitVolume", L"0.4", buf, 64, m_iniPath.c_str());
    m_hitVolume = clampFloat(static_cast<float>(_wtof(buf)), 0.0f, 1.0f);

    GetPrivateProfileStringW(L"Sound", L"missVolume", L"0.4", buf, 64, m_iniPath.c_str());
    m_missVolume = clampFloat(static_cast<float>(_wtof(buf)), 0.0f, 1.0f);

    GetPrivateProfileStringW(L"Sound", L"musicVolume", L"0.5", buf, 64, m_iniPath.c_str());
    m_musicVolume = clampFloat(static_cast<float>(_wtof(buf)), 0.0f, 1.0f);

    m_primaryKey = static_cast<int>(
        GetPrivateProfileIntW(L"Keys", L"primaryKey", VK_SPACE, m_iniPath.c_str()));
    m_secondaryKey = static_cast<int>(
        GetPrivateProfileIntW(L"Keys", L"secondaryKey", 'X', m_iniPath.c_str()));
}

void GameConfig::saveSettings()
{
    wchar_t buf[64] = {};

    swprintf_s(buf, L"%.6f", m_hitVolume);
    WritePrivateProfileStringW(L"Sound", L"hitVolume", buf, m_iniPath.c_str());

    swprintf_s(buf, L"%.6f", m_missVolume);
    WritePrivateProfileStringW(L"Sound", L"missVolume", buf, m_iniPath.c_str());

    swprintf_s(buf, L"%.6f", m_musicVolume);
    WritePrivateProfileStringW(L"Sound", L"musicVolume", buf, m_iniPath.c_str());

    swprintf_s(buf, L"%d", m_primaryKey);
    WritePrivateProfileStringW(L"Keys", L"primaryKey", buf, m_iniPath.c_str());

    swprintf_s(buf, L"%d", m_secondaryKey);
    WritePrivateProfileStringW(L"Keys", L"secondaryKey", buf, m_iniPath.c_str());
}

void GameConfig::setHitVolume(float volume)
{
    m_hitVolume = clampFloat(volume, 0.0f, 1.0f);
}

void GameConfig::setMissVolume(float volume)
{
    m_missVolume = clampFloat(volume, 0.0f, 1.0f);
}

void GameConfig::setMusicVolume(float volume)
{
    m_musicVolume = clampFloat(volume, 0.0f, 1.0f);
}

void GameConfig::setPrimaryKey(int key)
{
    m_primaryKey = key;
}

void GameConfig::setSecondaryKey(int key)
{
    m_secondaryKey = key;
}
