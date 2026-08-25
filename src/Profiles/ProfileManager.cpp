#include "Profiles/ProfileManager.h"
#include "Logging/Logger.h"
#include "Audio/AudioCommon.h"
#include <shlobj.h>
#include <fstream>
#include <sstream>
#include <iomanip>

namespace WinMidiSetup::Profiles {

static std::string EscapeJsonString(const std::string& str) {
    std::ostringstream ss;
    for (char c : str) {
        switch (c) {
            case '"': ss << "\\\""; break;
            case '\\': ss << "\\\\"; break;
            case '\b': ss << "\\b"; break;
            case '\f': ss << "\\f"; break;
            case '\n': ss << "\\n"; break;
            case '\r': ss << "\\r"; break;
            case '\t': ss << "\\t"; break;
            default: ss << c; break;
        }
    }
    return ss.str();
}

ProfileManager& ProfileManager::Instance() {
    static ProfileManager s_instance;
    return s_instance;
}

ProfileManager::ProfileManager() {
    EnsureConfigDirectory();
}

bool ProfileManager::EnsureConfigDirectory() {
    PWSTR pPath = nullptr;
    HRESULT hr = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &pPath);
    if (SUCCEEDED(hr) && pPath) {
        std::wstring appData = pPath;
        CoTaskMemFree(pPath);

        m_configDir = appData + L"\\WinMidiSetup";
        CreateDirectoryW(m_configDir.c_str(), nullptr);

        m_profilesFilePath = m_configDir + L"\\profiles.json";
        m_settingsFilePath = m_configDir + L"\\settings.json";
        return true;
    }
    return false;
}

bool ProfileManager::Initialize() {
    std::lock_guard<std::mutex> lock(m_mutex);
    EnsureConfigDirectory();
    LoadSettingsFromFile();
    LoadProfilesFromFile();
    CreateDefaultProfilesIfEmpty();
    return true;
}

std::vector<AudioProfile> ProfileManager::GetProfiles() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_profiles;
}

std::optional<AudioProfile> ProfileManager::GetProfile(const std::string& name) const {
    std::lock_guard<std::mutex> lock(m_mutex);
    for (const auto& p : m_profiles) {
        if (p.name == name) return p;
    }
    return std::nullopt;
}

bool ProfileManager::SaveProfile(const AudioProfile& profile) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = std::find_if(m_profiles.begin(), m_profiles.end(), [&](const AudioProfile& p) {
        return p.name == profile.name;
    });

    if (it != m_profiles.end()) {
        *it = profile;
    } else {
        m_profiles.push_back(profile);
    }

    return SaveProfilesToFile();
}

bool ProfileManager::DeleteProfile(const std::string& name) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = std::find_if(m_profiles.begin(), m_profiles.end(), [&](const AudioProfile& p) {
        return p.name == name;
    });

    if (it != m_profiles.end()) {
        m_profiles.erase(it);
        SaveProfilesToFile();
        return true;
    }
    return false;
}

bool ProfileManager::RenameProfile(const std::string& oldName, const std::string& newName) {
    std::lock_guard<std::mutex> lock(m_mutex);
    auto it = std::find_if(m_profiles.begin(), m_profiles.end(), [&](const AudioProfile& p) {
        return p.name == oldName;
    });

    if (it != m_profiles.end()) {
        it->name = newName;
        return SaveProfilesToFile();
    }
    return false;
}

AppSettings ProfileManager::GetSettings() const {
    std::lock_guard<std::mutex> lock(m_mutex);
    return m_settings;
}

bool ProfileManager::SaveSettings(const AppSettings& settings) {
    std::lock_guard<std::mutex> lock(m_mutex);
    m_settings = settings;
    SetStartWithWindows(settings.startWithWindows);
    return SaveSettingsToFile();
}

void ProfileManager::CreateDefaultProfilesIfEmpty() {
    if (!m_profiles.empty()) return;

    AudioProfile defProfile;
    defProfile.name = "Living Room";
    defProfile.masterVolume = 0.85f;
    defProfile.masterMuted = false;

    AudioProfile partyProfile;
    partyProfile.name = "Party Mode";
    partyProfile.masterVolume = 1.0f;
    partyProfile.masterMuted = false;

    AudioProfile movieProfile;
    movieProfile.name = "Movie Night";
    movieProfile.masterVolume = 0.75f;
    movieProfile.masterMuted = false;

    m_profiles.push_back(defProfile);
    m_profiles.push_back(partyProfile);
    m_profiles.push_back(movieProfile);

    SaveProfilesToFile();
}

