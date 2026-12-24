@echo off
rem Kiểm mọi trò chơi và công cụ Lua ngoài máy ảo (khoảng 10 giây).
setlocal & set PATH=C:\msys64\ucrt64\bin;%PATH%& cd /d "%~dp0"
set RA=%~dp0..\..\..\2_process\chay_thu\lua.exe
gcc -O2 -w -o "%RA%" -I ..\..\crosspoint\lib\Lua\src chay.c ..\..\crosspoint\lib\Lua\src\*.c -lm && "%RA%" thu.lua ..\..\cong_cu
