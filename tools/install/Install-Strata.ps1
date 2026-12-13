# Installs the Strata VST3 next to this script into the VST3 folder.
# A Strata already installed there is kept:
#   - the 0.2 prototype is renamed to Strata-0.2.vst3 (stays in Cubase for comparison),
#   - an earlier build of this project moves to %LOCALAPPDATA%\Strata\Backups (same plugin ID,
#     two copies in the VST3 folder would collide in the host).
param(
    [string] $Target = (Join-Path $env:CommonProgramFiles 'VST3'),
    [switch] $NoPause
)

$ErrorActionPreference = 'Stop'
$moved = $null   # where the previous version went, to put it back if the copy fails

function Finish([int] $code) {
    if (-not $NoPause) { Read-Host 'Enter druecken zum Schliessen' | Out-Null }
    exit $code
}

try {
    $source = Join-Path (Join-Path $PSScriptRoot 'VST3') 'Strata.vst3'
    if (-not (Test-Path $source)) { $source = Join-Path $PSScriptRoot 'Strata.vst3' }
    if (-not (Test-Path $source)) {
        Write-Host "Strata.vst3 nicht gefunden. Das Skript muss im entpackten Download-Ordner liegen." -ForegroundColor Red
        Finish 1
    }

    $hosts = Get-Process -ErrorAction SilentlyContinue | Where-Object { $_.ProcessName -match '^(Cubase|Nuendo|Reaper|Ableton|FL64|Studio One)' }
    if ($hosts) {
        Write-Host ("Bitte zuerst schliessen: " + (($hosts | Select-Object -ExpandProperty ProcessName -Unique) -join ', ')) -ForegroundColor Yellow
        Finish 1
    }

    New-Item -ItemType Directory -Force -Path $Target | Out-Null
    $installed = Join-Path $Target 'Strata.vst3'

    if (Test-Path $installed) {
        # Builds of this project carry a moduleinfo.json (written by JUCE); the 0.2 prototype does not.
        $isBuild = Test-Path (Join-Path (Join-Path (Join-Path $installed 'Contents') 'Resources') 'moduleinfo.json')
        $prototypeKeep = Join-Path $Target 'Strata-0.2.vst3'
        if (-not $isBuild -and -not (Test-Path $prototypeKeep)) {
            Rename-Item -Path $installed -NewName 'Strata-0.2.vst3'
            $moved = $prototypeKeep
            Write-Host "Prototyp 0.2 umbenannt: $prototypeKeep"
        } else {
            $backups = Join-Path (Join-Path $env:LOCALAPPDATA 'Strata') 'Backups'
            New-Item -ItemType Directory -Force -Path $backups | Out-Null
            $backup = Join-Path $backups ('Strata-' + (Get-Date -Format 'yyyy-MM-dd_HH-mm-ss') + '.vst3')
            Move-Item -Path $installed -Destination $backup
            $moved = $backup
            Write-Host "Bisherige Version gesichert: $backup"
        }
    }

    Copy-Item -Path $source -Destination $installed -Recurse
    if ($env:OS -eq 'Windows_NT') {
        # Files from a downloaded ZIP carry the internet mark; hosts may refuse them otherwise.
        Get-ChildItem -Path $installed -Recurse -File | Unblock-File
    }
    Write-Host "Strata installiert: $installed" -ForegroundColor Green
    Write-Host "In Cubase: Studio > VST-Plug-in-Manager > Neu scannen, falls Strata nicht erscheint."
    Finish 0
}
catch {
    Write-Host ("Fehler: " + $_.Exception.Message) -ForegroundColor Red
    if ($moved -and (Test-Path $moved)) {
        if (Test-Path $installed) { Remove-Item -Path $installed -Recurse -Force }
        Move-Item -Path $moved -Destination $installed
        Write-Host "Die bisherige Version ist wiederhergestellt."
    }
    Finish 1
}
