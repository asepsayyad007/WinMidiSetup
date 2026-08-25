#include "Audio/AudioCommon.h"
#include <iostream>

namespace WinMidiSetup::Tests {
    void TestResampler();
    void TestRingBuffer();
    void TestFormatConverter();
    void TestDelayBuffer();
    void TestProfiles();
}

int main() {
    using namespace WinMidiSetup::Audio;
    ScopedCoInitialize comInit(COINIT_MULTITHREADED);

    std::cout << "======================================================================\n";
    std::cout << "  WinMidiSetup Automated Unit Test Suite (Phase 8 Verification)\n";
    std::cout << "======================================================================\n\n";

    try {
        WinMidiSetup::Tests::TestResampler();
        WinMidiSetup::Tests::TestRingBuffer();
        WinMidiSetup::Tests::TestFormatConverter();
        WinMidiSetup::Tests::TestDelayBuffer();
        WinMidiSetup::Tests::TestProfiles();

        std::cout << "======================================================================\n";
        std::cout << "  ALL AUTOMATED UNIT TESTS PASSED SUCCESSFULLY! (100% SUCCESS)\n";
        std::cout << "======================================================================\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "[ERROR] Exception during test execution: " << ex.what() << "\n";
        return 1;
    }
}
