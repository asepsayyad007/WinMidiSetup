#include "UI/MainWindow.h"
#include "UI/Theme.h"
#include "UI/CustomControls.h"
#include "Logging/Logger.h"
#include <commctrl.h>
#include <windowsx.h>
#include <sstream>
#include <iomanip>

#pragma comment(lib, "comctl32.lib")

namespace WinMidiSetup::UI {

constexpr UINT_PTR TIMER_UI_REFRESH = 1001;
constexpr UINT WM_TRAY_CALLBACK = WM_USER + 100;

// Command IDs
enum ControlIds {
    ID_BTN_START_STOP = 2001,
    ID_COMBO_SOURCE,
    ID_COMBO_PROFILE,
    ID_BTN_SAVE_PROFILE,
    ID_SLIDER_MASTER_VOL,
    ID_BTN_MASTER_MUTE,
    ID_COMBO_TONE_MODE,
    ID_SLIDER_TONE_FREQ,
    ID_BTN_DIAGNOSTICS,

    ID_TRAY_OPEN = 3001,
    ID_TRAY_TOGGLE_ROUTING,
    ID_TRAY_MUTE_ALL,
    ID_TRAY_EXIT,

    ID_DEVICE_BASE = 4000
};

MainWindow::MainWindow() {
    m_router = std::make_shared<Audio::AudioRouter>();

    // Prepare default test tone source
    Audio::AudioFormat internalFmt;
    internalFmt.sampleRate = 48000;
    internalFmt.channels = 2;
    internalFmt.sampleFormat = Audio::SampleFormat::Float32;

    m_testToneSource = std::make_shared<Audio::TestToneSource>();
    m_testToneSource->Initialize(internalFmt);
    m_testToneSource->SetToneMode(Audio::ToneMode::SineWave);
    m_testToneSource->SetFrequency(1000.0f);
    m_testToneSource->SetAmplitude(0.4f);

    // Prepare loopback source
    m_loopbackSource = std::make_shared<Audio::WASAPILoopbackSource>();
    m_loopbackSource->Initialize(internalFmt);

    // Default to Loopback Source (System Audio)
    m_router->SetAudioSource(m_loopbackSource);

    m_deviceEnumerator = std::make_unique<Devices::DeviceEnumerator>();

    const auto& theme = GetTheme();
    m_hBrushBg = CreateSolidBrush(theme.background);
    m_hBrushHeader = CreateSolidBrush(theme.headerBg);
    m_hBrushCard = CreateSolidBrush(theme.cardBg);
    m_hBrushMasterPanel = CreateSolidBrush(theme.masterPanelBg);
}

MainWindow::~MainWindow() {
    if (m_hFontAppTitle) DeleteObject(m_hFontAppTitle);
    if (m_hFontSection) DeleteObject(m_hFontSection);
    if (m_hFontDeviceTitle) DeleteObject(m_hFontDeviceTitle);
    if (m_hFontRegular) DeleteObject(m_hFontRegular);
    if (m_hFontSmall) DeleteObject(m_hFontSmall);
    if (m_hFontBadge) DeleteObject(m_hFontBadge);
    if (m_hFontMono) DeleteObject(m_hFontMono);

    if (m_hBrushBg) DeleteObject(m_hBrushBg);
    if (m_hBrushHeader) DeleteObject(m_hBrushHeader);
    if (m_hBrushCard) DeleteObject(m_hBrushCard);
    if (m_hBrushMasterPanel) DeleteObject(m_hBrushMasterPanel);
}

void MainWindow::InitializeFonts() {
    m_hFontAppTitle = CreateFontW(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Display");
    if (!m_hFontAppTitle) {
        m_hFontAppTitle = CreateFontW(24, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    }

    m_hFontSection = CreateFontW(16, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
    m_hFontDeviceTitle = CreateFontW(16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI Variable Text");
    m_hFontRegular = CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontSmall = CreateFontW(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontBadge = CreateFontW(11, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontMono = CreateFontW(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Cascadia Code");
    if (!m_hFontMono) {
        m_hFontMono = CreateFontW(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");
    }
}

bool MainWindow::Create(HINSTANCE hInstance, int nCmdShow) {
    m_hInstance = hInstance;

    INITCOMMONCONTROLSEX icex;
    icex.dwSize = sizeof(INITCOMMONCONTROLSEX);
    icex.dwICC = ICC_WIN95_CLASSES | ICC_STANDARD_CLASSES | ICC_BAR_CLASSES;
    InitCommonControlsEx(&icex);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = MainWindow::WndProc;
    wc.hInstance = hInstance;
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = m_hBrushBg;
    wc.lpszClassName = L"WinMidiSetupMainWindowClass";
    wc.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);

    RegisterClassExW(&wc);
    InitializeFonts();

    int winWidth = 980;
    int winHeight = 740;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenW - winWidth) / 2;
    int posY = (screenH - winHeight) / 2;

    m_hWnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"WinMidiSetup Pro — Multi-Output Audio Studio",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VSCROLL,
        posX, posY, winWidth, winHeight,
        nullptr,
        nullptr,
        hInstance,
        this
    );

    if (!m_hWnd) return false;

    // Initialize System Tray Icon
    m_trayIcon = std::make_unique<TrayIcon>(m_hWnd, WM_TRAY_CALLBACK, 1001);
    m_trayIcon->Create(LoadIconW(nullptr, IDI_APPLICATION), L"WinMidiSetup Pro — Multi-Output Router");

    // Initialize Device Enumerator
    m_deviceEnumerator->Initialize();
    m_deviceEnumerator->SetOnDeviceListChanged([this](const std::vector<Devices::AudioDeviceInfo>&) {
        PostMessageW(m_hWnd, WM_USER + 200, 0, 0);
    });

    InitializeControls();
    RefreshDeviceList();

    // Start 30 FPS timer for real-time VU meters & statistics
    SetTimer(m_hWnd, TIMER_UI_REFRESH, 33, nullptr);

    ShowWindow(m_hWnd, nCmdShow);
    UpdateWindow(m_hWnd);

    return true;
}

void MainWindow::RunMessageLoop() {
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

LRESULT CALLBACK MainWindow::WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* pThis = nullptr;
    if (msg == WM_NCCREATE) {
        auto* pCreate = reinterpret_cast<CREATESTRUCTW*>(lParam);
        pThis = reinterpret_cast<MainWindow*>(pCreate->lpCreateParams);
        SetWindowLongPtrW(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(pThis));
    } else {
        pThis = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hWnd, GWLP_USERDATA));
    }

    if (pThis) {
        return pThis->HandleMessage(hWnd, msg, wParam, lParam);
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

LRESULT MainWindow::HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_SIZE:
            UpdateLayout();
            InvalidateRect(hWnd, nullptr, FALSE);
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            OnPaint(hdc);
            EndPaint(hWnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1; // Double buffering handles background

        case WM_TIMER:
            if (wParam == TIMER_UI_REFRESH) {
                OnTimer();
            }
            return 0;

        case WM_CTLCOLORSTATIC: {
            HDC hdcStatic = reinterpret_cast<HDC>(wParam);
            HWND hwndStatic = reinterpret_cast<HWND>(lParam);
            SetBkMode(hdcStatic, TRANSPARENT);
            SetTextColor(hdcStatic, GetTheme().textSecondary);

            // Check if control is inside a card
            for (const auto& card : m_deviceCards) {
                if (hwndStatic == card.hLblVol || hwndStatic == card.hLblDelay || hwndStatic == card.hLblStatus) {
                    return reinterpret_cast<LRESULT>(m_hBrushCard);
                }
            }
            return reinterpret_cast<LRESULT>(m_hBrushMasterPanel);
        }

        case WM_CTLCOLORBTN: {
            return reinterpret_cast<LRESULT>(m_hBrushCard);
        }

        case WM_DRAWITEM: {
            auto* pDraw = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
            if (!pDraw) break;

            if (pDraw->CtlID == ID_BTN_START_STOP) {
                std::wstring btnText = m_isRouting ? L"⏹  STOP ROUTING" : L"▶  START ROUTING";
                bool isPressed = (pDraw->itemState & ODS_SELECTED);
                CustomControls::DrawHeroButton(pDraw->hDC, pDraw->rcItem, btnText, m_isRouting, m_heroBtnHovered, isPressed, m_hFontSection);
                return TRUE;
            } else if (pDraw->CtlID == ID_BTN_SAVE_PROFILE || pDraw->CtlID == ID_BTN_DIAGNOSTICS) {
                const auto& theme = GetTheme();
                bool isPressed = (pDraw->itemState & ODS_SELECTED);
                COLORREF bg = isPressed ? RGB(45, 53, 72) : RGB(36, 43, 58);
                HBRUSH b = CreateSolidBrush(bg);
                HPEN p = CreatePen(PS_SOLID, 1, theme.cardBorder);
                HBRUSH oldB = static_cast<HBRUSH>(SelectObject(pDraw->hDC, b));
                HPEN oldP = static_cast<HPEN>(SelectObject(pDraw->hDC, p));
                RoundRect(pDraw->hDC, pDraw->rcItem.left, pDraw->rcItem.top, pDraw->rcItem.right, pDraw->rcItem.bottom, 6, 6);
                SelectObject(pDraw->hDC, oldB);
                SelectObject(pDraw->hDC, oldP);
                DeleteObject(b);
                DeleteObject(p);

                SetBkMode(pDraw->hDC, TRANSPARENT);
                SetTextColor(pDraw->hDC, theme.textPrimary);
                SelectObject(pDraw->hDC, m_hFontRegular);
                std::wstring t = (pDraw->CtlID == ID_BTN_SAVE_PROFILE) ? L"💾 Save" : L"📊 Diagnostics";
                DrawTextW(pDraw->hDC, t.c_str(), static_cast<int>(t.length()), &pDraw->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                return TRUE;
            } else if (pDraw->CtlID == ID_BTN_MASTER_MUTE) {
                const auto& theme = GetTheme();
                bool muted = m_router->IsMasterMuted();
                COLORREF bg = muted ? RGB(239, 68, 68) : RGB(45, 53, 72);
                HBRUSH b = CreateSolidBrush(bg);
                HPEN p = CreatePen(PS_SOLID, 1, muted ? RGB(248, 113, 113) : theme.cardBorder);
                HBRUSH oldB = static_cast<HBRUSH>(SelectObject(pDraw->hDC, b));
                HPEN oldP = static_cast<HPEN>(SelectObject(pDraw->hDC, p));
                RoundRect(pDraw->hDC, pDraw->rcItem.left, pDraw->rcItem.top, pDraw->rcItem.right, pDraw->rcItem.bottom, 6, 6);
                SelectObject(pDraw->hDC, oldB);
                SelectObject(pDraw->hDC, oldP);
                DeleteObject(b);
                DeleteObject(p);

                SetBkMode(pDraw->hDC, TRANSPARENT);
                SetTextColor(pDraw->hDC, RGB(255, 255, 255));
                SelectObject(pDraw->hDC, m_hFontBadge);
                std::wstring t = muted ? L"🔇 MUTED" : L"🔊 MUTE";
                DrawTextW(pDraw->hDC, t.c_str(), static_cast<int>(t.length()), &pDraw->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                return TRUE;
            } else {
                // Check device toggle switches & mute buttons
                for (auto& card : m_deviceCards) {
                    if (pDraw->hwndItem == card.hCheckEnable) {
                        CustomControls::DrawToggleSwitch(pDraw->hDC, pDraw->rcItem, card.isEnabled, card.isHovered);
                        return TRUE;
                    } else if (pDraw->hwndItem == card.hBtnMute) {
                        const auto& theme = GetTheme();
                        COLORREF bg = card.isMuted ? theme.accentRed : RGB(36, 43, 58);
                        HBRUSH b = CreateSolidBrush(bg);
                        HPEN p = CreatePen(PS_SOLID, 1, card.isMuted ? RGB(248, 113, 113) : theme.cardBorder);
                        HBRUSH oldB = static_cast<HBRUSH>(SelectObject(pDraw->hDC, b));
                        HPEN oldP = static_cast<HPEN>(SelectObject(pDraw->hDC, p));
                        RoundRect(pDraw->hDC, pDraw->rcItem.left, pDraw->rcItem.top, pDraw->rcItem.right, pDraw->rcItem.bottom, 6, 6);
                        SelectObject(pDraw->hDC, oldB);
                        SelectObject(pDraw->hDC, oldP);
                        DeleteObject(b);
                        DeleteObject(p);

                        SetBkMode(pDraw->hDC, TRANSPARENT);
                        SetTextColor(pDraw->hDC, RGB(255, 255, 255));
                        SelectObject(pDraw->hDC, m_hFontBadge);
                        std::wstring t = card.isMuted ? L"🔇" : L"🔊";
                        DrawTextW(pDraw->hDC, t.c_str(), static_cast<int>(t.length()), &pDraw->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
                        return TRUE;
                    }
                }
            }
            break;
        }

        case WM_HSCROLL: {
            HWND hScroll = reinterpret_cast<HWND>(lParam);
            if (hScroll == m_hSliderMasterVol) {
                int pos = static_cast<int>(SendMessageW(hScroll, TBM_GETPOS, 0, 0));
                float vol = pos / 100.0f;
                m_router->SetMasterVolume(vol);
                std::wstring str = std::to_wstring(pos) + L"%";
                SetWindowTextW(m_hLblMasterVol, str.c_str());
            } else if (hScroll == m_hSliderToneFreq) {
                int pos = static_cast<int>(SendMessageW(hScroll, TBM_GETPOS, 0, 0));
                m_testToneSource->SetFrequency(static_cast<float>(pos));
                std::wstring str = std::to_wstring(pos) + L" Hz";
                SetWindowTextW(m_hLblToneFreq, str.c_str());
            } else {
                for (auto& card : m_deviceCards) {
                    if (hScroll == card.hSliderVol) {
                        int pos = static_cast<int>(SendMessageW(hScroll, TBM_GETPOS, 0, 0));
                        float vol = pos / 100.0f;
                        m_router->SetDeviceVolume(card.info.id, vol);
                        std::wstring str = std::to_wstring(pos) + L"%";
                        SetWindowTextW(card.hLblVol, str.c_str());
                        break;
                    } else if (hScroll == card.hSliderDelay) {
                        int pos = static_cast<int>(SendMessageW(hScroll, TBM_GETPOS, 0, 0));
                        m_router->SetDeviceDelayMs(card.info.id, static_cast<double>(pos));
                        std::wstring str = std::to_wstring(pos) + L" ms";
                        SetWindowTextW(card.hLblDelay, str.c_str());
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);

            if (id == ID_BTN_START_STOP) {
                ToggleRouting();
            } else if (id == ID_COMBO_SOURCE && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(m_hComboSource, CB_GETCURSEL, 0, 0));
                SwitchAudioSource(sel);
            } else if (id == ID_COMBO_PROFILE && code == CBN_SELCHANGE) {
                wchar_t buf[128];
                int sel = static_cast<int>(SendMessageW(m_hComboProfile, CB_GETCURSEL, 0, 0));
                SendMessageW(m_hComboProfile, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(buf));
                ApplyProfile(Audio::WideToUtf8(buf));
            } else if (id == ID_BTN_SAVE_PROFILE) {
                wchar_t buf[128];
                GetWindowTextW(m_hComboProfile, buf, 128);
                SaveCurrentAsProfile(Audio::WideToUtf8(buf));
            } else if (id == ID_BTN_MASTER_MUTE) {
                bool isMuted = m_router->IsMasterMuted();
                m_router->SetMasterMute(!isMuted);
                InvalidateRect(m_hBtnMasterMute, nullptr, TRUE);
            } else if (id == ID_COMBO_TONE_MODE && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(m_hComboToneMode, CB_GETCURSEL, 0, 0));
                m_testToneSource->SetToneMode(static_cast<Audio::ToneMode>(sel));
            } else if (id == ID_BTN_DIAGNOSTICS) {
                std::string logStr = Logging::Logger::Instance().ExportLogsToString();
                std::wstring wLog = Audio::Utf8ToWide(logStr);
                MessageBoxW(m_hWnd, wLog.c_str(), L"WinMidiSetup — Live Diagnostics", MB_OK | MB_ICONINFORMATION);
            } else {
                // Check device toggle switches & mute buttons
                for (auto& card : m_deviceCards) {
                    if (id == GetDlgCtrlID(card.hCheckEnable)) {
                        card.isEnabled = !card.isEnabled;
                        m_router->SetDeviceEnabled(card.info.id, card.isEnabled);
                        InvalidateRect(card.hCheckEnable, nullptr, TRUE);
                        break;
                    } else if (id == GetDlgCtrlID(card.hBtnMute)) {
                        card.isMuted = !card.isMuted;
                        m_router->SetDeviceMute(card.info.id, card.isMuted);
                        InvalidateRect(card.hBtnMute, nullptr, TRUE);
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_TRAY_CALLBACK: {
            if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU) {
                POINT pt;
                GetCursorPos(&pt);
                ShowTrayMenu(pt);
            } else if (lParam == WM_LBUTTONDBLCLK) {
                ShowWindow(hWnd, SW_RESTORE);
                SetForegroundWindow(hWnd);
            }
            return 0;
        }

        case WM_USER + 200: // Hotplug event
            RefreshDeviceList();
            return 0;

        case WM_DESTROY:
            m_router->Stop();
            if (m_trayIcon) m_trayIcon->Destroy();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void MainWindow::InitializeControls() {
    // 1. Hero Start/Stop Routing Button (Owner Draw)
    m_hBtnStartStop = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        24, 18, 200, 44,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_START_STOP), m_hInstance, nullptr
    );

    // 2. Audio Source Selector Dropdown
    m_hComboSource = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        240, 24, 280, 200,
        m_hWnd, reinterpret_cast<HMENU>(ID_COMBO_SOURCE), m_hInstance, nullptr
    );
    SendMessageW(m_hComboSource, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);
    SendMessageW(m_hComboSource, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"🔈 Source: System Audio (Loopback)"));
    SendMessageW(m_hComboSource, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"🎛️ Source: Test Tone Synthesizer"));
    SendMessageW(m_hComboSource, CB_SETCURSEL, 0, 0);

    // 3. Profile Selector & Buttons
    m_hComboProfile = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        535, 24, 180, 200,
        m_hWnd, reinterpret_cast<HMENU>(ID_COMBO_PROFILE), m_hInstance, nullptr
    );
    SendMessageW(m_hComboProfile, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);

    auto profiles = Profiles::ProfileManager::Instance().GetProfiles();
    for (const auto& p : profiles) {
        SendMessageW(m_hComboProfile, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Audio::Utf8ToWide(p.name).c_str()));
    }
    SendMessageW(m_hComboProfile, CB_SETCURSEL, 0, 0);

    m_hBtnSaveProfile = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        725, 23, 75, 30,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_SAVE_PROFILE), m_hInstance, nullptr
    );

    m_hBtnDiagnostics = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        810, 23, 115, 30,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_DIAGNOSTICS), m_hInstance, nullptr
    );

    // 4. Master Volume Controls
    m_hSliderMasterVol = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
        140, 94, 200, 26,
        m_hWnd, reinterpret_cast<HMENU>(ID_SLIDER_MASTER_VOL), m_hInstance, nullptr
    );
    SendMessageW(m_hSliderMasterVol, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(m_hSliderMasterVol, TBM_SETPOS, TRUE, 85);

    m_hLblMasterVol = CreateWindowExW(
        0, L"STATIC", L"85%",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        350, 98, 48, 20,
        m_hWnd, nullptr, m_hInstance, nullptr
    );
    SendMessageW(m_hLblMasterVol, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontBadge), TRUE);

    m_hBtnMasterMute = CreateWindowExW(
        0, L"BUTTON", L"",
        WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        405, 93, 75, 26,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_MASTER_MUTE), m_hInstance, nullptr
    );