bool ProfileManager::SaveProfilesToFile() {
    std::ofstream file(m_profilesFilePath);
    if (!file.is_open()) return false;

    file << "{\n  \"profiles\": [\n";
    for (size_t i = 0; i < m_profiles.size(); ++i) {
        const auto& p = m_profiles[i];
        file << "    {\n";
        file << "      \"name\": \"" << EscapeJsonString(p.name) << "\",\n";
        file << "      \"masterVolume\": " << std::fixed << std::setprecision(3) << p.masterVolume << ",\n";
        file << "      \"masterMuted\": " << (p.masterMuted ? "true" : "false") << ",\n";
        file << "      \"devices\": [\n";

        for (size_t j = 0; j < p.devices.size(); ++j) {
            const auto& d = p.devices[j];
            file << "        {\n";
            file << "          \"deviceId\": \"" << EscapeJsonString(Audio::WideToUtf8(d.deviceId)) << "\",\n";
            file << "          \"friendlyName\": \"" << EscapeJsonString(d.friendlyName) << "\",\n";
            file << "          \"enabled\": " << (d.enabled ? "true" : "false") << ",\n";
            file << "          \"volume\": " << std::fixed << std::setprecision(3) << d.volume << ",\n";
            file << "          \"muted\": " << (d.muted ? "true" : "false") << ",\n";
            file << "          \"delayMs\": " << std::fixed << std::setprecision(1) << d.delayMs << "\n";
            file << "        }" << (j + 1 < p.devices.size() ? "," : "") << "\n";
        }

        file << "      ]\n";
        file << "    }" << (i + 1 < m_profiles.size() ? "," : "") << "\n";
    }
    file << "  ]\n}\n";

    LOG_DEBUG("Saved " << m_profiles.size() << " profile(s) to JSON.");
    return true;
}

bool ProfileManager::LoadProfilesFromFile() {
    std::ifstream file(m_profilesFilePath);
    if (!file.is_open()) return false;

    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    // Lightweight parser for our profiles schema
    std::vector<AudioProfile> loaded;

    size_t profPos = 0;
    while ((profPos = content.find("\"name\":", profPos)) != std::string::npos) {
        AudioProfile prof;
        size_t nameStart = content.find("\"", profPos + 7) + 1;
        size_t nameEnd = content.find("\"", nameStart);
        if (nameStart != std::string::npos && nameEnd != std::string::npos) {
            prof.name = content.substr(nameStart, nameEnd - nameStart);
        }

        size_t mvPos = content.find("\"masterVolume\":", profPos);
        if (mvPos != std::string::npos && mvPos < content.find("\"name\":", nameEnd)) {
            size_t valStart = content.find_first_of("0123456789.-", mvPos + 15);
            if (valStart != std::string::npos) {
                prof.masterVolume = std::stof(content.substr(valStart));
            }
        }

        size_t mmPos = content.find("\"masterMuted\":", profPos);
        if (mmPos != std::string::npos && mmPos < content.find("\"name\":", nameEnd)) {
            prof.masterMuted = (content.find("true", mmPos) < content.find("false", mmPos) && content.find("true", mmPos) < mmPos + 25);
        }

        // Parse devices array inside this profile
        size_t devArrayStart = content.find("\"devices\":", profPos);
        size_t nextProf = content.find("\"name\":", nameEnd);
        if (devArrayStart != std::string::npos && (nextProf == std::string::npos || devArrayStart < nextProf)) {
            size_t devPos = devArrayStart;
            size_t devArrayEnd = content.find("]", devArrayStart);
            while ((devPos = content.find("\"deviceId\":", devPos)) != std::string::npos && devPos < devArrayEnd) {
                DeviceProfileConfig dev;
                size_t idStart = content.find("\"", devPos + 11) + 1;
                size_t idEnd = content.find("\"", idStart);
                if (idStart != std::string::npos && idEnd != std::string::npos) {
                    dev.deviceId = Audio::Utf8ToWide(content.substr(idStart, idEnd - idStart));
                }

                size_t fnPos = content.find("\"friendlyName\":", devPos);
                if (fnPos != std::string::npos && fnPos < devArrayEnd) {
                    size_t fnStart = content.find("\"", fnPos + 15) + 1;
                    size_t fnEnd = content.find("\"", fnStart);
                    if (fnStart != std::string::npos && fnEnd != std::string::npos) {
                        dev.friendlyName = content.substr(fnStart, fnEnd - fnStart);
                    }
                }

                size_t enPos = content.find("\"enabled\":", devPos);
                if (enPos != std::string::npos && enPos < devArrayEnd) {
                    dev.enabled = (content.find("true", enPos) < content.find("false", enPos) && content.find("true", enPos) < enPos + 20);
                }

                size_t volPos = content.find("\"volume\":", devPos);
                if (volPos != std::string::npos && volPos < devArrayEnd) {
                    size_t vStart = content.find_first_of("0123456789.-", volPos + 9);
                    if (vStart != std::string::npos) {
                        dev.volume = std::stof(content.substr(vStart));
                    }
                }

                size_t mutPos = content.find("\"muted\":", devPos);
                if (mutPos != std::string::npos && mutPos < devArrayEnd) {
                    dev.muted = (content.find("true", mutPos) < content.find("false", mutPos) && content.find("true", mutPos) < mutPos + 20);
                }

                size_t delPos = content.find("\"delayMs\":", devPos);
                if (delPos != std::string::npos && delPos < devArrayEnd) {
                    size_t dStart = content.find_first_of("0123456789.-", delPos + 10);
                    if (dStart != std::string::npos) {
                        dev.delayMs = std::stod(content.substr(dStart));
                    }
                }

                prof.devices.push_back(dev);
                devPos = delPos != std::string::npos ? delPos + 10 : devPos + 11;
            }
        }

        loaded.push_back(prof);
        profPos = nameEnd + 1;
    }

    if (!loaded.empty()) {
        m_profiles = loaded;
        LOG_INFO("Loaded " << m_profiles.size() << " profile(s) from JSON.");
        return true;
    }
    return false;
}

