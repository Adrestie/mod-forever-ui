@echo off
rem Builds wxl-forever-ui.dll here, and the out-of-game bench in obj\ (nothing is copied into the game).
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul 2>nul
cd /d "%~dp0"
if not exist obj mkdir obj
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /W4 /LD /DWIN32_LEAN_AND_MEAN /DNOMINMAX /Isrc src\Module.cpp src\Functions.cpp src\Framing.cpp src\Settings.cpp /Foobj\ /Fe:wxl-forever-ui.dll /link /IMPLIB:obj\wxl-forever-ui.lib || exit /b 1
cl /nologo /std:c++20 /utf-8 /EHsc /O2 /MT /W4 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Isrc test\Bench.cpp src\Functions.cpp src\Framing.cpp src\Settings.cpp /Foobj\ /Fe:obj\bench.exe /link /BASE:0x20000000 /FIXED /DYNAMICBASE:NO || exit /b 1
