#include "SettingsDialog.h"
#include "resource.h"

#include <commctrl.h>
#include <cstdio>

namespace {
constexpr wchar_t PROP_DIALOG_PTR[] = L"BeatKeySettingsDlgPtr";
constexpr wchar_t PROP_ORIG_PROC[]  = L"BeatKeyOrigBtnProc";
} // namespace

bool SettingsDialog::show(HWND parent,
                          HINSTANCE hInstance,
                          SettingsValues& values,
                          std::function<void(const SettingsValues&)> onApply)
{
    SettingsDialog dlg;
    dlg.m_values = values;
    dlg.m_onApply = std::move(onApply);

    INT_PTR res = DialogBoxParamW(hInstance,
                                  MAKEINTRESOURCEW(IDD_SETTINGS),
                                  parent,
                                  dialogProc,
                                  reinterpret_cast<LPARAM>(&dlg));
    if (res == IDOK) {
        values = dlg.m_values;
        return true;
    }
    return false;
}

std::wstring SettingsDialog::keyToString(int vk)
{
    switch (vk) {
    case VK_SPACE:  return L"Пробел";
    case VK_RETURN: return L"Enter";
    case VK_UP:     return L"Стрелка вверх";
    case VK_DOWN:   return L"Стрелка вниз";
    case VK_LEFT:   return L"Стрелка влево";
    case VK_RIGHT:  return L"Стрелка вправо";
    case VK_TAB:    return L"Tab";
    case VK_ESCAPE: return L"Esc";
    case VK_BACK:   return L"Backspace";
    case VK_CAPITAL:return L"Caps Lock";
    case VK_DELETE: return L"Delete";
    case VK_HOME:   return L"Home";
    case VK_END:    return L"End";
    case VK_PRIOR:  return L"Page Up";
    case VK_NEXT:   return L"Page Down";
    case VK_OEM_1:  return L";";
    default:
        break;
    }

    if (vk >= 'A' && vk <= 'Z') {
        return std::wstring(1, static_cast<wchar_t>(vk));
    }
    if (vk >= '0' && vk <= '9') {
        return std::wstring(1, static_cast<wchar_t>(vk));
    }

    UINT scanCode = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
    wchar_t nameBuf[64] = {};
    if (scanCode != 0 && GetKeyNameTextW(static_cast<LONG>(scanCode << 16), nameBuf, 64) > 0) {
        return std::wstring(nameBuf);
    }

    wchar_t fallback[32] = {};
    swprintf_s(fallback, L"Key %d", vk);
    return fallback;
}

INT_PTR CALLBACK SettingsDialog::dialogProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    SettingsDialog* self = reinterpret_cast<SettingsDialog*>(
        GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
    case WM_INITDIALOG: {
        self = reinterpret_cast<SettingsDialog*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->onInit(hwnd);
        return TRUE;
    }

    case WM_COMMAND: {
        if (!self) break;
        int id = LOWORD(wParam);
        int code = HIWORD(wParam);

        if (code == BN_CLICKED) {
            if (id == IDC_PRIMARY_KEY) {
                self->beginKeyBind(hwnd, IDC_PRIMARY_KEY);
                return TRUE;
            }
            if (id == IDC_SECONDARY_KEY) {
                self->beginKeyBind(hwnd, IDC_SECONDARY_KEY);
                return TRUE;
            }
            if (id == IDC_APPLY) {
                self->readValuesFromControls(hwnd);
                if (self->m_onApply) {
                    self->m_onApply(self->m_values);
                }
                return TRUE;
            }
            if (id == IDOK) {
                self->readValuesFromControls(hwnd);
                if (self->m_onApply) {
                    self->m_onApply(self->m_values);
                }
                EndDialog(hwnd, IDOK);
                return TRUE;
            }
            if (id == IDCANCEL) {
                EndDialog(hwnd, IDCANCEL);
                return TRUE;
            }
        }
        break;
    }

    case WM_CLOSE:
        EndDialog(hwnd, IDCANCEL);
        return TRUE;

    default:
        break;
    }
    return FALSE;
}

