@echo off
call ..\VC6-SP6\activate.cmd || exit /b 1
cl /nologo /O2 /MT /G5 /I..\ATI-SDK\include /I..\DirectX-SDK\include\directx\5.0 /Isrc tools\test_tuning.cpp /Fobuild\test_tuning.obj /Febuild\test_tuning.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
build\test_tuning.exe

exit /b %errorlevel%
