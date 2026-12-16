# Launches The Sleeping Isle in a window at a story step, waits, saves a screenshot, closes it.
#   powershell -File Tools\PlayTest.ps1 -Step M8b -Seconds 60
param([string]$Step = "P1", [int]$Seconds = 60, [string]$Extra = "")
$ErrorActionPreference = "Stop"
$proj = Join-Path $PSScriptRoot "..\PCGCabin.uproject"
$editor = "C:\Program Files\Epic Games\UE_5.6\Engine\Binaries\Win64\UnrealEditor.exe"
$outDir = Join-Path $PSScriptRoot "..\Saved\Screenshots\PlayTest"
New-Item -ItemType Directory -Force $outDir | Out-Null

$p = Start-Process -FilePath $editor -ArgumentList "`"$proj`"", "/Game/Maps/Island_Main", "-game", "-windowed", "-ResX=1600", "-ResY=900", "-IslandStep=$Step", "-nop4", "-log=PlayTest_$Step.log", $Extra -PassThru
Start-Sleep -Seconds $Seconds

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System; using System.Runtime.InteropServices;
public class Win { [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  public struct RECT { public int L, T, R, B; } }
"@
$p.Refresh()
$h = $p.MainWindowHandle
[Win]::SetForegroundWindow($h) | Out-Null
Start-Sleep -Milliseconds 800
$r = New-Object Win+RECT
[Win]::GetWindowRect($h, [ref]$r) | Out-Null
$w = $r.R - $r.L; $hgt = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap $w, $hgt
$g = [System.Drawing.Graphics]::FromImage($bmp)
# PrintWindow renders the game window even when another window covers it
$dc = $g.GetHdc(); [Win]::PrintWindow($h, $dc, 2) | Out-Null; $g.ReleaseHdc($dc)
$file = Join-Path $outDir "$Step.png"
$bmp.Save($file, [System.Drawing.Imaging.ImageFormat]::Png)
Stop-Process -Id $p.Id -Force
Write-Output "Saved $file"
