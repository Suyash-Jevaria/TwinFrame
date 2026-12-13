# Copyright (C) 2026 Suyash Jevaria
# SPDX-License-Identifier: GPL-3.0-only
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $exe = (Resolve-Path build/TwinFrame.exe).Path
    New-Item -ItemType Directory -Force dist | Out-Null
    git archive --format=zip --prefix=TwinFrame/ --output=dist/TwinFrame-Source.zip HEAD
    if ($LASTEXITCODE) { throw 'Source archive failed' }
    Copy-Item dist/TwinFrame-Source.zip dist/TwinFrame-Windows-x64.zip -Force
    $zip = [IO.Compression.ZipFile]::Open((Resolve-Path dist/TwinFrame-Windows-x64.zip).Path, 'Update')
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip, $exe, 'TwinFrame/TwinFrame.exe') | Out-Null
    } finally { $zip.Dispose() }
    Get-Item dist/TwinFrame-Source.zip,dist/TwinFrame-Windows-x64.zip | ForEach-Object {
        (Get-FileHash $_.FullName).Hash.ToLower() + '  ' + $_.Name
    } | Set-Content dist/SHA256SUMS.txt -Encoding ascii
} finally { Pop-Location }
