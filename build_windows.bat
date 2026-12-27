@echo off
rem Windows build with MSVC. Output: build\efex.exe
call "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build\win mkdir build\win
set Z=third_party\zstd-1.5.7\lib
set ZS=%Z%\common\*.c %Z%\compress\*.c %Z%\decompress\*.c %Z%\dictBuilder\*.c
if not exist build\win\zstd_mt.txt ( del /q build\win\*.obj build\win\zstd.lib 2>nul & echo mt> build\win\zstd_mt.txt )
if not exist build\win\zstd.lib ( cl /nologo /O2 /MP4 /W0 /c /DZSTD_DISABLE_ASM /DZSTD_MULTITHREAD /Fobuild\win\ %ZS% >nul && lib /nologo /out:build\win\zstd.lib build\win\*.obj || exit /b 1 )
set AGE=
set SD=third_party\libsodium-msvc\libsodium
if exist %SD%\x64\Release\v142\static\libsodium.lib ( set AGE=/DEFEX_AGE /DSODIUM_STATIC /I%SD%\include %SD%\x64\Release\v142\static\libsodium.lib advapi32.lib ) else ( echo libsodium yok: sifreleme olmadan derleniyor ^(powershell -File tests\get_sodium_windows.ps1^) )
cl /nologo /std:c++latest /utf-8 /O2 /arch:AVX2 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /I%Z% src\efex.cpp build\win\zstd.lib %AGE% /Fobuild\ /Febuild\efex.exe || exit /b 1
cl /nologo /std:c++latest /utf-8 /O2 /arch:AVX2 /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /I%Z% tests\selftest.cpp build\win\zstd.lib /Fobuild\ /Febuild\selftest.exe || exit /b 1