bool ProfileManager::SaveSettingsToFile() {
    std::ofstream file(m_settingsFilePath);
    if (!file.is_open()) return false;

    file << "{\n";
    file << "  \"startWithWindows\": " << (m_settings.startWithWindows ? "true" : "false") << ",\n";
    file << "  \"startMinimized\": " << (m_settings.startMinimized ? "true" : "false") << ",\n";
    file << "  \"minimizeToTray\": " << (m_settings.minimizeToTray ? "true" : "false") << ",\n";
    file << "  \"autoActivateLastProfile\": " << (m_settings.autoActivateLastProfile ? "true" : "false") << ",\n";
    file << "  \"lastActiveProfile\": \"" << EscapeJsonString(m_settings.lastActiveProfile) << "\",\n";
    file << "  \"defaultSourceType\": \"" << EscapeJsonString(m_settings.defaultSourceType) << "\"\n";
    file << "}\n";

    return true;
}

bool ProfileManager::LoadSettingsFromFile() {
    std::ifstream file(m_settingsFilePath);
    if (!file.is_open()) return false;

    std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());

    auto parseBool = [&](const std::string& key, bool defaultVal) -> bool {
        size_t pos = content.find("\"" + key + "\":");
        if (pos != std::string::npos) {
            size_t t = content.find("true", pos);
            size_t f = content.find("false", pos);
            if (t != std::string::npos && (f == std::string::npos || t < f) && t < pos + 30) return true;
            if (f != std::string::npos && f < pos + 30) return false;
        }
        return defaultVal;
    };

    auto parseString = [&](const std::string& key, const std::string& defaultVal) -> std::string {
        size_t pos = content.find("\"" + key + "\":");
        if (pos != std::string::npos) {
            size_t sStart = content.find("\"", pos + key.size() + 3) + 1;
            size_t sEnd = content.find("\"", sStart);
            if (sStart != std::string::npos && sEnd != std::string::npos) {
                return content.substr(sStart, sEnd - sStart);
            }
        }
        return defaultVal;
    };

    m_settings.startWithWindows = parseBool("startWithWindows", false);
    m_settings.startMinimized = parseBool("startMinimized", false);
    m_settings.minimizeToTray = parseBool("minimizeToTray", true);
    m_settings.autoActivateLastProfile = parseBool("autoActivateLastProfile", true);
    m_settings.lastActiveProfile = parseString("lastActiveProfile", "Living Room");
    m_settings.defaultSourceType = parseString("defaultSourceType", "WASAPILoopback");

    LOG_INFO("Loaded application settings.");
    return true;
}

bool ProfileManager::SetStartWithWindows(bool enable) {
    HKEY hKey = nullptr;
    LPCWSTR runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, runKey, 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
        if (enable) {
            WCHAR exePath[MAX_PATH];
            GetModuleFileNameW(nullptr, exePath, MAX_PATH);
            std::wstring cmd = L"\"" + std::wstring(exePath) + L"\" --minimized";
            RegSetValueExW(hKey, L"WinMidiSetup", 0, REG_SZ, reinterpret_cast<const BYTE*>(cmd.c_str()), static_cast<DWORD>((cmd.size() + 1) * sizeof(WCHAR)));
        } else {
            RegDeleteValueW(hKey, L"WinMidiSetup");
        }
        RegCloseKey(hKey);
        return true;
    }
    return false;
}

bool ProfileManager::IsStartWithWindowsEnabled() const {
    HKEY hKey = nullptr;
    LPCWSTR runKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
    if (RegOpenKeyExW(HKEY_CURRENT_USER, runKey, 0, KEY_QUERY_VALUE, &hKey) == ERROR_SUCCESS) {
        DWORD type = 0;
        DWORD size = 0;
        LONG res = RegQueryValueExW(hKey, L"WinMidiSetup", nullptr, &type, nullptr, &size);
        RegCloseKey(hKey);
        return (res == ERROR_SUCCESS);
    }
    return false;
}

} // namespace WinMidiSetup::Profiles
