#include "MainWindow.h"
#include "SettingsDialog.h"
#include "resource.h"

#include <commdlg.h>
#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace {
constexpr wchar_t kWindowClassName[] = L"BeatKeyWinAPIMainWindow";

std::wstring getExeDir()
{
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring path(buf, len);
    size_t pos = path.find_last_of(L"\\/");
    return (pos != std::wstring::npos) ? path.substr(0, pos) : L".";
}

bool fileExists(const std::wstring& path)
{
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool dirExists(const std::wstring& path)
{
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}
} // namespace

MainWindow::MainWindow(HINSTANCE hInstance)
    : m_hInstance(hInstance)
{
    QueryPerformanceFrequency(&m_qpcFreq);
}

MainWindow::~MainWindow()
{
    if (m_fontBold14) {
        DeleteObject(m_fontBold14);
        m_fontBold14 = nullptr;
    }
}

bool MainWindow::create(int nCmdShow)
{
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = m_hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszMenuName = MAKEINTRESOURCEW(IDR_MAINMENU);
    wc.lpszClassName = kWindowClassName;
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);

    if (!RegisterClassExW(&wc)) {
        return false;
    }

    RECT rc = {0, 0, 800, 600};
    AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, TRUE, 0);

    m_hwnd = CreateWindowExW(
        0,
        kWindowClassName,
        L"BeatKey",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left,
        rc.bottom - rc.top,
        nullptr,
        nullptr,
        m_hInstance,
        this);

    if (!m_hwnd) {
        return false;
    }

    ShowWindow(m_hwnd, nCmdShow);
    UpdateWindow(m_hwnd);
    return true;
}

LRESULT CALLBACK MainWindow::wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    MainWindow* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        self = reinterpret_cast<MainWindow*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        return self->handleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

LRESULT MainWindow::handleMessage(UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        onCreate();
        return 0;

    case WM_DESTROY:
        onDestroy();
        PostQuitMessage(0);
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_PAINT:
        onPaint();
        return 0;

    case WM_KEYDOWN:
        onKeyDown(wParam, lParam);
        return 0;

    case WM_COMMAND:
        onCommand(LOWORD(wParam));
        return 0;

    case WM_TIMER:
        if (wParam == IDT_GAMELOOP) {
            onTimer();
        }
        return 0;

    default:
        return DefWindowProcW(m_hwnd, msg, wParam, lParam);
    }
}

void MainWindow::onCreate()
{
    m_config.loadSettings();
    m_primaryKey = m_config.primaryKey();
    m_secondaryKey = m_config.secondaryKey();

    m_audio.setMusicVolume(m_config.musicVolume());
    m_audio.setHitVolume(m_config.hitVolume());
    m_audio.setMissVolume(m_config.missVolume());

    std::wstring exeDir = getExeDir();
    m_noteBitmap = loadScaledBitmap(exeDir + L"\\assets\\note.png", kHitZoneSize);
    m_hitZoneBitmap = loadScaledBitmap(exeDir + L"\\assets\\hitzone.png", kSquareSize);

    m_audio.loadHitSound(exeDir + L"\\assets\\hit.wav");
    m_audio.loadMissSound(exeDir + L"\\assets\\miss.wav");

    HDC hdc = GetDC(m_hwnd);
    int fontHeight = -MulDiv(14, GetDeviceCaps(hdc, LOGPIXELSY), 72);
    ReleaseDC(m_hwnd, hdc);

    m_fontBold14 = CreateFontW(
        fontHeight, 0, 0, 0, FW_BOLD,
        FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS,
        L"Segoe UI");

    SetTimer(m_hwnd, IDT_GAMELOOP, 8, nullptr);
}

void MainWindow::onDestroy()
{
    KillTimer(m_hwnd, IDT_GAMELOOP);
    m_audio.closeMusic();
    m_config.saveSettings();
}

