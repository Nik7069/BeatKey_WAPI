#pragma once

#include <windows.h>
#include <string>

class GameConfig
{
public:
    static GameConfig& instance();

    float hitVolume() const { return m_hitVolume; }
    float missVolume() const { return m_missVolume; }
    float musicVolume() const { return m_musicVolume; }
    int primaryKey() const { return m_primaryKey; }
    int secondaryKey() const { return m_secondaryKey; }

    void setHitVolume(float volume);
    void setMissVolume(float volume);
    void setMusicVolume(float volume);
    void setPrimaryKey(int key);
    void setSecondaryKey(int key);

    void loadSettings();
    void saveSettings();

private:
    GameConfig();

    std::wstring m_iniPath;
    float m_hitVolume = 0.4f;
    float m_missVolume = 0.4f;
    float m_musicVolume = 0.5f;
    int m_primaryKey = VK_SPACE;
    int m_secondaryKey = 'X';
};
