# One-click setup for the Fallout Tactics static recompilation.
# Run it by double-clicking Setup.cmd in the repo folder; the README's "Step by
# step" is the same thing by hand, command for command. The shape is Red
# Alert 2's tools\setup.ps1.
#
# It puts the game in game\ (copied from your GOG install, or unpacked from the
# GOG installer with innoextract), analyses BOS.exe, builds the function
# catalog, lifts it to C, builds the 32-bit host and leaves a shortcut. Each
# step is skipped when its output already exists (-Force redoes them).
# -Game (or -GameDir) takes the install folder or the installer; -Yes answers
# yes to every install question. Everything it does goes to setup.log. Under
# recomp-launcher (RECOMP_LAUNCHER=1) it never waits for Enter, and exit code 0
# means the shortcut is there.
#
# The toolkit is ..\tools (PCRECOMP overrides it), on pcrecomp main.
param([switch]$Force, [switch]$Yes, [Alias('GameDir')][string]$Game = "")

$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Toolkit = if ($env:PCRECOMP) { $env:PCRECOMP } else { Join-Path (Split-Path -Parent $Root) 'tools' }
$env:PCRECOMP = $Toolkit   # run_lift.py reads it too
$T = Join-Path $Toolkit 'tools'
$Log = Join-Path $Root 'setup.log'
Set-Location $Root
$Steps = 7
# A log line that cannot be written (the log open in another program) is
# not a reason to stop the setup.
function Log($t) { try { Add-Content -Path $Log -Value $t -Encoding UTF8 -ErrorAction Stop } catch {} }
Log "==== setup $(Get-Date -Format s)"

function Say($t, $c = 'Gray') { Write-Host $t -ForegroundColor $c; Log $t }
function Step($n, $t) { Write-Host ""; Say "[$n/$Steps] $t" 'Cyan' }
function Pause-End { if (-not $Yes -and $env:RECOMP_LAUNCHER -ne '1') { Read-Host "Press Enter to close" | Out-Null } }
function Fail($t) {
  Say "" ; Say "Setup stopped: $t" 'Red'
  Say "The details are in $Log. Fix that and run Setup.cmd again; finished steps are skipped." 'Yellow'
  Pause-End; exit 1
}
trap { Fail "$_" }
function Ask($q) { if ($Yes) { Say "$q yes"; return $true }; $a = Read-Host "$q [Y/n]"; return -not ($a -match '^[nN]') }   # Enter = yes
function Refresh-Path {
  $env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('Path', 'User')
}
# Run a program with its output in the log. Windows PowerShell turns a native
# program's stderr into errors, so 'Stop' is off while it runs.
function Exec([string[]]$cmd) {
  $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
  $rest = @($cmd | Select-Object -Skip 1)   # @(): a one-element slice would splat as characters
  & $cmd[0] @rest 2>&1 | ForEach-Object { Log "$_" }
  $code = $LASTEXITCODE
  $ErrorActionPreference = $old
  return $code
}
function Run($what, [string[]]$cmd) {
  Say "  $what..."
  $code = Exec $cmd
  if ($code -ne 0) { Fail "$what failed (exit code $code)." }
}
function Winget-Install($id) {
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    Fail "winget is missing. Install 'App Installer' from the Microsoft Store, then run Setup.cmd again."
  }
  Exec @('winget', 'install', '-e', '--id', $id, '--accept-package-agreements', '--accept-source-agreements') | Out-Null
  Refresh-Path
}

if ($env:RECOMP_LAUNCHER -ne '1') { Clear-Host }
Say "Fallout Tactics - static recompilation setup" 'White'
Say "You need your copy of Fallout Tactics from GOG (installed, or its installer) and about 4 GB free."
Say "The function catalog, the lift and the build take about 20 minutes, once."

