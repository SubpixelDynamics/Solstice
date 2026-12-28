@echo off
setlocal
if not defined CIFVSDIR set "CIFVSDIR=%CD%\..\VC6-SP6"
if not defined CIFSDK set "CIFSDK=%CD%\..\ATI-SDK\include"
if not defined CIFDX set "CIFDX=%CD%\..\DirectX-SDK\include\directx\5.0"
call "%CIFVSDIR%\activate.cmd" || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\test_route.cpp /Fobuild\test_route.obj /Febuild\test_route.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
copy /y assets\VEIL.DAT build\VEIL.DAT >nul || exit /b 1
build\test_route.exe || exit /b 1
cl /DQUARTER_DEPTH /DSEAM_TEST /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\test_route.cpp /Fobuild\seams.obj /Febuild\seams.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
build\seams.exe || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\compile_route.cpp /Fobuild\compile_route.obj /Febuild\compile_route.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
python tools\check_route.py || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\compile_vis.cpp /Fobuild\compile_vis.obj /Febuild\compile_vis.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
python tools\check_vis.py || exit /b 1
exit /b %errorlevel%
