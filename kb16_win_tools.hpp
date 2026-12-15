#pragma once
// kb16_win_tools.hpp — 100 Windows Control Panel (.cpl), Canonical Control, and System Tool shortcuts
// Supports both one-click VIA Win+R macro generation and direct instant Windows launch.

#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#ifdef _MSC_VER
#pragma comment(lib, "shell32.lib")
#endif
#endif

namespace kb16 {

enum class WinToolCat : int {
    All = 0,
    Cpl,
    Control,
    Shortcut,
    COUNT
};

inline const char* WinToolCatName(WinToolCat c) {
    switch (c) {
    case WinToolCat::All:      return "All (100)";
    case WinToolCat::Cpl:      return "CPL (48)";
    case WinToolCat::Control:  return "Control (32)";
    case WinToolCat::Shortcut: return "Shortcuts (20)";
    default:                   return "?";
    }
}

struct WinToolDef {
    const char* cmd;
    const char* title;
    WinToolCat  cat;
};

inline const std::vector<WinToolDef>& WinToolsDb() {
    static const std::vector<WinToolDef> db = {
        // ── 1..48: .cpl Control Panel Applets ──
        { "appwiz.cpl",       "Programs & Features (Uninstall)",          WinToolCat::Cpl },
        { "appwiz.cpl,,1",    "Set Program Access & Defaults",            WinToolCat::Cpl },
        { "appwiz.cpl,,2",    "Turn Windows Features On/Off",             WinToolCat::Cpl },
        { "bthprops.cpl",     "Bluetooth Devices",                        WinToolCat::Cpl },
        { "collab.cpl",       "People Near Me (Legacy)",                  WinToolCat::Cpl },
        { "desk.cpl",         "Display / Screen Resolution",              WinToolCat::Cpl },
        { "desk.cpl,,1",      "Screen Saver Settings",                    WinToolCat::Cpl },
        { "desk.cpl,,2",      "Desktop Icon Settings",                    WinToolCat::Cpl },
        { "firewall.cpl",     "Windows Defender Firewall",                WinToolCat::Cpl },
        { "hdwwiz.cpl",       "Add Hardware Wizard",                      WinToolCat::Cpl },
        { "inetcpl.cpl",      "Internet Properties (General)",            WinToolCat::Cpl },
        { "inetcpl.cpl,,1",   "Internet Properties (Security)",           WinToolCat::Cpl },
        { "inetcpl.cpl,,2",   "Internet Properties (Privacy)",            WinToolCat::Cpl },
        { "inetcpl.cpl,,3",   "Internet Properties (Content/Certs)",      WinToolCat::Cpl },
        { "inetcpl.cpl,,4",   "Internet Properties (Connections/LAN)",    WinToolCat::Cpl },
        { "inetcpl.cpl,,5",   "Internet Properties (Programs)",           WinToolCat::Cpl },
        { "inetcpl.cpl,,6",   "Internet Properties (Advanced)",           WinToolCat::Cpl },
        { "intl.cpl",         "Region Settings (Formats)",                WinToolCat::Cpl },
        { "intl.cpl,,1",      "Region Settings (Location)",               WinToolCat::Cpl },
        { "intl.cpl,,2",      "Region Settings (System Locale)",          WinToolCat::Cpl },
        { "irprops.cpl",      "Infrared Properties",                      WinToolCat::Cpl },
        { "joy.cpl",          "Game Controllers",                         WinToolCat::Cpl },
        { "main.cpl",         "Mouse Properties (Buttons)",               WinToolCat::Cpl },
        { "main.cpl,,1",      "Mouse Properties (Pointers)",              WinToolCat::Cpl },
        { "main.cpl,,2",      "Mouse Properties (Pointer Options)",       WinToolCat::Cpl },
        { "main.cpl,,3",      "Mouse Properties (Wheel)",                 WinToolCat::Cpl },
        { "main.cpl,,4",      "Mouse Properties (Hardware)",              WinToolCat::Cpl },
        { "main.cpl @1",      "Keyboard Properties (Speed)",              WinToolCat::Cpl },
        { "main.cpl @1,1",    "Keyboard Properties (Hardware)",           WinToolCat::Cpl },
        { "mmsys.cpl",        "Sound Settings (Playback)",                WinToolCat::Cpl },
        { "mmsys.cpl,,1",     "Sound Settings (Recording)",               WinToolCat::Cpl },
        { "mmsys.cpl,,2",     "Sound Settings (System Sounds)",           WinToolCat::Cpl },
        { "mmsys.cpl,,3",     "Sound Settings (Communications)",          WinToolCat::Cpl },
        { "ncpa.cpl",         "Network Connections (Adapters)",           WinToolCat::Cpl },
        { "odbccp32.cpl",     "ODBC Data Source Admin",                   WinToolCat::Cpl },
        { "powercfg.cpl",     "Power Options",                            WinToolCat::Cpl },
        { "powercfg.cpl,,1",  "Advanced Power Settings",                  WinToolCat::Cpl },
        { "sapi.cpl",         "Speech Properties (TTS)",                  WinToolCat::Cpl },
        { "sysdm.cpl",        "System Properties (Computer Name)",        WinToolCat::Cpl },
        { "sysdm.cpl,,1",     "System Properties (Hardware/DevMgr)",      WinToolCat::Cpl },
        { "sysdm.cpl,,3",     "System Properties (Advanced/Env Vars)",    WinToolCat::Cpl },
        { "sysdm.cpl,,4",     "System Properties (System Restore)",       WinToolCat::Cpl },
        { "sysdm.cpl,,5",     "System Properties (Remote Desktop)",       WinToolCat::Cpl },
        { "TabletPC.cpl",     "Pen & Touch / Tablet PC",                  WinToolCat::Cpl },
        { "telephon.cpl",     "Phone & Modem Options",                    WinToolCat::Cpl },
        { "timedate.cpl",     "Date & Time Settings",                     WinToolCat::Cpl },
        { "timedate.cpl,,1",  "Date & Time (Additional Clocks)",          WinToolCat::Cpl },
        { "wscui.cpl",        "Security & Maintenance",                   WinToolCat::Cpl },

        // ── 49..80: Canonical Control Panel Commands (control /name ...) ──
        { "control /name Microsoft.ActionCenter",                 "Security and Maintenance",           WinToolCat::Control },
        { "control /name Microsoft.AdministrativeTools",          "Windows / Administrative Tools",     WinToolCat::Control },
        { "control /name Microsoft.AutoPlay",                     "AutoPlay Settings",                  WinToolCat::Control },
        { "control /name Microsoft.BackupAndRestore",             "Backup and Restore (Win 7)",         WinToolCat::Control },
        { "control /name Microsoft.BiometricDevices",             "Biometric Devices",                  WinToolCat::Control },
        { "control /name Microsoft.BitLockerDriveEncryption",     "BitLocker Drive Encryption",         WinToolCat::Control },
        { "control /name Microsoft.ColorManagement",              "Color Management",                   WinToolCat::Control },
        { "control /name Microsoft.CredentialManager",            "Credential Manager",                 WinToolCat::Control },
        { "control /name Microsoft.DefaultPrograms",              "Default Programs",                   WinToolCat::Control },
        { "control /name Microsoft.DeviceManager",                "Device Manager",                     WinToolCat::Control },
        { "control /name Microsoft.DevicesAndPrinters",           "Devices and Printers",               WinToolCat::Control },
        { "control /name Microsoft.EaseOfAccessCenter",           "Ease of Access Center",              WinToolCat::Control },
        { "control /name Microsoft.FileHistory",                  "File History",                       WinToolCat::Control },
        { "control /name Microsoft.FolderOptions",                "File Explorer / Folder Options",     WinToolCat::Control },
        { "control /name Microsoft.Fonts",                        "Fonts Manager",                      WinToolCat::Control },
        { "control /name Microsoft.IndexingOptions",              "Indexing Options",                   WinToolCat::Control },
        { "control /name Microsoft.iSCSIInitiator",               "iSCSI Initiator Properties",         WinToolCat::Control },
        { "control /name Microsoft.Language",                     "Language Preferences",               WinToolCat::Control },
        { "control /name Microsoft.MobilityCenter",               "Windows Mobility Center",            WinToolCat::Control },
        { "control /name Microsoft.NetworkAndSharingCenter",      "Network and Sharing Center",         WinToolCat::Control },
        { "control /name Microsoft.ParentalControls",             "Family Safety",                      WinToolCat::Control },
        { "control /name Microsoft.Personalization",              "Personalization",                    WinToolCat::Control },
        { "control /name Microsoft.Recovery",                     "System Recovery Options",            WinToolCat::Control },
        { "control /name Microsoft.RemoteAppAndDesktopConnections","RemoteApp & Desktop Connections",   WinToolCat::Control },
        { "control /name Microsoft.SpeechRecognition",            "Speech Recognition",                 WinToolCat::Control },
        { "control /name Microsoft.StorageSpaces",                "Storage Spaces",                     WinToolCat::Control },
        { "control /name Microsoft.SyncCenter",                   "Sync Center",                        WinToolCat::Control },
        { "control /name Microsoft.System",                       "System Info / About",                WinToolCat::Control },
        { "control /name Microsoft.Taskbar",                      "Taskbar & Navigation Properties",    WinToolCat::Control },
        { "control /name Microsoft.Troubleshooting",              "System Troubleshooting",             WinToolCat::Control },
        { "control /name Microsoft.UserAccounts",                 "User Accounts",                      WinToolCat::Control },
        { "control /name Microsoft.WorkFolders",                  "Work Folders",                       WinToolCat::Control },

        // ── 81..100: Legacy, Third-Party & Companion System Shortcuts ──
        { "access.cpl",           "Accessibility Options (Legacy)",     WinToolCat::Shortcut },
        { "alsndmgr.cpl",         "Realtek HD Audio Manager",           WinToolCat::Shortcut },
        { "igfxcpl.cpl",          "Intel Graphics Control Panel",       WinToolCat::Shortcut },
        { "infocardcpl.cpl",      "Windows CardSpace (Legacy)",         WinToolCat::Shortcut },
        { "jpicpl32.cpl",         "Java Control Panel",                 WinToolCat::Shortcut },
        { "mlcfg32.cpl",          "Mail / Outlook MAPI Profiles",       WinToolCat::Shortcut },
        { "netsetup.cpl",         "Network Setup Wizard (Legacy)",      WinToolCat::Shortcut },
        { "nusrmgr.cpl",          "User Accounts (Legacy)",             WinToolCat::Shortcut },
        { "nvtuicpl.cpl",         "NVIDIA Desktop Manager (Legacy)",    WinToolCat::Shortcut },
        { "sticpl.cpl",           "Scanners and Cameras",               WinToolCat::Shortcut },
        { "wuaucpl.cpl",          "Automatic Updates (Legacy)",         WinToolCat::Shortcut },
        { "control admintools",   "Administrative Tools Shortcut",      WinToolCat::Shortcut },
        { "control color",        "Display Appearance / Color",         WinToolCat::Shortcut },
        { "control desktop",      "Display / Personalization",          WinToolCat::Shortcut },
        { "control folders",      "Folder Options Shortcut",            WinToolCat::Shortcut },
        { "control fonts",        "Fonts Folder Shortcut",              WinToolCat::Shortcut },
        { "control keyboard",     "Keyboard Properties Shortcut",       WinToolCat::Shortcut },
        { "control mouse",        "Mouse Properties Shortcut",          WinToolCat::Shortcut },
        { "control printers",     "Devices and Printers Shortcut",      WinToolCat::Shortcut },
        { "control userpasswords2","Advanced User Accounts",            WinToolCat::Shortcut },
    };
    return db;
}

// Builds a standalone VIA hardware macro string: Win+R -> wait 250ms -> command -> Enter
inline std::string MakeWinRunMacro(const std::string& cmd) {
    return "{KC_LGUI,KC_R}${250}" + cmd + "{KC_ENT}";
}

// Instantly launches any .cpl, control /name ..., control ..., or Windows command without flashing a console
inline bool LaunchWinToolCommand(const std::string& rawCmd) {
#ifdef _WIN32
    if (rawCmd.empty()) return false;
    // Strip leading/trailing whitespace
    size_t a = rawCmd.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return false;
    size_t b = rawCmd.find_last_not_of(" \t\r\n");
    std::string cmd = rawCmd.substr(a, b - a + 1);

    // Commands starting with "control " -> invoke control.exe directly with arguments
    if (cmd.size() > 8 && (cmd.rfind("control ", 0) == 0 || cmd.rfind("CONTROL ", 0) == 0)) {
        std::string args = cmd.substr(8);
        HINSTANCE r = ShellExecuteA(nullptr, "open", "control.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<intptr_t>(r) > 32;
    }
    // Commands containing ".cpl" -> invoke control.exe <cmd> (supports ,,tab and @1 syntax!)
    if (cmd.find(".cpl") != std::string::npos || cmd.find(".CPL") != std::string::npos) {
        HINSTANCE r = ShellExecuteA(nullptr, "open", "control.exe", cmd.c_str(), nullptr, SW_SHOWNORMAL);
        return reinterpret_cast<intptr_t>(r) > 32;
    }
    // Generic executable / shortcut / URL
    HINSTANCE r = ShellExecuteA(nullptr, "open", cmd.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
    if (reinterpret_cast<intptr_t>(r) > 32) return true;

    // Fallback via hidden cmd /C start
    std::string fallback = "/C start \"\" " + cmd;
    r = ShellExecuteA(nullptr, "open", "cmd.exe", fallback.c_str(), nullptr, SW_HIDE);
    return reinterpret_cast<intptr_t>(r) > 32;
#else
    (void)rawCmd;
    return false;
#endif
}

} // namespace kb16
