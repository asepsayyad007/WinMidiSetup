#pragma once

#include "Profiles/ProfileModel.h"
#include <vector>
#include <string>
#include <mutex>
#include <optional>

namespace WinMidiSetup::Profiles {

class ProfileManager {
public:
    static ProfileManager& Instance();

    bool Initialize();

    // Profile Management
    std::vector<AudioProfile> GetProfiles() const;
    std::optional<AudioProfile> GetProfile(const std::string& name) const;
    bool SaveProfile(const AudioProfile& profile);
    bool DeleteProfile(const std::string& name);
    bool RenameProfile(const std::string& oldName, const std::string& newName);

    // Settings Management
    AppSettings GetSettings() const;
    bool SaveSettings(const AppSettings& settings);

    // Windows Auto-Start Registry Management
    bool SetStartWithWindows(bool enable);
    bool IsStartWithWindowsEnabled() const;

    std::wstring GetConfigDirectory() const { return m_configDir; }

private:
    ProfileManager();
    ~ProfileManager() = default;

    bool EnsureConfigDirectory();
    bool LoadProfilesFromFile();
    bool SaveProfilesToFile();
    bool LoadSettingsFromFile();
    bool SaveSettingsToFile();

    void CreateDefaultProfilesIfEmpty();

    mutable std::mutex m_mutex;
    std::wstring m_configDir;
    std::wstring m_profilesFilePath;
    std::wstring m_settingsFilePath;

    std::vector<AudioProfile> m_profiles;
    AppSettings m_settings;
};

} // namespace WinMidiSetup::Profiles
