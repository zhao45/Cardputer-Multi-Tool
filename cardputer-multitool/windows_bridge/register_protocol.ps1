[CmdletBinding()]
param(
    [switch]$Check
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$launcher = Join-Path $projectRoot 'Start Voice TNT.cmd'
$cmdExe = Join-Path $env:SystemRoot 'System32\cmd.exe'
$protocolRoot = 'HKCU:\Software\Classes\voicetnt'
$commandKey = Join-Path $protocolRoot 'shell\open\command'
$expectedCommand = '"' + $cmdExe + '" /d /c ""' + $launcher + '" --auto"'

if (-not (Test-Path -LiteralPath $launcher)) {
    throw "Voice TNT launcher not found: $launcher"
}

if ($Check) {
    if (-not (Test-Path -LiteralPath $commandKey)) {
        throw 'voicetnt: protocol is not registered'
    }
    $actualCommand = (Get-Item -LiteralPath $commandKey).GetValue('')
    if ($actualCommand -ne $expectedCommand) {
        throw "voicetnt: command does not match this project location: $actualCommand"
    }
    Write-Output "voicetnt: protocol is registered for $launcher"
    exit 0
}

New-Item -Path $protocolRoot -Force | Out-Null
Set-Item -LiteralPath $protocolRoot -Value 'URL:Cardputer Voice TNT'
New-ItemProperty -LiteralPath $protocolRoot -Name 'URL Protocol' -Value '' -PropertyType String -Force | Out-Null

$iconKey = Join-Path $protocolRoot 'DefaultIcon'
New-Item -Path $iconKey -Force | Out-Null
Set-Item -LiteralPath $iconKey -Value ('"' + $cmdExe + '",0')

New-Item -Path $commandKey -Force | Out-Null
Set-Item -LiteralPath $commandKey -Value $expectedCommand

Write-Output "Registered voicetnt: for $launcher"
