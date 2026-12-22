# Loads the real plugin in a pretend game folder and checks that it always behaves.
$ErrorActionPreference = 'Stop'
$test = (Get-ChildItem build -Recurse -Filter loader_test.exe | Select-Object -First 1).FullName
$fake = (Get-ChildItem build -Recurse -Filter fake_game.exe | Select-Object -First 1).FullName
$failed = 0

Write-Host '== Settings and paths'
& $test unit
if ($LASTEXITCODE -ne 0) { $failed++ }

function Test-Plugin($Name, $Exe, $ExeName, $Notice, $Log, $OriginalCET, $Mod, $FailedStarts) {
    Write-Host "== $Name"
    $dir = Join-Path $env:RUNNER_TEMP ([guid]::NewGuid())
    $bin = "$dir/bin/x64"
    New-Item "$bin/plugins" -ItemType Directory | Out-Null
    Copy-Item $Exe "$bin/$ExeName"
    Copy-Item package/bin/x64/plugins/jhomod_loader.asi "$bin/plugins"
    Copy-Item package/bin/x64/plugins/jhomod_loader "$bin/plugins" -Recurse
    if ($OriginalCET) { Set-Content "$bin/plugins/cyber_engine_tweaks.asi" 'x' }
    if ($Mod) { New-Item "$bin/plugins/jhomod_loader/mods/test" -ItemType Directory -Force | Out-Null; Set-Content "$bin/plugins/jhomod_loader/mods/test/init.lua" '-- test' }

    $start = "$bin/plugins/jhomod_loader/starting.txt"
    if ($FailedStarts) { Set-Content $start $FailedStarts }

    & "$bin/$ExeName" load "$bin/plugins/jhomod_loader.asi" $Notice
    $ok = $LASTEXITCODE -eq 0
    if (-not $ok) { Write-Host "FAIL  exit code $LASTEXITCODE" }

    $file = "$bin/plugins/jhomod_loader/jhomod_loader.log"
    $text = if (Test-Path $file) { Get-Content $file -Raw } else { '' }
    if ($Log -eq '' -and $text -ne '') { $ok = $false; Write-Host 'FAIL  it should stay off' }
    if ($Log -ne '' -and $text -notmatch $Log) { $ok = $false; Write-Host "FAIL  not in the log: $Log" }
    if ($Log -ne '' -and $text -notmatch 'jhomod_loader.mods') { if ($text -match 'search path') { $ok = $false; Write-Host 'FAIL  wrong mods folder' } }
    if (Test-Path $start) { $ok = $false; Write-Host 'FAIL  the start count was not cleared' }
    if ($text) { Write-Host $text }
    if (-not $ok) { $script:failed++ }
}

Test-Plugin 'Another program: stays off' $test 'other.exe' 0 '' $false
Test-Plugin 'Unknown game version: explains it and does not crash' $fake 'Cyberpunk2077.exe' 1 'Unsupported game version' $false
Test-Plugin 'Game without version data: explains it and does not crash' $test 'Cyberpunk2077.exe' 1 'Unknown Game Version' $false
Test-Plugin 'Cyber Engine Tweaks installed, no mods here: stays off' $fake 'Cyberpunk2077.exe' 0 '' $true $false
Test-Plugin 'Cyber Engine Tweaks installed, mods here: stays off and explains it' $fake 'Cyberpunk2077.exe' 1 '' $true $true
Test-Plugin 'Two failed starts: safe mode, stays off and explains it' $fake 'Cyberpunk2077.exe' 1 '' $false $true 2

if ($failed) { throw "$failed checks failed" }
Write-Host 'All checks passed'
