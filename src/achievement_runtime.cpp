// Hands the local store to xlive. The runtime does nothing until this runs,
// and still discards writes while enabled() is false.

#include "achievements.h"

#include "runtime/achievements.h"

#include <vector>

namespace {

bool On() { return gtaiv::achievements::Enabled(); }

void Record(uint32_t id) { (void)gtaiv::achievements::RecordUnlock(id); }

std::vector<recomp::AchievementItem> Page(uint32_t start, uint32_t count) {
  std::vector<recomp::AchievementItem> out;
  for (const auto& item : gtaiv::achievements::CurrentUnlocked(start, count)) {
    recomp::AchievementItem row;
    row.id = item.id;
    row.points = item.points;
    row.unlocked_at = item.unlocked_at;
    row.label = item.label;
    row.description = item.description;
    out.push_back(std::move(row));
  }
  return out;
}

}  // namespace

#if defined(__APPLE__)
extern void GtaivInstallAchievementOverlay();
#endif

void GtaivInstallAchievements() {
  recomp::AchievementHandler handler;
  handler.enabled = On;
  handler.record_unlock = Record;
  handler.current_unlocked = Page;
  handler.enum_buffer_bytes = gtaiv::achievements::EnumBufferBytes;
  handler.enum_label_chars = gtaiv::achievements::EnumLabelChars;
  handler.enum_description_chars = gtaiv::achievements::EnumDescriptionChars;
  recomp::SetAchievementHandler(handler);
#if defined(__APPLE__)
  GtaivInstallAchievementOverlay();
#endif
}