    // 5. Test Tone Controls
    m_hComboToneMode = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        550, 94, 150, 200,
        m_hWnd, reinterpret_cast<HMENU>(ID_COMBO_TONE_MODE), m_hInstance, nullptr
    );
    SendMessageW(m_hComboToneMode, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Sine Wave"));
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Left Channel"));
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Right Channel"));
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Alternating L/R"));
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Pink Noise"));
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Sync Pulses (1s)"));
    SendMessageW(m_hComboToneMode, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Frequency Sweep"));
    SendMessageW(m_hComboToneMode, CB_SETCURSEL, 0, 0);

    m_hSliderToneFreq = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
        710, 94, 130, 26,
        m_hWnd, reinterpret_cast<HMENU>(ID_SLIDER_TONE_FREQ), m_hInstance, nullptr
    );
    SendMessageW(m_hSliderToneFreq, TBM_SETRANGE, TRUE, MAKELPARAM(100, 5000));
    SendMessageW(m_hSliderToneFreq, TBM_SETPOS, TRUE, 1000);

    m_hLblToneFreq = CreateWindowExW(
        0, L"STATIC", L"1000 Hz",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        848, 98, 70, 20,
        m_hWnd, nullptr, m_hInstance, nullptr
    );
    SendMessageW(m_hLblToneFreq, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontBadge), TRUE);
}

