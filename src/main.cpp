#include "UI/MainWindow.h"
#include "Profiles/ProfileManager.h"
#include "Audio/AudioCommon.h"
#include "Logging/Logger.h"
#include <windows.h>

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, PWSTR pCmdLine, int /*nCmdShow*/) {
    using namespace WinMidiSetup;
    using namespace WinMidiSetup::Audio;
    using namespace WinMidiSetup::UI;
    using namespace WinMidiSetup::Profiles;

    ScopedCoInitialize comInit(COINIT_APARTMENTTHREADED);
    if (!comInit.Succeeded()) {
        MessageBoxW(nullptr, L"Failed to initialize COM apartment.", L"WinMidiSetup Initialization Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    LOG_INFO("Starting WinMidiSetup (Windows Multi-Output Audio Router)...");

    ProfileManager::Instance().Initialize();

    std::wstring cmdLine = pCmdLine ? pCmdLine : L"";
    bool startMinimized = (cmdLine.find(L"--minimized") != std::wstring::npos);

    MainWindow window;
    if (!window.Create(hInstance, startMinimized ? SW_HIDE : SW_SHOWNORMAL)) {
        MessageBoxW(nullptr, L"Failed to create main application window.", L"WinMidiSetup Initialization Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    SetForegroundWindow(window.GetHwnd());
    BringWindowToTop(window.GetHwnd());

    window.RunMessageLoop();

    LOG_INFO("WinMidiSetup application closed cleanly.");
    return 0;
}

int main(int argc, char* argv[]) {
    std::wstring cmdLine;
    for (int i = 1; i < argc; ++i) {
        cmdLine += ::WinMidiSetup::Audio::Utf8ToWide(argv[i]) + L" ";
    }
    return wWinMain(GetModuleHandleW(nullptr), nullptr, const_cast<PWSTR>(cmdLine.c_str()), SW_SHOWNORMAL);
}
