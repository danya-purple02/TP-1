param(
    [ValidateSet("gcc", "clang")]
    [string]$Compiler = "gcc",

    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug",

    [switch]$Clean
)

$ErrorActionPreference = "Stop"

# Project paths
$ProjectDir = Split-Path -Parent $PSScriptRoot
$SourceDir = Join-Path $ProjectDir "src"
$IncludeDir = Join-Path $ProjectDir "include"
$BuildDir = Join-Path $ProjectDir "build"

# Clean
if ($Clean)
{
    if (Test-Path -LiteralPath $BuildDir)
    {
        Remove-Item -LiteralPath $BuildDir -Recurse -Force
    }

    Write-Host "Build directory cleaned."
    exit 0
}

# Output paths
$OutputDir = Join-Path $BuildDir "$Compiler/x64/$Configuration"
$OutputFile = Join-Path $OutputDir "MarkdownParser.exe"

# Compiler selection
switch ($Compiler)
{
    "gcc"
    {
        $CompilerExe = "g++.exe"
    }

    "clang"
    {
        $CompilerExe = "clang++.exe"
    }
}

# Common compiler arguments
$CompilerArgs = @(
    "-std=c++20"
    "-m64"
    "-Wall"
    "-Wextra"
    "-Wpedantic"
    "-Wconversion"
    "-Wshadow"
    "-I"
    $IncludeDir
)

# Configuration-specific arguments
switch ($Configuration)
{
    "Debug"
    {
        $CompilerArgs += @(
            "-g3"
            "-O0"
            "-DDEBUG"
        )
    }

    "Release"
    {
        $CompilerArgs += @(
            "-O2"
            "-DNDEBUG"
            "-s"
        )
    }
}

# Find source files
$SourceFiles = @(
    Get-ChildItem -Path $SourceDir -Filter "*.cpp" -File -Recurse |
        Select-Object -ExpandProperty FullName
)

if ($SourceFiles.Count -eq 0)
{
    Write-Host "Error: no source files found." -ForegroundColor Red
    exit 1
}

# Create output directory
New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null

# Add source and output arguments
$CompilerArgs += $SourceFiles
$CompilerArgs += @("-o", $OutputFile)

# Build information
Write-Host ""
Write-Host "========================================"
Write-Host "Project:       MarkdownParser"
Write-Host "Compiler:      $CompilerExe"
Write-Host "Architecture:  x64"
Write-Host "Configuration: $Configuration"
Write-Host "Source files:  $($SourceFiles.Count)"
Write-Host "Output:        $OutputFile"
Write-Host "========================================"
Write-Host ""

# Compile and link
& $CompilerExe @CompilerArgs

$ExitCode = $LASTEXITCODE

# Build result
if ($ExitCode -ne 0)
{
    Write-Host ""
    Write-Host "Build failed." -ForegroundColor Red
    exit $ExitCode
}

Write-Host ""
Write-Host "Build completed successfully." -ForegroundColor Green

exit 0
