# For CI, on Windows: hosts a game the way a player does, checks what closing it leaves behind, and hosts again.
#   tools\test_host_close.ps1 [-BuildDir build]
param([string]$BuildDir = 'build', [int]$Port = 7000)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)

function Fail($why) { Write-Host "FAIL: $why"; exit 1 }

function Expect-Gone($when) {
    if (Get-Process gorgo_server -ErrorAction SilentlyContinue) { Fail "$when, the server process is still running" }
    if (Get-NetUDPEndpoint -LocalPort $Port -ErrorAction SilentlyContinue) { Fail "$when, UDP port $Port is still taken" }
}

# 1 and 2: the launcher hosts, joins and closes, and at once does it all again.
foreach ($turn in 'first', 'second') {
    powershell -NoProfile -ExecutionPolicy Bypass -File tools\play.ps1 -Check -NoBuild -BuildDir $BuildDir -Port $Port
    if ($LASTEXITCODE -ne 0) { Fail "the $turn game did not come up" }
    # A server that was killed instead of asked to stop never gets to write this.
    $log = Join-Path ([IO.Path]::GetTempPath()) 'gorgo_server.log'
    if (-not (Select-String -Path $log -SimpleMatch 'shutting down' -Quiet)) { Fail "after the $turn game the server was killed, so friends were not told" }
    Expect-Gone "after the $turn game"
    Write-Host "OK: the $turn game closed cleanly"
}

# 3: the host closes the console window. Windows kills whatever has not finished when its handler returns, with a
# code other than 0. A second process does the closing, because it has to leave its own console to reach that one.
$server = Get-ChildItem "$BuildDir\game" -Recurse -Filter gorgo_server.exe | Select-Object -First 1
# Under conhost by name, so that it has a classic console window whatever this machine's default terminal is.
Start-Process -FilePath conhost.exe -ArgumentList "`"$($server.FullName)`" --port $Port"
Start-Sleep -Seconds 2
$p = Get-Process gorgo_server -ErrorAction SilentlyContinue
if (-not $p) { Fail 'the server for the window test did not start' }
$null = $p.Handle   # without this, ExitCode can come back empty
$seen = Join-Path ([IO.Path]::GetTempPath()) 'gorgo_window.txt'
$closer = @"
Add-Type -Namespace Gorgo -Name Win -MemberDefinition '[DllImport("kernel32.dll")] public static extern bool FreeConsole(); [DllImport("kernel32.dll")] public static extern bool AttachConsole(int pid); [DllImport("kernel32.dll")] public static extern System.IntPtr GetConsoleWindow(); [DllImport("user32.dll")] public static extern bool PostMessage(System.IntPtr w, uint m, System.IntPtr a, System.IntPtr b); [DllImport("user32.dll", CharSet = CharSet.Auto)] public static extern int GetClassName(System.IntPtr w, System.Text.StringBuilder s, int n);'
[void][Gorgo.Win]::FreeConsole()
if (-not [Gorgo.Win]::AttachConsole($($p.Id))) { exit 2 }
`$window = [Gorgo.Win]::GetConsoleWindow()
if (`$window -eq [IntPtr]::Zero) { exit 3 }
`$class = New-Object Text.StringBuilder 100
[void][Gorgo.Win]::GetClassName(`$window, `$class, 100)
Set-Content '$seen' "`$class"
if (-not [Gorgo.Win]::PostMessage(`$window, 0x10, [IntPtr]::Zero, [IntPtr]::Zero)) { exit 4 }
"@
$encoded = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($closer))
$c = Start-Process powershell -ArgumentList '-NoProfile', '-EncodedCommand', $encoded -PassThru -Wait -WindowStyle Hidden
Write-Host "server window: $(Get-Content $seen -ErrorAction SilentlyContinue)"
# Closing a console ends everything attached to it, the closer too, so only its own three failures mean anything.
if ($c.ExitCode -in 2, 3, 4) { Stop-Process -Id $p.Id -Force; Fail "could not close the server's window (step $($c.ExitCode))" }
if (-not $p.WaitForExit(10000)) { Stop-Process -Id $p.Id -Force; Fail 'closing the window did not end the server' }
if ($p.ExitCode -ne 0) { Fail ('closing the window cut the server off (exit code 0x{0:X8}) before it told anyone' -f $p.ExitCode) }
Expect-Gone 'after the window was closed'
Write-Host 'OK: closing the window ends the server cleanly'
