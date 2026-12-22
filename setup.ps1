# Installs what ./film needs. Safe to run again: it skips anything already there.
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = $PSScriptRoot
$venv = Join-Path $root 'studio\.voice-env'
$cache = Join-Path $root 'studio\.voice-cache'
$packages = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'

function Stop-Setup($text) { Write-Host "`nSTOPPED: $text" -ForegroundColor Yellow; exit 1 }
function Test-Tool($name) {
    if (Get-Command $name -ErrorAction SilentlyContinue) { return $true }
    return [bool](Get-ChildItem $packages -Recurse -Depth 4 -Filter "$name.exe" -ErrorAction SilentlyContinue | Select-Object -First 1)
}
function Install-Tool($name, $id, $what) {
    if (Test-Tool $name) { Write-Host "  [ok]   $what"; return }
    if (-not (Get-Command winget -ErrorAction SilentlyContinue)) { Stop-Setup "winget is missing. Install 'App Installer' from the Microsoft Store, then run setup again." }
    Write-Host "  Installing $what ..."
    winget install --id $id -e --accept-package-agreements --accept-source-agreements --disable-interactivity | Out-Null
    if (-not (Test-Tool $name)) { Stop-Setup "$what did not install. Try: winget install $id" }
    Write-Host "  [ok]   $what"
}
function Find-Python {
    foreach ($v in '3.12', '3.11') {
        try { $p = & py "-$v" -c "import sys; print(sys.executable)" 2>$null; if ($LASTEXITCODE -eq 0 -and $p) { return $p } } catch {}
    }
    try { $p = & python -c "import sys; print(sys.executable if (3,11) <= sys.version_info[:2] <= (3,12) else '')" 2>$null; if ($p) { return $p } } catch {}
    return $null
}
function Get-Model($name, $url, $sha) {
    $file = Join-Path $cache $name
    if ((Test-Path $file) -and (Get-FileHash $file).Hash -eq $sha) { Write-Host "  [ok]   voice file $name"; return }
    Write-Host "  Downloading $name ..."
    Invoke-WebRequest $url -OutFile "$file.part" -UseBasicParsing
    if ((Get-FileHash "$file.part").Hash -ne $sha) { Remove-Item "$file.part"; Stop-Setup "$name did not download correctly. Run setup again." }
    Move-Item "$file.part" $file -Force
    Write-Host "  [ok]   voice file $name"
}

Write-Host 'Setting up. The first run downloads up to about 1 GB.'
Install-Tool 'ffmpeg' 'Gyan.FFmpeg' 'FFmpeg'
Install-Tool 'clang++' 'MartinStorsjo.LLVM-MinGW.UCRT' 'C++ compiler'

if (-not (Test-Path "$venv\Scripts\python.exe")) {
    $python = Find-Python
    if (-not $python) {
        Write-Host '  Installing Python 3.12 ...'
        winget install --id Python.Python.3.12 -e --scope user --accept-package-agreements --accept-source-agreements --disable-interactivity | Out-Null
        $python = Join-Path $env:LOCALAPPDATA 'Programs\Python\Python312\python.exe'
        if (-not (Test-Path $python)) { Stop-Setup 'Python did not install. Get Python 3.12 from python.org, then run setup again.' }
    }
    & $python -m venv $venv
    if ($LASTEXITCODE) { Stop-Setup 'Could not create the Python environment.' }
}
& "$venv\Scripts\python.exe" -c "import sys; sys.exit(sys.version_info[:2] not in ((3,11),(3,12)))"
if ($LASTEXITCODE) {
    # An environment made with another Python: the pinned versions do not fit it, so leave it alone if it already works.
    & "$venv\Scripts\python.exe" -c "import importlib.util as u, sys; sys.exit(not all(u.find_spec(m) for m in ('kokoro_onnx','faster_whisper','soundfile','scipy')))"
    if ($LASTEXITCODE) { Stop-Setup 'The folder studio\.voice-env was made with another Python version. Rename it, then run setup again.' }
} else {
    Write-Host '  Installing Python packages ...'
    & "$venv\Scripts\python.exe" -m pip install -q --disable-pip-version-check -r (Join-Path $root 'requirements.txt')
    if ($LASTEXITCODE) { Stop-Setup 'Python packages did not install. Check your internet connection and run setup again.' }
}
Write-Host '  [ok]   Python packages'

New-Item -ItemType Directory -Force $cache | Out-Null
$base = 'https://github.com/thewh1teagle/kokoro-onnx/releases/download/model-files-v1.0'
Get-Model 'kokoro.onnx' "$base/kokoro-v1.0.int8.onnx" '6e742170d309016e5891a994e1ce1559c702a2ccd0075e67ef7157974f6406cb'
Get-Model 'voices.bin' "$base/voices-v1.0.bin" 'bca610b8308e8d99f32e6fe4197e7ec01679264efed0cac9140fe9c29f1fbf7d'

Write-Host ''
& (Join-Path $root 'film.cmd') doctor
exit $LASTEXITCODE
