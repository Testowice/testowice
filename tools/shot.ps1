# Test shot in the editor build (-game, 1600x900 window): tools/shot.ps1 -Out C:\path\x.png [-View "45,-40,90"] [-NoMini] [-Extra "-world_mode=car -world_drive=1,0.3"]
param([Parameter(Mandatory)][string]$Out, [string]$View = "", [switch]$NoMini, [string]$Extra = "")
$u = Split-Path $PSScriptRoot -Parent
$a = "`"$u\World.uproject`" -game -windowed -ResX=1600 -ResY=900 -nosound -unattended -world_shot=`"$Out`""
if ($View) { $a += " -world_view=$View" }
if ($NoMini) { $a += " -world_nomini" }
if ($Extra) { $a += " $Extra" }
$p = Start-Process "C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" -ArgumentList $a -PassThru
if (-not $p.WaitForExit(240000)) { $p.Kill(); "TIMEOUT" }
if (Test-Path $Out) { "shot $Out" } else { "NO SHOT" }
