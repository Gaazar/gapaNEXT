#include "gamma.h"
#include "crow.h"

#include <windows.h>
#include <iostream>
#include <fstream>
#include <thread>
#include <atomic>
#include <algorithm>
#include <cctype>

// ----- Gamma ramp load / save (interleaved RGBRGB... file format) -----
using namespace std;
gamma_ramp::gamma_ramp()
{
    set_identity();
}
void gamma_ramp::set_identity()
{
    for (int i = 0; i < GAMMA_RAMP_SIZE; i++)
    {
        WORD v = (WORD)((double)i / (GAMMA_RAMP_SIZE - 1) * 65535.0);
        r[i] = v;
        g[i] = v;
        b[i] = v;
    }
}
gamma_ramp::gamma_ramp(filesystem::path path)
{
    ifstream fs(path, ios::binary);
    if (!fs)
    {
        std::cerr << "Cannot open: " << path << " (err " << fs.rdstate() << ")" << std::endl;
        set_identity();
        return;
    }
    fs.read((char*)this, sizeof(gamma_ramp));
    if (fs.gcount() != sizeof(gamma_ramp))
    {
        std::cerr << "Invalid gamma file: expected " << sizeof(gamma_ramp) << " bytes, got " << fs.gcount()
                  << std::endl;
        set_identity();
    }
}
bool gamma_ramp::to_file(const std::string& path) const
{
    std::ofstream fs(path, std::ios::binary);
    if (!fs)
    {
        std::cerr << "Cannot open: " << path << " (err " << fs.rdstate() << ")" << std::endl;
        return false;
    }
    fs.write((const char*)this, sizeof(gamma_ramp));
    return fs.good();
}

// ----- Gamma descriptor (.gmd file format) -----

gamma_desc::gamma_desc(std::filesystem::path path)
{
    std::ifstream fs(path, std::ios::binary | std::ios::ate);
    if (!fs)
    {
        std::cerr << "Cannot open preset: " << path << std::endl;
        return;
    }

    const auto size = fs.tellg();
    fs.seekg(0);
    auto read_vec = [&](std::vector<pioint_t>& v)
    {
        uint32_t count = 0;
        if (!fs.read((char*)&count, sizeof(count)) || count > (size - fs.tellg()) / (std::streamoff)sizeof(pioint_t))
            return false;
        v.resize(count);
        return bool(fs.read((char*)v.data(), count * sizeof(pioint_t)));
    };
    if (!read_vec(r) || !read_vec(g) || !read_vec(b))
    {
        r.clear();
        g.clear();
        b.clear();
    }
}

