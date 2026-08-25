#include "Profiles/ProfileManager.h"
#include <iostream>
#include <cassert>

namespace WinMidiSetup::Tests {

void TestProfiles() {
    std::cout << "[TEST] Running ProfileManager tests...\n";

    using namespace WinMidiSetup::Profiles;

    auto& pm = ProfileManager::Instance();
    pm.Initialize();

    // Test 1: Save and load profile
    AudioProfile testProf;
    testProf.name = "Unit Test Profile";
    testProf.masterVolume = 0.65f;
    testProf.masterMuted = false;

    DeviceProfileConfig dev1;
    dev1.deviceId = L"{0.0.0.00000000}.{TEST-DEVICE-GUID-1}";
    dev1.friendlyName = "Test TV (HDMI)";
    dev1.enabled = true;
    dev1.volume = 0.80f;
    dev1.muted = false;
    dev1.delayMs = 25.0;

    DeviceProfileConfig dev2;
    dev2.deviceId = L"{0.0.0.00000000}.{TEST-DEVICE-GUID-2}";
    dev2.friendlyName = "Test Bluetooth Speaker";
    dev2.enabled = true;
    dev2.volume = 0.50f;
    dev2.muted = true;
    dev2.delayMs = 120.0;

    testProf.devices.push_back(dev1);
    testProf.devices.push_back(dev2);

    bool saveOk = pm.SaveProfile(testProf);
    assert(saveOk);

    auto loaded = pm.GetProfile("Unit Test Profile");
    assert(loaded.has_value());
    assert(loaded->name == "Unit Test Profile");
    assert(std::fabs(loaded->masterVolume - 0.65f) < 0.01f);
    assert(loaded->devices.size() == 2);
    assert(loaded->devices[0].friendlyName == "Test TV (HDMI)");
    assert(loaded->devices[0].delayMs == 25.0);
    assert(loaded->devices[1].muted == true);
    assert(loaded->devices[1].delayMs == 120.0);
    std::cout << "  ✓ Profile save and load verified.\n";

    // Test 2: Rename profile
    bool renameOk = pm.RenameProfile("Unit Test Profile", "Renamed Unit Test Profile");
    assert(renameOk);
    assert(!pm.GetProfile("Unit Test Profile").has_value());
    assert(pm.GetProfile("Renamed Unit Test Profile").has_value());
    std::cout << "  ✓ Profile rename verified.\n";

    // Test 3: Delete profile
    bool delOk = pm.DeleteProfile("Renamed Unit Test Profile");
    assert(delOk);
    assert(!pm.GetProfile("Renamed Unit Test Profile").has_value());
    std::cout << "  ✓ Profile delete verified.\n";

    std::cout << "[TEST] ProfileManager tests PASSED!\n\n";
}

} // namespace WinMidiSetup::Tests
