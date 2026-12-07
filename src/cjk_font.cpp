// A larger CJK glyph atlas for the Japanese font (FO_FONT_STYLE_JAPANESE,
// font id 2 = font4.dds), so a Chinese text can have every character it
// needs.
//
// The game's own atlas is 2048x2048 with 41x41 cells laid out 49 to a row:
// 2401 cells, of which 32..159 are the Latin letters and symbols of
// FONTS_J.DAT's [MAP]. That leaves 2273 for CJK, and the Japanese texts use
// 2198 of them. A Chinese translation of IV and both episodes needs 3234.
//
// The cells keep their size, so the glyphs keep the weight and the advance
// (JAPANESE_SUBFONT_1_WIDTH) the Japanese ones have; only the atlas grows
// to 4096x4096 and the row becomes 99 cells, for 99 rows = 9801 cells.
// Nothing outside the font-2 path changes: the Latin fonts (font1/font3,
// ids 0, 1 and 3) are drawn by the branch above this one, with their own
// constants.
//
// The glyph's texture rectangle, in the CJK branch of CFont::DrawString's
// character setup (00884800, the `cl == 2` case at 0088484C..008848E9):
//
//     row = value / 49          idiv  0x31           @00884853
//     u   = (value * (1/49))    mulss [00D88884]     @00884876
//           - row               (truncated by the 8388608.0 round trip)
//     v   = row * (1/2048)      mulss [00EDF3B4]     @008848B5
//               * 41.0          mulss [00D88880]     @008848C5
//     du  = (value % 49)        (edx from the idiv)
//               * (41/2048)     movss [00D88888]     @0088486A
//
// With 99 columns and a 4096-pixel atlas: 1/99, 1/4096 and 41/4096. The
// idiv's divisor is an immediate (mov edi, 0x31), so the hook sets edi
// itself. [00EDF3B4] (1/2048) and [00D88880] (41.0) are shared with the
// other fonts and the rest of the game, so they are read, not written: each
// hook does the one multiply with its own constant instead.
//
// 00886506 `movss xmm0, [00D888A4]` (2048.0), stored to font 2's own
// [011ED024] at 0088650E and 00886516: the atlas width the glyph's u
// extent is divided by (00873F54, 00873F74 -- FONTS_J.DAT's width in
// texels / atlas width). With a 4096-wide atlas it must be 4096, or every
// glyph samples twice its cell. The advance (00874040) divides by
// [00F3814C], not this, so the spacing is unaffected.
//
// All of it only with Chinese on (language.cpp: a Chinese language id and
// the converted files); otherwise the game keeps its own 2048x2048 atlas,
// and the stock Japanese files draw as they always did.

#include <cstdint>
#include <cstring>

#include "hook_util.h"
#include "option.h"
#include "runtime/lifted.h"
#include "runtime/runtime.h"