gamma_ramp gamma_desc::to_ramp() const
{
    gamma_ramp ramp;

    auto interp = [](const std::vector<pioint_t>& pts, uint16_t* out)
    {
        const size_t n = pts.size();
        if (n == 0)
        {
            for (int i = 0; i < GAMMA_RAMP_SIZE; i++)
                out[i] = (WORD)((double)i / (GAMMA_RAMP_SIZE - 1) * 65535.0);
            return;
        }
        if (n == 1)
        {
            WORD v = (WORD)(pts[0].imag() * 65535.0f);
            for (int i = 0; i < GAMMA_RAMP_SIZE; i++)
                out[i] = v;
            return;
        }

        // Extract x, y in normalized space
        std::vector<float> xs(n), ys(n);
        for (size_t k = 0; k < n; k++)
        {
            xs[k] = pts[k].real();
            ys[k] = pts[k].imag();
        }

        // Segment slopes
        std::vector<float> m(n - 1);
        for (size_t k = 0; k < n - 1; k++)
        {
            float dx = xs[k + 1] - xs[k];
            m[k] = dx > 0 ? (ys[k + 1] - ys[k]) / dx : 0;
        }

        // Tangents (Fritsch-Carlson)
        std::vector<float> d(n);
        d[0] = m[0];
        d[n - 1] = m[n - 2];
        for (size_t k = 1; k < n - 1; k++)
        {
            if (m[k - 1] * m[k] <= 0)
            {
                d[k] = 0;
            }
            else
            {
                float h0 = xs[k] - xs[k - 1];
                float h1 = xs[k + 1] - xs[k];
                float a = (1.0f + h1 / (h0 + h1)) / 3.0f;
                d[k] = (m[k - 1] * m[k]) / (a * m[k] + (1.0f - a) * m[k - 1]);
            }
        }

        // Evaluate Hermite spline
        for (int i = 0; i < GAMMA_RAMP_SIZE; i++)
        {
            float x = (float)i / (GAMMA_RAMP_SIZE - 1);
            if (x <= xs[0])
            {
                out[i] = (WORD)(ys[0] * 65535.0f);
                continue;
            }
            if (x >= xs[n - 1])
            {
                out[i] = (WORD)(ys[n - 1] * 65535.0f);
                continue;
            }

            size_t seg = 0;
            while (seg < n - 2 && x > xs[seg + 1])
                seg++;

            float h = xs[seg + 1] - xs[seg];
            float t = (x - xs[seg]) / h;
            float t2 = t * t;
            float t3 = t2 * t;

            float y0 = ys[seg], y1 = ys[seg + 1];
            float m0 = d[seg] * h, m1 = d[seg + 1] * h;

            float v = (2.0f * t3 - 3.0f * t2 + 1.0f) * y0 + (t3 - 2.0f * t2 + t) * m0 + (-2.0f * t3 + 3.0f * t2) * y1 +
                      (t3 - t2) * m1;
            if (v < 0)
                v = 0;
            if (v > 1.0f)
                v = 1.0f;
            out[i] = (WORD)(v * 65535.0f);
        }

        // Enforce monotonic
        for (int i = 1; i < GAMMA_RAMP_SIZE; i++)
            if (out[i] < out[i - 1])
                out[i] = out[i - 1];
    };

    interp(r, ramp.r);
    interp(g, ramp.g);
    interp(b, ramp.b);
    return ramp;
}

bool gamma_desc::to_file(const std::filesystem::path& path) const
{
    std::ofstream fs(path, std::ios::binary);
    if (!fs)
    {
        std::cerr << "Cannot open for writing: " << path << std::endl;
        return false;
    }

    auto write_vec = [&fs](const std::vector<pioint_t>& v)
    {
        uint32_t count = (uint32_t)v.size();
        fs.write((const char*)&count, sizeof(count));
        fs.write((const char*)v.data(), count * sizeof(pioint_t));
    };
    write_vec(r);
    write_vec(g);
    write_vec(b);
    return fs.good();
}

// ----- Hotkey state (file-scope) -----
namespace
{
std::thread s_hotkeyThread;
std::atomic<bool> s_hotkeysRunning{false};
} // namespace

