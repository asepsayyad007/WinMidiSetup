#pragma once

#include <windows.h>
#include <shellapi.h>
#include <string>
#include <functional>

namespace WinMidiSetup::UI {

class TrayIcon {
public:
    using MenuActionCallback = std::function<void(int commandId)>;

    TrayIcon(HWND hWnd, UINT uCallbackMessage, UINT uId = 1001);
    ~TrayIcon();

    bool Create(HICON hIcon, const std::wstring& tooltip);
    void Destroy();
    void SetTooltip(const std::wstring& tooltip);
    void ShowBalloon(const std::wstring& title, const std::wstring& message, DWORD infoFlags = NIIF_INFO);

    void ShowContextMenu(HMENU hMenu, POINT pt);

private:
    HWND m_hWnd = nullptr;
    UINT m_uId = 1001;
    UINT m_uCallbackMessage = WM_USER + 1;
    NOTIFYICONDATAW m_nid{};
    bool m_created = false;
};

} // namespace WinMidiSetup::UI
