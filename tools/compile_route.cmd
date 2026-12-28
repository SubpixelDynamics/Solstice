@echo off
setlocal
if not defined CIFVSDIR set "CIFVSDIR=%CD%\..\VC6-SP6"
if not defined CIFSDK set "CIFSDK=%CD%\..\ATI-SDK\include"
if not defined CIFDX set "CIFDX=%CD%\..\DirectX-SDK\include\directx\5.0"
call "%CIFVSDIR%\activate.cmd" || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\compile_route.cpp /Fobuild\compile_route.obj /Febuild\compile_route.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
build\compile_route.exe || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\compile_visibility.cpp /Fobuild\compile_visibility.obj /Febuild\compile_visibility.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
build\compile_visibility.exe

exit /b %errorlevel%