void MainWindow::RefreshDeviceList() {
    for (auto& card : m_deviceCards) {
        if (card.hCheckEnable) DestroyWindow(card.hCheckEnable);
        if (card.hSliderVol) DestroyWindow(card.hSliderVol);
        if (card.hLblVol) DestroyWindow(card.hLblVol);
        if (card.hBtnMute) DestroyWindow(card.hBtnMute);
        if (card.hSliderDelay) DestroyWindow(card.hSliderDelay);
        if (card.hLblDelay) DestroyWindow(card.hLblDelay);
        if (card.hLblStatus) DestroyWindow(card.hLblStatus);
    }
    m_deviceCards.clear();

    auto devices = m_deviceEnumerator->EnumeratePlaybackDevices();
    int ctrlId = ID_DEVICE_BASE;

    for (const auto& dev : devices) {
        DeviceCardUI card;
        card.info = dev;

        // Auto-add to router
        m_router->AddOutputDevice(dev);

        // Custom Toggle Switch (Owner Draw)
        card.hCheckEnable = CreateWindowExW(
            0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 42, 22,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );

        // Volume Slider
        card.hSliderVol = CreateWindowExW(
            0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
            0, 0, 110, 24,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );
        SendMessageW(card.hSliderVol, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendMessageW(card.hSliderVol, TBM_SETPOS, TRUE, 100);

        // Volume Label Pill
        card.hLblVol = CreateWindowExW(
            0, L"STATIC", L"100%",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 42, 18,
            m_hWnd, nullptr, m_hInstance, nullptr
        );
        SendMessageW(card.hLblVol, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontBadge), TRUE);

        // Mute Button (Owner Draw)
        card.hBtnMute = CreateWindowExW(
            0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
            0, 0, 36, 24,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );

        // Delay Slider (0 to 500 ms)
        card.hSliderDelay = CreateWindowExW(
            0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
            0, 0, 110, 24,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );
        SendMessageW(card.hSliderDelay, TBM_SETRANGE, TRUE, MAKELPARAM(0, 500));
        SendMessageW(card.hSliderDelay, TBM_SETPOS, TRUE, 0);

        // Delay Label Pill
        card.hLblDelay = CreateWindowExW(
            0, L"STATIC", L"0 ms",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 48, 18,
            m_hWnd, nullptr, m_hInstance, nullptr
        );
        SendMessageW(card.hLblDelay, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontBadge), TRUE);

        // Telemetry status text
        card.hLblStatus = CreateWindowExW(
            0, L"STATIC", L"● Ready",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 400, 18,
            m_hWnd, nullptr, m_hInstance, nullptr
        );
        SendMessageW(card.hLblStatus, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontMono), TRUE);

        m_deviceCards.push_back(card);
    }

    UpdateLayout();
    InvalidateRect(m_hWnd, nullptr, FALSE);
}

