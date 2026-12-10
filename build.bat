@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars32.bat" >nul 2>&1 || exit /b 1
cd /d "%~dp0"
call :build YRFix "" || exit /b 1
call :build RA2Fix /DRA2 || exit /b 1
exit /b

:build
if not exist build\%1 mkdir build\%1
rem /arch:IA32: no SSE2, for pre-Pentium 4 CPUs. /OSVERSION:4.00 for Win9x.
cl /nologo /O1 /GS- /W4 /arch:IA32 %~2 /LD YRFix.cpp /Fobuild\%1\ /Febuild\%1\%1.dll /link /NODEFAULTLIB /ENTRY:DllMain /OSVERSION:4.00 kernel32.lib user32.lib || exit /b 1
rc /nologo %~2 /fobuild\%1\Loader.res Loader.rc || exit /b 1
cl /nologo /O1 /GS- /W4 /arch:IA32 %~2 Loader.cpp build\%1\Loader.res /Fobuild\%1\ /Febuild\%1\%1.exe /link /NODEFAULTLIB /ENTRY:Main /SUBSYSTEM:WINDOWS /OSVERSION:4.00 kernel32.lib user32.lib || exit /b 1
call :win9x build\%1\%1.dll || exit /b 1
call :win9x build\%1\%1.exe || exit /b 1
copy /y build\%1\%1.dll ..\%1.dll >nul
copy /y build\%1\%1.exe ..\%1.exe >nul
exit /b

:win9x
rem Win9x refuses to load images with subsystem version above 4.x and the linker won't go below 6.00,
rem so set MajorSubsystemVersion (optional header + 48) to 4, the minor version is already 0
powershell -NoProfile -Command "$f = '%1'; $b = [IO.File]::ReadAllBytes($f); $b[[BitConverter]::ToInt32($b, 0x3C) + 24 + 48] = 4; [IO.File]::WriteAllBytes($f, $b)"
