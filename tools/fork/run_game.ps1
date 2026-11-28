# Launch the rebuilt game the way it has to be launched on Windows, and bring
# its window to the foreground.
#
#   powershell -File tools\fork\run_game.ps1 [-WaitSeconds 25]
#
# The game must start with the installation folder as its working directory,
# and through Explorer rather than a restricted shell (see docs/fork-notes.md:
# the CD gate needs UAC registry virtualization). A wrapper .cmd in %TEMP%
# records the exit code in %TEMP%\lr2-exit.txt when the game ends; the
# unfinished-function guard writes %TEMP%\lr2-unfinished.log. Both are cleared
# here first. Prints the process id.
param([int]$WaitSeconds = 25)

$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$exe = Join-Path $root 'build\msvc\LEGO Racers 2.exe'
$user = Get-Content (Join-Path $root 'reccmp-user.yml') -Raw
if ($user -notmatch 'path:\s*"([^"]+)"') { throw 'reccmp-user.yml has no original path; run tools/setup.py' }
$install = Split-Path -Parent ($Matches[1] -replace '\\\\', '\')

$exitFile = Join-Path $env:TEMP 'lr2-exit.txt'
$logFile = Join-Path $env:TEMP 'lr2-unfinished.log'
Remove-Item $exitFile, $logFile -ErrorAction SilentlyContinue
$wrapper = Join-Path $env:TEMP 'lr2-run.cmd'
Set-Content $wrapper "@echo off`r`ncd /d `"$install`"`r`nstart /wait `"`" `"$exe`"`r`necho %errorlevel% > `"$exitFile`"" -Encoding ascii
explorer.exe $wrapper
Start-Sleep -Seconds $WaitSeconds

Add-Type @'
using System; using System.Runtime.InteropServices;
public class Lr2Window {
	[DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
	[DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
	[DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
}
'@
$game = Get-Process 'LEGO Racers 2' -ErrorAction SilentlyContinue | Where-Object { $_.Path -eq $exe } | Select-Object -First 1
if (-not $game) { 'not running'; exit 1 }
[void][Lr2Window]::ShowWindow($game.MainWindowHandle, 9)
[void][Lr2Window]::SetForegroundWindow($game.MainWindowHandle)
Start-Sleep -Seconds 6
"pid=$($game.Id) foreground=$([Lr2Window]::GetForegroundWindow() -eq $game.MainWindowHandle)"
