@echo off
set VSCMD_SKIP_SENDTELEMETRY=1
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
cd /d "%~dp0"
cl /nologo /std:c++14 /EHsc /W4 /I../include test_core.cpp /Fetest_core.exe >build.log 2>&1
if errorlevel 1 (type build.log & exit /b 1)
test_core.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++14 /EHsc /W4 /I../include /Ifake test_board.cpp /Fetest_board.exe >>build.log 2>&1
if errorlevel 1 (type build.log & exit /b 1)
test_board.exe