/*gamma_panel*/
void gamma_panel::apply_shortkeys()
{
    // Stop existing hotkey thread
    if (s_hotkeysRunning)
    {
        s_hotkeysRunning = false;
        if (s_hotkeyThread.joinable())
        {
            PostThreadMessage(GetThreadId(s_hotkeyThread.native_handle()), WM_QUIT, 0, 0);
            s_hotkeyThread.join();
        }
    }

    // Read gapa.json
    std::cout << "Loading keybindings... " << std::endl;
    ;
    auto configPath = std::filesystem::current_path() / "gapa.json";
    std::ifstream f(configPath);
    if (!f)
    {
        std::cout << "Open config file failed: " << configPath << std::endl;
        return;
    }

    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (content.empty())
    {
        std::cout << "Empty keybindings" << std::endl;
        return;
    }

    auto json = crow::json::load(content);
    if (!json || !json.has("keybindings"))
    {
        std::cout << "Empty keybindings" << std::endl;
        return;
    }

    struct Action
    {
        std::string action;
        std::string preset;
        std::vector<int> displays;
        UINT mods = 0;
        UINT vk = 0;
    };
    std::vector<Action> actions;

    for (auto& kb : json["keybindings"])
    {
        if (!kb.has("action") || !kb.has("key"))
            continue;
        Action act;
        act.action = (std::string)kb["action"].s();
        if (kb.has("preset"))
            act.preset = (std::string)kb["preset"].s();
        if (kb.has("display"))
        {
            for (auto& d : kb["display"])
                act.displays.push_back((int)d);
        }
        // Parse key combo into modifiers + virtual key
        UINT mods = 0, vk = 0;
        for (auto& k : kb["key"])
        {
            std::string ks = (std::string)k.s();
            for (auto& c : ks)
                c = (char)tolower((unsigned char)c);
            if (ks == "shift")
                mods |= MOD_SHIFT;
            else if (ks == "alt")
                mods |= MOD_ALT;
            else if (ks == "ctrl" || ks == "control")
                mods |= MOD_CONTROL;
            else if (ks == "win" || ks == "lwin" || ks == "rwin")
                mods |= MOD_WIN;
            else if (ks.size() >= 2 && ks[0] == 'f')
            {
                int fn = atoi(ks.c_str() + 1);
                if (fn >= 1 && fn <= 24)
                    vk = VK_F1 + fn - 1;
            }
            else if (ks.size() == 1)
                vk = (UINT)toupper((unsigned char)ks[0]);
        }
        act.mods = mods;
        act.vk = vk;
        if (act.vk != 0)
            actions.push_back(std::move(act));
    }

    if (actions.empty())
    {
        std::cout << "Empty keybindings" << std::endl;
        return;
    }

    // Start background message-pump thread for hotkey handling
    s_hotkeysRunning = true;
    s_hotkeyThread = std::thread(
        [actions = std::move(actions)]()
        {
            // Create a message queue for this thread
            MSG msg;
            PeekMessage(&msg, NULL, 0, 0, PM_NOREMOVE);

            // Register all hotkeys
            for (size_t i = 0; i < actions.size(); i++)
            {
                auto ok = RegisterHotKey(NULL, (int)(i + 1), actions[i].mods, actions[i].vk);
                if (!ok)
                    std::cout << "Failed to register hotkey for action " << i << std::endl;
                else
                    std::cout << "Registered hotkey for action " << i << std::endl;
            }
            std::cout << "Loaded keybindings" << std::endl;

            // Message loop
            while (s_hotkeysRunning && GetMessage(&msg, NULL, 0, 0))
            {
                if (msg.message == WM_HOTKEY)
                {
                    int id = (int)msg.wParam;
                    if (id < 1 || id > (int)actions.size())
                        continue;
                    auto& act = actions[id - 1];
                    auto* panel = gamma_panel::instance();

                    auto forEachDisplay = [&](auto callback)
                    {
                        auto displays = panel->displays();
                        if (act.displays.empty())
                        {
                            for (auto& d : displays)
                                callback(d.index);
                        }
                        else
                        {
                            for (int di : act.displays)
                            {
                                if (di == 0)
                                {
                                    for (auto& d : displays)
                                        callback(d.index);
                                }
                                else
                                {
                                    callback(di - 1);
                                }
                            }
                        }
                    };

                    if (act.action == "reset_all")
                    {
                        forEachDisplay([&](int idx) { panel->reset_display(idx); });
                    }
                    else if (act.action == "reset_display")
                    {
                        forEachDisplay([&](int idx) { panel->reset_display(idx); });
                    }
                    else if (act.action == "apply_preset")
                    {
                        auto presetPath = PresetPath(act.preset);
                        forEachDisplay([&](int idx) { panel->apply_preset(presetPath, idx); });
                    }
                }
            }

            // Unregister all hotkeys on exit
            std::cout << "Unregistering hotkeys... " << std::endl;
            for (size_t i = 0; i < actions.size(); i++)
            {
                auto ok = UnregisterHotKey(NULL, (int)(i + 1));
                if (!ok)
                    std::cout << "Failed to unregister hotkey for action " << i << std::endl;
                else
                    std::cout << "Unregistered hotkey for action " << i << std::endl;
            }
            std::cout << "Unregistered hotkeys" << std::endl;
        });
}

void gamma_panel::suspend_shortkeys()
{
    if (s_hotkeysRunning)
    {
        s_hotkeysRunning = false;
        if (s_hotkeyThread.joinable())
        {
            PostThreadMessage(GetThreadId(s_hotkeyThread.native_handle()), WM_QUIT, 0, 0);
            s_hotkeyThread.join();
        }
        std::cout << "Hotkeys suspended" << std::endl;
    }
}

gamma_panel* gamma_panel::instance()
{
    static gamma_panel inst;
    return &inst;
}

