#pragma once

#include <windows.h>
#include <functional>
#include <string>

struct SettingsValues {
    float hitVolume = 0.4f;
    float missVolume = 0.4f;
    float musicVolume = 0.5f;
    int primaryKey = VK_SPACE;
    int secondaryKey = 'X';
};

class SettingsDialog
{
public:
    static bool show(HWND parent,
                     HINSTANCE hInstance,
                     SettingsValues& values,
                     std::function<void(const SettingsValues&)> onApply);

    static std::wstring keyToString(int vk);

private:
    static INT_PTR CALLBACK dialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK keyButtonSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void onInit(HWND hwnd);
    void readValuesFromControls(HWND hwnd);
    void beginKeyBind(HWND hwnd, int controlId);
    void finishKeyBind(HWND hwnd, int vk, bool cancelled);

    SettingsValues m_values;
    std::function<void(const SettingsValues&)> m_onApply;

    bool m_isWaitingForKey = false;
    int m_activeKeyControlId = 0;
    WNDPROC m_origPrimaryProc = nullptr;
    WNDPROC m_origSecondaryProc = nullptr;
};