# ---------------------------------------------------------------- tools
Step 1 "Checking the tools the pipeline needs"
# A Python that answers "Python 3.x". The Store's placeholder "python" (the
# one that opens the Store) answers nothing, so asking is the reliable test.
function Find-Python {
  # The per-user install winget makes, before PATH has it.
  $user = @(Get-ChildItem "$env:LOCALAPPDATA\Programs\Python\Python3*\python.exe" -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | ForEach-Object { ,@($_.FullName) })
  foreach ($c in (@(@('py', '-3'), @('python'), @('python3')) + $user)) {
    if (-not (Get-Command $c[0] -ErrorAction SilentlyContinue)) { continue }
    $old = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    $rest = @($c | Select-Object -Skip 1)
    $v = (& $c[0] @rest --version 2>&1 | Out-String).Trim()
    $ErrorActionPreference = $old
    if ($v -match '^Python 3\.(\d+)' -and [int]$Matches[1] -ge 10) { return ,$c }
  }
  return $null
}
$pyargs = Find-Python
if (-not $pyargs) {
  Say "  Python 3.10 or newer is not installed."
  if (-not (Ask "  Install Python 3.12 now (winget, for your user only, about 30 MB)?")) { Fail "Python 3 is required." }
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) {
    Fail "winget is missing. Install 'App Installer' from the Microsoft Store, or install Python yourself."
  }
  Exec @('winget', 'install', '-e', '--id', 'Python.Python.3.12', '--scope', 'user', '--accept-package-agreements', '--accept-source-agreements') | Out-Null
  Refresh-Path
  $pyargs = Find-Python
  if (-not $pyargs) { Fail "Python installed, but Windows has not picked it up yet: close this window and run Setup.cmd again." }
}
Say "  Python: $($pyargs -join ' ')"

if ((Exec ($pyargs + @('-c', 'import pefile, capstone'))) -ne 0) {
  Say "  The Python packages pefile and capstone are missing (about 15 MB)."
  if (-not (Ask "  Install them now (pip, for your user only)?")) { Fail "pefile and capstone are required." }
  Run "Installing pefile and capstone" ($pyargs + @('-m', 'pip', 'install', '--user', 'pefile', 'capstone'))
}