void gamma_panel::release()
{
    instance()->suspend_shortkeys();
    gamma_ramp identity;
    auto& disps = instance()->displays_;

    // Re-enumerate to refresh the display list
    instance()->displays();

    std::cout << "\nResetting all displays to linear gamma..." << std::endl;
    for (auto& [idx, name] : disps)
    {
        HDC hdc = CreateDCA(name.c_str(), nullptr, nullptr, nullptr);
        if (!hdc)
        {
            std::cout << "  [" << idx << "] " << name << " ... SKIP (cannot access)" << std::endl;
            continue;
        }
        BOOL result = SetDeviceGammaRamp(hdc, const_cast<LPVOID>(static_cast<LPCVOID>(&identity)));
        DeleteDC(hdc);
        std::cout << "  [" << idx << "] " << name << " ... " << (result ? "OK" : "FAILED") << std::endl;
    }

    std::cout << "release complete." << std::endl;
}
std::vector<std::filesystem::path> gamma_panel::presets() const
{
    std::vector<std::filesystem::path> presets;
    std::error_code ec;
    for (auto& entry : std::filesystem::directory_iterator(std::filesystem::current_path() / "gamma", ec))
    {
        if (ec)
            break;
        if (!entry.is_regular_file())
            continue;
        auto ext = entry.path().extension().string();
        if (ext == ".gmd")
            presets.push_back(entry.path().filename());
    }
    std::sort(presets.begin(), presets.end());
    return presets;
}
// Convert a wide string (e.g. MONITORINFOEXW::szDevice) to UTF-8.
static std::string WideToUtf8(const wchar_t* w)
{
    if (!w || !*w)
        return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 0)
        return {};
    std::string s(n - 1, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}

// Read a REG_BINARY value from HKLM.
static bool ReadRegBinary(const std::string& path, const std::string& value, std::vector<uint8_t>& out)
{
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, path.c_str(), 0, KEY_READ, &key) != ERROR_SUCCESS)
        return false;
    DWORD size = 0;
    LONG r = RegQueryValueExA(key, value.c_str(), nullptr, nullptr, nullptr, &size);
    if (r == ERROR_SUCCESS && size > 0)
    {
        out.resize(size);
        r = RegQueryValueExA(key, value.c_str(), nullptr, nullptr, out.data(), &size);
    }
    RegCloseKey(key);
    return r == ERROR_SUCCESS;
}

// Parse monitor name (0xFC) and serial (0xFF) descriptors from the EDID base block.
static void ParseEdid(const std::vector<uint8_t>& edid, std::string& name, std::string& serial)
{
    if (edid.size() < 128)
        return;
    // The base block holds up to 4 display descriptors at these offsets.
    static const size_t offs[] = {0x36, 0x48, 0x5A, 0x6C};
    for (size_t off : offs)
    {
        if (edid[off] != 0 || edid[off + 1] != 0 || edid[off + 2] != 0)
            continue;
        uint8_t tag = edid[off + 3];
        if (tag != 0xFC && tag != 0xFF)
            continue;
        std::string s;
        for (int i = 0; i < 13; i++)
        {
            char c = (char)edid[off + 5 + i];
            if (c == 0x0A || c == 0x00) // newline / terminator
                break;
            s += c;
        }
        while (!s.empty() && s.back() == ' ')
            s.pop_back();
        if (tag == 0xFC)
            name = s;
        else
            serial = s;
    }
}

// Look up the real monitor model name and serial number from the registry EDID.
// The device interface path (\\.\DISPLAY#<hwid>#<instance>#<guid>) identifies the
// matching Enum\DISPLAY key, whose "Device Parameters\EDID" value holds the raw EDID.
static bool ReadMonitorEdid(const std::string& interfacePath, std::string& name, std::string& serial)
{
    // Split "\\?\DISPLAY#AUS25A9#5&1a3e7fa5&2&UID4355#{...}" on '#'.
    std::vector<std::string> segs;
    size_t pos = 0;
    while (pos <= interfacePath.size())
    {
        size_t hash = interfacePath.find('#', pos);
        segs.push_back(interfacePath.substr(pos, hash == std::string::npos ? std::string::npos : hash - pos));
        if (hash == std::string::npos)
            break;
        pos = hash + 1;
    }
    if (segs.size() < 4 || segs[0] != "\\\\?\\DISPLAY")
        return false;

    std::vector<uint8_t> edid;
    bool ok = false;
    for (const char* root : {"DISPLAY", "MONITOR"})
    {
        std::string base = std::string("SYSTEM\\CurrentControlSet\\Enum\\") + root + "\\" + segs[1] + "\\" + segs[2];
        if (ReadRegBinary(base + "\\Device Parameters", "EDID", edid) || ReadRegBinary(base, "EDID", edid))
        {
            ok = true;
            break;
        }
    }
    if (!ok)
        return false;
    ParseEdid(edid, name, serial);
    return true;
}

