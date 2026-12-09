#include <windows.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <mmsystem.h>

#include "MainWindow.h"

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow)
{
    timeBeginPeriod(1);

    INITCOMMONCONTROLSEX icc = {};
    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_BAR_CLASSES;
    InitCommonControlsEx(&icc);

    Gdiplus::GdiplusStartupInput gdiplusStartupInput;
    ULONG_PTR gdiplusToken = 0;
    Gdiplus::GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, nullptr);

    int exitCode = 0;
    {
        MainWindow window(hInstance);
        if (!window.create(nCmdShow)) {
            Gdiplus::GdiplusShutdown(gdiplusToken);
            return 1;
        }

        MSG msg = {};
        while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        exitCode = static_cast<int>(msg.wParam);
    }

    Gdiplus::GdiplusShutdown(gdiplusToken);
    timeEndPeriod(1);
    return exitCode;
}
