# Copyright (C) 2026 Suyash Jevaria
# SPDX-License-Identifier: GPL-3.0-only
param([Parameter(Mandatory)][string]$Toolchain)
$ErrorActionPreference = 'Stop'
$bin = (Resolve-Path (Join-Path $Toolchain 'bin')).Path
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory build -Force | Out-Null
    & "$bin\windres.exe" -i TwinFrame.rc -o build/icon.o
    if ($LASTEXITCODE) { throw 'Resource compilation failed' }
    $flags = @('-std=c++17','-static','-O2','-Wall','-Wextra','-s','build/icon.o',
        '-ld3d11','-ldxgi','-ld3dcompiler_47','-lwindowscodecs','-lole32','-luser32',
        '-lshell32','-luuid','-lgdi32','-lruntimeobject','-ldwmapi','-lwinmm','-lcomctl32')
    & "$bin\clang++.exe" @flags -mwindows TwinFrame.cpp -o build/TwinFrame.exe
    if ($LASTEXITCODE) { throw 'App build failed' }
    & "$bin\clang++.exe" @flags bench.cpp -o build/TwinFrameBench.exe
    if ($LASTEXITCODE) { throw 'Benchmark build failed' }
    $app = Get-Item build/TwinFrame.exe
    if ($app.VersionInfo.CompanyName -ne 'Suyash Jevaria') { throw 'Missing version resources' }
    Write-Output "Built TwinFrame $($app.VersionInfo.FileVersion)"
} finally {
    Pop-Location
}
