// Chạy thử công cụ Lua ngoài máy ảo: chay.exe <thu.lua> <thư mục công cụ>. Cùng lõi Lua với firmware.
#include <stdio.h>
#include "lauxlib.h"
#include "lualib.h"
int main(int n, char** v) {
  lua_State* L = luaL_newstate(); const luaL_Reg r[] = {{"_G", luaopen_base}, {"string", luaopen_string}, {"table", luaopen_table}, {"math", luaopen_math}, {"utf8", luaopen_utf8}};
  for (int i = 0; i < 5; ++i) { luaL_requiref(L, r[i].name, r[i].func, 1); lua_pop(L, 1); }
  lua_pushstring(L, n > 2 ? v[2] : "."); lua_setglobal(L, "THUMUC");
  if (luaL_dofile(L, v[1])) { printf("LOI %s\n", lua_tostring(L, -1)); return 1; }
  return 0;
}
