// The trainer: an on-screen menu, run once a frame from inside the game's
// scripts (see WaitNative at the end).
//
//   F4         open / close the menu
//   Up / Down  move (held: repeats)
//   Left/Right change a value (wanted level, hour, weather...)
//   Enter      choose
//   Backspace  back
//
// Quick keys that work with the menu closed: F5 god mode, F6 one more
// wanted star, F7 wanted cleared, F8 the next car of a short list,
// F9 healed and car fixed.
//
// Natives are called the way bench.cpp calls them (script_natives.h).
// Hashes are the 1.0.8.0 ones (gtac_sco natives32.h).

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <sys/mman.h>
#include <unistd.h>

#include "runtime/hle/input_state.h"
#include "runtime/lifted.h"
#include "runtime/log.h"
#include "runtime/runtime.h"
#include "script_natives.h"

namespace recomp::gen {

void f_00625750(Ctx& c);  // WAIT's handler (lifted)
// The handlers of the natives scripts read buttons and keys with (lifted).
void f_00B4D910(Ctx& c);  // IS_BUTTON_PRESSED
void f_00B4DC60(Ctx& c);  // IS_BUTTON_JUST_PRESSED
void f_00B4DA90(Ctx& c);  // IS_CONTROL_PRESSED
void f_00B4DC90(Ctx& c);  // IS_CONTROL_JUST_PRESSED
void f_00B4DB50(Ctx& c);  // IS_GAME_KEYBOARD_KEY_PRESSED
void f_00B4DC20(Ctx& c);  // IS_GAME_KEYBOARD_KEY_JUST_PRESSED
void f_00B4DAE0(Ctx& c);  // IS_GAME_KEYBOARD_NAV_UP_PRESSED
void f_00B4DBD0(Ctx& c);  // IS_GAME_KEYBOARD_NAV_DOWN_PRESSED
void f_00B4D980(Ctx& c);  // IS_GAME_KEYBOARD_NAV_LEFT_PRESSED
void f_00B4DAB0(Ctx& c);  // IS_GAME_KEYBOARD_NAV_RIGHT_PRESSED
void f_00B4D930(Ctx& c);  // IS_KEYBOARD_KEY_PRESSED
void f_00B4D9F0(Ctx& c);  // IS_KEYBOARD_KEY_JUST_PRESSED

namespace {

using natives::kFindPlayerPed;
using natives::kOut;
using natives::kSize;

enum : uint32_t {
  // player
  GET_PLAYER_ID = 0x62E319C6,
  CONVERT_INT_TO_PLAYERINDEX = 0x5996315E,
  GET_PLAYER_CHAR = 0x511454A9,
  IS_PAUSE_MENU_ACTIVE = 0x6C4568A7,
  SET_PLAYER_CONTROL = 0x1A6203EA,
  IS_PLAYER_CONTROL_ON = 0x30CD2F1F,
  SET_CHAR_INVINCIBLE = 0x2A58578B,
  SET_CHAR_PROOFS = 0x76F25B4B,
  SET_CHAR_HEALTH = 0x575E2880,
  ADD_ARMOUR_TO_CHAR = 0x1C623537,
  SET_PLAYER_NEVER_GETS_TIRED = 0x0DDC19F4,
  ADD_SCORE = 0x537379A8,
  GET_CHAR_HEADING = 0x057A3AC7,
  SET_CHAR_COORDINATES = 0x689D0F5F,
  SET_CHAR_VELOCITY = 0x07C76803,
  SET_CHAR_WILL_FLY_THROUGH_WINDSCREEN = 0x6FC75ABD,
  GIVE_WEAPON_TO_CHAR = 0x03E90416,
  // wanted
  STORE_WANTED_LEVEL = 0x12AA6D71,
  ALTER_WANTED_LEVEL = 0x60C80EC9,
  APPLY_WANTED_LEVEL_CHANGE_NOW = 0x705A6ED9,
  CLEAR_WANTED_LEVEL = 0x205622AC,
  SET_MAX_WANTED_LEVEL = 0x5D622498,
  SET_POLICE_IGNORE_PLAYER = 0x619D51D3,
  // vehicles
  IS_CHAR_IN_ANY_CAR = 0x71184DA3,
  GET_CAR_CHAR_IS_USING = 0x1B067237,
  IS_MODEL_IN_CDIMAGE = 0x771C2838,
  REQUEST_MODEL = 0x502B5185,
  HAS_MODEL_LOADED = 0x4E61480A,
  MARK_MODEL_AS_NO_LONGER_NEEDED = 0x00FA0E33,
  IS_THIS_MODEL_A_HELI = 0x62EA75E0,
  GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS = 0x737F24F9,
  CREATE_CAR = 0x2F1D6843,
  SET_CAR_HEADING = 0x75E40528,
  SET_CAR_ON_GROUND_PROPERLY = 0x0E717E98,
  SET_CAR_COORDINATES = 0x567B6C56,
  WARP_CHAR_INTO_CAR = 0x73D3504A,
  MARK_CAR_AS_NO_LONGER_NEEDED = 0x20C76FD1,
  SET_HELI_BLADES_FULL_SPEED = 0x557C3641,
  FIX_CAR = 0x3D562F78,
  SET_VEHICLE_DIRT_LEVEL = 0x02A57428,
  SET_CAR_PROOFS = 0x137C35BA,
  SET_CAR_CAN_BE_DAMAGED = 0x394E733E,
  SET_CAR_CAN_BE_VISIBLY_DAMAGED = 0x4727446B,
  GET_CAR_SPEED = 0x16DD2D00,
  SET_CAR_FORWARD_SPEED = 0x65BB0060,
  CHANGE_CAR_COLOUR = 0x06441EAF,
  EXPLODE_CAR = 0x505518A2,
  // world
  GET_TIME_OF_DAY = 0x384B3876,
  SET_TIME_OF_DAY = 0x52100540,
  FORCE_WEATHER_NOW = 0x63737D31,
  RELEASE_WEATHER = 0x3A115D9D,
  SET_TIME_SCALE = 0x24D467CC,
  SET_CAR_DENSITY_MULTIPLIER = 0x0AA73A12,
  SET_PED_DENSITY_MULTIPLIER = 0x540F2DF7,
  SET_ALL_RANDOM_PEDS_FLEE = 0x110957EF,
  SET_GRAVITY_OFF = 0x3CDA1A07,
  ADD_EXPLOSION = 0x32DA5E3A,
  // map marker
  GET_FIRST_BLIP_INFO_ID = 0x3BD729E9,
  DOES_BLIP_EXIST = 0x590A6FF4,
  GET_BLIP_COORDS = 0x4C1E75DB,
  LOAD_SCENE = 0x39F62BFB,
  GET_GROUND_Z_FOR_3D_COORD = 0x6D902EE3,
  // drawing
  DRAW_RECT = 0x3B2526E3,
  DISPLAY_TEXT_WITH_LITERAL_STRING = 0x661B239A,
  SET_TEXT_SCALE = 0x02C069E5,
  SET_TEXT_COLOUR = 0x19C967B5,
  SET_TEXT_FONT = 0x75363BB5,
  SET_TEXT_DROPSHADOW = 0x58F5023F,
  SET_TEXT_PROPORTIONAL = 0x15585A65,
  PRINT_STRING_WITH_LITERAL_STRING_NOW = 0x0CA539D6,
};

// Windows virtual keys (the runtime keeps them in g_key_down).
enum : uint8_t {
  VK_BACK = 0x08, VK_RETURN = 0x0D,
  VK_LEFT = 0x25, VK_UP, VK_RIGHT, VK_DOWN,
  VK_F4 = 0x73, VK_F5, VK_F6, VK_F7, VK_F8, VK_F9,
};

uint32_t Bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}
float Float(uint32_t u) {
  float f;
  std::memcpy(&f, &u, 4);
  return f;
}

// The game's model name hash (one-at-a-time of the lower case name).
uint32_t ModelHash(std::string_view s) {
  uint32_t h = 0;
  for (char ch : s) {
    h += uint8_t(ch >= 'A' && ch <= 'Z' ? ch + 32 : ch);
    h += h << 10;
    h ^= h >> 6;
  }
  h += h << 3;
  h ^= h >> 11;
  h += h << 15;
  return h;
}

// --- Calling natives. The context and the scratch area of the frame being
// run, so the menu code can call N(...) without passing them around.
Ctx* g_c = nullptr;
uint32_t g_base = 0;
std::unordered_map<uint32_t, uint32_t> g_handlers;

uint32_t N(uint32_t hash, std::initializer_list<uint32_t> args) {
  uint32_t& fn = g_handlers[hash];
  if (!fn) fn = uint32_t(natives::Find(*g_c, hash));
  if (!fn) {
    WarnF("gtaiv: trainer: no native %08X\n", hash);
    return 0;
  }
  return natives::Call(*g_c, g_base, fn, args);
}
bool B(uint32_t hash, std::initializer_list<uint32_t> args) { return (N(hash, args) & 0xFF) != 0; }
// Out slots in the scratch area (kOut + 4 * i, i < 8).
uint32_t Out(int i) { return g_base + kOut + 4 * uint32_t(i); }
uint32_t OutVal(int i) { return Rd32(Out(i)); }

// --- Guest memory of the trainer's own (64 KiB, kept for the game's life):
//   +0000 "STRING", +0010 the message buffer,
//   +2000 the menu's text lines (two banks of 64 x 96 bytes).
constexpr uint32_t kMessageSize = 128;
constexpr uint32_t kLinesOffset = 0x2000, kLineSize = 96, kLinesPerBank = 64;
uint32_t g_strings = 0;

bool Strings() {
  if (g_strings) return true;
  const uint64_t b = g_proc->vm.Reserve(0, 0x10000);
  if (!b || !g_proc->vm.Commit(b, 0x10000, Prot::RW)) return false;
  g_strings = uint32_t(b);
  std::memcpy(GPtr(g_strings), "STRING", 7);
  return true;
}

// The script thread running now (rage::scrThread): natives such as
// REQUEST_MODEL and CREATE_CAR file what they make under it.
constexpr gaddr kCurrentThread = 0x01794FB4;

uint32_t PutString(uint32_t at, std::string_view text, uint32_t size) {
  const size_t n = std::min<size_t>(text.size(), size - 1);
  std::memcpy(GPtr(at), text.data(), n);
  Wr8(at + uint32_t(n), 0);
  return at;
}

void Say(const std::string& text) {
  WarnF("gtaiv: trainer: %s\n", text.c_str());
  const uint32_t msg = PutString(g_strings + 16, text, kMessageSize);
  N(PRINT_STRING_WITH_LITERAL_STRING_NOW, {g_strings, msg, 2500, 1});
}

// --- Keys.
bool Pressed(uint8_t vk) {
  static bool was[256] = {};
  const bool down = recomp::g_key_down[vk].load(std::memory_order_relaxed) != 0;
  const bool hit = down && !was[vk];
  was[vk] = down;
  return hit;
}
// Pressed, then again every few frames while held.
bool Repeat(uint8_t vk) {
  static uint32_t held[256] = {};
  const bool down = recomp::g_key_down[vk].load(std::memory_order_relaxed) != 0;
  if (!down) {
    held[vk] = 0;
    return false;
  }
  const uint32_t n = held[vk]++;
  return n == 0 || (n >= 18 && n % 4 == 0);
}

// --- What the trainer keeps between frames.
struct State {
  uint32_t player = 0, ped = 0;
  bool god = false, never_wanted = false, never_tired = false;
  bool car_god = false, no_traffic = false, peds_flee = false, slow_mo = false;
  bool low_gravity = false, windscreen = false;
  int weather = -1;
  int quick_car = 0;
  std::string loading;  // a car model being streamed in, "" if none
  uint32_t loading_model = 0;
  uint32_t loading_frames = 0;
  uint32_t frames = 0;
  bool menu = false;
  std::vector<int> pages{0};  // the page stack, the open one last
  std::unordered_map<int, int> cursor;
};
State g;

uint32_t CurrentCar() {
  if (!B(IS_CHAR_IN_ANY_CAR, {g.ped})) return 0;
  Wr32(Out(0), 0);
  N(GET_CAR_CHAR_IS_USING, {g.ped, Out(0)});
  return OutVal(0);
}

// --- Actions.
void Spawn(const std::string& name) {
  if (!g.loading.empty()) {
    Say("Trainer: still loading " + g.loading);
    return;
  }
  const uint32_t model = ModelHash(name);
  if (!B(IS_MODEL_IN_CDIMAGE, {model})) {
    Say("Trainer: no model " + name);
    return;
  }
  g.loading = name;
  g.loading_model = model;
  g.loading_frames = 0;
  N(REQUEST_MODEL, {model});
  Say("Trainer: loading " + name + "...");
}

void SpawnTick() {
  if (g.loading.empty()) return;
  const uint32_t model = g.loading_model;
  N(REQUEST_MODEL, {model});
  if (!B(HAS_MODEL_LOADED, {model})) {
    if (++g.loading_frames > 600) {
      Say("Trainer: " + g.loading + " did not load");
      g.loading.clear();
    }
    return;
  }
  const bool heli = B(IS_THIS_MODEL_A_HELI, {model});
  N(GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS,
    {g.ped, Bits(0), Bits(heli ? 9.f : 5.f), Bits(0), Out(0), Out(1), Out(2)});
  const uint32_t x = OutVal(0), y = OutVal(1), z = OutVal(2);
  N(GET_CHAR_HEADING, {g.ped, Out(3)});
  const uint32_t heading = OutVal(3);
  Wr32(Out(4), 0);
  N(CREATE_CAR, {model, x, y, z, Out(4), 1});
  const uint32_t car = OutVal(4);
  if (car) {
    N(SET_CAR_HEADING, {car, heading});
    N(SET_CAR_ON_GROUND_PROPERLY, {car});
    N(WARP_CHAR_INTO_CAR, {g.ped, car});
    if (heli) N(SET_HELI_BLADES_FULL_SPEED, {car});
    if (g.car_god) {
      N(SET_CAR_PROOFS, {car, 1, 1, 1, 1, 1});
      N(SET_CAR_CAN_BE_DAMAGED, {car, 0});
      N(SET_CAR_CAN_BE_VISIBLY_DAMAGED, {car, 0});
    }
    // Off the trainer's cleanup list: it behaves like any other car.
    Wr32(Out(5), car);
    N(MARK_CAR_AS_NO_LONGER_NEEDED, {Out(5)});
    Say("Trainer: spawned " + g.loading);
  } else {
    Say("Trainer: " + g.loading + " could not be made");
  }
  N(MARK_MODEL_AS_NO_LONGER_NEEDED, {model});
  g.loading.clear();
}

uint32_t WantedLevel() {
  Wr32(Out(0), 0);
  N(STORE_WANTED_LEVEL, {g.player, Out(0)});
  return OutVal(0);
}

void SetWanted(uint32_t level) {
  N(CLEAR_WANTED_LEVEL, {g.player});
  if (level) {
    N(ALTER_WANTED_LEVEL, {g.player, level});
    N(APPLY_WANTED_LEVEL_CHANGE_NOW, {g.player});
  }
}

void SetGod(bool on) {
  g.god = on;
  N(SET_CHAR_INVINCIBLE, {g.ped, on});
  N(SET_CHAR_PROOFS, {g.ped, on, on, on, on, on});
}

void SetNeverWanted(bool on) {
  g.never_wanted = on;
  N(SET_MAX_WANTED_LEVEL, {on ? 0u : 6u});
  N(SET_POLICE_IGNORE_PLAYER, {g.player, on});
  if (on) N(CLEAR_WANTED_LEVEL, {g.player});
}

void Heal() {
  N(SET_CHAR_HEALTH, {g.ped, 200});
  N(ADD_ARMOUR_TO_CHAR, {g.ped, 100});
}

void FixCar() {
  if (const uint32_t car = CurrentCar()) {
    N(FIX_CAR, {car});
    N(SET_VEHICLE_DIRT_LEVEL, {car, Bits(0)});
    Say("Trainer: car fixed");
  } else {
    Say("Trainer: you are not in a car");
  }
}

void CarGod(uint32_t car, bool on) {
  N(SET_CAR_PROOFS, {car, on, on, on, on, on});
  N(SET_CAR_CAN_BE_DAMAGED, {car, !on});
  N(SET_CAR_CAN_BE_VISIBLY_DAMAGED, {car, !on});
}

void TeleportToMarker() {
  const uint32_t blip = N(GET_FIRST_BLIP_INFO_ID, {8});  // the waypoint
  if (!blip || !B(DOES_BLIP_EXIST, {blip})) {
    Say("Trainer: put a marker on the map first");
    return;
  }
  N(GET_BLIP_COORDS, {blip, Out(0)});
  const float x = Float(OutVal(0)), y = Float(OutVal(1));
  const uint32_t car = CurrentCar();
  auto put = [&](float z) {
    if (car) N(SET_CAR_COORDINATES, {car, Bits(x), Bits(y), Bits(z)});
    else N(SET_CHAR_COORDINATES, {g.ped, Bits(x), Bits(y), Bits(z)});
  };
  put(100);
  N(LOAD_SCENE, {Bits(x), Bits(y), Bits(100)});
  Wr32(Out(3), Bits(0));
  float z = 100;
  if (N(GET_GROUND_Z_FOR_3D_COORD, {Bits(x), Bits(y), Bits(1000), Out(3)}))
    z = Float(OutVal(3)) + 1;
  put(z);
  Say("Trainer: teleported");
}

void Explosion() {
  N(GET_OFFSET_FROM_CHAR_IN_WORLD_COORDS,
    {g.ped, Bits(0), Bits(10), Bits(0), Out(0), Out(1), Out(2)});
  N(ADD_EXPLOSION, {OutVal(0), OutVal(1), OutVal(2), 0, Bits(6), 1, 0, Bits(1)});
}

// --- The menu's content.
struct Item {
  std::string label, value;      // value: "" none, shown on the right
  std::function<void(int)> act;  // 0 chosen, -1 / +1 left / right
  int page = -1;                 // a sub page opened when chosen
};

struct VehicleGroup {
  const char* name;
  std::vector<const char*> models;
};
const std::vector<VehicleGroup>& Vehicles() {
  static const std::vector<VehicleGroup> v = {
      {"Super & sports", {"infernus", "turismo", "comet", "banshee", "coquette", "sultanrs",
                          "feltzer", "supergt", "superd", "cognoscenti"}},
      {"Muscle", {"buccaneer", "dukes", "faction", "ruiner", "sabre", "sabre2", "sabregt",
                  "stalion", "vigero", "vigero2", "voodoo"}},
      {"Sedans & coupes", {"admiral", "blista", "chavos", "df8", "emperor", "esperanto",
                           "feroci", "fortune", "futo", "hakumai", "ingot", "intruder",
                           "lokus", "marbella", "merit", "oracle", "pinnacle", "pmp600",
                           "premier", "pres", "primo", "schafter", "sentinel", "solair",
                           "stratum", "sultan", "uranus", "vincent", "virgo", "washington",
                           "willard"}},
      {"SUVs & trucks", {"cavalcade", "habanero", "huntley", "landstalker", "patriot",
                         "rancher", "rebla", "bobcat", "yankee", "mule", "benson",
                         "flatbed", "packer", "phantom", "biff", "trash", "airtug",
                         "forklift", "ripley"}},
      {"Vans & buses", {"burrito", "burrito2", "boxville", "minivan", "moonbeam", "pony",
                        "speedo", "steed", "mrtasty", "bus", "stretch", "romero"}},
      {"Emergency", {"police", "police2", "polpatriot", "noose", "fbi", "nstockade",
                     "pstockade", "ambulance", "firetruk", "taxi", "taxi2", "cabby"}},
      {"Motorbikes", {"nrg900", "pcj", "sanchez", "faggio", "bobber", "hellfury", "zombieb"}},
      {"Helicopters", {"maverick", "polmav", "tourmav", "annihilator"}},
      {"Boats", {"dinghy", "jetmax", "marquis", "predator", "reefer", "squalo", "tropic",
                 "tuga"}},
  };
  return v;
}

struct Weapon {
  const char* name;
  uint32_t id, ammo;
};
const Weapon kWeaponList[] = {
    {"Baseball bat", 1, 1},      {"Knife", 3, 1},          {"Grenades", 4, 25},
    {"Molotovs", 5, 25},         {"Pistol", 7, 500},       {"Desert Eagle", 9, 500},
    {"Pump shotgun", 10, 250},   {"Combat shotgun", 11, 250}, {"Micro SMG", 12, 1000},
    {"SMG", 13, 1000},           {"AK-47", 14, 1000},      {"M4", 15, 1000},
    {"Combat sniper", 16, 200},  {"Sniper rifle", 17, 200}, {"Rocket launcher", 18, 50},
};

const char* const kWeather[] = {"Extra sunny", "Sunny", "Sunny & windy", "Cloudy", "Rain",
                                "Drizzle", "Fog", "Thunderstorm", "Extra sunny 2",
                                "Sunny & windy 2"};

enum Page { kMain, kPlayer, kWanted, kVehicles, kVehicleOptions, kWeapons, kWorld, kFun,
            kVehicleGroup0 = 100 };

const char* OnOff(bool b) { return b ? "ON" : "OFF"; }

Item Toggle(const char* label, bool value, std::function<void(bool)> set) {
  return {label, OnOff(value), [value, set](int) { set(!value); }};
}
Item Action(const char* label, std::function<void()> f) {
  return {label, "", [f](int dir) { if (dir == 0) f(); }};
}
Item Sub(const char* label, int page) { return {label, ">", nullptr, page}; }

std::string PageTitle(int page) {
  switch (page) {
    case kMain: return "TRAINER";
    case kPlayer: return "PLAYER";
    case kWanted: return "WANTED LEVEL";
    case kVehicles: return "SPAWN VEHICLE";
    case kVehicleOptions: return "MY VEHICLE";
    case kWeapons: return "WEAPONS";
    case kWorld: return "WORLD";
    case kFun: return "CHAOS";
  }
  if (page >= kVehicleGroup0) return Vehicles()[size_t(page - kVehicleGroup0)].name;
  return "";
}

std::vector<Item> PageItems(int page) {
  std::vector<Item> v;
  switch (page) {
    case kMain:
      v = {Sub("Player", kPlayer), Sub("Wanted level", kWanted),
           Sub("Spawn vehicle", kVehicles), Sub("My vehicle", kVehicleOptions),
           Sub("Weapons", kWeapons), Sub("World", kWorld), Sub("Chaos", kFun)};
      break;
    case kPlayer:
      v.push_back(Toggle("God mode", g.god, [](bool b) { SetGod(b); }));
      v.push_back(Toggle("Never wanted", g.never_wanted, [](bool b) { SetNeverWanted(b); }));
      v.push_back(Toggle("Never tired", g.never_tired, [](bool b) {
        g.never_tired = b;
        N(SET_PLAYER_NEVER_GETS_TIRED, {g.player, b});
      }));
      v.push_back(Action("Heal + full armour", [] { Heal(); Say("Trainer: healed"); }));
      v.push_back(Action("Add $100,000", [] { N(ADD_SCORE, {g.player, 100000}); }));
      v.push_back(Action("Add $1,000,000", [] { N(ADD_SCORE, {g.player, 1000000}); }));
      v.push_back(Action("Teleport to map marker", [] { TeleportToMarker(); }));
      break;
    case kWanted: {
      const uint32_t level = WantedLevel();
      v.push_back({"Wanted level", "< " + std::to_string(level) + " >", [level](int dir) {
                     const int l = std::clamp(int(level) + (dir == 0 ? 1 : dir), 0, 6);
                     SetWanted(uint32_t(l));
                   }});
      v.push_back(Action("Max it (6 stars)", [] { SetWanted(6); }));
      v.push_back(Action("Clear", [] { SetWanted(0); }));
      v.push_back(Toggle("Never wanted", g.never_wanted, [](bool b) { SetNeverWanted(b); }));
      break;
    }
    case kVehicles:
      for (size_t i = 0; i < Vehicles().size(); i++)
        v.push_back(Sub(Vehicles()[i].name, kVehicleGroup0 + int(i)));
      break;
    case kVehicleOptions:
      v.push_back(Action("Fix + clean", [] { FixCar(); }));
      v.push_back(Toggle("Indestructible", g.car_god, [](bool b) {
        g.car_god = b;
        if (const uint32_t car = CurrentCar()) CarGod(car, b);
      }));
      v.push_back(Action("Boost!", [] {
        if (const uint32_t car = CurrentCar()) {
          N(GET_CAR_SPEED, {car, Out(1)});
          N(SET_CAR_FORWARD_SPEED, {car, Bits(Float(OutVal(1)) + 30)});
        }
      }));
      v.push_back(Action("Flip upright", [] {
        if (const uint32_t car = CurrentCar()) N(SET_CAR_ON_GROUND_PROPERLY, {car});
      }));
      v.push_back(Action("Random colour", [] {
        if (const uint32_t car = CurrentCar())
          N(CHANGE_CAR_COLOUR, {car, uint32_t(std::rand() % 134), uint32_t(std::rand() % 134)});
      }));
      v.push_back(Action("Explode it", [] {
        if (const uint32_t car = CurrentCar()) N(EXPLODE_CAR, {car, 1, 0});
      }));
      break;
    case kWeapons:
      v.push_back(Action("Give ALL weapons", [] {
        for (const Weapon& w : kWeaponList) N(GIVE_WEAPON_TO_CHAR, {g.ped, w.id, w.ammo, 0});
        Say("Trainer: all weapons");
      }));
      for (const Weapon& w : kWeaponList) {
        const Weapon* p = &w;
        v.push_back(Action(w.name, [p] { N(GIVE_WEAPON_TO_CHAR, {g.ped, p->id, p->ammo, 0}); }));
      }
      break;
    case kWorld: {
      Wr32(Out(0), 0);
      Wr32(Out(1), 0);
      N(GET_TIME_OF_DAY, {Out(0), Out(1)});
      const int hour = int(OutVal(0) % 24);
      char t[16];
      std::snprintf(t, sizeof t, "< %02d:00 >", hour);
      v.push_back({"Time", t, [hour](int dir) {
                     const int h = (hour + (dir == 0 ? 1 : dir) + 24) % 24;
                     N(SET_TIME_OF_DAY, {uint32_t(h), 0});
                   }});
      v.push_back({"Weather",
                   g.weather < 0 ? "< Normal >" : std::string("< ") + kWeather[g.weather] + " >",
                   [](int dir) {
                     g.weather += dir == 0 ? 1 : dir;
                     if (g.weather > 9) g.weather = -1;
                     if (g.weather < -1) g.weather = 9;
                     if (g.weather < 0) N(RELEASE_WEATHER, {});
                     else N(FORCE_WEATHER_NOW, {uint32_t(g.weather)});
                   }});
      v.push_back(Toggle("Slow motion", g.slow_mo, [](bool b) {
        g.slow_mo = b;
        N(SET_TIME_SCALE, {Bits(b ? 0.35f : 1.f)});
      }));
      v.push_back(Toggle("Empty streets", g.no_traffic, [](bool b) {
        g.no_traffic = b;
        if (!b) {
          N(SET_CAR_DENSITY_MULTIPLIER, {Bits(1)});
          N(SET_PED_DENSITY_MULTIPLIER, {Bits(1)});
        }
      }));
      break;
    }
    case kFun:
      v.push_back(Toggle("Everyone runs from you", g.peds_flee, [](bool b) {
        g.peds_flee = b;
        N(SET_ALL_RANDOM_PEDS_FLEE, {g.player, b});
      }));
      v.push_back(Toggle("Moon gravity", g.low_gravity, [](bool b) {
        g.low_gravity = b;
        N(SET_GRAVITY_OFF, {b});
      }));
      v.push_back(Toggle("Fly through windscreen", g.windscreen, [](bool b) {
        g.windscreen = b;
        N(SET_CHAR_WILL_FLY_THROUGH_WINDSCREEN, {g.ped, b});
      }));
      v.push_back(Action("Launch me into the sky", [] {
        if (!CurrentCar()) N(SET_CHAR_VELOCITY, {g.ped, Bits(0), Bits(0), Bits(40)});
      }));
      v.push_back(Action("Explosion in front", [] { Explosion(); }));
      v.push_back(Action("6 stars + god mode", [] { SetGod(true); SetWanted(6); }));
      break;
    default:
      if (page >= kVehicleGroup0 && size_t(page - kVehicleGroup0) < Vehicles().size()) {
        for (const char* m : Vehicles()[size_t(page - kVehicleGroup0)].models) {
          const std::string name = m;
          v.push_back(Action(m, [name] { Spawn(name); }));
        }
      }
  }
  return v;
}

// --- Drawing (screen coordinates 0..1).
uint32_t g_bank = 0, g_line = 0;

void Rect(float x, float y, float w, float h, uint32_t r, uint32_t gr, uint32_t b, uint32_t a) {
  N(DRAW_RECT, {Bits(x + w / 2), Bits(y + h / 2), Bits(w), Bits(h), r, gr, b, a});
}

void Text(float x, float y, const std::string& s, float scale, uint32_t r, uint32_t gr,
          uint32_t b) {
  if (g_line >= kLinesPerBank) return;
  const uint32_t at = g_strings + kLinesOffset + (g_bank * kLinesPerBank + g_line++) * kLineSize;
  PutString(at, s, kLineSize);
  N(SET_TEXT_FONT, {0});
  N(SET_TEXT_PROPORTIONAL, {1});
  N(SET_TEXT_SCALE, {Bits(scale * 0.66f), Bits(scale)});
  N(SET_TEXT_COLOUR, {r, gr, b, 255});
  N(SET_TEXT_DROPSHADOW, {1, 0, 0, 0, 200});
  N(DISPLAY_TEXT_WITH_LITERAL_STRING, {Bits(x), Bits(y), g_strings, at});
}

constexpr float kX = 0.04f, kY = 0.12f, kW = 0.30f, kRowH = 0.034f;
constexpr int kVisible = 14;

void DrawMenu(int page, const std::vector<Item>& items, int cur) {
  g_bank ^= 1;
  g_line = 0;
  // Title.
  Rect(kX, kY, kW, 0.055f, 200, 40, 40, 230);
  Text(kX + 0.012f, kY + 0.008f, PageTitle(page), 0.55f, 255, 255, 255);
  // Rows, scrolled so the cursor stays in view.
  const int n = int(items.size());
  const int first = std::clamp(cur - kVisible / 2, 0, std::max(0, n - kVisible));
  const int shown = std::min(n, kVisible);
  float y = kY + 0.055f;
  Rect(kX, y, kW, kRowH * float(shown) + 0.006f, 10, 10, 10, 200);
  y += 0.003f;
  for (int i = first; i < first + shown; i++) {
    const Item& it = items[size_t(i)];
    const bool sel = i == cur;
    if (sel) Rect(kX, y, kW, kRowH, 240, 240, 240, 235);
    const uint32_t c = sel ? 20 : 235;
    Text(kX + 0.012f, y + 0.005f, it.label, 0.36f, c, c, c);
    if (!it.value.empty())
      Text(kX + kW - 0.012f - 0.0072f * float(it.value.size()), y + 0.005f, it.value, 0.36f,
           sel ? 170 : 255, sel ? 20 : 200, sel ? 20 : 80);
    y += kRowH;
  }
  // Footer.
  y += 0.006f;
  Rect(kX, y, kW, 0.03f, 200, 40, 40, 230);
  char foot[80];
  std::snprintf(foot, sizeof foot, "%d/%d   Enter pick   Backspace back   F4 close", cur + 1, n);
  Text(kX + 0.012f, y + 0.005f, foot, 0.28f, 255, 255, 255);
}

void OpenMenu(bool open) {
  // The player keeps control: taking it away made a menu that failed to
  // draw look like a frozen game.
  g.menu = open;
}

void MenuFrame() {
  if (Pressed(VK_F4)) OpenMenu(!g.menu);
  // Keys read every frame, so one held while the menu opens is no press.
  const bool up = Repeat(VK_UP), down = Repeat(VK_DOWN), left = Repeat(VK_LEFT),
             right = Repeat(VK_RIGHT), enter = Pressed(VK_RETURN), back = Pressed(VK_BACK);
  if (!g.menu) return;

  const int page = g.pages.back();
  std::vector<Item> items = PageItems(page);
  int& cur = g.cursor[page];
  const int n = int(items.size());
  if (n == 0) return;
  if (up) cur = (cur + n - 1) % n;
  if (down) cur = (cur + 1) % n;
  cur = std::clamp(cur, 0, n - 1);
  const Item& it = items[size_t(cur)];
  if (enter) {
    if (it.page >= 0) g.pages.push_back(it.page);
    else if (it.act) it.act(0);
  } else if ((left || right) && it.act) {
    it.act(left ? -1 : 1);
  } else if (back) {
    if (g.pages.size() > 1) g.pages.pop_back();
    else OpenMenu(false);
  }
  if (!g.menu) return;
  // Built again after acting, so the values shown are the new ones.
  const int now = g.pages.back();
  DrawMenu(now, PageItems(now), g.cursor[now]);
}

// --- The quick keys and what toggles keep on.
const char* const kQuickCars[] = {"infernus", "turismo", "comet", "sultanrs", "banshee",
                                  "nrg900", "maverick", "police", "bus"};

void QuickKeys() {
  if (Pressed(VK_F5)) {
    SetGod(!g.god);
    Say(g.god ? "Trainer: god mode ON" : "Trainer: god mode OFF");
  }
  if (Pressed(VK_F6)) {
    const uint32_t l = std::min<uint32_t>(WantedLevel() + 1, 6);
    SetWanted(l);
    Say("Trainer: wanted level " + std::to_string(l));
  }
  if (Pressed(VK_F7)) {
    SetWanted(0);
    Say("Trainer: wanted level cleared");
  }
  if (Pressed(VK_F8)) {
    Spawn(kQuickCars[g.quick_car]);
    g.quick_car = (g.quick_car + 1) % int(sizeof kQuickCars / sizeof kQuickCars[0]);
  }
  if (Pressed(VK_F9)) {
    Heal();
    if (CurrentCar()) FixCar();
    else Say("Trainer: healed");
  }
}

void KeepOn() {
  ++g.frames;
  if (g.no_traffic) {  // these last one frame
    N(SET_CAR_DENSITY_MULTIPLIER, {Bits(0)});
    N(SET_PED_DENSITY_MULTIPLIER, {Bits(0)});
  }
  if (g.frames % 30) return;
  // The ped changes after dying or a mission's player swap.
  if (g.god) {
    SetGod(true);
    N(SET_CHAR_HEALTH, {g.ped, 200});
  }
  if (g.never_wanted && WantedLevel()) N(CLEAR_WANTED_LEVEL, {g.player});
  if (g.car_god)
    if (const uint32_t car = CurrentCar()) CarGod(car, true);
}

void Frame() {
  g.player = N(CONVERT_INT_TO_PLAYERINDEX, {N(GET_PLAYER_ID, {})});
  Wr32(Out(0), 0);
  N(GET_PLAYER_CHAR, {g.player, Out(0)});
  g.ped = OutVal(0);
  if (!g.ped) return;
  MenuFrame();
  if (!g.menu) QuickKeys();
  SpawnTick();
  KeepOn();
}

uint32_t g_main_frame = 0, g_ran_frame = ~0u;

void RunTrainer(Ctx& c) {
  // Nothing while there is no player (menus, loading) or a cutscene.
  if (!CallGuest(c, kFindPlayerPed, {})) return;
  if (CallGuest(c, natives::kCutsceneRunning, {}) & 0xFF) return;
  if (!Strings()) return;
  const uint32_t eax = c.eax, ebx = c.ebx, ecx = c.ecx, edx = c.edx, esi = c.esi, edi = c.edi,
                 ebp = c.ebp;
  const uint32_t esp = c.esp;
  c.esp -= kSize + 0x40;
  const uint32_t base = uint32_t(c.esp) & ~0xFu;
  c.esp = base;
  g_c = &c;
  g_base = base;
  if (!B(IS_PAUSE_MENU_ACTIVE, {})) Frame();
  g_c = nullptr;
  c.eax = eax;
  c.ebx = ebx;
  c.ecx = ecx;
  c.edx = edx;
  c.esi = esi;
  c.edi = edi;
  c.ebp = ebp;
  c.esp = esp;
}

// WAIT (native 0x266716AC, handler 00625750): every script calls it once a
// frame. The trainer runs right after the first WAIT of each frame, inside
// a real script thread. That is where the game's own scripts draw (the
// menu's DRAW_RECT / DISPLAY_TEXT only show when called from there) and
// create cars (CREATE_CAR checks the spot against the current viewport,
// which is only set while scripts run: outside, it crashed).
void WaitNative(Ctx& c) {
  f_00625750(c);
  if (g_ran_frame == g_main_frame || !Rd32(kCurrentThread)) return;
  g_ran_frame = g_main_frame;
  static bool said = false;
  if (!said) {
    said = true;
    WarnF("trainer: running from WAIT (thread %08X)", Rd32(kCurrentThread));
  }
  RunTrainer(c);
}

// While the menu is open, the natives scripts read buttons and keys with
// say nothing is pressed, so its arrows, Enter and Backspace do not also
// work the game's scripts (the up arrow brought the phone up). The
// player's own movement is the game's code, not a script's, and is left
// alone. A native's context: +00 where the result goes.
template <void (*Original)(Ctx&)>
void NoInputWhileMenu(Ctx& c) {
  const uint32_t ctx = Rd32(c.esp + 4);
  Original(c);
  if (g.menu) Wr32(Rd32(ctx), 0);
}

// The VM calls a native's handler through Dispatch, which looks the
// address up in the table of lifted functions (kLiftedFunctions) that the
// runtime indexes when the game starts, after every static initializer.
// The entries of the handlers above are changed in place. (Handing the
// runtime a copy does not work: lifted_table.cpp's initializer runs after
// this one and hands it the original.)
struct Patch {
  uint32_t va;
  GuestFn fn;
};

int PatchHandlers(std::initializer_list<Patch> patches) {
  const long page = sysconf(_SC_PAGESIZE);
  int done = 0;
  for (uint32_t i = 0; i < kLiftedFunctionCount; i++)
    for (const Patch& p : patches) {
      if (kLiftedFunctions[i].va != p.va) continue;
      auto* entry = const_cast<LiftedFn*>(&kLiftedFunctions[i]);
      const uintptr_t lo = uintptr_t(entry) & ~uintptr_t(page - 1);
      const size_t len = (uintptr_t(entry + 1) - lo + size_t(page) - 1) & ~size_t(page - 1);
      if (mprotect(reinterpret_cast<void*>(lo), len, PROT_READ | PROT_WRITE) != 0) continue;
      entry->fn = p.fn;
      mprotect(reinterpret_cast<void*>(lo), len, PROT_READ);
      done++;
    }
  return done;
}

const int kPatched = PatchHandlers({
    {0x00625750u, &WaitNative},  // WAIT
    {0x00B4D910u, &NoInputWhileMenu<f_00B4D910>},  // IS_BUTTON_PRESSED
    {0x00B4DC60u, &NoInputWhileMenu<f_00B4DC60>},  // IS_BUTTON_JUST_PRESSED
    {0x00B4DA90u, &NoInputWhileMenu<f_00B4DA90>},  // IS_CONTROL_PRESSED
    {0x00B4DC90u, &NoInputWhileMenu<f_00B4DC90>},  // IS_CONTROL_JUST_PRESSED
    {0x00B4DB50u, &NoInputWhileMenu<f_00B4DB50>},  // IS_GAME_KEYBOARD_KEY_PRESSED
    {0x00B4DC20u, &NoInputWhileMenu<f_00B4DC20>},  // IS_GAME_KEYBOARD_KEY_JUST_PRESSED
    {0x00B4DAE0u, &NoInputWhileMenu<f_00B4DAE0>},  // IS_GAME_KEYBOARD_NAV_UP_PRESSED
    {0x00B4DBD0u, &NoInputWhileMenu<f_00B4DBD0>},  // IS_GAME_KEYBOARD_NAV_DOWN_PRESSED
    {0x00B4D980u, &NoInputWhileMenu<f_00B4D980>},  // IS_GAME_KEYBOARD_NAV_LEFT_PRESSED
    {0x00B4DAB0u, &NoInputWhileMenu<f_00B4DAB0>},  // IS_GAME_KEYBOARD_NAV_RIGHT_PRESSED
    {0x00B4D930u, &NoInputWhileMenu<f_00B4D930>},  // IS_KEYBOARD_KEY_PRESSED
    {0x00B4D9F0u, &NoInputWhileMenu<f_00B4D9F0>},  // IS_KEYBOARD_KEY_JUST_PRESSED
});

}  // namespace

// Called once a frame from the main loop (bench.cpp): only counts frames,
// so the trainer runs once a frame from WAIT.
void GtaivTrainerFrame(Ctx&) {
  if (++g_main_frame == 1) WarnF("trainer: %d of 13 native hooks installed", kPatched);
}

}  // namespace recomp::gen