// Extract the serial segment from a PnP monitor instance ID, ignoring fabricated
// values (class GUIDs / hashes) that do not actually identify the monitor.
// Format: MONITOR\<vendor+product>\<serial>\<instance>
static std::string ExtractSerial(const std::string& deviceId)
{
    auto first = deviceId.find('\\');
    if (first == std::string::npos)
        return {};
    auto second = deviceId.find('\\', first + 1);
    if (second == std::string::npos)
        return {};
    auto third = deviceId.find('\\', second + 1);
    if (third == std::string::npos)
        return {};
    std::string s = deviceId.substr(second + 1, third - second - 1);
    // GUID-shaped segments (e.g. "{4d36e96e-...}") are not real serials.
    if (s.empty() || s[0] == '{' || s.find('-') != std::string::npos)
        return {};
    return s;
}

std::vector<display_info> gamma_panel::displays()
{
    // 1) Physical layout of all monitors on the virtual desktop.
    //    EnumDisplayMonitors reports position; this is independent of the
    //    EnumDisplayDevices order, which can change whenever the primary
    //    display is switched.
    struct layout_t
    {
        RECT rc{}; // virtual-screen bounds
    };
    std::map<std::string, layout_t> layout; // key: lowercase GDI device name ("\\.\display1")

    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR hMon, HDC, LPRECT, LPARAM lp) -> BOOL
        {
            auto* map = static_cast<std::map<std::string, layout_t>*>(reinterpret_cast<void*>(lp));
            MONITORINFOEXW mi{};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(hMon, &mi))
            {
                layout_t lt;
                lt.rc = mi.rcMonitor;
                std::string key = WideToUtf8(mi.szDevice);
                std::transform(key.begin(), key.end(), key.begin(),
                               [](unsigned char c) { return (char)std::tolower(c); });
                (*map)[key] = lt;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&layout));

    // 2) Enumerate display devices and collect stable identity + position.
    std::vector<display_info> displays;

    DISPLAY_DEVICEA dd = {sizeof(dd)};
    for (int devNum = 0; EnumDisplayDevicesA(nullptr, devNum, &dd, 0); devNum++, dd = {sizeof(dd)})
    {
        if (!(dd.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP))
            continue;

        DISPLAY_DEVICEA monitor = {sizeof(monitor)};
        EnumDisplayDevicesA(dd.DeviceName, 0, &monitor, 0);
        DISPLAY_DEVICEA iface = {sizeof(iface)};
        EnumDisplayDevicesA(dd.DeviceName, 0, &iface, EDD_GET_DEVICE_INTERFACE_NAME);

        display_info di;
        di.deviceName = dd.DeviceName;
        // Unique identifier of the physical monitor (PnP instance ID).
        // Falls back to the GDI name when unavailable.
        di.id = monitor.DeviceID[0] ? monitor.DeviceID : dd.DeviceName;
        di.serial = ExtractSerial(di.id);

        // Prefer the real model name and serial from the monitor's EDID
        // (registry) over the driver string, which is often just
        // "Generic PnP Monitor".
        std::string edidName, edidSerial;
        if (ReadMonitorEdid(iface.DeviceID, edidName, edidSerial))
        {
            if (!edidName.empty())
                di.name = edidName;
            if (!edidSerial.empty())
                di.serial = edidSerial;
        }
        if (di.name.empty())
            di.name = monitor.DeviceString[0] ? monitor.DeviceString : dd.DeviceString;

        std::string key = dd.DeviceName;
        std::transform(key.begin(), key.end(), key.begin(),
                       [](unsigned char c) { return (char)std::tolower(c); });
        auto it = layout.find(key);
        if (it != layout.end())
        {
            di.hasPos = true;
            di.posX = it->second.rc.left;
            di.posY = it->second.rc.top;
        }
        displays.push_back(std::move(di));
    }

    // 3) Stable numbering: order by physical position (left→right, top→bottom).
    //    The numbering therefore does not depend on which monitor is primary;
    //    devices without a known position keep their enumeration order at the end.
    std::stable_sort(displays.begin(), displays.end(),
                     [](const display_info& a, const display_info& b)
                     {
                         if (a.hasPos != b.hasPos)
                             return a.hasPos; // positioned first
                         if (!a.hasPos)
                             return false;
                         if (a.posX != b.posX)
                             return a.posX < b.posX;
                         return a.posY < b.posY;
                     });

    std::lock_guard lock(display_mutex_);
    displays_.clear();
    for (size_t i = 0; i < displays.size(); i++)
    {
        displays[i].index = (int)i;
        displays_[i] = displays[i].deviceName;
    }
    return displays;
}
bool gamma_panel::apply_preset(const std::filesystem::path& preset, int display_idx)
{
    gamma_desc desc(preset);
    gamma_ramp ramp = desc.to_ramp();

    return apply_ramp(ramp, display_idx);
}
static bool SetRamp(const std::string& device, const gamma_ramp& ramp)
{
    HDC hdc = CreateDCA(device.c_str(), nullptr, nullptr, nullptr);
    if (!hdc)
    {
        std::cerr << "Error: Cannot access display " << device << std::endl;
        return false;
    }
    BOOL result = SetDeviceGammaRamp(hdc, const_cast<LPVOID>(static_cast<LPCVOID>(&ramp)));
    DWORD err = GetLastError();
    DeleteDC(hdc);

    if (!result)
    {
        std::cerr << "Error: SetDeviceGammaRamp failed (err " << err << ")" << std::endl;
        return false;
    }
    return true;
}
bool gamma_panel::apply_ramp(const gamma_ramp& ramp, int display_idx)
{
    std::lock_guard lock(display_mutex_);
    auto it = displays_.find(display_idx);
    if (it == displays_.end() || !SetRamp(it->second, ramp))
        return false;
    // A manual change (including a hotkey) supersedes this display's temporary preset.
    previous_ramps_.erase(it->second);
    return true;
}
bool gamma_panel::reset_display(int display_idx)
{
    gamma_ramp identity;
    return apply_ramp(identity, display_idx);
}

