#ifndef CORSIX_TH_CONFIG_H_
#define CORSIX_TH_CONFIG_H_
#define CORSIX_TH_INTERPRETER_NAME "CorsixTH.lua"
#ifdef __amigaos__
#define CORSIX_TH_INTERPRETER_PATH "PROGDIR:boot.lua"
#else
#define CORSIX_TH_INTERPRETER_PATH "CorsixTH.lua"
#endif
#define CORSIX_TH_LINK_LUA_MODULES
#define FrameMark
#define ZoneScoped
#define ZoneScopedN(x)
#define ZoneText(x,y)
#define ZoneTextV(x,y,z)
#define ZoneTextF(x,...)
#define ZoneTextVF(x,y,...)
#define ZoneName(x,y)
#define ZoneNameV(x,y,z)
#define ZoneNameF(x,...)
#define ZoneNameVF(x,y,...)
#define CORSIX_TH_USE_PACK_PRAGMAS 0
#define CORSIX_TH_PACKED_FLAGS __attribute__((__packed__))
#include <cstddef>
#include <cstdint>
using std::int8_t; using std::int16_t; using std::int32_t; using std::int64_t; using std::size_t;
using std::uint8_t; using std::uint16_t; using std::uint32_t; using std::uint64_t;
#define CORSIX_TH_AMIGA
#define CORSIX_TH_OS "amiga"
#define CORSIX_TH_ARCH "m68k"
#endif
