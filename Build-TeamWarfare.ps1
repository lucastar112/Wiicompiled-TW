[CmdletBinding()]
param(
    [string]$Workspace = $PSScriptRoot,
    [string]$Toolkit = (Join-Path $PSScriptRoot 'Launcher\artifacts\portable-tools'),
    [string]$DependenciesDirectory = (Join-Path $PSScriptRoot 'Launcher\artifacts\dependencies'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot 'build\TeamWarfare'),
    [string]$SetupOutputDirectory = (Join-Path $PSScriptRoot 'build\Setup'),
    [ValidateRange(0, 256)] [int]$Parallel = 12,
    [ValidateSet('v2', 'v3')] [string]$X86CpuProfile = 'v3',
    [switch]$SkipSetup,
    [switch]$ForceCleanBuild
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$repoRoot = [IO.Path]::GetFullPath($PSScriptRoot)
$Workspace = [IO.Path]::GetFullPath($Workspace)
$Toolkit = [IO.Path]::GetFullPath($Toolkit)
$DependenciesDirectory = [IO.Path]::GetFullPath($DependenciesDirectory)
$OutputDirectory = [IO.Path]::GetFullPath($OutputDirectory)
$SetupOutputDirectory = [IO.Path]::GetFullPath($SetupOutputDirectory)

function Assert-Path([string]$Path, [string]$Description, [bool]$Directory = $false) {
    $exists = if ($Directory) { Test-Path -LiteralPath $Path -PathType Container } else { Test-Path -LiteralPath $Path -PathType Leaf }
    if (-not $exists) { throw "$Description was not found: $Path" }
}
function Invoke-Native([string]$File, [string[]]$Arguments, [string]$Description) {
    Write-Host "`n== $Description ==" -ForegroundColor Cyan
    & $File @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Description failed with exit code $LASTEXITCODE." }
}

Assert-Path (Join-Path $repoRoot 'Launcher\LocalBuild.ps1') 'LocalBuild.ps1'
Assert-Path (Join-Path $Workspace 'Launcher\NativeBuildFlags.ps1') 'NativeBuildFlags.ps1'
Assert-Path (Join-Path $Workspace 'runtime\CMakeLists.txt') 'WiiCompiled runtime source'
Assert-Path (Join-Path $Workspace 'aurora-main\CMakeLists.txt') 'Aurora source'
Assert-Path (Join-Path $Workspace 'Assets\main.dol') 'Extracted main.dol'
Assert-Path (Join-Path $Workspace 'Assets\StaticR.rel') 'Extracted StaticR.rel'
Assert-Path $DependenciesDirectory 'Prepared dependency directory' $true
Assert-Path (Join-Path $DependenciesDirectory 'dawn_prebuilt') 'Prepared Dawn package' $true

$dotnet = Get-Command dotnet -ErrorAction SilentlyContinue
if (-not $dotnet) { throw '.NET SDK was not found. Install the .NET 8 SDK and reopen PowerShell.' }
$cmake = Join-Path $Toolkit 'CMake\bin\cmake.exe'
$ninja = Join-Path $Toolkit 'Ninja\ninja.exe'
$clang = Join-Path $Toolkit 'llvm-mingw\bin\x86_64-w64-mingw32-clang++.exe'
foreach ($tool in @($cmake, $ninja, $clang)) { Assert-Path $tool "Required build tool" }

# Build the translator CLI and place it where LocalBuild.ps1 expects it.
$translatorProject = Join-Path $repoRoot 'translator\src\Translator.Cli\Translator.Cli.csproj'
Assert-Path $translatorProject 'Translator CLI project'
$translatorOutput = Join-Path $Toolkit 'Translator'
[IO.Directory]::CreateDirectory($translatorOutput) | Out-Null
Invoke-Native 'dotnet' @('publish', $translatorProject, '-m', '-c', 'Release', '-r', 'win-x64', '--self-contained', 'true', '-p:PublishSingleFile=true', '-p:DebugType=None', '-o', $translatorOutput) 'Publishing Translator CLI'

# LocalBuild.ps1 performs incremental translation and native compilation. Its own automatic
# parallelism is memory-aware; -Parallel overrides it only when the caller explicitly requests it.
$localBuild = Join-Path $repoRoot 'Launcher\LocalBuild.ps1'
$buildArgs = @(
    '-NoLogo', '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass',
    '-File', $localBuild,
    '-Workspace', $Workspace,
    '-Toolkit', $Toolkit,
    '-Profile', 'base',
    '-OutputDirectory', $OutputDirectory,
    '-DependenciesDirectory', $DependenciesDirectory,
    '-X86CpuProfile', $X86CpuProfile
)
if ($Parallel -gt 0) { $buildArgs += @('-Parallel', "$Parallel") }
if ($ForceCleanBuild) { $buildArgs += '-ForceCleanBuild' }
Invoke-Native (Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe') $buildArgs 'Building WiiCompiled Team Warfare runtime'

if (-not $SkipSetup) {
    $setupProject = Join-Path $repoRoot 'Launcher\WiiCompiled.Setup.Windows\WiiCompiled.Setup.Windows.csproj'
    Assert-Path $setupProject 'Windows setup project'
    [IO.Directory]::CreateDirectory($SetupOutputDirectory) | Out-Null
    Invoke-Native 'dotnet' @('publish', $setupProject, '-m', '-c', 'Release', '-r', 'win-x64', '--self-contained', 'true', '-p:DebugType=None', '-o', $SetupOutputDirectory) 'Publishing Windows launcher'
}

Write-Host "`nBuild completed." -ForegroundColor Green
Write-Host "Runtime: $OutputDirectory\WiiCompiled.exe"
if (-not $SkipSetup) { Write-Host "Setup:   $SetupOutputDirectory" }
Write-Host 'The runtime build uses LocalBuild.ps1 incremental caches. Omit -Parallel to use its memory-aware automatic job count.'