static bool ReadRamp(const std::string& device, gamma_ramp& ramp)
{
    HDC hdc = CreateDCA(device.c_str(), nullptr, nullptr, nullptr);
    if (!hdc)
        return false;

    BOOL ok = GetDeviceGammaRamp(hdc, &ramp);
    DeleteDC(hdc);
    if (!ok)
    {
        std::cerr << "Error: GetDeviceGammaRamp failed" << std::endl;
    }
    return ok != FALSE;
}

gamma_ramp gamma_panel::current_gamma(int display_idx) const
{
    std::lock_guard lock(display_mutex_);
    gamma_ramp ramp;
    auto it = displays_.find(display_idx);
    if (it != displays_.end())
        ReadRamp(it->second, ramp);
    return ramp;
}

void gamma_panel::apply_foreground(const std::filesystem::path& preset, int display)
{
    gamma_desc desc(preset);
    if (desc.r.empty() || desc.g.empty() || desc.b.empty())
        return;
    auto ramp = desc.to_ramp();
    auto targets = displays();
    std::lock_guard lock(display_mutex_);
    for (const auto& d : targets)
    {
        if (display != 0 && display != d.index + 1)
            continue;
        gamma_ramp previous;
        if (ReadRamp(d.deviceName, previous) && SetRamp(d.deviceName, ramp))
            previous_ramps_.try_emplace(d.deviceName, std::move(previous));
    }
}

void gamma_panel::restore_foreground()
{
    std::lock_guard lock(display_mutex_);
    for (const auto& [device, ramp] : previous_ramps_)
        SetRamp(device, ramp);
    previous_ramps_.clear();
}
