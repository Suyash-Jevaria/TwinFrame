@echo off
rem Copyright (C) 2026 Suyash Jevaria
rem SPDX-License-Identifier: GPL-3.0-only
setlocal
pushd "%~dp0" || exit /b 1
TwinFrame.exe %*
set "rc=%errorlevel%"
if not "%rc%"=="0" pause
popd
exit /b %rc%