void MainWindow::UpdateLayout() {
    RECT rcClient;
    GetClientRect(m_hWnd, &rcClient);
    int clientWidth = rcClient.right - rcClient.left;

    // Position Header elements
    SetWindowPos(m_hBtnStartStop, nullptr, 24, 18, 200, 44, SWP_NOZORDER);
    SetWindowPos(m_hComboSource, nullptr, 236, 26, 270, 32, SWP_NOZORDER);
    SetWindowPos(m_hComboProfile, nullptr, 518, 26, 180, 32, SWP_NOZORDER);
    SetWindowPos(m_hBtnSaveProfile, nullptr, 710, 24, 85, 32, SWP_NOZORDER);
    SetWindowPos(m_hBtnDiagnostics, nullptr, 805, 24, 130, 32, SWP_NOZORDER);

    // Master Panel Rect
    m_masterPanelRect = { 24, 76, clientWidth - 24, 160 };

    // Position Master Controls
    SetWindowPos(m_hSliderMasterVol, nullptr, 140, 92, 170, 24, SWP_NOZORDER);
    SetWindowPos(m_hLblMasterVol, nullptr, 316, 96, 44, 18, SWP_NOZORDER);
    SetWindowPos(m_hBtnMasterMute, nullptr, 368, 92, 70, 24, SWP_NOZORDER);

    SetWindowPos(m_hComboToneMode, nullptr, 520, 92, 140, 28, SWP_NOZORDER);
    SetWindowPos(m_hSliderToneFreq, nullptr, 670, 92, 140, 24, SWP_NOZORDER);
    SetWindowPos(m_hLblToneFreq, nullptr, 818, 96, 60, 18, SWP_NOZORDER);

    // Master VU meter rect inside master panel
    m_masterMeterRect = { 36, 126, clientWidth - 36, 148 };

    // Position Device Cards
    int cardY = 210;
    int cardHeight = 98;
    int cardMargin = 12;
    int cardWidth = clientWidth - 48;

    for (auto& card : m_deviceCards) {
        card.cardRect = { 24, cardY, 24 + cardWidth, cardY + cardHeight };

        // Toggle switch on the left
        SetWindowPos(card.hCheckEnable, nullptr, 40, cardY + 22, 42, 22, SWP_NOZORDER);

        // Volume controls
        SetWindowPos(card.hSliderVol, nullptr, 96, cardY + 58, 95, 22, SWP_NOZORDER);
        SetWindowPos(card.hLblVol, nullptr, 196, cardY + 62, 38, 16, SWP_NOZORDER);
        SetWindowPos(card.hBtnMute, nullptr, 238, cardY + 58, 30, 22, SWP_NOZORDER);

        // Delay controls
        SetWindowPos(card.hSliderDelay, nullptr, 350, cardY + 58, 95, 22, SWP_NOZORDER);
        SetWindowPos(card.hLblDelay, nullptr, 452, cardY + 62, 46, 16, SWP_NOZORDER);

        // Status telemetry label
        SetWindowPos(card.hLblStatus, nullptr, 510, cardY + 62, 420, 18, SWP_NOZORDER);

        // VU meter rect on the right
        card.meterRect = { 24 + cardWidth - 260, cardY + 16, 24 + cardWidth - 20, cardY + 42 };

        cardY += cardHeight + cardMargin;
    }
}