if (-not (Test-Path (Join-Path $T 'lift\lift32.py'))) {
  Say "  The pcrecomp toolkit is not beside this folder ($Toolkit)."
  if (-not (Get-Command git -ErrorAction SilentlyContinue)) {
    if (-not (Ask "  git is needed to fetch it. Install Git for Windows now (winget, about 60 MB)?")) { Fail "git is needed to fetch pcrecomp." }
    Winget-Install 'Git.Git'
    if (-not (Get-Command git -ErrorAction SilentlyContinue)) { Fail "Git did not install. Install Git for Windows yourself." }
  }
  if (-not (Ask "  Download it now (git, about 20 MB)?")) { Fail "pcrecomp is required at $Toolkit." }
  Run "Cloning pcrecomp" @('git', 'clone', '--depth', '1', 'https://github.com/sp00nznet/pcrecomp', $Toolkit)
}
if (-not (Test-Path (Join-Path $Toolkit 'runtime\native32\native32.c'))) {
  Fail "your pcrecomp at $Toolkit predates runtime\native32. Update it: git -C `"$Toolkit`" pull"
}
Say "  pcrecomp: $Toolkit"

# Visual Studio 2022 or its Build Tools, with the C++ x86 compiler; CMake and
# Ninja ship inside that workload, so build.cmd needs nothing else.
function Find-VS {
  foreach ($p in @("${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe",
                   "$env:ProgramFiles\Microsoft Visual Studio\Installer\vswhere.exe")) {
    if (Test-Path $p) {
      $vs = & $p -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
      if ($vs) { return $vs }
    }
  }
  return $null
}
if (-not (Find-VS)) {
  Say "  Visual Studio 2022 with the C++ tools is not installed. The recompiled game is C, and this is the compiler."
  if (-not (Ask "  Install the Visual Studio 2022 Build Tools with the C++ workload now (winget, about 3 GB)?")) { Fail "a C compiler (Visual Studio 2022 C++) is required." }
  if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Fail "winget is missing. Install Visual Studio 2022 Build Tools with 'Desktop development with C++' yourself." }
  Exec @('winget', 'install', '-e', '--id', 'Microsoft.VisualStudio.2022.BuildTools', '--accept-package-agreements', '--accept-source-agreements',
         '--override', '--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended') | Out-Null
  if (-not (Find-VS)) { Fail "the Build Tools did not install. Install Visual Studio 2022 with 'Desktop development with C++' yourself." }
}
Say "  Visual Studio: $(Find-VS)"

# ---------------------------------------------------------------- the game
Step 2 "Putting your copy of Fallout Tactics in game\"
function Is-Install([string]$d) { return ($d -and (Test-Path (Join-Path $d 'BOS.exe')) -and (Test-Path (Join-Path $d 'core'))) }
function Is-Installer([string]$f) { return ($f -and (Test-Path $f -PathType Leaf) -and ((Split-Path -Leaf $f) -like 'setup_fallout_tactics*.exe')) }
# GOG Galaxy and the offline installer both record the folder under GOG.com\Games\3.
function Find-Gog {
  foreach ($k in 'HKLM:\SOFTWARE\WOW6432Node\GOG.com\Games\3', 'HKLM:\SOFTWARE\GOG.com\Games\3') {
    try { $p = (Get-ItemProperty $k -ErrorAction Stop).path; if (Is-Install $p) { return $p } } catch {}
  }
  foreach ($p in 'C:\GOG Games\Fallout Tactics', 'C:\Program Files (x86)\GOG Galaxy\Games\Fallout Tactics') {
    if (Is-Install $p) { return $p }
  }
  return ""
}
# The installer beside this folder or in Downloads.
function Find-Installer {
  foreach ($d in @($Root, (Split-Path -Parent $Root), (Join-Path $env:USERPROFILE 'Downloads'))) {
    $f = Get-ChildItem -Path $d -Filter 'setup_fallout_tactics*.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($f) { return $f.FullName }
  }
  return ""
}

if ((Is-Install 'game') -and -not $Force) {
  Say "  Already in game\ (skipping)."
} else {
  $Game = $Game.Trim('"', ' ')
  # A folder holding the installer (as recomp-launcher passes it) means the installer.
  if ($Game -and -not (Is-Install $Game) -and (Test-Path $Game -PathType Container)) {
    $f = Get-ChildItem -Path $Game -Filter 'setup_fallout_tactics*.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($f) { $Game = $f.FullName }
  }
  if (-not ((Is-Install $Game) -or (Is-Installer $Game))) {
    $Game = Find-Gog
    if ($Game) { Say "  Found your GOG install: $Game" }
    else {
      $Game = Find-Installer
      if ($Game) { Say "  Found the GOG installer: $Game" }
    }
  }
  if (-not ((Is-Install $Game) -or (Is-Installer $Game)) -and $Yes) { Fail "Fallout Tactics wasn't found. Give its install folder or the GOG installer with -Game." }
  while (-not ((Is-Install $Game) -or (Is-Installer $Game))) {
    $Game = (Read-Host "  Paste the folder Fallout Tactics is installed in (the one with BOS.exe), or the path of setup_fallout_tactics_*.exe").Trim('"', ' ')
    if (-not ((Is-Install $Game) -or (Is-Installer $Game))) { Say "  That is neither a folder with BOS.exe nor the GOG installer." 'Yellow' }
  }
  if (Is-Install $Game) {
    Say "  Copying $Game (about 1.8 GB)..."
    $code = Exec @('robocopy', $Game, (Join-Path $Root 'game'), '/E', '/NFL', '/NDL', '/NJH', '/NP')
    if ($code -ge 8) { Fail "copying the game failed (robocopy exit code $code)." }   # robocopy: <8 is success
  } else {
    # The installer is unpacked, not run: nothing is installed on this PC.
    if (-not (Get-Command innoextract -ErrorAction SilentlyContinue)) {
      Say "  innoextract unpacks the GOG installer without running it, and is not installed."
      if (-not (Ask "  Install innoextract now (winget, about 2 MB)?")) { Fail "innoextract is needed to unpack the installer (or install the game and point Setup.cmd at it)." }
      Winget-Install 'dscharrer.innoextract'
      if (-not (Get-Command innoextract -ErrorAction SilentlyContinue)) { Fail "innoextract installed, but Windows has not picked it up yet: close this window and run Setup.cmd again." }
    }
    $unpacked = Join-Path $Root 'unpacked'
    Run "Unpacking the installer (about 1.8 GB)" @('innoextract', '-e', '-q', '-d', $unpacked, $Game)
    $code = Exec @('robocopy', (Join-Path $unpacked 'app'), (Join-Path $Root 'game'), '/E', '/MOVE', '/NFL', '/NDL', '/NJH', '/NP')
    if ($code -ge 8) { Fail "moving the unpacked game failed (robocopy exit code $code)." }
    Remove-Item -Recurse -Force $unpacked -ErrorAction SilentlyContinue
  }
  if (-not (Is-Install 'game')) { Fail "game\ has no BOS.exe and core\ after copying." }
}

# ---------------------------------------------------------------- the pipeline
New-Item -ItemType Directory -Force work | Out-Null
Step 3 "Analysing BOS.exe (seconds)"
if ((Test-Path 'work\rtti_seeds.json') -and -not $Force) { Say "  Already done (skipping)." }
else {
  Run "Headers and imports" ($pyargs + @("$T\pe\pe_analyze.py", 'game\BOS.exe', '--json', 'work\pe_analysis.json'))
  Run "C++ classes from RTTI" ($pyargs + @("$T\cpp\rtti.py", 'game\BOS.exe', '-o', 'work\rtti.json', '--seeds', 'work\rtti_seeds.json'))
}

Step 4 "Finding every function (about 3 minutes, once)"
if ((Test-Path 'work\functions.json') -and -not $Force) { Say "  Already done (skipping)." }
else {
  Run "Disassembling" ($pyargs + @("$T\disasm\disasm32.py", 'game\BOS.exe', '-o', 'work\functions.json', '--seed-functions', 'work\rtti_seeds.json'))
}

Step 5 "Lifting to C (a minute or two)"
if ((Test-Path 'src\recomp\gen\recomp_dispatch.c') -and -not $Force) { Say "  Already done (skipping)." }
else {
  Run "Lifting" ($pyargs + @('run_lift.py', '--all'))
}

Step 6 "Building build\ft.exe (about 10 minutes)"
if ((Test-Path 'build\ft.exe') -and -not $Force) { Say "  Already done (skipping)." }
else {
  $env:CMAKE_ARGS = "-DPCRECOMP=$($Toolkit -replace '\\', '/')"
  Run "Compiling" @('cmd', '/d', '/c', "`"$Root\build.cmd`"")
}

# ---------------------------------------------------------------- shortcut
Step 7 "Making the shortcut"
$lnk = Join-Path $Root 'Fallout Tactics (recomp).cmd'
Set-Content -Path $lnk -Encoding ASCII -Value @(
  '@echo off',
  'rem Plays the recompiled game in its own window: settings F10, scaling F12, fullscreen F11.',
  'rem -window -dx3: the virtual display is DirectX 3 for now (docs\host.md).',
  'cd /d "%~dp0"',
  'start "" build\ft.exe --run -- -window -dx3')
Say "  $lnk"

Write-Host ""
Say "Done. Double-click 'Fallout Tactics (recomp).cmd' to play." 'Green'
Say "F10 opens the settings (scaling, fullscreen); F12 cycles the scaling."
if (-not (Test-Path $lnk)) { Fail "the shortcut was not made." }
Pause-End
exit 0
