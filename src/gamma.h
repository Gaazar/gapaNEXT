#include <string>
#include <vector>
#include <stdint.h>
#include <filesystem>
#include <map>
#include <complex>

constexpr int GAMMA_RAMP_SIZE = 256;

struct gamma_ramp
{
    uint16_t r[GAMMA_RAMP_SIZE];
    uint16_t g[GAMMA_RAMP_SIZE];
    uint16_t b[GAMMA_RAMP_SIZE];

    gamma_ramp();
    gamma_ramp(gamma_ramp&&) = default;
    gamma_ramp& operator=(gamma_ramp&&) = default;
    gamma_ramp(std::filesystem::path path);
    bool to_file(const std::string& path) const;
    void set_identity();
};
struct gamma_desc
{
    using pioint_t = std::complex<float>;
    std::vector<pioint_t> r, g, b;

    gamma_desc() : r{0, 1}, g{0, 1}, b{0, 1} {};
    gamma_desc(std::filesystem::path path);
    gamma_ramp to_ramp() const;
    bool to_file(const std::string& path) const;
};
struct display_info
{
    int index;        // stable index: sorted by physical position (left→right, top→bottom)
    std::string name; // monitor model name (e.g. "DELL U2720Q")
    std::string deviceName; // GDI device name (e.g. "\\.\DISPLAY1")
    std::string id;   // unique monitor identifier: PnP instance ID (e.g. "MONITOR\DEL40E8\SN12345\0001")
    std::string serial; // human-readable serial number extracted from the PnP ID (may be a hash or empty)
    bool hasPos = false; // internal: whether a physical position was resolved
    int posX = 0;        // internal: virtual-screen X of the monitor's top-left corner
    int posY = 0;        // internal: virtual-screen Y of the monitor's top-left corner
};

struct gamma_panel
{

  private:
    std::filesystem::path current_preset_;
    std::map<int, std::string> displays_;

  public:
    static gamma_panel* instance();
    static void release();
    std::vector<std::filesystem::path> presets() const;
    std::vector<display_info> displays();
    bool apply_preset(const std::filesystem::path& preset, int display_idx);
    bool apply_ramp(const gamma_ramp& ramp, int display_idx);
    bool reset_display(int display_idx);
    std::filesystem::path current_preset() const
    {
        return current_preset_;
    }
    gamma_ramp current_gamma(int display_idx) const;
    void apply_shortkeys();
    void suspend_shortkeys();
};

