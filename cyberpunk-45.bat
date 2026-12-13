@echo off
rem Copyright (C) 2026 Suyash Jevaria
rem SPDX-License-Identifier: GPL-3.0-only
pushd "%~dp0" || exit /b 1
TwinFrame.exe --cyberpunk --mult 2 --base-limit 45 --steady --on
if errorlevel 1 pause
popd
