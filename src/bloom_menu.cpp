// FusionFix's PREF_BLOOM row, with the launcher choosing who may change it.
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <string>
#include <string_view>
#include <strings.h>
#include <unistd.h>

#if defined(__APPLE__)
#include <TargetConditionals.h>
#endif

#include "hook_util.h"
#include "option.h"
#include "runtime/hle/kernel32_state.h"
#include "runtime/log.h"

namespace recomp::gen {
namespace {
namespace fs = std::filesystem;

bool MenuOwnsBloom() {
#if TARGET_OS_OSX
  static const bool enabled = [] {
    const char* owner = std::getenv("GTAIV_BLOOM_OWNER");
    return owner && std::strcmp(owner, "menu") == 0;
  }();
  return enabled;
#else
  return false;
#endif
}

bool LogTimecycle() {
  const char* log = std::getenv("GTAIV_LOAD_LOG");
  return log && *log && *log != '0';
}

struct BloomSetting {
  fs::path path;
  std::atomic<bool> enabled{OptionOn("GTAIV_BLOOM", true)};
  std::atomic<bool> reload{false};

  BloomSetting() {
    if (MenuOwnsBloom()) {
      // Use a separate path from the experimental integration's preferences.
      path = fs::path(DataDir()) / "menu-settings" / "bloom";
      std::ifstream input(path);
      std::string value, extra;
      if (input >> value && (value == "0" || value == "1") && !(input >> extra))
        enabled.store(value == "1", std::memory_order_relaxed);
    }
    if (LogTimecycle())
      WarnF("gtaiv: Bloom %s from %s\n", enabled.load() ? "on" : "off",
            MenuOwnsBloom() ? "Display menu" : "launcher");
  }

  bool Save(bool value) const {
    std::error_code ec;
    fs::create_directories(path.parent_path(), ec);
    if (ec) return false;
    std::string temporary = path.string() + ".XXXXXX";
    const int fd = mkstemp(temporary.data());
    if (fd < 0) return false;
    const bool wrote = write(fd, value ? "1\n" : "0\n", 2) == 2;
    const bool closed = close(fd) == 0;
    if (wrote && closed && std::rename(temporary.c_str(), path.c_str()) == 0) return true;
    std::remove(temporary.c_str());
    return false;
  }

