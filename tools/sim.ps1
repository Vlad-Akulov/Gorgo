# Plays AI-against-AI matches on every core of this PC, then draws what happened (docs/features/mass-sim.md).
#   tools\sim.bat                      until you press Ctrl+C
#   tools\sim.bat -Matches 200         that many
#   tools\sim.bat -Minutes 30          for that long
#   tools\sim.bat -Jobs 4              leave cores free for other things
#   -Pace quick|standard|long  -FreshMaps  -Seed N  -NoMatchLogs (graphs and totals only)  -AllEvents (every shot and hit too)
param(
    [int]$Matches,
    [double]$Minutes,
    [int]$Jobs,
    [long]$Seed,
    [ValidateSet('quick', 'standard', 'long')][string]$Pace,
    [switch]$FreshMaps,
    [switch]$NoMatchLogs,
    [switch]$AllEvents,
    [switch]$NoBuild,
    [string]$BuildDir = 'build-win'
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$onWindows = $env:OS -eq 'Windows_NT'
$exe = if ($onWindows) { '.exe' } else { '' }
Set-Location $root

function Fail($why) { Write-Host $why -ForegroundColor Red; exit 1 }

if (-not $NoBuild) {
    $cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
    if (-not $cmake -and $onWindows) {   # Visual Studio ships its own CMake without putting it on the PATH.
        $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
        if (Test-Path $vswhere) {
            $cmake = & $vswhere -latest -products * -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1
        }
    }
    if (-not $cmake) { Fail 'CMake not found. Run tools\play.bat once: it says how to install the build tools.' }
    & $cmake -S . -B $BuildDir -DCMAKE_BUILD_TYPE=Release | Out-Null
    if ($LASTEXITCODE -ne 0) { Fail "CMake could not set up the build. Are the Visual Studio C++ build tools installed?" }
    & $cmake --build $BuildDir --config Release --parallel --target gorgo_sim
    if ($LASTEXITCODE -ne 0) { Fail 'The build failed (see above).' }
}

$sim = 'game/Release', 'game' | ForEach-Object { Join-Path $root "$BuildDir/$_/gorgo_sim$exe" } | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $sim) { Fail 'gorgo_sim is not built yet: run without -NoBuild' }

$run = @()
if ($Matches) { $run += @('--matches', "$Matches") }
if ($Minutes) { $run += @('--minutes', "$Minutes") }
if ($Jobs) { $run += @('--jobs', "$Jobs") }
if ($PSBoundParameters.ContainsKey('Seed')) { $run += @('--seed', "$Seed") }
if ($Pace) { $run += @('--pace', $Pace) }
if ($FreshMaps) { $run += '--fresh-maps' }
if ($NoMatchLogs) { $run += '--no-match-logs' }
if ($AllEvents) { $run += '--all-events' }
& $sim @run
exit $LASTEXITCODE
