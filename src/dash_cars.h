// Which dashboard a vehicle has. LOOKS are the designs; CARS gives every model one of them, with its own colours where the car asks for it.
#pragma once
#include "dash.h"

namespace dash {
enum LookId : uint8_t { CITY, EXEC, SPORT, TRACK, HYPER, PONY, MUSCLE, FIFTIES, ROADSTER, VINTAGE, DIGITAL80, TOURING, TUNER, SALOON, PICKUP, FARM, TRAIL, VAN, RIG, ARMY, SERVICE, PLANT, SUPERBIKE, CRUISER, SCOOTER, VOLT, MARINE, AVIATOR, BUGGY, LOOKS };
constexpr Look kLooks[LOOKS] = {
    // name            layout  numerals   badge      bezel   finish  plate  hand   ticks  minis  start  sweep  middle    edge      ink       red       needle    accent    glow      body
    {"City",           TWIN,   BARLOW,    BARLOW,    THIN,   FLAT,   PANEL, WEDGE, LINES, false, -130, 260, 0x23272D, 0x111317, 0xF1F4F7, 0xE5352B, 0xFF5A36, 0x7FC4E8, 0xCFE9FF, 0x1A1D22},
    {"Executive",      TWIN,   MARCELLUS, MARCELLUS, BRASS,  RINGS,  HIDE,  SLIM,  LINES, false, -130, 260, 0x2A2622, 0x12100E, 0xF6EBD5, 0xC8322B, 0xFFF6E3, 0xD9B36C, 0xFFE3AE, 0x2B1D14},
    {"Sport",          TRIO,   SAIRA,     SAIRA,     BLACK,  FLAT,   BARE,  WEDGE, BLOCKS, false, -140, 250, 0x1B1C1F, 0x08090A, 0xF4F6F8, 0xF0281E, 0xFF2D20, 0xFF2D20, 0xFFD9D2, 0x101113},
    {"Track",          TRIO,   SAIRA,     SAIRA,     STEEL,  CARBON, BARE,  BLADE, BLOCKS, false, -140, 250, 0x202226, 0x0A0B0C, 0xFFFFFF, 0xFF2A1F, 0xFFC21A, 0xFFC21A, 0xFFF0BF, 0x15171A},
    {"Hyper",          SCREEN, SAIRA,     SAIRA,     NONE,   FLAT,   PANEL, BLADE, BLOCKS, false, -135, 270, 0x0A0B0D, 0x0A0B0D, 0xF4F7FA, 0xFF3426, 0xFFFFFF, 0xFF7A1A, 0xFFFFFF, 0x0B0C0F},
    {"Pony",           TWIN,   JOST,      JOST,      STEEL,  SUNK,   METAL, BLADE, LINES, true,  -130, 260, 0x26292E, 0x0E1012, 0xEAF4F6, 0xE8382D, 0xFF6A1F, 0x6FD3DB, 0x9FF1F5, 0x3A3F45},
    {"Muscle",         TWIN,   JOST,      SCRIPT,    CHROME, FLAT,   PAINT, WEDGE, LINES, true,  -130, 260, 0x1C1D1F, 0x0B0B0C, 0xF3F0E6, 0xD93A25, 0xFF5B22, 0xE9C46A, 0xBFF0C8, 0x1E2023},
    {"Fifties",        FAN,    JOST,      SCRIPT,    CHROME, FLAT,   PAINT, CLUB,  LINES, false, -130, 260, 0xF3EAD3, 0xDCCFAF, 0x2A2A28, 0xB5342A, 0xC23A2B, 0xB5342A, 0xBFF5D8, 0x7FBFB4},
    {"Roadster",       TWIN,   JOSEFIN,   JOSEFIN,   CHROME, SUNK,   WOOD,  SLIM,  LINES, false, -130, 260, 0x1A1B1C, 0x0A0A0B, 0xF4F2EA, 0xC9302A, 0xFFFFFF, 0xC9302A, 0xD4F7D0, 0x5A2C14},
    {"Vintage",        TWIN,   LIMELIGHT, LIMELIGHT, BRASS,  PAPER,  WOOD,  CLUB,  LINES, false, -130, 260, 0xF6EDD3, 0xE2D1A4, 0x2B2115, 0xA8321E, 0x1E1A16, 0x8A5A20, 0xFFDFA0, 0x4A2411},
    {"Digital",        VFD,    MICHROMA,  MICHROMA,  NONE,   FLAT,   PANEL, WEDGE, BLOCKS, false, -130, 260, 0x07090A, 0x07090A, 0x3DF2B0, 0xFF5A2A, 0x3DF2B0, 0xFFB02E, 0x3DF2B0, 0x26292C},
    {"Touring",        TWIN,   BARLOW,    MICHROMA,  THIN,   FLAT,   PANEL, WEDGE, LINES, false, -130, 260, 0x161719, 0x0B0C0D, 0xF2F2EE, 0xE0301F, 0xFF4B1E, 0xFF8A2B, 0xFF9A3D, 0x17181A},
    {"Tuner",          TRIO,   MICHROMA,  MICHROMA,  STEEL,  FLAT,   BARE,  WEDGE, BLOCKS, false, -140, 250, 0xF7F7F3, 0xDDDDD6, 0x16181B, 0xE3241B, 0xE3241B, 0xE3241B, 0xFFB45A, 0x1B1D20},
    {"Saloon",         RIBBON, OSWALD,    SCRIPT,    CHROME, FLAT,   WOOD,  WEDGE, LINES, false, -130, 260, 0x17181A, 0x262729, 0xF3EEDF, 0xD5402B, 0xFF4A22, 0xF0B45A, 0xBFEFD6, 0x5B2E15},
    {"Pickup",         TWIN,   OSWALD,    OSWALD,    STEEL,  FLAT,   PANEL, WEDGE, BLOCKS, true,  -130, 260, 0x1C2024, 0x0C0E10, 0xF2F5F7, 0xE23A2A, 0xFF4F2A, 0x5FB6E8, 0xA6DDFF, 0x1D2125},
    {"Farm",           TWIN,   OSWALD,    SCRIPT,    CHROME, PAPER,  PAINT, WEDGE, LINES, false, -130, 260, 0xEFE7D2, 0xD8CCAA, 0x26241F, 0xB3301F, 0xC2331F, 0xB3301F, 0xFFE0A6, 0x7A3B2C},
    {"Trail",          TWIN,   RUSSO,     RUSSO,     RUGGED, FLAT,   PANEL, BLADE, BLOCKS, false, -130, 260, 0x25272A, 0x101113, 0xF4F1E8, 0xE8412A, 0xFF7A1A, 0xFF7A1A, 0xFFC98A, 0x202326},
    {"Van",            TWIN,   BARLOW,    BARLOW,    BLACK,  FLAT,   PANEL, WEDGE, LINES, false, -130, 260, 0x2E3135, 0x1B1D20, 0xE9ECEE, 0xD9402F, 0xF0F2F4, 0x9DB2C4, 0xBFE3C8, 0x2A2D31},
    {"Rig",            TWIN,   OSWALD,    OSWALD,    CHROME, SUNK,   METAL, CLUB,  BLOCKS, true,  -130, 260, 0x1E1F21, 0x0D0E0F, 0xF7F2E6, 0xE0392A, 0xFFB01F, 0xFFB01F, 0xFFCF7A, 0x4A4F55},
    {"Army",           TWIN,   STENCIL,   STENCIL,   RUGGED, FLAT,   PAINT, CLUB,  BLOCKS, false, -130, 260, 0x20231B, 0x11130E, 0xE6E7C8, 0xC64A2B, 0xE6E7C8, 0xC9D27A, 0xB6F26A, 0x4C5338},
    {"Service",        TWIN,   BARLOW,    BARLOW,    BLACK,  FLAT,   PANEL, WEDGE, BLOCKS, true,  -130, 260, 0x15181D, 0x0A0C0F, 0xFFFFFF, 0xF03A2E, 0xFFFFFF, 0x4C8DFF, 0x9CC2FF, 0x161A20},
    {"Plant",          SINGLE, RUSSO,     RUSSO,     RUGGED, FLAT,   METAL, CLUB,  BLOCKS, false, -130, 260, 0x222426, 0x121314, 0xFFE9A8, 0xE8412A, 0xFFC21A, 0xFFC21A, 0xFFD66B, 0xC98F14},
    {"Superbike",      BIKE,   SAIRA,     SAIRA,     STEEL,  FLAT,   PANEL, BLADE, BLOCKS, false, -130, 260, 0x1A1C1F, 0x090A0B, 0xFFFFFF, 0xFF2D20, 0xFF3A22, 0xFF3A22, 0x7FD0FF, 0x17191C},
    {"Cruiser",        SINGLE, JOSEFIN,   SCRIPT,    CHROME, FLAT,   BARE,  SLIM,  LINES, false, -130, 260, 0x1A1A1B, 0x0A0A0A, 0xF5EFE0, 0xC9302A, 0xFF4A22, 0xE0A94F, 0xFFD48A, 0x1A1A1B},
    {"Dirt bike",      BIKE,   RUSSO,     RUSSO,     BLACK,  FLAT,   PANEL, BLADE, BLOCKS, false, -130, 260, 0xF4F4EF, 0xDCDCD4, 0x1A1C1E, 0xE3301F, 0xE3301F, 0x2E9E4F, 0xA6F0B8, 0x1C1E20},
    {"Volt",           SCREEN, BARLOW,    BARLOW,    NONE,   FLAT,   PANEL, SLIM,  LINES, false, -135, 270, 0x0A0D12, 0x0A0D12, 0xF1F7FB, 0xFF5A4A, 0xFFFFFF, 0x2FD6C3, 0xFFFFFF, 0x0A0E14},
    {"Marine",         TWIN,   JOSEFIN,   SCRIPT,    CHROME, FLAT,   PAINT, SLIM,  LINES, false, -130, 260, 0xFAFBFA, 0xDDE4E6, 0x14304A, 0xC9302A, 0xC9302A, 0x1D5C8C, 0x9FE3FF, 0xE9EEF0},
    {"Aviator",        TWIN,   BARLOW,    BARLOW,    RUGGED, FLAT,   PANEL, CLUB,  BLOCKS, false, -150, 300, 0x17191B, 0x0C0D0E, 0xFFFFFF, 0xE8412A, 0xFFFFFF, 0xFFFFFF, 0xC8FFC2, 0x2C3034},
    {"Buggy",          TRIO,   RUSSO,     RUSSO,     RUGGED, CARBON, BARE,  BLADE, BLOCKS, false, -140, 250, 0x25272A, 0x101113, 0xFFFFFF, 0xFF3426, 0xFF7A1A, 0xFF7A1A, 0xFFC98A, 0x202326},
};
constexpr uint32_t OWN = 0xFF000000;  // the design's own colour
struct CarRow { const char* model; LookId look; uint32_t needle, accent, face, body; const char* badge; };
constexpr CarRow kCars[] = {
    // ---- super
    {"emerus", HYPER, OWN, 0xFF8A1E, OWN, OWN, nullptr}, {"furia", HYPER, OWN, 0xFFE11A, OWN, OWN, nullptr}, {"tempesta", HYPER, OWN, 0x7BE03A, OWN, OWN, nullptr},
    {"thrax", EXEC, 0x4FB0FF, 0x4FB0FF, 0x10233F, 0x0C1524, nullptr}, {"vitello", TRACK, 0xFF2D20, 0xFFD21A, 0xF2C71A, OWN, nullptr}, {"zorrusso", HYPER, OWN, 0xE9423A, OWN, OWN, nullptr},
    // ---- sports
    {"banshee", TRACK, 0xFF3A2A, 0x3F8CFF, OWN, OWN, nullptr}, {"carbonizzare", TRACK, 0xFF2D20, 0xFF2D20, 0xE9ECEE, OWN, nullptr}, {"cometretro", TOURING, 0xFFFFFF, 0xF2F2EE, OWN, OWN, nullptr},
    {"comet7", SPORT, 0xFFFFFF, 0xD5DADF, OWN, OWN, nullptr}, {"coquette", SPORT, 0xFF3A22, 0xFFC21A, OWN, OWN, nullptr}, {"coquette4", HYPER, OWN, 0xFF4A2A, OWN, OWN, nullptr},
    {"elegy", TUNER, 0xFF5A1E, 0xFF5A1E, 0x1A1C20, OWN, nullptr}, {"growler", SPORT, 0xFFD21A, 0xFFD21A, OWN, OWN, nullptr}, {"italirsx", HYPER, OWN, 0xFF2A2A, OWN, OWN, nullptr},
    {"jugular", SPORT, 0xFF2D20, 0xC0C6CC, OWN, OWN, nullptr}, {"neon", VOLT, OWN, 0x5AA9FF, OWN, OWN, nullptr},
    // ---- sports classics
    {"cheetah2", TOURING, 0xFF4A1E, 0xFF4A1E, OWN, OWN, nullptr}, {"coquette2", ROADSTER, 0xFF4A2A, 0xD93A25, OWN, 0x8E1B1B, nullptr}, {"devanity", FIFTIES, OWN, OWN, OWN, 0xD98FA0, nullptr},
    {"impaler6", SALOON, OWN, OWN, OWN, OWN, nullptr}, {"infernus2", TOURING, 0xFF7A1A, 0xFFB01F, OWN, OWN, nullptr}, {"wymankitcar", BUGGY, 0xFF2D20, 0xFF2D20, OWN, OWN, "Kit Car"},
    {"lasso", TOURING, 0xFFFFFF, 0x4FB0FF, OWN, OWN, nullptr}, {"mambagt", ROADSTER, 0xFFFFFF, 0x2F6FE0, OWN, 0x2A2D31, nullptr}, {"manana", SALOON, OWN, OWN, OWN, 0x6E3A1C, nullptr},
    {"parkland", SALOON, OWN, OWN, 0xE9DFC6, 0x4A2411, nullptr}, {"sentinelclassic2", TOURING, 0xFF4B1E, 0xFF8A2B, OWN, OWN, nullptr}, {"stanier55", FIFTIES, OWN, OWN, OWN, 0xE3B72E, nullptr},
    {"sungrazer", ROADSTER, 0xFFFFFF, 0xC9302A, OWN, 0x6B3417, nullptr}, {"woodland", SALOON, OWN, OWN, OWN, 0x7A4A22, nullptr},
    // ---- muscle
    {"buccaneer", MUSCLE, OWN, OWN, OWN, 0x5B1F1F, nullptr}, {"chino", MUSCLE, 0xFFFFFF, OWN, OWN, 0x23384F, nullptr}, {"deviant", MUSCLE, 0xFF5B22, 0xFF8A1E, OWN, 0x7A3A12, nullptr},
    {"dominator", PONY, 0xFF3A2A, 0x6FA8FF, OWN, OWN, nullptr}, {"dominatorclassic", MUSCLE, 0xFF5B22, 0xE9C46A, OWN, 0x1F2F4A, nullptr}, {"dominator9", PONY, 0xFF6A1F, 0xFF6A1F, OWN, 0x23262A, nullptr},
    {"gauntlet5", MUSCLE, 0xFF7A1A, 0xFF7A1A, OWN, 0x4A2A5E, nullptr}, {"gauntlet4", PONY, 0xFF2D20, 0xFF2D20, 0xECEDEA, 0x2A1414, nullptr}, {"phoenix", MUSCLE, 0xFFB01F, 0xFFC94A, OWN, 0x15130F, nullptr},
    {"ruiner", DIGITAL80, OWN, 0xFF4A3A, OWN, OWN, nullptr}, {"stallion", MUSCLE, 0xFFFFFF, 0xC0392B, OWN, 0x24402E, nullptr}, {"transgressor", MUSCLE, 0xFF4A2A, 0xE9C46A, OWN, 0x3B3F44, nullptr},
    {"tulip", MUSCLE, 0xFF5B22, 0x8FD16A, OWN, 0x2F5A32, nullptr}, {"tulip2", MUSCLE, 0xFFB01F, 0xFFB01F, 0xEDE4CC, 0x5A3A1C, nullptr}, {"vamos", MUSCLE, 0xFFFFFF, 0x5FC0D8, OWN, 0x1D4A5A, nullptr},
    // ---- coupes and saloons
    {"drafter", SPORT, 0xFF3A2A, 0xC0C6CC, OWN, OWN, nullptr}, {"akane", TUNER, OWN, OWN, OWN, OWN, nullptr}, {"animus", CITY, OWN, 0x8FD0B4, OWN, OWN, nullptr}, {"zion2", SPORT, 0xFF5A1E, 0x5AA9FF, OWN, OWN, nullptr},
    {"arcturus", TOURING, 0xFF4B1E, 0x7FE08A, OWN, OWN, nullptr}, {"asterope2", CITY, OWN, 0x5FB6E8, OWN, OWN, nullptr}, {"blista2", DIGITAL80, OWN, 0x4FD8FF, OWN, OWN, nullptr}, {"bogan", CITY, 0xFFB01F, 0xFFB01F, OWN, OWN, nullptr},
    {"buffalo", PONY, 0xFF4A2A, 0xF2F5F7, OWN, OWN, nullptr}, {"buffalo6", PONY, 0xFF2D20, 0xFF2D20, OWN, 0x1D1F23, nullptr}, {"chavosxs", CITY, 0xFF3A2A, 0xFF3A2A, OWN, OWN, nullptr}, {"cypher", SPORT, 0xFF5A1E, 0x7FB2FF, OWN, OWN, nullptr},
    {"dominator7", PONY, 0x3FD0FF, 0x3FD0FF, OWN, OWN, nullptr}, {"emperor", SALOON, OWN, OWN, OWN, 0x4E2812, nullptr}, {"feroci", TOURING, 0xFFFFFF, 0xC9A25A, OWN, OWN, nullptr}, {"fr36", TUNER, 0xE3241B, 0xE3241B, OWN, OWN, nullptr},
    {"futo", TOURING, 0xFF6A1F, 0xFF6A1F, OWN, OWN, nullptr}, {"greta", CITY, 0x7FE0C8, 0x7FE0C8, OWN, OWN, nullptr}, {"grouse", DIGITAL80, 0x7FD8FF, 0x7FD8FF, OWN, OWN, nullptr}, {"hermes", FIFTIES, OWN, OWN, OWN, 0x3B2A2A, nullptr},
    {"hustler", VINTAGE, OWN, OWN, OWN, OWN, nullptr}, {"meritlx", CITY, OWN, 0xC0C6CC, OWN, OWN, nullptr}, {"impaler5", PONY, 0xFFB01F, 0xFFB01F, OWN, 0x1C1D20, nullptr}, {"intruder", CITY, 0xFFFFFF, 0xC9A25A, OWN, OWN, nullptr},
    {"jubilee", EXEC, OWN, OWN, OWN, 0x3A1E1E, nullptr}, {"lowline", MUSCLE, 0xFF5B22, OWN, OWN, 0x3A2459, nullptr}, {"paragon", EXEC, 0xFF6A4A, 0xC0C6CC, 0x20262E, 0x1C2229, nullptr}, {"penumbra", TUNER, 0xFF3A2A, 0x3FA0FF, 0x15171A, OWN, nullptr},
    {"penumbraff", TUNER, 0xFF7A1A, 0xFF7A1A, OWN, OWN, nullptr}, {"pmp700", EXEC, 0x8FE0FF, 0xC0C6CC, OWN, 0x25272B, nullptr}, {"primo", CITY, OWN, 0xE9C46A, OWN, OWN, nullptr}, {"raiden", VOLT, OWN, 0xE8EEF2, OWN, OWN, nullptr},
    {"schafters", TOURING, 0xFF4A2A, 0xC0C6CC, OWN, OWN, nullptr}, {"schafter3", EXEC, OWN, 0xC0C6CC, OWN, 0x1E2024, nullptr}, {"schutzen", TOURING, 0xFFB01F, 0xFFB01F, OWN, OWN, nullptr}, {"slamvan", FIFTIES, OWN, OWN, OWN, 0x8E1B1B, nullptr},
    {"stanier", CITY, 0xFF6A2A, 0xBFE3C8, 0x1C2A24, OWN, nullptr}, {"stanierg2", CITY, OWN, 0x5AA9FF, OWN, OWN, nullptr}, {"sugoi", TUNER, 0xE3241B, 0xE3241B, 0x17191C, OWN, nullptr}, {"sultan", TUNER, 0x2F7BFF, 0x2F7BFF, 0x15181E, OWN, nullptr},
    {"tailgater2", SPORT, 0xFFFFFF, 0xE0392A, OWN, OWN, nullptr}, {"vstr", SPORT, 0xE0392A, 0xC9A25A, OWN, OWN, nullptr}, {"vectre", TUNER, 0xFF3A2A, 0xFF3A2A, 0x1C1D20, OWN, nullptr}, {"vigero3", PONY, 0xFF8A1E, 0xFFC94A, OWN, OWN, nullptr},
    {"willard", SALOON, OWN, 0x8FD16A, OWN, 0x50331C, nullptr}, {"windsor2", EXEC, 0x2B2115, 0xD9B36C, 0xF6EFDD, 0x5B2E15, nullptr},
    // ---- SUVs and pickups
    {"aleutian", PICKUP, OWN, OWN, OWN, OWN, nullptr}, {"allander", TRAIL, 0xF4F1E8, 0x8FB48A, OWN, OWN, nullptr}, {"astron", CITY, 0xFF3A2A, 0xE0392A, OWN, OWN, nullptr}, {"baller2", EXEC, 0xFF6A4A, 0x9FC7A8, 0x20241F, 0x23271F, nullptr},
    {"baller8", SPORT, 0xFF5A1E, 0x9FC7A8, OWN, OWN, nullptr}, {"bison", PICKUP, 0xFF3A2A, 0xFF3A2A, OWN, OWN, nullptr}, {"bison1800", PICKUP, 0xFF3A2A, 0xC0C6CC, OWN, OWN, nullptr}, {"bison3800", PICKUP, 0xFFB01F, 0xFFB01F, OWN, OWN, nullptr},
    {"bison900", PICKUP, 0xFF6A2A, 0x8FE0A8, OWN, OWN, nullptr}, {"declasse500", FIFTIES, OWN, OWN, OWN, 0x3E7C59, nullptr}, {"bobcatxl", FARM, OWN, OWN, 0x1D1E20, 0x3A2A1E, nullptr}, {"caracara4x4", PICKUP, 0x4FB0FF, 0x4FB0FF, OWN, OWN, nullptr},
    {"cavalcade3", EXEC, 0xFFFFFF, 0xD9B36C, OWN, 0x1A1614, nullptr}, {"contender", PICKUP, 0xFF7A1A, 0xFF7A1A, OWN, OWN, nullptr}, {"crawler", TRAIL, 0xFFC21A, 0xFFC21A, OWN, 0x3A3222, nullptr}, {"dorado", CITY, 0x4FB0FF, 0x4FB0FF, OWN, OWN, nullptr},
    {"dubsta", TRAIL, 0xFFFFFF, 0xC0C6CC, OWN, OWN, nullptr}, {"ganado", FARM, OWN, OWN, OWN, 0x2F5D7A, nullptr}, {"granger", PICKUP, 0xFFFFFF, 0xC9A25A, OWN, OWN, nullptr}, {"granger3600lx", PICKUP, 0xFFFFFF, 0x5FB6E8, OWN, OWN, nullptr},
    {"gresleyxt", CITY, 0xFF5A36, 0xC9A25A, OWN, OWN, nullptr}, {"hellion", TRAIL, 0xFFB01F, 0xFFB01F, OWN, OWN, nullptr}, {"kamacho", TRAIL, 0xFF3A2A, 0xFF3A2A, OWN, OWN, nullptr}, {"landstalker2", CITY, 0xFFFFFF, 0x9DB2C4, OWN, OWN, nullptr},
    {"montagne", CITY, 0xFF7A1A, 0xFF7A1A, OWN, OWN, nullptr}, {"montagnepu", PICKUP, 0xFF7A1A, 0x8FD16A, OWN, OWN, nullptr}, {"montagnexl", PICKUP, 0xFFFFFF, 0xC0C6CC, OWN, OWN, nullptr}, {"picador", MUSCLE, 0xFF5B22, OWN, OWN, 0x7A2E14, nullptr},
    {"rancher", FARM, 0xFF5A22, 0xE9C46A, 0x1D1E20, 0x5A4632, nullptr}, {"rebel", TRAIL, 0xFF5A1E, 0xFFB01F, OWN, 0x4A3A22, nullptr}, {"reblagts", SPORT, 0xFF5A1E, 0x5AA9FF, OWN, OWN, nullptr}, {"reclaimer", TRAIL, 0x8FD16A, 0x8FD16A, OWN, OWN, nullptr},
    {"reclaimerclassic", FARM, OWN, OWN, OWN, 0x4F7F8C, nullptr}, {"riata", TRAIL, 0xFFFFFF, 0x4FB0FF, OWN, OWN, nullptr}, {"riataclassic", FARM, OWN, OWN, OWN, 0xC9722E, nullptr}, {"sandking_4dr", PICKUP, 0xFF3A2A, 0xFF6A1F, OWN, OWN, nullptr},
    {"sandkingxt", TRAIL, 0xFF6A1F, 0xFF6A1F, OWN, OWN, nullptr}, {"toros", HYPER, OWN, 0xFFD21A, OWN, OWN, nullptr}, {"walton", FARM, 0xFF5A22, 0xE9C46A, 0x1D1E20, 0x30506B, nullptr}, {"xls", EXEC, OWN, 0xC0C6CC, OWN, 0x22252A, nullptr},
    {"yosemite", FARM, OWN, OWN, OWN, 0xB6432E, nullptr}, {"yosemite1500", PICKUP, 0xFFC21A, 0xFFC21A, OWN, OWN, nullptr},
    // ---- off-road
    {"bandito", BUGGY, 0xFF2D20, 0xFF2D20, 0xF4F4EF, OWN, nullptr}, {"bison4", TRAIL, 0xFF6A2A, 0xC9A25A, OWN, OWN, nullptr}, {"blast", BUGGY, 0x3FD0FF, 0x3FD0FF, OWN, OWN, nullptr}, {"dominatorbuggy", BUGGY, 0xFFC21A, 0xFFC21A, OWN, OWN, nullptr},
    {"bfinjection4", FARM, OWN, 0xD9742B, OWN, 0xD9A02B, nullptr}, {"marshall", BUGGY, 0x7BE03A, 0x7BE03A, OWN, OWN, nullptr}, {"mesa", TRAIL, 0xFF7A1A, 0xC9D27A, OWN, OWN, nullptr}, {"outlaw", BUGGY, 0xFF7A1A, 0xFF7A1A, OWN, OWN, nullptr},
    {"blazer4", SCOOTER, 0xFF2D20, 0xFF2D20, OWN, OWN, nullptr}, {"swamp", BUGGY, 0x8FD16A, 0x8FD16A, OWN, 0x2F3B24, nullptr}, {"verus", TRAIL, 0xFFC21A, 0xFFC21A, OWN, OWN, nullptr}, {"wastelander", RIG, 0xFF6A1F, 0xFF6A1F, OWN, 0x6B4A2C, nullptr},
    // ---- vans and buses
    {"airbus", RIG, 0xFFFFFF, 0x9DB2C4, OWN, OWN, nullptr}, {"boxville", VAN, OWN, OWN, OWN, OWN, nullptr}, {"burrito", VAN, 0xFF6A2A, OWN, OWN, OWN, nullptr}, {"bus2", RIG, 0xFFFFFF, 0x4FB0FF, OWN, OWN, nullptr}, {"bus2_dmg", RIG, 0xFFFFFF, 0x4FB0FF, OWN, OWN, "Bus"},
    {"bus2_frag", RIG, 0xFFFFFF, 0x4FB0FF, OWN, OWN, "Bus"}, {"coach", RIG, 0xFFFFFF, 0xE0392A, OWN, OWN, nullptr}, {"journey", FARM, OWN, OWN, OWN, 0xB9925A, nullptr}, {"moocher", FARM, OWN, OWN, OWN, 0x8C6B4A, nullptr}, {"rentalbus", VAN, OWN, 0xFFB01F, OWN, OWN, nullptr},
    {"rumpo", VAN, OWN, OWN, OWN, OWN, nullptr}, {"shifter", VAN, 0xFFB01F, 0xFFB01F, OWN, OWN, nullptr}, {"shuttle", VAN, OWN, 0x5FB6E8, OWN, OWN, nullptr}, {"minivan", CITY, OWN, 0x9DB2C4, OWN, OWN, nullptr}, {"speedo", VAN, 0xFF5A36, OWN, OWN, OWN, nullptr},
    {"spritz", VAN, 0xFF5A36, 0xE0392A, OWN, OWN, nullptr}, {"taco", VAN, 0xFFB01F, 0x7BC04A, OWN, OWN, nullptr}, {"trotter", VAN, OWN, 0xE9C46A, OWN, OWN, nullptr}, {"vivanite", CITY, 0x7FE0C8, 0x7FE0C8, OWN, OWN, nullptr}, {"voyager", VAN, OWN, 0x9DB2C4, OWN, OWN, nullptr},
    {"youga2", FARM, OWN, 0xD9742B, OWN, 0xC9702B, nullptr}, {"yougaxl", FARM, 0xFF5A22, 0xD9742B, 0x1D1E20, 0x5B3A1E, nullptr},
    // ---- industrial
    {"airtug", PLANT, OWN, OWN, OWN, 0xD8DCDF, nullptr}, {"digger", PLANT, OWN, OWN, OWN, OWN, nullptr}, {"benson", RIG, OWN, OWN, OWN, OWN, nullptr}, {"biff", RIG, 0xFF6A2A, 0xFF6A2A, OWN, OWN, nullptr}, {"bulldozer", PLANT, OWN, OWN, OWN, OWN, nullptr},
    {"caddy", PLANT, 0xFFFFFF, 0x8FD16A, OWN, 0xE4E6DF, nullptr}, {"caddy2", PLANT, 0xFFFFFF, 0x8FD16A, OWN, 0x9FB59A, nullptr}, {"crane", PLANT, OWN, OWN, OWN, OWN, nullptr}, {"tiptruck", RIG, OWN, OWN, OWN, 0x6B5520, nullptr}, {"dump", RIG, 0xFFC21A, 0xFFC21A, OWN, 0xB98512, nullptr},
    {"tractor2", PLANT, 0xFFFFFF, 0xE9D44A, OWN, 0x2F6B34, nullptr}, {"furrowtc2350", PLANT, 0xFFFFFF, 0xE0392A, OWN, 0x9A2A20, nullptr}, {"golfcarthotrod", VINTAGE, OWN, OWN, OWN, 0x7A1F1A, nullptr}, {"guardiantx2", RIG, 0xFF7A1A, 0xFF7A1A, OWN, OWN, nullptr}, {"hauler", RIG, OWN, OWN, OWN, OWN, nullptr},
    {"iota", PLANT, 0x2FD6C3, 0x2FD6C3, OWN, 0xE4E8EA, nullptr}, {"forklift", PLANT, OWN, OWN, OWN, OWN, nullptr}, {"mb210", PLANT, OWN, OWN, OWN, OWN, nullptr}, {"wheelchair", SCOOTER, OWN, OWN, OWN, OWN, nullptr}, {"mule", RIG, 0xFFFFFF, 0x9DB2C4, OWN, OWN, nullptr}, {"packer", RIG, OWN, 0xE0392A, OWN, OWN, nullptr},
    {"phantom3", RIG, 0xFFB01F, 0xFFC94A, OWN, 0x5B1F1F, nullptr}, {"ripley", PLANT, OWN, OWN, OWN, 0xE4E6DF, nullptr}, {"rubble", RIG, OWN, 0xFF7A1A, OWN, OWN, nullptr}, {"sprayer", PLANT, 0xFFFFFF, 0xE9D44A, OWN, 0x2F6B34, nullptr}, {"telehandler", PLANT, OWN, OWN, OWN, OWN, nullptr}, {"towtruck", RIG, 0xFF5A22, 0xFF5A22, OWN, 0x3A2A1E, nullptr},
    // ---- emergency and military
    {"ambulance", SERVICE, 0xFF3A2E, 0xFF3A2E, OWN, OWN, nullptr}, {"ambulance2", SERVICE, 0xFF3A2E, 0xFF3A2E, OWN, OWN, nullptr}, {"apc", ARMY, OWN, OWN, OWN, OWN, nullptr}, {"brigade", ARMY, OWN, OWN, OWN, 0x5A5E4A, nullptr}, {"cargobob", AVIATOR, OWN, OWN, OWN, 0x3C4232, nullptr}, {"crake", AVIATOR, OWN, OWN, OWN, OWN, nullptr},
    {"coastguard", MARINE, 0xFF5A1E, 0xFF5A1E, OWN, 0xE96A2B, nullptr}, {"lazer", AVIATOR, 0x7BFF6A, 0x7BFF6A, OWN, 0x33383C, nullptr}, {"patriot3", ARMY, 0xFF7A1A, OWN, OWN, 0x6B6244, nullptr}, {"polmav", AVIATOR, 0xFFFFFF, 0x4C8DFF, OWN, OWN, nullptr}, {"riot", SERVICE, OWN, OWN, OWN, OWN, nullptr}, {"firetruk2", RIG, 0xFFFFFF, 0xFFC94A, OWN, 0x9A1E18, nullptr},
    {"rhino", ARMY, OWN, OWN, OWN, OWN, nullptr}, {"ridgway", SERVICE, OWN, OWN, OWN, OWN, nullptr}, {"stockade", SERVICE, 0xFFB01F, 0x8FD16A, OWN, OWN, nullptr}, {"valkyrie", AVIATOR, OWN, OWN, OWN, 0x3C4232, nullptr},
    // ---- two wheels
    {"alvinov1", SUPERBIKE, 0xFFD21A, 0xFFD21A, OWN, OWN, nullptr}, {"aphid", SCOOTER, 0x2F7BFF, 0x2F7BFF, OWN, OWN, nullptr}, {"avarus", CRUISER, OWN, OWN, OWN, OWN, nullptr}, {"mobilityscooter", SCOOTER, OWN, OWN, OWN, OWN, nullptr}, {"carbonrs", SUPERBIKE, OWN, 0xFF6A1F, OWN, OWN, nullptr},
    {"cliffhanger", CRUISER, 0xFFFFFF, OWN, OWN, OWN, nullptr}, {"double", SUPERBIKE, 0x4FD8FF, 0x4FD8FF, OWN, OWN, nullptr}, {"enduro", CRUISER, 0xFF4A22, 0x8FD16A, 0xF3EEDF, OWN, nullptr}, {"erode", SCOOTER, 0xFF6A1F, 0xFF6A1F, OWN, OWN, nullptr}, {"esskey", CRUISER, 0xFF3A2A, 0xFFB01F, OWN, OWN, nullptr},
    {"eboost", SCOOTER, 0x2FD6C3, 0x2FD6C3, 0x15181C, OWN, nullptr}, {"fcr", SUPERBIKE, 0xE3241B, 0xE3241B, 0xF4F4EF, OWN, nullptr}, {"lectro", SCOOTER, 0x7BE03A, 0x7BE03A, 0x15181C, OWN, nullptr}, {"manchez", SCOOTER, 0xE3301F, 0xE3301F, OWN, OWN, nullptr}, {"nightblade2", CRUISER, 0xFF4A22, 0xC0C6CC, OWN, OWN, nullptr},
    {"nimbe", SCOOTER, 0xE96A9A, 0xE96A9A, OWN, OWN, nullptr}, {"pulsebike", SUPERBIKE, 0x2FD6C3, 0x2FD6C3, OWN, OWN, nullptr}, {"ragno", SUPERBIKE, 0xFFC21A, 0xFFC21A, OWN, OWN, nullptr}, {"sanchez", SCOOTER, 0xE3301F, 0x2F7BFF, OWN, OWN, nullptr}, {"sfb1000", SUPERBIKE, 0x4FB0FF, 0x4FB0FF, OWN, OWN, nullptr},
    {"sovereign107", CRUISER, 0xFF4A22, 0xE9C46A, OWN, OWN, nullptr}, {"zombieb", CRUISER, 0xFF4A22, 0x8FD16A, OWN, OWN, nullptr},
};
// The categories' own designs, for a model that is not in the list.
inline LookId lookOfKind(const std::string& c) {
    const std::pair<const char*, LookId> k[] = {{"Boats", MARINE}, {"Emergency & Military", SERVICE}, {"Helicopters", AVIATOR}, {"Planes", AVIATOR}, {"Industrial & Utility", RIG}, {"Motorcycles & Bicycles", SUPERBIKE}, {"Muscle", MUSCLE}, {"Off-Road", TRAIL}, {"SUVs & Pickups", PICKUP}, {"Sports", SPORT}, {"Sports Classics", ROADSTER}, {"Super", TRACK}, {"Trailers & Trains", RIG}, {"Vans & Buses", VAN}};
    for (auto& [n, l] : k) if (c == n) return l;
    return CITY;
}
inline bool darkFace(uint32_t f) { return (f >> 16 & 255) + (f >> 8 & 255) + (f & 255) < 330; }
// A design in a car's own colours.
inline Look dress(LookId id, const CarRow* r) {
    Look l = kLooks[id];
    if (!r) return l;
    if (r->needle != OWN) l.needle = r->needle;
    if (r->accent != OWN) l.accent = r->accent;
    if (r->body != OWN) l.body = r->body;
    if (r->face != OWN) {
        const bool flips = darkFace(r->face) != darkFace(l.face0);
        l.face0 = r->face, l.face1 = mix(r->face, 0, darkFace(r->face) ? .5f : .13f);
        if (flips) l.ink = darkFace(r->face) ? 0xF4F2EA : 0x1A1C1E;
        if (flips && !darkFace(r->face) && r->needle == 0xFFFFFF) l.needle = 0xC9302A;
    }
    return l;
}
// A dial's end and its numbers for a vehicle that does TOP (in the dial's own unit).
inline void speedScale(float top, bool knots, float* max, float* step) {
    const float ends[] = {40, 60, 80, 100, 120, 140, 160, 180, 200, 220, 240, 260, 280, 300, 320, 360, 400, 480, 560, 640, 800, 1000, 1200};
    *max = 1200;
    for (float e : ends) if (e >= top * 1.10f) { *max = e; break; }
    *step = *max <= 60 ? 10.f : *max <= 100 ? 10.f : *max <= 260 ? 20.f : *max <= 320 ? 20.f : *max <= 480 ? 40.f : *max <= 800 ? 80.f : 200.f;
    if (*max == 280 || *max == 300) *step = 20;
    if (*max == 560) *step = 80;
    if (*max == 1000) *step = 100;
    (void)knots;
}
inline void revScale(float red, float* max, float* step) {
    *step = red < 3.4f ? .5f : 1;
    *max = std::ceil(red / *step + .15f) * *step + (red >= 3.4f && std::ceil(red + .15f) - red < .6f ? 1.f : 0.f);
}
}  // namespace dash