std::unique_ptr<Gdiplus::Bitmap> MainWindow::loadScaledBitmap(const std::wstring& path, int targetSize)
{
    auto src = std::unique_ptr<Gdiplus::Bitmap>(Gdiplus::Bitmap::FromFile(path.c_str()));
    if (!src || src->GetLastStatus() != Gdiplus::Ok || src->GetWidth() == 0 || src->GetHeight() == 0) {
        return nullptr;
    }

    UINT srcW = src->GetWidth();
    UINT srcH = src->GetHeight();
    double scale = (std::min)(static_cast<double>(targetSize) / srcW,
                              static_cast<double>(targetSize) / srcH);
    int dstW = (std::max)(1, static_cast<int>(std::round(srcW * scale)));
    int dstH = (std::max)(1, static_cast<int>(std::round(srcH * scale)));

    auto dst = std::make_unique<Gdiplus::Bitmap>(dstW, dstH, PixelFormat32bppPARGB);
    Gdiplus::Graphics g(dst.get());
    g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
    g.DrawImage(src.get(), 0, 0, dstW, dstH);

    return dst;
}

void MainWindow::onKeyDown(WPARAM vk, LPARAM lParam)
{
    if (m_gameState != GameState::Playing) {
        return;
    }

    // Ignore auto-repeat
    if ((lParam & (1LL << 30)) != 0) {
        return;
    }

    int key = static_cast<int>(vk);
    if (key != m_primaryKey && key != m_secondaryKey) {
        return;
    }

    long long gameTime = elapsedMs();
    long long musicTime = gameTime - kPreStartDelay;

    Note* bestNote = nullptr;
    long long bestDiff = LLONG_MAX;

    for (Note& note : m_currentMap.notes) {
        if (note.hit || note.missed) {
            continue;
        }
        long long diff = musicTime - note.beatTime;
        if (std::llabs(diff) < std::llabs(bestDiff)) {
            bestDiff = diff;
            bestNote = &note;
        }
    }

    if (!bestNote) {
        return;
    }

    registerHit(bestDiff);

    if (std::llabs(bestDiff) <= kMissAfterTime) {
        bestNote->hit = true;
    }
}

void MainWindow::onCommand(int id)
{
    switch (id) {
    case IDM_LOAD_MAP:
        loadMap();
        break;
    case IDM_PLAY_GAME:
        startGame();
        break;
    case IDM_SETTINGS:
        showSettingsDialog();
        break;
    default:
        break;
    }
}

void MainWindow::onTimer()
{
    updateGame();
}

