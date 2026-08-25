#include "UI/MainWindow.h"
#include "UI/Theme.h"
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
}

MainWindow::~MainWindow() {
    if (m_hFontTitle) DeleteObject(m_hFontTitle);
    if (m_hFontHeader) DeleteObject(m_hFontHeader);
    if (m_hFontRegular) DeleteObject(m_hFontRegular);
    if (m_hFontSmall) DeleteObject(m_hFontSmall);
    if (m_hFontMono) DeleteObject(m_hFontMono);
}

bool MainWindow::Create(HINSTANCE hInstance, int nCmdShow) {
    m_hInstance = hInstance;

    // Initialize Common Controls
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
    wc.hbrBackground = CreateSolidBrush(GetTheme().background);
    wc.lpszClassName = L"WinMidiSetupMainWindowClass";
    wc.hIconSm = LoadIconW(nullptr, IDI_APPLICATION);

    RegisterClassExW(&wc);

    // Create fonts
    m_hFontTitle = CreateFontW(22, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontHeader = CreateFontW(16, 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontRegular = CreateFontW(14, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontSmall = CreateFontW(12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Segoe UI");
    m_hFontMono = CreateFontW(13, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

    int winWidth = 960;
    int winHeight = 720;
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    int posX = (screenW - winWidth) / 2;
    int posY = (screenH - winHeight) / 2;

    m_hWnd = CreateWindowExW(
        0,
        wc.lpszClassName,
        L"WinMidiSetup — Windows Multi-Output Audio Router",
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
    m_trayIcon->Create(LoadIconW(nullptr, IDI_APPLICATION), L"WinMidiSetup — Multi-Output Audio Router");

    // Initialize Device Enumerator
    m_deviceEnumerator->Initialize();
    m_deviceEnumerator->SetOnDeviceListChanged([this](const std::vector<Devices::AudioDeviceInfo>&) {
        PostMessageW(m_hWnd, WM_USER + 200, 0, 0); // Trigger safe UI refresh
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
            return 1; // Prevent background erase flicker

        case WM_TIMER:
            if (wParam == TIMER_UI_REFRESH) {
                OnTimer();
            }
            return 0;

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
                // Check device sliders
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
                int sel = static_cast<int>(SendMessageW(m_hComboProfile, CB_GETCURSEL, 0, 0));
                WCHAR nameBuf[128];
                SendMessageW(m_hComboProfile, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(nameBuf));
                ApplyProfile(Audio::WideToUtf8(nameBuf));
            } else if (id == ID_BTN_SAVE_PROFILE) {
                int sel = static_cast<int>(SendMessageW(m_hComboProfile, CB_GETCURSEL, 0, 0));
                WCHAR nameBuf[128];
                SendMessageW(m_hComboProfile, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(nameBuf));
                SaveCurrentAsProfile(Audio::WideToUtf8(nameBuf));
                MessageBoxW(m_hWnd, L"Profile settings saved successfully!", L"Profile Saved", MB_OK | MB_ICONINFORMATION);
            } else if (id == ID_BTN_MASTER_MUTE) {
                bool isMuted = (SendMessageW(m_hBtnMasterMute, BM_GETCHECK, 0, 0) == BST_CHECKED);
                m_router->SetMasterMute(isMuted);
            } else if (id == ID_COMBO_TONE_MODE && code == CBN_SELCHANGE) {
                int sel = static_cast<int>(SendMessageW(m_hComboToneMode, CB_GETCURSEL, 0, 0));
                Audio::ToneMode mode = static_cast<Audio::ToneMode>(sel);
                m_testToneSource->SetToneMode(mode);
            } else if (id == ID_BTN_DIAGNOSTICS) {
                std::string logDump = Logging::Logger::Instance().ExportLogsToString();
                MessageBoxA(m_hWnd, logDump.empty() ? "No recent log entries." : logDump.substr(0, 1500).c_str(), "WinMidiSetup Engine Diagnostics", MB_OK);
            } else {
                // Check device enable and mute checkboxes
                for (auto& card : m_deviceCards) {
                    if (id == GetDlgCtrlID(card.hCheckEnable)) {
                        bool en = (SendMessageW(card.hCheckEnable, BM_GETCHECK, 0, 0) == BST_CHECKED);
                        m_router->SetDeviceEnabled(card.info.id, en);
                        break;
                    } else if (id == GetDlgCtrlID(card.hBtnMute)) {
                        bool mut = (SendMessageW(card.hBtnMute, BM_GETCHECK, 0, 0) == BST_CHECKED);
                        m_router->SetDeviceMute(card.info.id, mut);
                        break;
                    }
                }
            }
            return 0;
        }

        case WM_TRAY_CALLBACK: {
            if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
                ShowWindow(hWnd, SW_RESTORE);
                SetForegroundWindow(hWnd);
            } else if (lParam == WM_RBUTTONUP) {
                POINT pt;
                GetCursorPos(&pt);
                ShowTrayMenu(pt);
            }
            return 0;
        }

        case WM_USER + 200: // Hotplug event
            RefreshDeviceList();
            return 0;

        case WM_SYSCOMMAND:
            if ((wParam & 0xFFF0) == SC_MINIMIZE) {
                if (Profiles::ProfileManager::Instance().GetSettings().minimizeToTray) {
                    ShowWindow(hWnd, SW_HIDE);
                    m_trayIcon->ShowBalloon(L"WinMidiSetup Active", L"Audio router running in background tray.");
                    return 0;
                }
            }
            break;

        case WM_DESTROY:
            m_router->Stop();
            if (m_trayIcon) m_trayIcon->Destroy();
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

void MainWindow::InitializeControls() {
    // 1. Start/Stop Routing Button
    m_hBtnStartStop = CreateWindowExW(
        0, L"BUTTON", L"▶  START ROUTING",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | BS_DEFPUSHBUTTON,
        20, 20, 180, 42,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_START_STOP), m_hInstance, nullptr
    );
    SendMessageW(m_hBtnStartStop, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontHeader), TRUE);

    // 2. Audio Source Selector
    m_hComboSource = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        220, 26, 260, 200,
        m_hWnd, reinterpret_cast<HMENU>(ID_COMBO_SOURCE), m_hInstance, nullptr
    );
    SendMessageW(m_hComboSource, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);
    SendMessageW(m_hComboSource, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Source: System Audio (Loopback)"));
    SendMessageW(m_hComboSource, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Source: Test Tone Generator"));
    SendMessageW(m_hComboSource, CB_SETCURSEL, 0, 0);

    // 3. Profile Selector & Save Button
    m_hComboProfile = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        500, 26, 170, 200,
        m_hWnd, reinterpret_cast<HMENU>(ID_COMBO_PROFILE), m_hInstance, nullptr
    );
    SendMessageW(m_hComboProfile, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);

    auto profiles = Profiles::ProfileManager::Instance().GetProfiles();
    for (const auto& p : profiles) {
        SendMessageW(m_hComboProfile, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(Audio::Utf8ToWide(p.name).c_str()));
    }
    SendMessageW(m_hComboProfile, CB_SETCURSEL, 0, 0);

    m_hBtnSaveProfile = CreateWindowExW(
        0, L"BUTTON", L"Save",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        680, 25, 60, 28,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_SAVE_PROFILE), m_hInstance, nullptr
    );
    SendMessageW(m_hBtnSaveProfile, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);

    // 4. Diagnostics Button
    m_hBtnDiagnostics = CreateWindowExW(
        0, L"BUTTON", L"Diagnostics",
        WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        750, 25, 95, 28,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_DIAGNOSTICS), m_hInstance, nullptr
    );
    SendMessageW(m_hBtnDiagnostics, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);

    // 5. Master Volume Trackbar
    m_hSliderMasterVol = CreateWindowExW(
        0, TRACKBAR_CLASSW, L"",
        WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_AUTOTICKS | TBS_NOTICKS,
        140, 80, 200, 28,
        m_hWnd, reinterpret_cast<HMENU>(ID_SLIDER_MASTER_VOL), m_hInstance, nullptr
    );
    SendMessageW(m_hSliderMasterVol, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
    SendMessageW(m_hSliderMasterVol, TBM_SETPOS, TRUE, 85);

    m_hLblMasterVol = CreateWindowExW(
        0, L"STATIC", L"85%",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        350, 84, 45, 20,
        m_hWnd, nullptr, m_hInstance, nullptr
    );
    SendMessageW(m_hLblMasterVol, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);

    m_hBtnMasterMute = CreateWindowExW(
        0, L"BUTTON", L"Mute Master",
        WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
        405, 83, 105, 22,
        m_hWnd, reinterpret_cast<HMENU>(ID_BTN_MASTER_MUTE), m_hInstance, nullptr
    );
    SendMessageW(m_hBtnMasterMute, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);

    // 6. Test Tone Frequency & Mode Controls
    m_hComboToneMode = CreateWindowExW(
        0, L"COMBOBOX", L"",
        WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST | WS_VSCROLL,
        550, 80, 150, 200,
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
        710, 80, 120, 28,
        m_hWnd, reinterpret_cast<HMENU>(ID_SLIDER_TONE_FREQ), m_hInstance, nullptr
    );
    SendMessageW(m_hSliderToneFreq, TBM_SETRANGE, TRUE, MAKELPARAM(100, 5000));
    SendMessageW(m_hSliderToneFreq, TBM_SETPOS, TRUE, 1000);

    m_hLblToneFreq = CreateWindowExW(
        0, L"STATIC", L"1000 Hz",
        WS_CHILD | WS_VISIBLE | SS_LEFT,
        840, 84, 70, 20,
        m_hWnd, nullptr, m_hInstance, nullptr
    );
    SendMessageW(m_hLblToneFreq, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontRegular), TRUE);
}

void MainWindow::RefreshDeviceList() {
    // Destroy previous controls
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

        // Checkbox: Enable device
        card.hCheckEnable = CreateWindowExW(
            0, L"BUTTON", L"",
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
            0, 0, 20, 20,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );
        SendMessageW(card.hCheckEnable, BM_SETCHECK, BST_CHECKED, 0);

        // Volume Slider
        card.hSliderVol = CreateWindowExW(
            0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
            0, 0, 110, 26,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );
        SendMessageW(card.hSliderVol, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendMessageW(card.hSliderVol, TBM_SETPOS, TRUE, 100);

        card.hLblVol = CreateWindowExW(
            0, L"STATIC", L"100%",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 45, 18,
            m_hWnd, nullptr, m_hInstance, nullptr
        );
        SendMessageW(card.hLblVol, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontSmall), TRUE);

        // Mute Checkbox
        card.hBtnMute = CreateWindowExW(
            0, L"BUTTON", L"Mute",
            WS_CHILD | WS_VISIBLE | BS_AUTOCHECKBOX,
            0, 0, 55, 20,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );
        SendMessageW(card.hBtnMute, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontSmall), TRUE);

        // Delay Slider (0 to 1000 ms)
        card.hSliderDelay = CreateWindowExW(
            0, TRACKBAR_CLASSW, L"",
            WS_CHILD | WS_VISIBLE | TBS_HORZ | TBS_NOTICKS,
            0, 0, 110, 26,
            m_hWnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ctrlId++)), m_hInstance, nullptr
        );
        SendMessageW(card.hSliderDelay, TBM_SETRANGE, TRUE, MAKELPARAM(0, 500));
        SendMessageW(card.hSliderDelay, TBM_SETPOS, TRUE, 0);

        card.hLblDelay = CreateWindowExW(
            0, L"STATIC", L"0 ms",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 50, 18,
            m_hWnd, nullptr, m_hInstance, nullptr
        );
        SendMessageW(card.hLblDelay, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontSmall), TRUE);

        // Status Label
        card.hLblStatus = CreateWindowExW(
            0, L"STATIC", L"Ready · Latency: 22 ms · Drift: 0.0 ppm · Underruns: 0",
            WS_CHILD | WS_VISIBLE | SS_LEFT,
            0, 0, 400, 18,
            m_hWnd, nullptr, m_hInstance, nullptr
        );
        SendMessageW(card.hLblStatus, WM_SETFONT, reinterpret_cast<WPARAM>(m_hFontSmall), TRUE);

        m_deviceCards.push_back(card);
    }

    UpdateLayout();
}

