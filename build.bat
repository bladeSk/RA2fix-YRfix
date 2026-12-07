@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1 || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
rem /arch:IA32: no SSE2, for pre-Pentium 4 CPUs. /OSVERSION:4.00 for Win9x.
cl /nologo /O1 /GS- /W4 /arch:IA32 /LD YRFix.cpp /Fobuild\ /Febuild\YRFix.dll /link /NODEFAULTLIB /ENTRY:DllMain /OSVERSION:4.00 kernel32.lib user32.lib || exit /b 1
rem Win9x refuses to load images with subsystem version above 4.x and the linker won't go below 6.00,
rem so set MajorSubsystemVersion (optional header + 48) to 4, the minor version is already 0
powershell -NoProfile -Command "$f = 'build\YRFix.dll'; $b = [IO.File]::ReadAllBytes($f); $b[[BitConverter]::ToInt32($b, 0x3C) + 24 + 48] = 4; [IO.File]::WriteAllBytes($f, $b)" || exit /b 1
copy /y build\YRFix.dll ..\YRFix.dll >nul