void MainWindow::OnTimer() {
    try {
        // 1. Update Master VU Meter
        float mPeakL = 0.0f, mPeakR = 0.0f;
        m_router->GetMasterPeakLevels(mPeakL, mPeakR);
        m_masterVuMeter.UpdateLevels(mPeakL, mPeakR);

        // 2. Update Device VU Meters & Stats by Device ID
        auto stats = m_router->GetStats();
        for (auto& card : m_deviceCards) {
            for (const auto& chStats : stats.channelStats) {
                if (chStats.deviceId == card.info.id) {
                    card.vuMeter.UpdateLevels(chStats.peakLeft, chStats.peakRight);

                    std::ostringstream ss;
                    if (chStats.rendererState == Audio::RendererState::Running) {
                        ss << "● STREAMING  ·  " << std::fixed << std::setprecision(1) << chStats.estimatedLatencyMs << " ms latency"
                           << "  ·  " << std::showpos << chStats.driftPPM << " ppm drift"
                           << "  ·  " << chStats.underrunCount << " underruns";
                    } else if (chStats.rendererState == Audio::RendererState::Recovering) {
                        ss << "● RECOVERING (Standby)";
                    } else {
                        ss << "○ READY";
                    }

                    std::wstring wStr = Audio::Utf8ToWide(ss.str());
                    if (card.hLblStatus) {
                        SetWindowTextW(card.hLblStatus, wStr.c_str());
                    }
                    break;
                }
            }
        }

        // Invalidate meter areas for fluid 30fps repaint
        InvalidateRect(m_hWnd, &m_masterMeterRect, FALSE);
        for (const auto& card : m_deviceCards) {
            InvalidateRect(m_hWnd, &card.meterRect, FALSE);
        }
    } catch (...) {}
}

