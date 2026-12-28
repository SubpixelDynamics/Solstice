@echo off
setlocal
if not defined CIFVSDIR set "CIFVSDIR=%CD%\..\VC6-SP6"
if not defined CIFSDK set "CIFSDK=%CD%\..\ATI-SDK\include"
if not defined CIFDX set "CIFDX=%CD%\..\DirectX-SDK\include\directx\5.0"
call "%CIFVSDIR%\activate.cmd" || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\measure_fill.cpp /Fobuild\measure_fill.obj /Febuild\measure_fill.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
build\measure_fill.exe %*

exit /b %errorlevel%
