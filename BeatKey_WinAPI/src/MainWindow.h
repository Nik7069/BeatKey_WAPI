#pragma once

#include <windows.h>
#include <gdiplus.h>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "AudioEngine.h"
#include "GameConfig.h"

class MainWindow
{
public:
    explicit MainWindow(HINSTANCE hInstance);
    ~MainWindow();

    bool create(int nCmdShow);
    HWND hwnd() const { return m_hwnd; }

private:
    enum class GameState {
        Idle,
        Playing
    };

    struct Note {
        long long beatTime = 0;
        bool hit = false;
        bool missed = false;
    };

    struct BeatMap {
        std::wstring musicPath;
        std::vector<Note> notes;
    };

    static LRESULT CALLBACK wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT handleMessage(UINT msg, WPARAM wParam, LPARAM lParam);

    void onCreate();
    void onDestroy();
    void onPaint();
    void onKeyDown(WPARAM vk, LPARAM lParam);
    void onCommand(int id);
    void onTimer();

    void loadMap();
    void startGame();
    void updateGame();
    void registerHit(long long diff);
    void updateHpLabel();
    void showSettingsDialog();
    void applySettings();

    void restartTimer();
    long long elapsedMs() const;
    double elapsedExactMs() const;
    static long long currentQpcMs();

    std::unique_ptr<Gdiplus::Bitmap> loadScaledBitmap(const std::wstring& path, int targetSize);

    HINSTANCE m_hInstance = nullptr;
    HWND m_hwnd = nullptr;

    GameConfig& m_config = GameConfig::instance();
    AudioEngine m_audio;

    GameState m_gameState = GameState::Idle;
    BeatMap m_currentMap;

    LARGE_INTEGER m_qpcFreq = {};
    LARGE_INTEGER m_gameStartQpc = {};

    static constexpr long long kPreStartDelay = 1000;
    static constexpr int kHitZoneX = 20;
    static constexpr int kHitZoneSize = 60;
    static constexpr int kSquareSize = 60;
    static constexpr long long kTravelTime = 1000;
    static constexpr int kNoteTravelDistance = 600;
    static constexpr long long kMissAfterTime = 100;

    std::unique_ptr<Gdiplus::Bitmap> m_noteBitmap;
    std::unique_ptr<Gdiplus::Bitmap> m_hitZoneBitmap;

    std::wstring m_statusMapText = L"Нет загруженной карты";
    std::wstring m_statusGameText = L"Игра не началась";
    std::wstring m_lastHitText;
    COLORREF m_lastHitColor = RGB(255, 255, 255);

    std::wstring m_hpText;
    COLORREF m_hpColor = RGB(0, 220, 0);
    int m_hp = 50;

    bool m_musicStarted = false;
    long long m_scoreAnimStartMs = 0;
    bool m_scoreAnimActive = false;

    int m_primaryKey = VK_SPACE;
    int m_secondaryKey = 'X';

    HFONT m_fontBold14 = nullptr;
};