namespace recomp::gen {

// language.cpp: the game in Chinese.
bool ChineseText();

namespace {

// The game's layout, and ours.
constexpr int kStockCols = 49;
constexpr float kStockAtlas = 2048.0f;
constexpr int kCols = 99;
constexpr float kAtlas = 4096.0f;
// The cell, unchanged: 41 px of a 2048-pixel atlas.
constexpr float kCell = 41.0f;

bool AtlasOn() { return ChineseText(); }

int Cols() { return AtlasOn() ? kCols : kStockCols; }
float Atlas() { return AtlasOn() ? kAtlas : kStockAtlas; }

}  // namespace

// 00884853 `mov edi, 0x31`: the divisor of the idiv that follows, which
// splits the glyph's value into its row (eax) and column (edx).
void hook_00884853(Ctx& c) { c.edi = uint32_t(Cols()); }

// 0088486A `movss xmm5, [00D88888]` (41/2048): the cell's width in u.
// xmm5 is also the cell's height in v, added at 008848D8.
void hook_0088486A(Ctx& c) { hook::LoadSs(c.xmm[5], kCell / Atlas()); }

// 00884876 `mulss xmm1, [00D88884]` (1/49): the glyph's value in rows,
// whose whole part is the row and whose fraction becomes u.
void hook_00884876(Ctx& c) {
  hook::SetLane0(c.xmm[1], hook::Lane0(c.xmm[1]) * (1.0f / float(Cols())));
}

// 008848B5 `mulss xmm0, [00EDF3B4]` (1/2048) and 008848C5 `mulss xmm0,
// [00D88880]` (41.0): the row's offset in v. One multiply by 41/atlas,
// here, and none at 008848C5.
void hook_008848B5(Ctx& c) {
  hook::SetLane0(c.xmm[0], hook::Lane0(c.xmm[0]) * (kCell / Atlas()));
}
void hook_008848C5(Ctx& c) { (void)c; }

// 00886506 `movss xmm0, [00D888A4]` (2048.0), stored to font 2's own
// [011ED024] at 0088650E and 00886516: the atlas width the glyph's u
// extent is divided by (00873F54, 00873F74 -- FONTS_J.DAT's width in
// texels over the atlas width). With a 4096-wide atlas it must be 4096,
// or every glyph samples twice its cell. The advance (00874040) divides
// by [00F3814C], not this, so the spacing is unaffected.
void hook_00886506(Ctx& c) { hook::LoadSs(c.xmm[0], Atlas()); }

// The pause menu's tabs and a few titles are Latin in the Japanese text
// ("Map", "Controls", ...), so the game draws them with a Latin font
// (font1/font3, ids 0, 1 and 3). Those take a character through
// FONTS_J.DAT's 256-entry [MAP] ([011ED290], 0x600 bytes per font): a CJK
// character is past its end, so the cell, the advance and the texture width
// all come from whatever follows the table -- the wrong glyph at the wrong
// spacing, which is why Chinese tabs came out overlapping.
//
// Only font 2 has the "a character at or above [011ED004] is a cell number"
// path (008847F1) and the fixed CJK advance (JAPANESE_SUBFONT_1_WIDTH), so a
// string with CJK in it has to be font 2 throughout.
//
// The choice must be made before the texture is bound. CFont::PrintString
// (0088A010) reads the font id at 0088A1ED, binds that font's texture at
// 0088A214 (and only when the id changed, [esp+0x20]), and only then walks
// the characters from 0088A246. Setting the id at 0088A246 -- after the
// bind -- gives font 2's cell numbers with the Latin atlas still bound,
// which is nonsense in both the glyph and the width.
//
// So the id is set at the read, 0088A1ED, from the string the call is about
// to draw ([esp+0x18] there, esp unchanged from the function's frame). The
// width function (00884BC0) gets the same treatment for the same string, so
// a label is measured with the font it is drawn with.
constexpr uint32_t kFontId = 0x00F3813D;
constexpr uint8_t kJapaneseFont = 2;

// Font 2 for a string with a CJK character in it, else the game's choice.
// A button icon (0x8000 | ASCII) is not a CJK character.
uint8_t FontForString(uint32_t str) {
  const uint8_t font = Rd8(kFontId);
  if (!AtlasOn() || font == kJapaneseFont || !str) return font;
  for (uint32_t p = str, n = 0; n < 1024; ++n, p += 2) {
    const uint16_t ch = Rd16(p);
    if (ch == 0) break;
    if (ch >= 0x100 && ch < 0x8000) {
      Wr8(kFontId, kJapaneseFont);
      return kJapaneseFont;
    }
  }
  return font;
}

// 0088A1ED `mov cl, [00F3813D]`, the font PrintString is about to bind: cl
// is that id, and the string it draws is at [esp+0x18].
void hook_0088A1ED(Ctx& c) {
  c.ecx = (c.ecx & ~0xFFu) | FontForString(Rd32(c.esp + 0x18));
}

// 00884BC0 `sub esp, 0x24`, the string-width function: its string argument
// is at [esp+4] before the frame, so a Chinese label is measured with the
// font it will be drawn with.
void hook_00884BC0(Ctx& c) {
  FontForString(Rd32(c.esp + 4));
  c.esp -= 0x24;
}


// 00884121 `mov cl, [eax*2 + 011F5BF0]`, in the per-character width the
// menus lay their labels out with (00884110, called from 00884A90, the
// frontend's 0088A7D5/0088B62D.. and 008D3805..). It takes the font from
// the text style's slot, not from [00F3813D], so PrintString's choice above
// never reaches it: the tabs were drawn with font 2 but placed with the
// Latin widths of CJK characters, and piled up. The character is the first
// argument, at [esp+0x14] here (sub esp, 8 and two pushes); cl is the font
// the rest of the function indexes its width tables with.
void hook_00884121(Ctx& c) {
  uint8_t font = Rd8(c.eax * 2 + 0x011F5BF0u);
  const uint32_t ch = Rd16(c.esp + 0x14);
  if (AtlasOn() && ch >= 0x100 && ch < 0x8000) font = kJapaneseFont;
  c.ecx = (c.ecx & ~0xFFu) | font;
}

// The loading screen's "Loading - <save name>" (LDNGGAME, 00858D00): at
// 00858DE6 the game takes the slot's name through 00857A30, which narrows
// the wide name ([011D03C0 + slot*0x134]) to bytes in [011D5EB8]
// (008A3730, at most 0x3B characters), and widens it back into the
// caller's buffer with 00873B40. A Chinese name is glyph numbers above
// 0xFF, so it lost its high bytes (0x0237 became '7'). The same steps here,
// but in Chinese the wide name is copied as it is.
//
// The stack holds 00857A30's four arguments: slot, "the current slot",
// where the slot's dword ([011D012C + slot*4]) goes, and the wide buffer
// 00873B40 then writes to. Both calls' pops (0xC and 8, with one push
// between) leave esp 0x10 higher.
void hook_00858DE6(Ctx& c) {
  uint32_t slot = Rd32(c.esp);
  const uint32_t current = Rd32(0x00F348E4);
  if (Rd8(c.esp + 4) && slot != current) slot = current;
  const uint32_t name = 0x011D03C0u + slot * 0x134u;
  const uint32_t narrow = 0x011D5EB8u;
  const uint32_t wide = Rd32(c.esp + 0xC);
  const bool chinese = AtlasOn();
  uint32_t n = 0;
  for (; n < 0x3B; ++n) {
    const uint16_t ch = Rd16(name + 2 * n);
    if (ch == 0) break;
    Wr8(narrow + n, uint8_t(ch));
  }
  Wr8(narrow + n, 0);
  uint32_t out = 0;
  for (uint32_t i = 0; i < n; ++i) {
    const uint16_t ch = chinese ? Rd16(name + 2 * i) : Rd8(narrow + i);
    if (ch == 0) break;
    Wr16(wide + 2 * out++, ch);
  }
  Wr16(wide + 2 * out, 0);
  Wr32(Rd32(c.esp + 8), Rd32(0x011D012Cu + slot * 4));
  c.esp += 0x10;
}

}  // namespace recomp::gen