void MainWindow::OnPaint(HDC hdc) {
    RECT rcClient;
    GetClientRect(m_hWnd, &rcClient);
    int width = rcClient.right - rcClient.left;
    int height = rcClient.bottom - rcClient.top;

    // Double buffering
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, width, height);
    HBITMAP oldBitmap = static_cast<HBITMAP>(SelectObject(memDC, memBitmap));

    const auto& theme = GetTheme();

    // 1. Background Obsidian Canvas
    HBRUSH bgBrush = CreateSolidBrush(theme.background);
    FillRect(memDC, &rcClient, bgBrush);
    DeleteObject(bgBrush);

    SetBkMode(memDC, TRANSPARENT);

    // 2. Master Control Panel Card
    CustomControls::DrawCardFrame(memDC, m_masterPanelRect, false, m_isRouting);

    SelectObject(memDC, m_hFontBadge);
    SetTextColor(memDC, theme.textDim);
    TextOutW(memDC, 36, 96, L"MASTER VOLUME:", 14);
    TextOutW(memDC, 470, 96, L"TEST TONE:", 10);

    // Master VU Meter label & drawing
    TextOutW(memDC, 36, 128, L"MONITOR (L / R)", 15);
    m_masterVuMeter.Draw(memDC, m_masterMeterRect);

    // 3. Section Title
    SelectObject(memDC, m_hFontSection);
    SetTextColor(memDC, theme.textPrimary);
    TextOutW(memDC, 24, 180, L"OUTPUT DEVICES RACK", 19);

    // 4. Draw Device Cards
    for (const auto& card : m_deviceCards) {
        CustomControls::DrawCardFrame(memDC, card.cardRect, false, card.isEnabled && m_isRouting);

        // Friendly Name
        SelectObject(memDC, m_hFontDeviceTitle);
        SetTextColor(memDC, card.isEnabled ? theme.textPrimary : theme.textDim);
        std::wstring nameW = Audio::Utf8ToWide(card.info.friendlyName);
        TextOutW(memDC, card.cardRect.left + 72, card.cardRect.top + 16, nameW.c_str(), static_cast<int>(nameW.size()));

        // Format & Device Type Badges
        COLORREF bBg, bFg;
        if (card.info.isBluetooth) {
            bBg = theme.badgeBgBluetooth; bFg = theme.badgeTextBluetooth;
        } else if (card.info.isUSB) {
            bBg = theme.badgeBgSpeaker; bFg = theme.badgeTextSpeaker;
        } else {
            bBg = theme.badgeBgHDMI; bFg = theme.badgeTextHDMI;
        }

        std::wstring typeStr = L" " + Audio::Utf8ToWide(card.info.GetDeviceTypeString()) + L" ";
        CustomControls::DrawBadgePill(memDC, card.cardRect.left + 72, card.cardRect.top + 36, typeStr, bBg, bFg, m_hFontBadge);

        // Format specification string
        SelectObject(memDC, m_hFontSmall);
        SetTextColor(memDC, theme.textDim);
        std::wstring fmtStr = L"·  " + Audio::Utf8ToWide(card.info.nativeFormat.ToString());
        TextOutW(memDC, card.cardRect.left + 185, card.cardRect.top + 38, fmtStr.c_str(), static_cast<int>(fmtStr.size()));

        // Sliders sub-labels
        SelectObject(memDC, m_hFontBadge);
        SetTextColor(memDC, theme.textMuted);
        TextOutW(memDC, card.cardRect.left + 40, card.cardRect.top + 60, L"VOL", 3);
        TextOutW(memDC, card.cardRect.left + 295, card.cardRect.top + 60, L"DELAY", 5);

        // Device VU Meter
        card.vuMeter.Draw(memDC, card.meterRect);
    }

    // Blit from backbuffer
    BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);
}

