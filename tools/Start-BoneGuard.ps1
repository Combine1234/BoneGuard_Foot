param(
    [int]$Port = 8765,
    [switch]$NoBrowser
)

$ErrorActionPreference = 'Stop'

$repoRoot = Split-Path -Parent $PSScriptRoot
$webRoot = Join-Path $repoRoot 'web'
$htmlName = 'BoneGuard-Sensor-Simulator.html'
$htmlPath = Join-Path $webRoot $htmlName

if (-not (Test-Path -LiteralPath $htmlPath)) {
    throw "BoneGuard HTML was not found at $htmlPath"
}

$pythonCommand = Get-Command python -ErrorAction SilentlyContinue
$pythonCandidates = @(
    $(if ($pythonCommand) { $pythonCommand.Source }),
    "$env:LOCALAPPDATA\Programs\Python\Python311\python.exe",
    "$env:LOCALAPPDATA\Programs\Python\Python312\python.exe",
    "$env:LOCALAPPDATA\Programs\Python\Python313\python.exe"
) | Where-Object { $_ -and (Test-Path -LiteralPath $_) }

$python = $pythonCandidates | Select-Object -First 1
if (-not $python) {
    throw 'Python 3 was not found. Install Python or run another local HTTP server for the web directory.'
}

$encodedName = [Uri]::EscapeDataString($htmlName)
$reuseServer = $false

while ($Port -le 8790) {
    $listener = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
    if (-not $listener) {
        break
    }

    try {
        $probe = Invoke-WebRequest -Uri "http://127.0.0.1:$Port/$encodedName" -UseBasicParsing -TimeoutSec 1
        if ($probe.StatusCode -eq 200) {
            $reuseServer = $true
            break
        }
    } catch {}

    $Port++
}

if ($Port -gt 8790) {
    throw 'No free local port was found in the range 8765-8790.'
}

if (-not $reuseServer) {
    Start-Process `
        -FilePath $python `
        -ArgumentList @('-m', 'http.server', $Port, '--bind', '127.0.0.1') `
        -WorkingDirectory $webRoot `
        -WindowStyle Hidden
    Start-Sleep -Milliseconds 700
}

$url = "http://127.0.0.1:$Port/$encodedName"
$browserCandidates = @(
    "$env:LOCALAPPDATA\Google\Chrome\Application\chrome.exe",
    "$env:ProgramFiles\Google\Chrome\Application\chrome.exe",
    "${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe",
    "$env:ProgramFiles\Microsoft\Edge\Application\msedge.exe"
)

$browser = $browserCandidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $NoBrowser) {
    if ($browser) {
        Start-Process -FilePath $browser -ArgumentList $url
    } else {
        Start-Process $url
    }
}

Write-Host "BoneGuard is running at $url"
