@echo off
rem Copyright (C) 2026 Suyash Jevaria
rem SPDX-License-Identifier: GPL-3.0-only
setlocal
pushd "%~dp0" || exit /b 1
if not exist "test-results" mkdir "test-results"
TwinFrame.exe --list
set "choice="
if "%~1"=="" (
  for /f "tokens=2" %%G in ('TwinFrame.exe --list ^| findstr /b /c:"GPU " ^| findstr /i /c:"GTX 1660"') do set "choice=--gpu %%G"
)
TwinFrame.exe %choice% %* --selftest "test-results\sample"
set "rc=%errorlevel%"
if "%rc%"=="0" echo Compare sample_a.png, sample_mid.png and sample_b.png in test-results.
pause
popd
exit /b %rc%
