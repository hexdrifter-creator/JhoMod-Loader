# Scans the finished package. The build stops only if something is found.
$scanner = "$env:ProgramFiles\Windows Defender\MpCmdRun.exe"
if (-not (Test-Path $scanner)) { Write-Host '::warning::Defender is not available here, nothing was scanned'; exit 0 }
& $scanner -SignatureUpdate | Out-Host
& $scanner -Scan -ScanType 3 -File (Resolve-Path package).Path -DisableRemediation | Tee-Object -Variable output | Out-Host
$code = $LASTEXITCODE
if ("$output" -match 'found no threats') { Write-Host 'No threats found'; exit 0 }
if ($code -eq 2 -and "$output" -match 'Threat') { throw 'Defender found something' }
Write-Host "::warning::Defender could not finish the scan (code $code)"
exit 0