  void Set(bool value) {
    if (!MenuOwnsBloom() || enabled.load(std::memory_order_relaxed) == value) return;
    if (!Save(value)) {
      WarnF("gtaiv: could not save the Display menu's Bloom setting\n");
      return;
    }
    enabled.store(value, std::memory_order_relaxed);
    reload.store(true, std::memory_order_release);
  }
};

BloomSetting& Bloom() {
  static BloomSetting setting;
  return setting;
}

constexpr uint32_t kBloomPreference = 0xA5;
constexpr uint32_t kPreferences = 0x010FC0B8;
constexpr uint32_t kScalers = 0x010FC3A8;

uint32_t ReadPreference(uint32_t id) {
  if (id == kBloomPreference) return Bloom().enabled.load(std::memory_order_relaxed);
  return Rd32(kPreferences + id * 4);
}
void WritePreference(uint32_t id, uint32_t value) {
  if (id == kBloomPreference) Bloom().Set(value != 0);
  else Wr32(kPreferences + id * 4, value);
}
void WriteScaler(uint32_t id, uint32_t value) {
  if (id != kBloomPreference) Wr32(kScalers + id * 4, value);
}

struct FrontendFiles {
  std::map<std::string, std::string> paths;
  fs::path directory;
  ~FrontendFiles() {
    if (directory.empty()) return;
    std::error_code ec;
    fs::remove_all(directory, ec);
  }
};

// Keep each game's own layout. Only insert before the end marker of the two
// Display pages. A custom layout that already supplies the row stays intact.
bool InsertBloomRow(std::string& xml, std::string_view page) {
  const std::string selector = "enum=\"" + std::string(page) + "\"";
  const size_t start = xml.find(selector);
  if (start == std::string::npos) return false;
  const size_t next = xml.find("</menu", start);
  const size_t end = xml.find("action=\"END_OF_MENU_OPTIONS\"", start);
  if (next == std::string::npos || end >= next) return false;
  const size_t row = xml.find("value=\"PREF_BLOOM\"", start);
  if (row < next) return false;
  xml.insert(xml.rfind('<', end),
             "<optionspc action=\"MENUOPT_ADJUST\" label=\"Bloom\" value=\"PREF_BLOOM\" "
             "scaler=\"2\" displayValue=\"MENU_DISPLAY_ON_OFF\"/>\n");
  return true;
}
}  // namespace

bool GtaivBloomEnabled() { return Bloom().enabled.load(std::memory_order_relaxed); }

std::string BloomMenuRedirect(const std::string& guest_path, const std::string& redirected) {
  static thread_local bool resolving = false;
  if (resolving || !MenuOwnsBloom()) return {};
  constexpr std::string_view suffix = "\\common\\data\\frontend_menus.xml";
  if (guest_path.size() < suffix.size() ||
      strcasecmp(guest_path.c_str() + guest_path.size() - suffix.size(), suffix.data()) != 0)
    return {};
  // Resolve the real source through the normal install/overlay logic. The
  // nested redirect must not enter this function again.
  resolving = true;
  const auto source = HostPath(redirected.empty() ? guest_path : redirected);
  resolving = false;
  static std::mutex mutex;
  const std::lock_guard lock(mutex);
  static FrontendFiles files;
  auto [it, added] = files.paths.try_emplace(source);
  if (!added) return it->second;

  std::ifstream in(source, std::ios::binary);
  if (!in) return {};
  std::string xml((std::istreambuf_iterator<char>(in)), {});
  const bool pause = InsertBloomRow(xml, "SCR_DISPLAY");
  const bool title = InsertBloomRow(xml, "SCR_TDISPLAY");
  if (!pause && !title) return {};

  if (files.directory.empty()) {
    const auto drive = fs::path(DataDir()) / "drive_c";
    std::error_code ec;
    fs::create_directories(drive, ec);
    if (ec) return {};
    std::string directory = (drive / ".liberty-bloom-XXXXXX").string();
    if (!mkdtemp(directory.data())) return {};
    files.directory = directory;
  }
  const std::string name = std::to_string(files.paths.size()) + ".xml";
  std::ofstream out(files.directory / name, std::ios::binary);
  out << xml;
  out.close();
  if (!out) return {};
  it->second = "C:\\" + files.directory.filename().string() + "\\" + name;
  return it->second;
}

void GtaivBloomSettingsFrame(Ctx& c) {
  if (!MenuOwnsBloom() || !Bloom().reload.load(std::memory_order_acquire) ||
      !Rd32(0x00F488EC) || Rd8(0x018CB06C)) return;
  if (!Bloom().reload.exchange(false, std::memory_order_acq_rel)) return;
  hook::KeepRegs keep(c);
  CallGuest(c, 0x00A3B450, {});  // reload the active episode's timecycle
  if (LogTimecycle())
    WarnF("gtaiv: Bloom %s; reloaded timecycle\n", GtaivBloomEnabled() ? "on" : "off");
}

void f_0049BD90_lifted(Ctx& c);
void f_0049BD90(Ctx& c) {
  if (MenuOwnsBloom() && c.edi &&
      strcasecmp(reinterpret_cast<const char*>(GPtr(c.edi)), "PREF_BLOOM") == 0) {
    c.eax = kBloomPreference;
    c.esp += 4;
    return;
  }
  f_0049BD90_lifted(c);
}

void hook_0048DB56(Ctx& c) { WriteScaler(c.ecx, c.edx); }
void hook_0048E4B7(Ctx& c) { WriteScaler(c.ebp, c.edi); }
void hook_0049BD38(Ctx& c) { WriteScaler(c.ecx, c.eax); }
void hook_007BEF34(Ctx& c) { c.eax = c.eax == kBloomPreference ? 2 : Rd32(kScalers + c.eax * 4); }
void hook_007C3F0F(Ctx& c) { c.ecx = ReadPreference(c.ecx); }
void hook_007C4785(Ctx& c) { hook::SetLane0(c.xmm[1], float(int32_t(ReadPreference(c.eax)))); }
void hook_007C9CE4(Ctx& c) { c.ebx = ReadPreference(c.ecx); }
void hook_007C9DDB(Ctx& c) { hook::CmpFlags<4>(c, ReadPreference(c.edx), 0); }
void hook_007C9E47(Ctx& c) { WritePreference(c.ecx, c.ebx); }
void hook_007CA193(Ctx& c) { hook::CmpFlags<4>(c, c.edx, ReadPreference(c.edi)); }
void hook_007CA1A0(Ctx& c) { WritePreference(c.edi, c.edx); }
}  // namespace recomp::gen
