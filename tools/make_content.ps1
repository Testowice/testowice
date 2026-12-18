# Runs tools/make_content.py in a hidden UE 5.9 commandlet (below-normal priority). Log: Saved/make_content.log
param([string]$Script = "make_content.py")
$u = Split-Path $PSScriptRoot -Parent
$log = "$u\Saved\make_content.log"
New-Item -ItemType Directory -Force "$u\Saved" | Out-Null
$p = Start-Process "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" -ArgumentList "`"$u\World.uproject`" -run=pythonscript -script=`"$u\tools\$Script`" -unattended -nosplash -AllowCommandletRendering -abslog=`"$log`"" -PassThru -WindowStyle Hidden
try { $p.PriorityClass = 'BelowNormal' } catch {}
$p.WaitForExit()
Select-String -Path $log -Pattern 'WORLDCONTENT|Error:' | Select-Object -Last 20 | ForEach-Object { $_.Line }