void MainWindow::StartRouting() {
    LOG_INFO("[Timeline] User clicked START ROUTING. Initializing audio distribution pipeline...");
    if (m_isRouting) return;

    try {
        bool started = m_router->Start();
        if (started) {
            m_isRouting = true;
            InvalidateRect(m_hBtnStartStop, nullptr, TRUE);
            m_trayIcon->SetTooltip(L"WinMidiSetup Pro — Routing Active");
            LOG_INFO("[Timeline] Audio Router started successfully. Live audio streaming active.");
        }
    } catch (const std::exception& ex) {
        LOG_ERROR("[Timeline] Exception in StartRouting: " << ex.what());
    }
}

void MainWindow::StopRouting() {
    LOG_INFO("[Timeline] User clicked STOP ROUTING.");
    if (!m_isRouting) return;
    try {
        m_router->Stop();
    } catch (const std::exception& ex) {
        LOG_ERROR("[Timeline] Exception in StopRouting: " << ex.what());
    }
    m_isRouting = false;
    InvalidateRect(m_hBtnStartStop, nullptr, TRUE);
    m_trayIcon->SetTooltip(L"WinMidiSetup Pro — Stopped");
    LOG_INFO("[Timeline] Audio Router stopped cleanly.");
}

void MainWindow::ToggleRouting() {
    if (m_isRouting) {
        StopRouting();
    } else {
        StartRouting();
    }
}

