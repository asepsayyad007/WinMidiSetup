#pragma once

#include "Audio/AudioRouter.h"
#include "Audio/TestToneSource.h"
#include "Audio/WASAPILoopbackSource.h"
#include "Devices/DeviceEnumerator.h"
#include "Profiles/ProfileManager.h"
#include "UI/TrayIcon.h"
#include "UI/VUMeterControl.h"
#include "UI/CustomControls.h"
#include <windows.h>
#include <commctrl.h>
#include <vector>
#include <memory>
#include <string>

namespace WinMidiSetup::UI {

struct DeviceCardUI {
    Devices::AudioDeviceInfo info;
    bool isEnabled = true;
    bool isMuted = false;
    bool isHovered = false;

    HWND hCheckEnable = nullptr;
    HWND hSliderVol = nullptr;
    HWND hLblVol = nullptr;
    HWND hBtnMute = nullptr;
    HWND hSliderDelay = nullptr;
    HWND hLblDelay = nullptr;
    HWND hLblStatus = nullptr;

    VUMeterControl vuMeter;
    RECT cardRect{};
    RECT toggleRect{};
    RECT meterRect{};
};

class MainWindow {
public:
    MainWindow();
    ~MainWindow();

    bool Create(HINSTANCE hInstance, int nCmdShow = SW_SHOWNORMAL);
    void RunMessageLoop();

    HWND GetHwnd() const { return m_hWnd; }

private:
    static LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
    LRESULT HandleMessage(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void InitializeFonts();
    void InitializeControls();
    void RefreshDeviceList();
    void UpdateLayout();
    void OnTimer();
    void OnPaint(HDC hdc);

    void StartRouting();
    void StopRouting();
    void ToggleRouting();

    void SwitchAudioSource(int sourceIndex);
    void ApplyProfile(const std::string& profileName);
    void SaveCurrentAsProfile(const std::string& profileName);

    void ShowTrayMenu(POINT pt);

    HINSTANCE m_hInstance = nullptr;
    HWND m_hWnd = nullptr;

    // Modern Fluent Fonts
    HFONT m_hFontAppTitle = nullptr;
    HFONT m_hFontSection = nullptr;
    HFONT m_hFontDeviceTitle = nullptr;
    HFONT m_hFontRegular = nullptr;
    HFONT m_hFontSmall = nullptr;
    HFONT m_hFontBadge = nullptr;
    HFONT m_hFontMono = nullptr;

    // Solid Brushes for WM_CTLCOLOR
    HBRUSH m_hBrushBg = nullptr;
    HBRUSH m_hBrushHeader = nullptr;
    HBRUSH m_hBrushCard = nullptr;
    HBRUSH m_hBrushMasterPanel = nullptr;

    // Header Controls
    HWND m_hBtnStartStop = nullptr;
    HWND m_hComboSource = nullptr;
    HWND m_hComboProfile = nullptr;
    HWND m_hBtnSaveProfile = nullptr;
    HWND m_hBtnDiagnostics = nullptr;

    // Master Controls
    HWND m_hSliderMasterVol = nullptr;
    HWND m_hLblMasterVol = nullptr;
    HWND m_hBtnMasterMute = nullptr;

    // Test tone controls
    HWND m_hComboToneMode = nullptr;
    HWND m_hSliderToneFreq = nullptr;
    HWND m_hLblToneFreq = nullptr;

    VUMeterControl m_masterVuMeter;
    RECT m_masterMeterRect{};
    RECT m_masterPanelRect{};

    std::vector<DeviceCardUI> m_deviceCards;

    std::unique_ptr<TrayIcon> m_trayIcon;
    std::shared_ptr<Audio::AudioRouter> m_router;
    std::shared_ptr<Audio::TestToneSource> m_testToneSource;
    std::shared_ptr<Audio::WASAPILoopbackSource> m_loopbackSource;
    std::unique_ptr<Devices::DeviceEnumerator> m_deviceEnumerator;

    bool m_isRouting = false;
    bool m_heroBtnHovered = false;
    bool m_heroBtnPressed = false;
    bool m_minimizedToTray = false;
    int m_scrollOffset = 0;
};

} // namespace WinMidiSetup::UI
