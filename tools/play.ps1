# One command to play on Windows: builds if needed, starts the server and one bridge, opens Godot at the menu.
#   tools\play.bat [-Pace quick|standard|long] [-Hades] [-FreshMaps] [-Argo] [-NoBuild] [-Debug]
#   -Debug (host only) writes where every Kleos point came from into kleos-logs\ after each match (docs/features/kleos-log.md)
#   tools\play.bat -Join IP[:PORT]        play on someone else's server (starts only the bridge and Godot)
# Godot 4.5 is taken from -Godot, $env:GODOT or your PATH, else downloaded once into %LOCALAPPDATA%\Gorgo.
param(
    [string]$Join,
    [ValidateSet('quick', 'standard', 'long')][string]$Pace,
    [switch]$Argo,
    [switch]$Hades,   # the trial underworld (docs/features/hades.md)
    [switch]$FreshMaps,   # a new surface map every match (docs/features/fresh-maps.md)
    [switch]$NoBuild,
    [string]$Godot = $env:GODOT,
    [int]$Port = 7000,
    [string]$BuildDir = 'build-win',
    [switch]$Check,   # for CI: join as the Spartan without a window, then exit
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$GodotArgs
)
# Godot turns the console to UTF-8 (code page 65001) and leaves it so, and the old Windows console then changes its
# font. Whatever happens below (a failed build, Ctrl+C), the finally at the end hands the terminal back as it was.
# -Debug is PowerShell's own switch on every script with parameters like these, so it cannot be declared above. It also
# turns on PowerShell's debug messages (which stop and ask on Windows PowerShell): we want only ours.
$debugLog = $PSBoundParameters.ContainsKey('Debug')
$DebugPreference = 'SilentlyContinue'
$consoleWas = $null
try { $consoleWas = @([Console]::OutputEncoding, [Console]::InputEncoding) } catch {}   # (no console: nothing to keep)
try {
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'   # Windows PowerShell downloads crawl with the progress bar on
$root = Split-Path -Parent $PSScriptRoot
$onWindows = $env:OS -eq 'Windows_NT'
$exe = if ($onWindows) { '.exe' } else { '' }
$temp = [IO.Path]::GetTempPath()
Set-Location $root

function Fail($why) { Write-Host $why -ForegroundColor Red; exit 1 }

function Find-CMake {
    $c = Get-Command cmake -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    # Visual Studio ships its own CMake without putting it on the PATH.
    if ($onWindows) {
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $vswhere) {
            $found = & $vswhere -latest -products * -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
            if ($found) { return $found }
        }
    }
    Fail "CMake not found. Install the C++ build tools once, then run this again:`n  winget install Microsoft.VisualStudio.2022.BuildTools --override `"--add Microsoft.VisualStudio.Workload.VCTools --includeRecommended --passive`""
}

function Find-Godot {
    if ($Godot) {
        $c = Get-Command $Godot -ErrorAction SilentlyContinue
        if (-not $c) { Fail "Godot not found at '$Godot'" }
        return $c.Source
    }
    $c = Get-Command godot -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    if (-not $onWindows) { Fail 'Godot 4.5 not found: set GODOT' }
    $dir = Join-Path $env:LOCALAPPDATA 'Gorgo\godot-4.5'
    $console = Join-Path $dir 'Godot_v4.5-stable_win64_console.exe'
    if (Test-Path $console) { return $console }
    $name = 'Godot_v4.5-stable_win64.exe.zip'
    $release = 'https://github.com/godotengine/godot-builds/releases/download/4.5-stable'
    Write-Host "Downloading Godot 4.5 (about 75 MB) from its official GitHub release into $dir ..."
    [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
    New-Item -ItemType Directory -Force $dir | Out-Null
    $zip = Join-Path $dir $name
    $sums = Join-Path $dir 'SHA512-SUMS.txt'
    Invoke-WebRequest "$release/$name" -OutFile $zip -UseBasicParsing
    Invoke-WebRequest "$release/SHA512-SUMS.txt" -OutFile $sums -UseBasicParsing
    $line = Select-String -Path $sums -SimpleMatch "  $name" | Select-Object -First 1
    if (-not $line -or ($line.Line -split '\s+')[0] -ne (Get-FileHash $zip -Algorithm SHA512).Hash) {
        Remove-Item $zip
        Fail 'The Godot download does not match its published checksum. Try again.'
    }
    Expand-Archive $zip $dir -Force
    Remove-Item $zip, $sums
    return $console
}

# Runs Godot to the end and returns its exit code. (Start-Process waits for the windowed build too.)
function Invoke-Godot($arguments) {
    $p = Start-Process -FilePath $script:godotPath -ArgumentList $arguments -WorkingDirectory $root -NoNewWindow -PassThru
    $null = $p.Handle   # without this, ExitCode can come back empty
    $p.WaitForExit()
    return $p.ExitCode
}

function Find-Built($name) {
    foreach ($sub in 'game/Release', 'game') {
        $path = Join-Path $root "$BuildDir/$sub/$name$exe"
        if (Test-Path $path) { return $path }
    }
    Fail "$name is not built yet: run without -NoBuild"
}

# Fail now, with the reason, rather than after a build.
$script:godotPath = Find-Godot

if (-not $NoBuild) {
    $cmake = Find-CMake
    & $cmake -S . -B $BuildDir -DCMAKE_BUILD_TYPE=Release | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "CMake could not set up the build. Are the Visual Studio C++ build tools installed?" }
    $targets = @('gorgo_client_bridge')
    if (-not $Join) { $targets += 'gorgo_server' }
    & $cmake --build $BuildDir --config Release --parallel --target $targets
    if ($LASTEXITCODE -ne 0) { Fail 'The build failed (see above).' }
}

# Godot caches the client's class names and assets. After a pull that cache is stale (scripts fail with "Parse error"),
# so import again whenever anything in client/ is newer than the last import. A fresh clone imports too.
$stamp = Join-Path $root 'client/.godot/gorgo_imported'
$stale = -not (Test-Path $stamp)
if (-not $stale) {
    $last = (Get-Item $stamp).LastWriteTimeUtc
    $stale = [bool](Get-ChildItem (Join-Path $root 'client') -Recurse |
        Where-Object { $_.FullName -notmatch '[\\/]\.godot([\\/]|$)' -and $_.LastWriteTimeUtc -gt $last } |
        Select-Object -First 1)
}
if ($stale) {
    Write-Host 'importing the Godot project (first run, or the client has changed)...'
    if ((Invoke-Godot @('--headless', '--path', 'client', '--import')) -ne 0) { Fail 'Godot could not import the project (see above).' }
    Set-Content $stamp 'imported'
}

$started = @()
# Making this file asks our server to say goodbye and exit. It is named relative to $root: a path through a user
# folder with letters outside the Windows code page would not reach the server whole.
$stopFile = "$BuildDir/gorgo_stop_$Port"
# Runs a program in the background, and says why if it dies at once.
function Start-Part($name, $path, $arguments) {
    $log = Join-Path $temp "gorgo_$name.log"
    $p = Start-Process -FilePath $path -ArgumentList $arguments -WorkingDirectory $root -NoNewWindow -PassThru `
        -RedirectStandardOutput $log -RedirectStandardError "$log.err"
    $script:started += $p
    Start-Sleep -Milliseconds 500
    if ($p.HasExited) {
        Get-Content $log, "$log.err" -Tail 20
        Fail "the $name did not start"
    }
    Write-Host "$name pid $($p.Id) (log: $log)"
}