void MainWindow::loadMap()
{
    wchar_t fileBuf[MAX_PATH] = {};
    std::wstring musicDir = getExeDir() + L"\\music";

    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(OPENFILENAMEW);
    ofn.hwndOwner = m_hwnd;
    ofn.lpstrFilter = L"Beatmap (*.txt)\0*.txt\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrTitle = L"Load beatmap";
    if (dirExists(musicDir)) {
        ofn.lpstrInitialDir = musicDir.c_str();
    }
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetOpenFileNameW(&ofn)) {
        return;
    }

    std::wstring txtPath(fileBuf);
    std::ifstream in(txtPath.c_str());
    if (!in.is_open()) {
        m_statusMapText = L"Ошибка загрузки карты";
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }

    m_currentMap.notes.clear();
    std::string line;
    while (std::getline(in, line)) {
        // Trim whitespace
        size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) continue;
        size_t end = line.find_last_not_of(" \t\r\n");
        std::string trimmed = line.substr(start, end - start + 1);
        try {
            size_t idx = 0;
            long long t = std::stoll(trimmed, &idx);
            if (idx == trimmed.size()) {
                m_currentMap.notes.push_back(Note{t, false, false});
            }
        } catch (...) {
        }
    }
    in.close();

    // Find mp3 next to txt
    size_t slashPos = txtPath.find_last_of(L"\\/");
    std::wstring dir = (slashPos != std::wstring::npos) ? txtPath.substr(0, slashPos) : L".";
    std::wstring fileName = (slashPos != std::wstring::npos) ? txtPath.substr(slashPos + 1) : txtPath;
    size_t dotPos = fileName.find_last_of(L'.');
    std::wstring baseName = (dotPos != std::wstring::npos) ? fileName.substr(0, dotPos) : fileName;

    std::wstring mp3Path = dir + L"\\" + baseName + L".mp3";
    if (!fileExists(mp3Path)) {
        m_statusMapText = L"MP3 не найден рядом с картой";
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }

    m_currentMap.musicPath = mp3Path;
    m_audio.loadMusic(mp3Path);

    m_statusMapText = L"Карта загружена: " + baseName;
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void MainWindow::startGame()
{
    if (m_currentMap.notes.empty()) {
        m_statusGameText = L"Карта не загружена";
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }

    for (Note& note : m_currentMap.notes) {
        note.hit = false;
        note.missed = false;
    }

    m_hp = 50;
    updateHpLabel();
    m_lastHitText.clear();
    m_scoreAnimActive = false;

    m_gameState = GameState::Playing;
    m_musicStarted = false;
    m_statusGameText = L"Подготовка...";

    m_audio.stopMusic();
    restartTimer();
    SetFocus(m_hwnd);
    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void MainWindow::updateGame()
{
    if (m_gameState != GameState::Playing) {
        if (m_scoreAnimActive) {
            InvalidateRect(m_hwnd, nullptr, FALSE);
        }
        return;
    }

    long long gameTime = elapsedMs();
    long long musicTime = gameTime - kPreStartDelay;

    if (gameTime >= kPreStartDelay && !m_musicStarted) {
        m_audio.playMusic();
        m_musicStarted = true;
        m_statusGameText = L"Игра началась";
    }

    for (Note& note : m_currentMap.notes) {
        if (note.hit || note.missed) {
            continue;
        }
        if (musicTime > note.beatTime + 200) {
            note.missed = true;
            registerHit(9999);
            if (m_gameState != GameState::Playing) {
                return;
            }
        }
    }

    bool allProcessed = true;
    for (const Note& note : m_currentMap.notes) {
        if (!note.hit && !note.missed) {
            allProcessed = false;
            break;
        }
    }

    if (allProcessed && musicTime > 0) {
        m_gameState = GameState::Idle;
        m_audio.stopMusic();
        m_statusGameText = L"Игра окончена";
        InvalidateRect(m_hwnd, nullptr, FALSE);
        return;
    }

    InvalidateRect(m_hwnd, nullptr, FALSE);
}

void MainWindow::registerHit(long long diff)
{
    diff = std::llabs(diff);

    int hpDelta = 0;
    if (diff <= 25) {
        m_lastHitText = L"ОТЛИЧНО";
        m_lastHitColor = RGB(0, 255, 0);
        hpDelta = +2;
    } else if (diff <= 50) {
        m_lastHitText = L"ХОРОШО";
        m_lastHitColor = RGB(0, 200, 255);
        hpDelta = +1;
    } else if (diff <= kMissAfterTime) {
        m_lastHitText = L"СОЙДЕТ";
        m_lastHitColor = RGB(255, 255, 0);
        hpDelta = 0;
    } else {
        m_lastHitText = L"ПРОМАХ";
        m_lastHitColor = RGB(255, 0, 0);
        hpDelta = -5;
    }

    m_hp += hpDelta;
    updateHpLabel();

    if (hpDelta >= 0) {
        m_audio.playHit();
    } else {
        m_audio.playMiss();
    }

    m_scoreAnimStartMs = currentQpcMs();
    m_scoreAnimActive = true;

    if (m_hp <= 0) {
        m_gameState = GameState::Idle;
        m_audio.stopMusic();
        m_statusGameText = L"Вы проиграли";
        InvalidateRect(m_hwnd, nullptr, FALSE);
    }
}

void MainWindow::updateHpLabel()
{
    m_hp = (std::max)(0, (std::min)(m_hp, 100));

    wchar_t buf[32] = {};
    swprintf_s(buf, L"HP: %d", m_hp);
    m_hpText = buf;

    if (m_hp > 60) {
        m_hpColor = RGB(0, 220, 0);
    } else if (m_hp > 30) {
        m_hpColor = RGB(255, 200, 0);
    } else {
        m_hpColor = RGB(255, 0, 0);
    }
}

void MainWindow::onPaint()
{
    PAINTSTRUCT ps = {};
    HDC hdc = BeginPaint(m_hwnd, &ps);

    RECT clientRect = {};
    GetClientRect(m_hwnd, &clientRect);
    int w = clientRect.right - clientRect.left;
    int h = clientRect.bottom - clientRect.top;
    if (w <= 0 || h <= 0) {
        EndPaint(m_hwnd, &ps);
        return;
    }

    // Double buffering
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(memDC, memBmp);

    // Background RGB(125, 125, 125)
    HBRUSH bgBrush = CreateSolidBrush(RGB(125, 125, 125));
    FillRect(memDC, &clientRect, bgBrush);
    DeleteObject(bgBrush);

    {
        Gdiplus::Graphics g(memDC);
        g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
        g.SetSmoothingMode(Gdiplus::SmoothingModeHighQuality);
        g.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHalf);

        int hitZoneW = m_hitZoneBitmap ? static_cast<int>(m_hitZoneBitmap->GetWidth()) : kSquareSize;
        int hitZoneH = m_hitZoneBitmap ? static_cast<int>(m_hitZoneBitmap->GetHeight()) : kSquareSize;
        int hitY = h / 2 - hitZoneH / 2;

        // Draw hit zone
        if (m_hitZoneBitmap) {
            g.DrawImage(m_hitZoneBitmap.get(), kHitZoneX, hitY, hitZoneW, hitZoneH);
        }

        // Draw notes
        if (m_gameState == GameState::Playing && m_noteBitmap) {
            double gameTime = elapsedExactMs();
            double musicTime = gameTime - static_cast<double>(kPreStartDelay);

            float noteW = static_cast<float>(m_noteBitmap->GetWidth());
            float noteH = static_cast<float>(m_noteBitmap->GetHeight());
            float startX = static_cast<float>(kHitZoneX + kNoteTravelDistance);
            float y = static_cast<float>(h) / 2.0f - noteH / 2.0f;

            for (const Note& note : m_currentMap.notes) {
                if (note.hit || note.missed) {
                    continue;
                }
                double spawnTime = static_cast<double>(note.beatTime - kTravelTime);
                double delta = musicTime - spawnTime;
                if (delta < 0.0 || delta > static_cast<double>(kTravelTime + kMissAfterTime)) {
                    continue;
                }

                double progress = delta / static_cast<double>(kTravelTime);
                float x = startX - static_cast<float>(kNoteTravelDistance * progress);
                g.DrawImage(m_noteBitmap.get(), x, y, noteW, noteH);
            }
        }
    }

    // Draw HUD text
    SetBkMode(memDC, TRANSPARENT);
    HGDIOBJ oldFont = SelectObject(memDC, m_fontBold14);

    // Status labels (top-left)
    SetTextColor(memDC, RGB(0, 0, 0));
    RECT rcMap = {10, 1, 500, 41};
    DrawTextW(memDC, m_statusMapText.c_str(), -1, &rcMap, DT_LEFT | DT_TOP | DT_SINGLELINE);

    RECT rcGame = {10, 25, 500, 65};
    DrawTextW(memDC, m_statusGameText.c_str(), -1, &rcGame, DT_LEFT | DT_TOP | DT_SINGLELINE);

    int hitZoneW = m_hitZoneBitmap ? static_cast<int>(m_hitZoneBitmap->GetWidth()) : kSquareSize;
    int hitZoneH = m_hitZoneBitmap ? static_cast<int>(m_hitZoneBitmap->GetHeight()) : kSquareSize;
    int hitCenterX = kHitZoneX + hitZoneW / 2;
    int hitY = h / 2 - hitZoneH / 2;

    // Score feedback label (with 150ms OutCubic slide-up animation)
    if (!m_lastHitText.empty()) {
        int animOffsetY = 0;
        if (m_scoreAnimActive) {
            long long dt = currentQpcMs() - m_scoreAnimStartMs;
            if (dt >= 150) {
                m_scoreAnimActive = false;
            } else {
                double t = static_cast<double>(dt) / 150.0;
                double ease = 1.0 - std::pow(1.0 - t, 3.0);
                animOffsetY = static_cast<int>(std::round(10.0 * (1.0 - ease)));
            }
        }
        int baseY = hitY - 51 - 20;
        int labelX = hitCenterX - 80;
        RECT rcScore = {labelX, baseY + animOffsetY, labelX + 161, baseY + animOffsetY + 51};
        SetTextColor(memDC, m_lastHitColor);
        DrawTextW(memDC, m_lastHitText.c_str(), -1, &rcScore, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    // HP label
    if (!m_hpText.empty()) {
        int labelX = hitCenterX - 80;
        int labelY = hitY + hitZoneH;
        RECT rcHp = {labelX, labelY, labelX + 161, labelY + 51};
        SetTextColor(memDC, m_hpColor);
        DrawTextW(memDC, m_hpText.c_str(), -1, &rcHp, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }

    SelectObject(memDC, oldFont);

    BitBlt(hdc, 0, 0, w, h, memDC, 0, 0, SRCCOPY);
    SelectObject(memDC, oldBmp);
    DeleteObject(memBmp);
    DeleteDC(memDC);

    EndPaint(m_hwnd, &ps);
}

void MainWindow::showSettingsDialog()
{
    SettingsValues vals;
    vals.hitVolume = m_config.hitVolume();
    vals.missVolume = m_config.missVolume();
    vals.musicVolume = m_config.musicVolume();
    vals.primaryKey = m_config.primaryKey();
    vals.secondaryKey = m_config.secondaryKey();

    SettingsDialog::show(m_hwnd, m_hInstance, vals, [this](const SettingsValues& updated) {
        m_config.setHitVolume(updated.hitVolume);
        m_config.setMissVolume(updated.missVolume);
        m_config.setMusicVolume(updated.musicVolume);
        m_config.setPrimaryKey(updated.primaryKey);
        m_config.setSecondaryKey(updated.secondaryKey);
        applySettings();
    });
}

void MainWindow::applySettings()
{
    m_audio.setHitVolume(m_config.hitVolume());
    m_audio.setMissVolume(m_config.missVolume());
    m_audio.setMusicVolume(m_config.musicVolume());

    m_primaryKey = m_config.primaryKey();
    m_secondaryKey = m_config.secondaryKey();

    m_config.saveSettings();
}

void MainWindow::restartTimer()
{
    QueryPerformanceCounter(&m_gameStartQpc);
}

long long MainWindow::elapsedMs() const
{
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    return (now.QuadPart - m_gameStartQpc.QuadPart) * 1000LL / m_qpcFreq.QuadPart;
}

double MainWindow::elapsedExactMs() const
{
    LARGE_INTEGER now = {};
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart - m_gameStartQpc.QuadPart) * 1000.0 /
           static_cast<double>(m_qpcFreq.QuadPart);
}

long long MainWindow::currentQpcMs()
{
    LARGE_INTEGER freq = {};
    LARGE_INTEGER now = {};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&now);
    return now.QuadPart * 1000LL / freq.QuadPart;
}