LRESULT CALLBACK SettingsDialog::keyButtonSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    auto* self = reinterpret_cast<SettingsDialog*>(GetPropW(hwnd, PROP_DIALOG_PTR));
    auto origProc = reinterpret_cast<WNDPROC>(GetPropW(hwnd, PROP_ORIG_PROC));

    if (self && self->m_isWaitingForKey && GetDlgCtrlID(hwnd) == self->m_activeKeyControlId) {
        if (msg == WM_GETDLGCODE) {
            return DLGC_WANTALLKEYS;
        }
        if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
            // Ignore auto-repeat
            if ((lParam & (1LL << 30)) != 0) {
                return 0;
            }
            int vk = static_cast<int>(wParam);
            if (vk == VK_SHIFT || vk == VK_CONTROL || vk == VK_MENU ||
                vk == VK_LWIN || vk == VK_RWIN ||
                vk == VK_LSHIFT || vk == VK_RSHIFT ||
                vk == VK_LCONTROL || vk == VK_RCONTROL ||
                vk == VK_LMENU || vk == VK_RMENU) {
                return 0;
            }

            HWND dlgHwnd = GetParent(hwnd);
            if (vk == VK_ESCAPE) {
                self->finishKeyBind(dlgHwnd, 0, true);
            } else {
                self->finishKeyBind(dlgHwnd, vk, false);
            }
            return 0;
        }
    }

    if (msg == WM_NCDESTROY) {
        RemovePropW(hwnd, PROP_DIALOG_PTR);
        RemovePropW(hwnd, PROP_ORIG_PROC);
    }

    return origProc ? CallWindowProcW(origProc, hwnd, msg, wParam, lParam)
                    : DefWindowProcW(hwnd, msg, wParam, lParam);
}

void SettingsDialog::onInit(HWND hwnd)
{
    HWND hitSlider = GetDlgItem(hwnd, IDC_HIT_SLIDER);
    HWND missSlider = GetDlgItem(hwnd, IDC_MISS_SLIDER);
    HWND musicSlider = GetDlgItem(hwnd, IDC_MUSIC_SLIDER);

    SendMessageW(hitSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(missSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(musicSlider, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));

    SendMessageW(hitSlider, TBM_SETPOS, TRUE, static_cast<LPARAM>(m_values.hitVolume * 100.0f));
    SendMessageW(missSlider, TBM_SETPOS, TRUE, static_cast<LPARAM>(m_values.missVolume * 100.0f));
    SendMessageW(musicSlider, TBM_SETPOS, TRUE, static_cast<LPARAM>(m_values.musicVolume * 100.0f));

    SetDlgItemTextW(hwnd, IDC_PRIMARY_KEY, keyToString(m_values.primaryKey).c_str());
    SetDlgItemTextW(hwnd, IDC_SECONDARY_KEY, keyToString(m_values.secondaryKey).c_str());

    auto subclassBtn = [this](HWND btn) {
        SetPropW(btn, PROP_DIALOG_PTR, reinterpret_cast<HANDLE>(this));
        WNDPROC orig = reinterpret_cast<WNDPROC>(
            SetWindowLongPtrW(btn, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(keyButtonSubclassProc)));
        SetPropW(btn, PROP_ORIG_PROC, reinterpret_cast<HANDLE>(orig));
    };

    subclassBtn(GetDlgItem(hwnd, IDC_PRIMARY_KEY));
    subclassBtn(GetDlgItem(hwnd, IDC_SECONDARY_KEY));
}

void SettingsDialog::readValuesFromControls(HWND hwnd)
{
    int hitPos = static_cast<int>(SendDlgItemMessageW(hwnd, IDC_HIT_SLIDER, TBM_GETPOS, 0, 0));
    int missPos = static_cast<int>(SendDlgItemMessageW(hwnd, IDC_MISS_SLIDER, TBM_GETPOS, 0, 0));
    int musicPos = static_cast<int>(SendDlgItemMessageW(hwnd, IDC_MUSIC_SLIDER, TBM_GETPOS, 0, 0));

    m_values.hitVolume = hitPos / 100.0f;
    m_values.missVolume = missPos / 100.0f;
    m_values.musicVolume = musicPos / 100.0f;
}

void SettingsDialog::beginKeyBind(HWND hwnd, int controlId)
{
    if (m_isWaitingForKey && m_activeKeyControlId != 0 && m_activeKeyControlId != controlId) {
        finishKeyBind(hwnd, 0, true);
    }

    m_isWaitingForKey = true;
    m_activeKeyControlId = controlId;
    SetDlgItemTextW(hwnd, controlId, L"Нажмите клавишу...");
    SetFocus(GetDlgItem(hwnd, controlId));
}

void SettingsDialog::finishKeyBind(HWND hwnd, int vk, bool cancelled)
{
    if (!cancelled) {
        if (m_activeKeyControlId == IDC_PRIMARY_KEY) {
            m_values.primaryKey = vk;
        } else if (m_activeKeyControlId == IDC_SECONDARY_KEY) {
            m_values.secondaryKey = vk;
        }
    }

    int boundKey = (m_activeKeyControlId == IDC_PRIMARY_KEY)
                       ? m_values.primaryKey
                       : m_values.secondaryKey;
    SetDlgItemTextW(hwnd, m_activeKeyControlId, keyToString(boundKey).c_str());

    m_isWaitingForKey = false;
    m_activeKeyControlId = 0;
    SetFocus(hwnd);
}
