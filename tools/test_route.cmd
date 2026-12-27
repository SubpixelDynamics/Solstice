@echo off
setlocal
if not defined CIFVSDIR set "CIFVSDIR=%CD%\..\VC6-SP6"
if not defined CIFSDK set "CIFSDK=%CD%\..\ATI-SDK\include"
if not defined CIFDX set "CIFDX=%CD%\..\DirectX-SDK\include\directx\5.0"
call "%CIFVSDIR%\activate.cmd" || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\test_route.cpp /Fobuild\test_route.obj /Febuild\test_route.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
build\test_route.exe || exit /b 1
cl /nologo /O2 /MT /G5 /I"%CIFSDK%" /I"%CIFDX%" /Isrc tools\compile_route.cpp /Fobuild\compile_route.obj /Febuild\compile_route.exe /link /INCREMENTAL:NO kernel32.lib user32.lib version.lib advapi32.lib gdi32.lib || exit /b 1
python -c "from pathlib import Path as P; import subprocess as sp; r,h=P('assets/ROUTE.DAT'),P('src/route_id.h'); rb,hb=r.read_bytes(),h.read_bytes(); rc=sp.run([r'build\compile_route.exe']).returncode; ok=(rc==0 and r.read_bytes()==rb and h.read_bytes()==hb); (not ok) and (r.write_bytes(rb),h.write_bytes(hb)); assert ok,'ROUTE.DAT regeneration mismatch'" || exit /b 1

exit /b %errorlevel%