void MainWindow::UpdateLayout() {
    RECT rcClient;
    GetClientRect(m_hWnd, &rcClient);
    int width = rcClient.right - rcClient.left;

    // Master VU Meter Rect
    m_masterMeterRect = { 20, 118, width - 20, 134 };

    // Layout Device Cards
    int cardY = 160;
    int cardHeight = 100;
    int cardMargin = 12;
    int cardWidth = width - 40;

    for (auto& card : m_deviceCards) {
        card.cardRect = { 20, cardY, 20 + cardWidth, cardY + cardHeight };

        // Position checkbox
        SetWindowPos(card.hCheckEnable, nullptr, 32, cardY + 16, 20, 20, SWP_NOZORDER);

        // Position volume slider & label
        SetWindowPos(card.hSliderVol, nullptr, 32, cardY + 62, 110, 24, SWP_NOZORDER);
        SetWindowPos(card.hLblVol, nullptr, 146, cardY + 66, 40, 18, SWP_NOZORDER);

        // Position mute checkbox
        SetWindowPos(card.hBtnMute, nullptr, 192, cardY + 64, 55, 20, SWP_NOZORDER);

        // Position delay slider & label
        SetWindowPos(card.hSliderDelay, nullptr, 260, cardY + 62, 110, 24, SWP_NOZORDER);
        SetWindowPos(card.hLblDelay, nullptr, 374, cardY + 66, 50, 18, SWP_NOZORDER);

        // Position status label
        SetWindowPos(card.hLblStatus, nullptr, 440, cardY + 66, 380, 18, SWP_NOZORDER);

        // Per-device VU meter rect
        card.meterRect = { 20 + cardWidth - 180, cardY + 18, 20 + cardWidth - 20, cardY + 34 };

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
                    ss << (chStats.rendererState == Audio::RendererState::Running ? "RUNNING" : "Ready")
                       << " · Latency: " << std::fixed << std::setprecision(1) << chStats.estimatedLatencyMs << " ms"
                       << " · Drift: " << std::showpos << chStats.driftPPM << " ppm"
                       << " · Underruns: " << chStats.underrunCount;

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
    } catch (...) {
        // Catch all to prevent UI timer crashes
    }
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

    // Background fill
    HBRUSH bgBrush = CreateSolidBrush(theme.background);
    FillRect(memDC, &rcClient, bgBrush);
    DeleteObject(bgBrush);

    SetBkMode(memDC, TRANSPARENT);

    // Header labels
    SelectObject(memDC, m_hFontRegular);
    SetTextColor(memDC, theme.textSecondary);
    TextOutW(memDC, 20, 84, L"MASTER VOLUME:", 14);
    TextOutW(memDC, 515, 84, L"TONE:", 5);

    // Master VU Meter label & drawing
    SetTextColor(memDC, theme.textDim);
    SelectObject(memDC, m_hFontSmall);
    TextOutW(memDC, 20, 104, L"MASTER AUDIO LEVEL (L / R)", 26);
    m_masterVuMeter.Draw(memDC, m_masterMeterRect);

    // Section title
    SelectObject(memDC, m_hFontHeader);
    SetTextColor(memDC, theme.textPrimary);
    TextOutW(memDC, 20, 138, L"OUTPUT DEVICES", 14);

    // Draw Device Cards
    for (const auto& card : m_deviceCards) {
        // Card background & rounded border
        HBRUSH cardBrush = CreateSolidBrush(theme.cardBg);
        HPEN borderPen = CreatePen(PS_SOLID, 1, theme.cardBorder);
        HBRUSH oldBrush = static_cast<HBRUSH>(SelectObject(memDC, cardBrush));
        HPEN oldPen = static_cast<HPEN>(SelectObject(memDC, borderPen));

        RoundRect(memDC, card.cardRect.left, card.cardRect.top, card.cardRect.right, card.cardRect.bottom, 8, 8);

        SelectObject(memDC, oldBrush);
        SelectObject(memDC, oldPen);
        DeleteObject(cardBrush);
        DeleteObject(borderPen);

        // Friendly Name
        SelectObject(memDC, m_hFontHeader);
        SetTextColor(memDC, theme.textPrimary);
        std::wstring nameW = Audio::Utf8ToWide(card.info.friendlyName);
        TextOutW(memDC, card.cardRect.left + 58, card.cardRect.top + 15, nameW.c_str(), static_cast<int>(nameW.size()));

        // Format and connection badge
        SelectObject(memDC, m_hFontSmall);
        SetTextColor(memDC, card.info.isBluetooth ? theme.accentPurple : (card.info.isUSB ? theme.accentBlue : theme.accentAmber));
        std::wstring typeW = L"[" + Audio::Utf8ToWide(card.info.GetDeviceTypeString()) + L"] · " + Audio::Utf8ToWide(card.info.nativeFormat.ToString());
        TextOutW(memDC, card.cardRect.left + 58, card.cardRect.top + 36, typeW.c_str(), static_cast<int>(typeW.size()));

        // Sliders sub-labels
        SetTextColor(memDC, theme.textDim);
        TextOutW(memDC, card.cardRect.left + 32, card.cardRect.top + 48, L"VOLUME", 6);
        TextOutW(memDC, card.cardRect.left + 260, card.cardRect.top + 48, L"DELAY (SYNC)", 12);

        // Per-device VU meter
        card.vuMeter.Draw(memDC, card.meterRect);
    }

    // Blit to screen
    BitBlt(hdc, 0, 0, width, height, memDC, 0, 0, SRCCOPY);

    SelectObject(memDC, oldBitmap);
    DeleteObject(memBitmap);
    DeleteDC(memDC);
}

