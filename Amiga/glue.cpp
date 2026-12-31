#include "config.h"
#include "lua.hpp"
#include "th_lua.h"
#include "th_lua_internal.h"
#include <cstdio>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_GLYPH_H
void shim_open(lua_State *L);
void lua_register_midi(const lua_register_state *s) { shim_open(s->L); }
extern "C" { /* only for the player's own fonts, which this build has not */
FT_Error FT_Init_FreeType(FT_Library *) { return 1; }
FT_Error FT_Done_FreeType(FT_Library) { return 0; }
FT_Error FT_Done_Face(FT_Face) { return 0; }
void FT_Done_Glyph(FT_Glyph) {}
FT_UInt FT_Get_Char_Index(FT_Face, FT_ULong) { return 0; }
FT_Error FT_Get_Glyph(FT_GlyphSlot, FT_Glyph *) { return 1; }
FT_Error FT_Get_Kerning(FT_Face, FT_UInt, FT_UInt, FT_UInt, FT_Vector *) { return 1; }
FT_Error FT_Glyph_To_Bitmap(FT_Glyph *, FT_Render_Mode, const FT_Vector *, FT_Bool) { return 1; }
FT_Error FT_Load_Glyph(FT_Face, FT_UInt, FT_Int32) { return 1; }
FT_Error FT_New_Memory_Face(FT_Library, const FT_Byte *, FT_Long, FT_Long, FT_Face *) { return 1; }
FT_Error FT_Select_Size(FT_Face, FT_Int) { return 1; }
FT_Error FT_Set_Pixel_Sizes(FT_Face, FT_UInt, FT_UInt) { return 1; }
}
#include <SDL3/SDL.h>
static int stats(lua_State *L) { lua_pushnumber(L, shim_draws); lua_pushnumber(L, shim_pixels); return 2; }
struct lua_State; void shim_palette(const Uint8 *); bool shim_shot(const char *);
static int l_pal(lua_State *L) { size_t n; const char *p = luaL_checklstring(L, 1, &n); if (n >= 768) shim_palette((const Uint8 *)p); return 0; }
#include "music.h"
static int l_covered(lua_State *L) { lua_pushboolean(L, shim_covered()); return 1; }
static int l_bank(lua_State *L) { size_t n; const char *p = luaL_checklstring(L, 1, &n); lua_pushboolean(L, music_bank((const unsigned char *)p, n)); return 1; }
static int l_shot(lua_State *L) { lua_pushboolean(L, shim_shot(luaL_checkstring(L, 1))); return 1; }
static int l_kstart(lua_State *L) { lua_pushboolean(L, shim_keep_start()); return 1; }
static int l_kend(lua_State *L) { lua_pushinteger(L, shim_keep_end()); return 1; }
static int l_kagain(lua_State *L) { lua_pushboolean(L, shim_keep_again((unsigned)lua_tointeger(L, 1))); return 1; }
void shim_open(lua_State *L) { lua_pushcfunction(L, l_kstart); lua_setglobal(L, "shim_keep_start"); lua_pushcfunction(L, l_kend); lua_setglobal(L, "shim_keep_end"); lua_pushcfunction(L, l_kagain); lua_setglobal(L, "shim_keep_again"); lua_pushcfunction(L, l_covered); lua_setglobal(L, "shim_covered"); lua_pushcfunction(L, l_bank); lua_setglobal(L, "shim_instruments"); lua_pushcfunction(L, l_pal); lua_setglobal(L, "shim_palette"); lua_pushcfunction(L, l_shot); lua_setglobal(L, "shim_shot"); lua_pushcfunction(L, stats); lua_setglobal(L, "shim_stats"); }
#ifdef __amigaos__
#include <errno.h>
extern "C" { int readlink(const char *, char *, size_t) { errno = EINVAL; return -1; } int fcntl(int, int, ...) { errno = EINVAL; return -1; }
unsigned long __stack = 400000; }
#endif
#ifdef __amigaos__
/* AmigaDOS takes a slash at the end for "the drawer above": tidy names first. */
#include <dirent.h>
#include <sys/stat.h>
#include <string>
static std::string tidy(const char *p)
{
	std::string s;
	while (p[0] == '.' && p[1] == '/') p += 2;
	for (; *p; p++) { if (*p == '/' && (s.empty() || s.back() == '/' || s.back() == ':') && !(s.empty())) continue; s += *p; if (*p == '/') while (p[1] == '.' && p[2] == '/') p += 2; }
	if (s.size() > 1 && s.back() == '/') s.pop_back();
	return s;
}
extern "C" {
DIR *__real_opendir(const char *); DIR *__wrap_opendir(const char *p) { return __real_opendir(tidy(p).c_str()); }
int __real_stat(const char *, struct stat *); int __wrap_stat(const char *p, struct stat *b) { return __real_stat(tidy(p).c_str(), b); }
int __real_lstat(const char *, struct stat *); int __wrap_lstat(const char *p, struct stat *b) { return __real_stat(tidy(p).c_str(), b); }
int __real_mkdir(const char *, mode_t); int __wrap_mkdir(const char *p, mode_t m) { return __real_mkdir(tidy(p).c_str(), m); }
/* The C library reads 1 KB at a time, and each read is a round trip if the file is on a network drive. */
FILE *__real_fopen(const char *, const char *); FILE *__wrap_fopen(const char *p, const char *m)
{
#ifdef PROFILE_TO			/* a build with -fprofile-generate: where its counts go, one drawer, whatever the names were on the PC */
	std::string s = p;
	if (s.size() > 5 && !s.compare(s.size() - 5, 5, ".gcda")) return __real_fopen((PROFILE_TO + s.substr(s.rfind('/') + 1)).c_str(), m);
#endif
	FILE *f = __real_fopen(p, m);
	if (f && m[0] == 'r') setvbuf(f, NULL, _IOFBF, 16384);
	return f;
}
int __real_open(const char *, int, ...);
int __wrap_open(const char *p, int f, int m)
{
	return __real_open(tidy(p).c_str(), f, m);
}
}
#endif
