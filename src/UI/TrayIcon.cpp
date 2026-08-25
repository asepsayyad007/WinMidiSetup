#include "UI/TrayIcon.h"

namespace WinMidiSetup::UI {

TrayIcon::TrayIcon(HWND hWnd, UINT uCallbackMessage, UINT uId)
    : m_hWnd(hWnd), m_uCallbackMessage(uCallbackMessage), m_uId(uId) {}

TrayIcon::~TrayIcon() {
    Destroy();
}

bool TrayIcon::Create(HICON hIcon, const std::wstring& tooltip) {
    if (m_created) return true;

    ZeroMemory(&m_nid, sizeof(m_nid));
    m_nid.cbSize = sizeof(NOTIFYICONDATAW);
    m_nid.hWnd = m_hWnd;
    m_nid.uID = m_uId;
    m_nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    m_nid.uCallbackMessage = m_uCallbackMessage;
    m_nid.hIcon = hIcon ? hIcon : LoadIconW(nullptr, IDI_APPLICATION);

    wcsncpy_s(m_nid.szTip, tooltip.c_str(), 127);

    m_created = Shell_NotifyIconW(NIM_ADD, &m_nid) == TRUE;
    return m_created;
}

void TrayIcon::Destroy() {
    if (m_created) {
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        m_created = false;
    }
}

void TrayIcon::SetTooltip(const std::wstring& tooltip) {
    if (!m_created) return;
    wcsncpy_s(m_nid.szTip, tooltip.c_str(), 127);
    m_nid.uFlags = NIF_TIP;
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::ShowBalloon(const std::wstring& title, const std::wstring& message, DWORD infoFlags) {
    if (!m_created) return;
    m_nid.uFlags = NIF_INFO;
    wcsncpy_s(m_nid.szInfoTitle, title.c_str(), 63);
    wcsncpy_s(m_nid.szInfo, message.c_str(), 255);
    m_nid.dwInfoFlags = infoFlags;
    Shell_NotifyIconW(NIM_MODIFY, &m_nid);
}

void TrayIcon::ShowContextMenu(HMENU hMenu, POINT pt) {
    if (!hMenu || !m_hWnd) return;
    SetForegroundWindow(m_hWnd);
    TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, nullptr);
    PostMessage(m_hWnd, WM_NULL, 0, 0);
}

} // namespace WinMidiSetup::UI
