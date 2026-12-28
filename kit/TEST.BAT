@echo off
BENCH.EXE --preset 4 --range extended --profile --frames 630 --capture
if errorlevel 1 echo Test failed. Keep all logs.
echo Please return the LOGS folder.
pause