void MainWindow::SwitchAudioSource(int sourceIndex) {
    if (sourceIndex == 0) {
        m_router->SetAudioSource(m_loopbackSource);
        LOG_INFO("Switched source to System Audio Loopback.");
    } else {
        m_router->SetAudioSource(m_testToneSource);
        LOG_INFO("Switched source to Test Tone Synthesizer.");
    }
}

void MainWindow::ApplyProfile(const std::string& profileName) {
    auto pOpt = Profiles::ProfileManager::Instance().GetProfile(profileName);
    if (!pOpt.has_value()) return;

    const auto& profile = pOpt.value();
    m_router->SetMasterVolume(profile.masterVolume);
    m_router->SetMasterMute(profile.masterMuted);
    SendMessageW(m_hSliderMasterVol, TBM_SETPOS, TRUE, static_cast<LPARAM>(profile.masterVolume * 100.0f));
    SetWindowTextW(m_hLblMasterVol, (std::to_wstring(static_cast<int>(profile.masterVolume * 100.0f)) + L"%").c_str());

    for (const auto& devProf : profile.devices) {
        m_router->SetDeviceVolume(devProf.deviceId, devProf.volume);
        m_router->SetDeviceMute(devProf.deviceId, devProf.muted);
        m_router->SetDeviceDelayMs(devProf.deviceId, devProf.delayMs);
        m_router->SetDeviceEnabled(devProf.deviceId, devProf.enabled);

        for (auto& card : m_deviceCards) {
            if (card.info.id == devProf.deviceId) {
                card.isEnabled = devProf.enabled;
                card.isMuted = devProf.muted;
                SendMessageW(card.hSliderVol, TBM_SETPOS, TRUE, static_cast<LPARAM>(devProf.volume * 100.0f));
                SetWindowTextW(card.hLblVol, (std::to_wstring(static_cast<int>(devProf.volume * 100.0f)) + L"%").c_str());
                SendMessageW(card.hSliderDelay, TBM_SETPOS, TRUE, static_cast<LPARAM>(devProf.delayMs));
                SetWindowTextW(card.hLblDelay, (std::to_wstring(static_cast<int>(devProf.delayMs)) + L" ms").c_str());
                InvalidateRect(card.hCheckEnable, nullptr, TRUE);
                InvalidateRect(card.hBtnMute, nullptr, TRUE);
                break;
            }
        }
    }
}

void MainWindow::SaveCurrentAsProfile(const std::string& profileName) {
    Profiles::AudioProfile prof;
    prof.name = profileName.empty() ? "Custom Setup" : profileName;
    prof.masterVolume = m_router->GetMasterVolume();
    prof.masterMuted = m_router->IsMasterMuted();

    auto stats = m_router->GetStats();
    for (const auto& ch : stats.channelStats) {
        Profiles::DeviceProfileConfig cfg;
        cfg.deviceId = ch.deviceId;
        cfg.friendlyName = ch.friendlyName;
        cfg.volume = ch.volume;
        cfg.muted = ch.isMuted;
        cfg.delayMs = ch.delayMs;
        cfg.enabled = ch.isEnabled;
        prof.devices.push_back(cfg);
    }

    Profiles::ProfileManager::Instance().SaveProfile(prof);
    MessageBoxW(m_hWnd, L"Preset configuration saved successfully!", L"WinMidiSetup Pro", MB_OK | MB_ICONINFORMATION);
}

void MainWindow::ShowTrayMenu(POINT pt) {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_OPEN, L"Open WinMidiSetup Pro");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_TOGGLE_ROUTING, m_isRouting ? L"Stop Routing" : L"Start Routing");
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_MUTE_ALL, L"Mute All");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Exit");

    SetForegroundWindow(m_hWnd);
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, m_hWnd, nullptr);
    DestroyMenu(hMenu);

    if (cmd == ID_TRAY_OPEN) {
        ShowWindow(m_hWnd, SW_RESTORE);
        SetForegroundWindow(m_hWnd);
    } else if (cmd == ID_TRAY_TOGGLE_ROUTING) {
        ToggleRouting();
    } else if (cmd == ID_TRAY_MUTE_ALL) {
        m_router->SetMasterMute(true);
    } else if (cmd == ID_TRAY_EXIT) {
        DestroyWindow(m_hWnd);
    }
}

} // namespace WinMidiSetup::UI
