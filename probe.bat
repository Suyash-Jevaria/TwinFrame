@echo off
rem Copyright (C) 2026 Suyash Jevaria
rem SPDX-License-Identifier: GPL-3.0-only
setlocal
pushd "%~dp0" || exit /b 1
TwinFrame.exe --list
echo.
TwinFrame.exe --probe %*
set "rc=%errorlevel%"
echo.
echo This check uses the display owner and leaves the overlay hidden.
pause
popd
exit /b %rc%