void MainWindow::StartRouting() {
    LOG_INFO("[Timeline] User clicked START ROUTING. Initializing audio distribution pipeline...");
    if (m_isRouting) {
        LOG_WARN("[Timeline] Audio router already in routing state.");
        return;
    }

    try {
        bool started = m_router->Start();
        if (started) {
            m_isRouting = true;
            SetWindowTextW(m_hBtnStartStop, L"⏹  STOP ROUTING");
            m_trayIcon->SetTooltip(L"WinMidiSetup — Routing Active");
            LOG_INFO("[Timeline] Audio Router started successfully. Live audio streaming active.");
        } else {
            LOG_ERROR("[Timeline] Audio Router failed to start.");
        }
    } catch (const std::exception& ex) {
        LOG_ERROR("[Timeline] Exception in StartRouting: " << ex.what());
    } catch (...) {
        LOG_ERROR("[Timeline] Unknown exception caught in StartRouting.");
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
    SetWindowTextW(m_hBtnStartStop, L"▶  START ROUTING");
    m_trayIcon->SetTooltip(L"WinMidiSetup — Stopped");
    LOG_INFO("[Timeline] Audio Router stopped cleanly.");
}

void MainWindow::ToggleRouting() {
    LOG_INFO("[Timeline] ToggleRouting invoked (current state: " << (m_isRouting ? "ROUTING" : "STOPPED") << ").");
    if (m_isRouting) {
        StopRouting();
    } else {
        StartRouting();
    }
}

void MainWindow::SwitchAudioSource(int sourceIndex) {
    if (sourceIndex == 0) {
        // System Loopback
        m_router->SetAudioSource(m_loopbackSource);
        LOG_INFO("Switched source to System Audio Loopback.");
    } else {
        // Test Tone Generator
        m_router->SetAudioSource(m_testToneSource);
        LOG_INFO("Switched source to Test Tone Generator.");
    }
}

void MainWindow::ApplyProfile(const std::string& profileName) {
    auto pOpt = Profiles::ProfileManager::Instance().GetProfile(profileName);
    if (!pOpt.has_value()) return;

    const auto& profile = pOpt.value();
    m_router->SetMasterVolume(profile.masterVolume);
    m_router->SetMasterMute(profile.masterMuted);

    SendMessageW(m_hSliderMasterVol, TBM_SETPOS, TRUE, static_cast<LPARAM>(profile.masterVolume * 100));
    SetWindowTextW(m_hLblMasterVol, (std::to_wstring(static_cast<int>(profile.masterVolume * 100)) + L"%").c_str());
    SendMessageW(m_hBtnMasterMute, BM_SETCHECK, profile.masterMuted ? BST_CHECKED : BST_UNCHECKED, 0);

    for (const auto& dConf : profile.devices) {
        m_router->SetDeviceEnabled(dConf.deviceId, dConf.enabled);
        m_router->SetDeviceVolume(dConf.deviceId, dConf.volume);
        m_router->SetDeviceMute(dConf.deviceId, dConf.muted);
        m_router->SetDeviceDelayMs(dConf.deviceId, dConf.delayMs);

        // Update UI controls for this card
        for (auto& card : m_deviceCards) {
            if (card.info.id == dConf.deviceId) {
                SendMessageW(card.hCheckEnable, BM_SETCHECK, dConf.enabled ? BST_CHECKED : BST_UNCHECKED, 0);
                SendMessageW(card.hSliderVol, TBM_SETPOS, TRUE, static_cast<LPARAM>(dConf.volume * 100));
                SetWindowTextW(card.hLblVol, (std::to_wstring(static_cast<int>(dConf.volume * 100)) + L"%").c_str());
                SendMessageW(card.hBtnMute, BM_SETCHECK, dConf.muted ? BST_CHECKED : BST_UNCHECKED, 0);
                SendMessageW(card.hSliderDelay, TBM_SETPOS, TRUE, static_cast<LPARAM>(dConf.delayMs));
                SetWindowTextW(card.hLblDelay, (std::to_wstring(static_cast<int>(dConf.delayMs)) + L" ms").c_str());
                break;
            }
        }
    }

    LOG_INFO("Applied audio profile: " << profileName);
}

void MainWindow::SaveCurrentAsProfile(const std::string& profileName) {
    Profiles::AudioProfile prof;
    prof.name = profileName;
    prof.masterVolume = m_router->GetMasterVolume();
    prof.masterMuted = m_router->IsMasterMuted();

    for (const auto& card : m_deviceCards) {
        Profiles::DeviceProfileConfig dConf;
        dConf.deviceId = card.info.id;
        dConf.friendlyName = card.info.friendlyName;
        dConf.enabled = m_router->IsDeviceEnabled(card.info.id);
        dConf.volume = m_router->GetDeviceVolume(card.info.id);
        dConf.muted = m_router->IsDeviceMuted(card.info.id);
        dConf.delayMs = m_router->GetDeviceDelayMs(card.info.id);
        prof.devices.push_back(dConf);
    }

    Profiles::ProfileManager::Instance().SaveProfile(prof);
}

void MainWindow::ShowTrayMenu(POINT pt) {
    HMENU hMenu = CreatePopupMenu();
    AppendMenuW(hMenu, MF_STRING | MF_GRAYED, 0, L"WinMidiSetup Multi-Output");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_OPEN, L"Open Application");
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_TOGGLE_ROUTING, m_isRouting ? L"Pause / Stop Routing" : L"Start Routing");
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_MUTE_ALL, m_router->IsMasterMuted() ? L"Unmute All" : L"Mute All");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Exit");

    SetForegroundWindow(m_hWnd);
    int cmd = TrackPopupMenu(hMenu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON, pt.x, pt.y, 0, m_hWnd, nullptr);
    DestroyMenu(hMenu);

    if (cmd == ID_TRAY_OPEN) {
        ShowWindow(m_hWnd, SW_RESTORE);
        SetForegroundWindow(m_hWnd);
    } else if (cmd == ID_TRAY_TOGGLE_ROUTING) {
        ToggleRouting();
    } else if (cmd == ID_TRAY_MUTE_ALL) {
        bool m = !m_router->IsMasterMuted();
        m_router->SetMasterMute(m);
        SendMessageW(m_hBtnMasterMute, BM_SETCHECK, m ? BST_CHECKED : BST_UNCHECKED, 0);
    } else if (cmd == ID_TRAY_EXIT) {
        DestroyWindow(m_hWnd);
    }
}

} // namespace WinMidiSetup::UI
