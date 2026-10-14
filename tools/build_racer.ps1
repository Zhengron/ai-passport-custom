$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$project = Split-Path -Parent $PSScriptRoot
Push-Location $project
try {
    if (Test-Path -LiteralPath main/network_app.c) { throw 'Network branch: use tools/build_network.ps1; legacy BIN must stay unchanged.' }
    $env:IDF_PATH = Join-Path $project '.tools/esp-idf'
    $env:IDF_TOOLS_PATH = Join-Path $project '.tools/idf-tools'
    $env:IDF_PYTHON_ENV_PATH = Join-Path $project '.tools/venv'
    $env:IDF_COMPONENT_CACHE_PATH = Join-Path $project '.tools/component-cache'
    $env:PATH = "$project/.tools/venv/Scripts;$project/.tools/rv/riscv32-esp-elf/bin;$env:PATH"
    $python = Join-Path $project '.tools/venv/Scripts/python.exe'
    $idf = Join-Path $env:IDF_PATH 'tools/idf.py'
    $version = & $python $idf --version
    if ($LASTEXITCODE -ne 0 -or "$version" -notmatch 'ESP-IDF v5\.5\.3') { throw 'ESP-IDF 5.5.3 required' }
    Add-Content .agent_history.log "[$(Get-Date -Format o)] [EXEC] Isolated firmware build, merge, verify and archive"
    & $python $idf -B build/pocket -D "SDKCONFIG=$project/build/pocket/sdkconfig" reconfigure build
    if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed' }
    & $python $idf -B build/pocket merge-bin -o "$project/build/pocket/FoloToy-AI-Passport-full.bin"
    if ($LASTEXITCODE -ne 0) { throw 'Firmware merge failed' }
    & $python tools/verify_firmware.py build/pocket
    if ($LASTEXITCODE -ne 0) { throw 'Firmware verification failed' }
    & $python tools/archive_firmware.py create build/pocket --archive-root build/firmware
    if ($LASTEXITCODE -ne 0) { throw 'Firmware archive failed' }
    Copy-Item -LiteralPath build/pocket/FoloToy-AI-Passport-full.bin -Destination build/FoloToy-AI-Passport-full.bin
} finally { Pop-Location }
