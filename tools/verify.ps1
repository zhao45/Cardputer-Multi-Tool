param(
    [switch]$SkipFirmware
)

$ErrorActionPreference = 'Stop'
$repoRoot = Split-Path -Parent $PSScriptRoot
$firmwareDir = Join-Path $repoRoot 'cardputer-multitool'
$bridgeDir = Join-Path $firmwareDir 'windows_bridge'

if (-not $SkipFirmware) {
    Push-Location $firmwareDir
    try {
        python -m platformio run -e cardputer
        if ($LASTEXITCODE -ne 0) { throw 'PlatformIO firmware build failed.' }
        python -m platformio run -e cardputer -t buildfs
        if ($LASTEXITCODE -ne 0) { throw 'PlatformIO LittleFS image build failed.' }
    }
    finally { Pop-Location }
}

Push-Location $bridgeDir
try {
    python -m unittest discover -s tests -v
    if ($LASTEXITCODE -ne 0) { throw 'Windows Bridge unit tests failed.' }
    python -m compileall -q cardputer_bridge
    if ($LASTEXITCODE -ne 0) { throw 'Windows Bridge bytecode compilation failed.' }
}
finally { Pop-Location }

Push-Location $repoRoot
try {
    python -m unittest discover -s tools/tests -v
    if ($LASTEXITCODE -ne 0) { throw 'Firmware contract tests failed.' }
}
finally { Pop-Location }

Write-Host 'All firmware and Windows Bridge checks passed.'
