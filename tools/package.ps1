# Packages the game: tools/package.ps1 -Ver v1 [-Config Development|Shipping] -> WORLD\buildy\<Ver>\Windows\World.exe, log buildy\<Ver>_package.log
# Another project's UnrealBuildTool blocks ours ("ConflictingInstance"): then wait 60 s and retry (up to 30 tries).
param([Parameter(Mandatory)][string]$Ver, [string]$Config = "Development")
$u = Split-Path $PSScriptRoot -Parent
$out = Join-Path (Split-Path $u -Parent) "buildy\$Ver"
if (Test-Path $out) { "STOP: $out already exists (never overwritten)"; exit 1 }
$log = Join-Path (Split-Path $u -Parent) "buildy\${Ver}_package.log"
for ($i = 0; $i -lt 30; $i++) {
  & "C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$u\World.uproject" -platform=Win64 "-clientconfig=$Config" -build -cook -stage -pak -archive "-archivedirectory=$out" -nop4 -utf8output -unattended *> $log
  if (-not (Select-String -Path $log -Pattern "ConflictingInstance" -Quiet)) { break }
  "UBT busy (other project), waiting 60 s"; Start-Sleep 60
}
Select-String -Path $log -Pattern "BUILD SUCCESSFUL|BUILD FAILED|Error:" | Select-Object -Last 8 | ForEach-Object { $_.Line }
# v2.9.3 (author "build testowice.exe"): the launcher players click is Testowice.exe (the bootstrap finds World\Binaries by itself)
if (Test-Path "$out\Windows\World.exe") { Rename-Item "$out\Windows\World.exe" "Testowice.exe" }
if (Test-Path "$out\Windows\Testowice.exe") { "OK $out\Windows\Testowice.exe" } else { "NO EXE" }
