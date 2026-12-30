[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$WiiCompiledRoot,

    [string]$Toolkit = '',
    [string]$BuildDirectory = (Join-Path $PSScriptRoot 'build')
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$WiiCompiledRoot = [IO.Path]::GetFullPath($WiiCompiledRoot)
if ([string]::IsNullOrWhiteSpace($Toolkit)) {
    $Toolkit = Join-Path $WiiCompiledRoot 'Launcher\artifacts\portable-tools'
}
$Toolkit = [IO.Path]::GetFullPath($Toolkit)
$BuildDirectory = [IO.Path]::GetFullPath($BuildDirectory)

# CMake's generated compiler files treat backslashes as escape characters.
# Convert every path passed through -D to CMake-style forward slashes.
function ConvertTo-CMakePath([string]$Path) {
    return $Path.Replace('\', '/')
}

$abiHeader = Join-Path $WiiCompiledRoot 'runtime\include\team_warfare_module.h'
if (-not (Test-Path -LiteralPath $abiHeader -PathType Leaf)) {
    throw "The ABI header was not found. Apply the M1 runtime patch first: $abiHeader"
}

# Use the exact native Windows x64 toolchain bundled with WiiCompiled. Do not use
# cmake/compiler commands resolved from PATH: devkitPro MSYS and other MinGW
# installations can select a 32-bit or POSIX compiler and corrupt CMake's cache.
$cmake = Join-Path $Toolkit 'CMake\bin\cmake.exe'
$ninja = Join-Path $Toolkit 'Ninja\ninja.exe'
$toolchainBin = Join-Path $Toolkit 'llvm-mingw\bin'
$cxx = Join-Path $toolchainBin 'x86_64-w64-mingw32-clang++.exe'
$cc = Join-Path $toolchainBin 'x86_64-w64-mingw32-clang.exe'
$windres = Join-Path $toolchainBin 'x86_64-w64-mingw32-windres.exe'

foreach ($tool in @($cmake, $ninja, $cxx, $cc, $windres)) {
    if (-not (Test-Path -LiteralPath $tool -PathType Leaf)) {
        throw "Required WiiCompiled portable tool was not found: $tool. Run Launcher\Prepare-PortableTools.ps1 first."
    }
}

# Start with a clean CMake cache. This is important if an earlier attempt used
# devkitPro's MSYS CMake or a 32-bit MinGW compiler.
if (Test-Path -LiteralPath $BuildDirectory) {
    Remove-Item -LiteralPath $BuildDirectory -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $BuildDirectory | Out-Null

$oldPath = $env:PATH
try {
    $env:PATH = @(
        $toolchainBin,
        (Split-Path -Parent $ninja),
        (Split-Path -Parent $cmake),
        (Join-Path $env:SystemRoot 'System32'),
        $env:SystemRoot
    ) -join ';'

    $cmakeNinja = ConvertTo-CMakePath $ninja
    $cmakeCc = ConvertTo-CMakePath $cc
    $cmakeCxx = ConvertTo-CMakePath $cxx
    $cmakeWindres = ConvertTo-CMakePath $windres
    $cmakeWiiCompiledRoot = ConvertTo-CMakePath $WiiCompiledRoot

    $configureArgs = @(
        '-S', $PSScriptRoot,
        '-B', $BuildDirectory,
        '-G', 'Ninja',
        "-DCMAKE_MAKE_PROGRAM=$cmakeNinja",
        "-DCMAKE_C_COMPILER=$cmakeCc",
        "-DCMAKE_CXX_COMPILER=$cmakeCxx",
        "-DCMAKE_RC_COMPILER=$cmakeWindres",
        '-DCMAKE_BUILD_TYPE=Release',
        "-DWII_COMPILED_ROOT=$cmakeWiiCompiledRoot"
    )

    Write-Host 'Configuring Team Warfare test DLL with WiiCompiled LLVM-MinGW x64...' -ForegroundColor Cyan
    & $cmake @configureArgs
    if ($LASTEXITCODE -ne 0) {
        throw "CMake configure failed with exit code $LASTEXITCODE."
    }

    Write-Host 'Building TeamWarfare.dll...' -ForegroundColor Cyan
    & $cmake --build $BuildDirectory --config Release
    if ($LASTEXITCODE -ne 0) {
        throw "Test DLL build failed with exit code $LASTEXITCODE."
    }
}
finally {
    $env:PATH = $oldPath
}

$module = Join-Path $WiiCompiledRoot 'mods\team-warfare\TeamWarfare.dll'
if (-not (Test-Path -LiteralPath $module -PathType Leaf)) {
    throw "Build completed but the expected DLL was not produced: $module"
}
Write-Host "Built test module: $module" -ForegroundColor Green
