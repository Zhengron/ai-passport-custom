$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [System.Text.Encoding]::UTF8
$project = Split-Path -Parent $PSScriptRoot
Push-Location $project
try {
    $identity = (& git rev-parse --short HEAD).Trim()
    $buildDirectory = "build/network-$identity"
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
    & $python $idf -B $buildDirectory -D "SDKCONFIG=$project/$buildDirectory/sdkconfig" -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.network.defaults" reconfigure build
    if ($LASTEXITCODE -ne 0) { throw 'Firmware build failed' }
    & $python $idf -B $buildDirectory merge-bin -o "$project/$buildDirectory/FoloToy-AI-Passport-full.bin"
    if ($LASTEXITCODE -ne 0) { throw 'Firmware merge failed' }
    & $python tools/verify_firmware.py $buildDirectory
    if ($LASTEXITCODE -ne 0) { throw 'Firmware verification failed' }
    & $python tools/archive_firmware.py create $buildDirectory --archive-root build/firmware
    if ($LASTEXITCODE -ne 0) { throw 'Firmware archive failed' }
    $destination = "build/FoloToy-AI-Passport-network-$identity-full.bin"
    if (Test-Path -LiteralPath $destination) { throw "Refusing to overwrite $destination" }
    Copy-Item -LiteralPath "$buildDirectory/FoloToy-AI-Passport-full.bin" -Destination $destination
    Write-Output "Network firmware: $destination"
} finally { Pop-Location }
