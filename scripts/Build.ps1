# Build, verify and package the Windows x64 UE4SS Lite module.
[CmdletBinding()]
param(
    [string]$GameExe = 'D:/Steam/steamapps/common/Deep Rock Galactic/FSD/Binaries/Win64/FSD-Win64-Shipping.exe',
    [string]$DependencyRoot = (Join-Path $PSScriptRoot '../../EnemyWaveIndicator'),
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '../build')
)

$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$src = Join-Path $project 'src'
$game = (Resolve-Path -LiteralPath $GameExe).Path
$dependency = (Resolve-Path -LiteralPath $DependencyRoot).Path
$minHook = Join-Path $dependency 'third_party/MinHook'
$bindings = Join-Path $dependency 'mods/EnemyWaveNativeProbe'
$version = [regex]::Match((Get-Content -LiteralPath (Join-Path $src 'Bindings.h') -Raw), 'Version\[\] = "([\d.]+)";').Groups[1].Value
if (!$version) { throw 'Version declaration is missing.' }

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio/Installer/vswhere.exe'
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsPath) { throw 'Install Visual Studio Desktop development with C++ and a Windows SDK.' }
& (Join-Path $vsPath 'Common7/Tools/Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Host

$build = (New-Item -ItemType Directory -Path $BuildDirectory -Force).FullName
$dist = (New-Item -ItemType Directory -Path (Join-Path $project 'dist') -Force).FullName
$minHookSources = @('src/buffer.c', 'src/hook.c', 'src/trampoline.c', 'src/hde/hde64.c') |
    ForEach-Object { Join-Path $minHook $_ }
$minHookObjects = @('buffer.obj', 'hook.obj', 'trampoline.obj', 'hde64.obj')
$sources = @('main.cpp', 'Navigation.cpp', 'QueueTelemetry.cpp', 'Chat.cpp') | ForEach-Object { Join-Path $src $_ }
$cpp = @('/nologo', '/std:c++17', '/O2', '/MT', '/EHsc', '/W4', '/WX', '/utf-8',
    "/I$src", "/I$bindings", "/I$(Join-Path $minHook 'include')")

Push-Location -LiteralPath $build
try {
    & cl.exe /nologo /O2 /MT /W3 /c @minHookSources 2>&1 | Tee-Object build-minhook.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'MinHook compilation failed.' }
    & ml64.exe /nologo /c /Foqueue-gateways.obj (Join-Path $src 'QueueGateways.asm') 2>&1 | Tee-Object build-asm.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Queue gateway assembly failed.' }
    & cl.exe @cpp /LD @sources queue-gateways.obj @minHookObjects /link /OUT:main.dll /INCREMENTAL:NO 2>&1 |
        Tee-Object build-dll.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'DLL compilation failed.' }

    & cl.exe @cpp (Join-Path $PSScriptRoot 'VerifyBindings.cpp') @minHookObjects /link /OUT:verify-bindings.exe /INCREMENTAL:NO 2>&1 |
        Tee-Object build-verifier.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Binding verifier compilation failed.' }
    & .\verify-bindings.exe $game 2>&1 | Tee-Object verify-bindings.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'The selected Steam executable failed offline validation.' }

    & ml64.exe /nologo /c /Fogateway-fixture.obj (Join-Path $project 'tests/GatewayFixture.asm') 2>&1 |
        Tee-Object build-gateway-fixture.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Gateway fixture assembly failed.' }
    & cl.exe @cpp (Join-Path $project 'tests/Offline.cpp') (Join-Path $src 'Navigation.cpp') queue-gateways.obj gateway-fixture.obj /link /OUT:offline-tests.exe /INCREMENTAL:NO 2>&1 |
        Tee-Object build-tests.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Offline test compilation failed.' }
    & .\offline-tests.exe 2>&1 | Tee-Object offline-tests.log | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Offline tests failed.' }

    & dumpbin.exe /headers /exports /dependents main.dll | Set-Content -LiteralPath pe-inspection.txt -Encoding utf8
    if ($LASTEXITCODE -ne 0) { throw 'DLL inspection failed.' }
    $exports = @(Select-String -LiteralPath pe-inspection.txt -Pattern 'ue4ssl_mod_\w+')
    if ($exports.Count -ne 3) { throw 'Expected the three UE4SS Lite lifecycle exports.' }
    $license = Join-Path $build 'LICENSES.txt'
    $notices = @(Get-Content -LiteralPath (Join-Path $project 'LICENSE') -Raw
        Get-Content -LiteralPath (Join-Path $dependency 'LICENSE') -Raw
        Get-Content -LiteralPath (Join-Path $minHook 'LICENSE.txt') -Raw)
    Set-Content -LiteralPath $license -Value ($notices -join "`r`n`r`n") -Encoding utf8
    $dll = Join-Path $build 'main.dll'
    $archive = Join-Path $dist "NormalWaveSkipFix-$version.zip"
    Compress-Archive -LiteralPath @($dll, (Join-Path $project 'README.md'), $license) -DestinationPath $archive -Force
    [ordered]@{
        Version=$version
        GameSHA256=(Get-FileHash -LiteralPath $game).Hash
        DllSHA256=(Get-FileHash -LiteralPath $dll).Hash
        ZipSHA256=(Get-FileHash -LiteralPath $archive).Hash
        Archive=$archive
    } | ConvertTo-Json | Set-Content -LiteralPath build-receipt.json -Encoding utf8
    Write-Output "Package $archive"
    Write-Output "Build evidence $build"
} finally {
    Pop-Location
}
