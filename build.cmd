@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not defined CIFVSDIR set "CIFVSDIR=%CD%\..\..\VC6-SP6"
if not defined CIFSDK set "CIFSDK=%CD%\..\..\ATI-SDK\include"
if not defined CIFDX set "CIFDX=%CD%\..\..\DirectX-SDK\include\directx\5.0"
call "%CIFVSDIR%\activate.cmd" || exit /b 1
if not exist build mkdir build
python tools\identity.py "%CIFVSDIR%" "%CIFSDK%" "%CIFDX%" || exit /b 1
cl /nologo /W4 /WX /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" src\probe.cpp /Fobuild\probe.obj /Febuild\CIFPROBE.EXE /link /SUBSYSTEM:CONSOLE,4.0 /MACHINE:I386 /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib > build\build.log 2>&1
if errorlevel 1 (
  type build\build.log
  exit /b 1
)
python tools\identity.py --normalize build\CIFPROBE.EXE || exit /b 1
type build\build.log
exit /b 0

