param(
    [string]$Engine = "C:\Users\az\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe",
    [int]$LongRunSeconds = 600,
    [float]$TimeScale = 3.0
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "projgaia.uproject"
$GaiaOut = Join-Path $Root "Saved\Gaia"
$DataOut = Join-Path $Root "Docs\data"

function Invoke-GaiaRun([string]$Preset, [int]$Seed, [int]$Seconds, [float]$Scale, [int]$ShotInterval) {
    Write-Host "== $Preset (seed $Seed): $Seconds simulated seconds, x$Scale"
    $args = @("`"$Project`"", "-game", "-windowed", "-ResX=1600", "-ResY=900", "-NoSplash",
              "-GaiaPreset=$Preset", "-GaiaSeed=$Seed", "-GaiaCapture=$Preset",
              "-GaiaShotInterval=$ShotInterval", "-GaiaQuitAfter=$Seconds", "-GaiaTimeScale=$Scale")
    $p = Start-Process -FilePath $Engine -ArgumentList $args -PassThru
    $p.WaitForExit()
}

if (Test-Path (Join-Path $GaiaOut "Captures")) { Remove-Item -Recurse -Force (Join-Path $GaiaOut "Captures") }
New-Item -ItemType Directory -Force $DataOut | Out-Null

Invoke-GaiaRun "Archipelago" 4242 60 1.0 15
Invoke-GaiaRun "AridHighlands" 777 60 1.0 15
Invoke-GaiaRun "Wetlands" 90210 60 1.0 15

if (Test-Path (Join-Path $GaiaOut "Evolution")) { Remove-Item -Recurse -Force (Join-Path $GaiaOut "Evolution") }
Invoke-GaiaRun "Pangaea" 2024 $LongRunSeconds $TimeScale 30

Copy-Item (Join-Path $GaiaOut "Evolution\*.csv") $DataOut -Force
Get-ChildItem $GaiaOut -Directory -Filter "World_*" | ForEach-Object {
    $dest = Join-Path $DataOut $_.Name
    New-Item -ItemType Directory -Force $dest | Out-Null
    Copy-Item (Join-Path $_.FullName "*") $dest -Force
}
Copy-Item (Join-Path $GaiaOut "Flora\*.png") $DataOut -Force -ErrorAction SilentlyContinue
Write-Host "Done: $DataOut"