# For the host: the line a friend on the same home network types. Only home-network addresses are shown.
function Show-JoinLine {
    try {
        $mine = @(Get-NetIPConfiguration | Where-Object { $_.IPv4DefaultGateway } | ForEach-Object { $_.IPv4Address.IPAddress } |
            Where-Object { $_ -match '^(10\.|192\.168\.|172\.(1[6-9]|2[0-9]|3[01])\.)' })
    } catch { return }
    if ($mine.Count -eq 0) { return }
    $at = if ($Port -eq 7000) { '' } else { ":$Port" }
    $script:hostAt = @($mine | ForEach-Object { "$_$at" }) -join ','   # the menu shows these above the choice of side
    Write-Host ''
    Write-Host 'Friends on the same home network can join with:' -ForegroundColor Cyan
    foreach ($ip in $mine) { Write-Host "    .\tools\play.bat -Join $ip$at" -ForegroundColor Cyan }
    Write-Host 'If Windows asks whether to let gorgo_server through the firewall, allow it on Private networks only.'
    Write-Host ''
}

$code = 1
$hostAt = ''
$hosting = $null
$logDir = $null
try {
    if ($Join) {
        $server = if ($Join.Contains(':')) { $Join } else { "${Join}:$Port" }
    } else {
        $serverArgs = @('--port', "$Port")
        if ($Pace) { $serverArgs += @('--pace', $Pace) }
        if ($Argo) { $serverArgs += '--pocket-demo' }
        if ($Hades) { $serverArgs += '--hades' }
        if ($FreshMaps) { $serverArgs += '--fresh-maps' }
        if ($debugLog) {
            $serverArgs += @('--kleos-log', 'kleos-logs')   # (relative to $root, like the stop file below)
            $logDir = Join-Path $root 'kleos-logs'
            $logsBefore = @(Get-ChildItem $logDir -Filter 'kleos_*' -ErrorAction SilentlyContinue | ForEach-Object Name)
            Write-Host "Debug: Kleos logs go into $logDir" -ForegroundColor Cyan
        }
        $serverArgs += @('--stop-file', "`"$stopFile`"")
        Start-Part 'server' (Find-Built 'gorgo_server') $serverArgs
        $hosting = $script:started[-1]
        $server = "127.0.0.1:$Port"
        if ($onWindows) { Show-JoinLine }
    }
    Start-Part 'bridge' (Find-Built 'gorgo_client_bridge') @('--server', $server)
    if ($Check) {
        $code = Invoke-Godot @('--headless', '--path', 'client', '-s', 'res://tests/smoke_join.gd')
    } else {
        $run = @('--path', 'client', '--')
        if ($Join) { $run += "--join=$server" } else { $run += @("--hosting=$hostAt", "--host-port=$Port") }
        if ($Argo) { $run += '--view=pocket' }
        if ($logDir) { $run += "`"--kleos-logs=$($logDir -replace '\\', '/')`"" }
        if ($GodotArgs) { $run += $GodotArgs }
        $code = Invoke-Godot $run
    }
} finally {
    # Let the server tell the friends on it that the host closed the game, before anything is killed.
    if ($hosting -and -not $hosting.HasExited) {
        Set-Content $stopFile 'stop'
        $null = $hosting.WaitForExit(3000)
    }
    foreach ($p in $started) { if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force } }
    if ($logDir) {
        $new = @(Get-ChildItem $logDir -Filter 'kleos_*' -ErrorAction SilentlyContinue | Where-Object { $logsBefore -notcontains $_.Name })
        if ($new.Count) { Write-Host 'Kleos logs saved:' -ForegroundColor Cyan; $new | ForEach-Object { Write-Host "    $($_.FullName)" } }
        else { Write-Host 'No Kleos log: nothing was earned in a match.' }
    }
}
exit $code
} finally {
    if ($consoleWas) {
        try { [Console]::OutputEncoding = $consoleWas[0]; [Console]::InputEncoding = $consoleWas[1] } catch {}
    }
}
