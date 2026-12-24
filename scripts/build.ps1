param(
    [ValidateSet("gcc", "clang")]
    [string]$Compiler = "gcc",

    [ValidateSet("x86", "x64")]
    [string]$Architecture = "x64",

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

# Toolchain selection
. (Join-Path $PSScriptRoot "toolchain.ps1")
$Toolchain = Get-Toolchain -Compiler $Compiler -Architecture $Architecture
$CompilerExe = $Toolchain.CompilerExe
$ObjdumpExe = "C:\msys64\ucrt64\bin\objdump.exe"

if (!(Test-Path -LiteralPath $ObjdumpExe -PathType Leaf))
{
    throw "Binary inspection tool not found: $ObjdumpExe"
}

# Output paths
$OutputDir = Join-Path $BuildDir "$Compiler/$Architecture/$Configuration"
$OutputFile = Join-Path $OutputDir "MarkdownParser.exe"
$LoadTimeDll = Join-Path $OutputDir "loadtime.dll"
$LoadTimeImportLibrary = Join-Path $OutputDir "libloadtime.dll.a"
$RunTimeDll = Join-Path $OutputDir "runtime.dll"
$RunTimeDef = Join-Path $SourceDir "runtime/runtime.def"

# Architecture selection
$ArchitectureFlag = if ($Architecture -eq "x86")
{
    "-m32"
}
else
{
    "-m64"
}

# Common compiler arguments
$CompilerArgs = @(
    "-std=c++20"
    $ArchitectureFlag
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

# Source files belonging to the load-time library
$LoadTimeSources = @(
    (Join-Path $SourceDir "loadtime/Document.cpp")
    (Join-Path $SourceDir "loadtime/LoadTime.cpp")
)

# Source files belonging to the run-time library
$RunTimeSources = @(
    (Join-Path $SourceDir "runtime/MarkdownParser.cpp")
    (Join-Path $SourceDir "runtime/RunTime.cpp")
)

# Source files belonging to the application
$ApplicationSources = @(
    (Join-Path $SourceDir "app/main.cpp")
    (Join-Path $SourceDir "app/DocumentClient.cpp")
    (Join-Path $SourceDir "app/RuntimeLibrary.cpp")
)

foreach ($SourceFile in ($LoadTimeSources + $RunTimeSources + $ApplicationSources + @($RunTimeDef)))
{
    if (!(Test-Path -LiteralPath $SourceFile -PathType Leaf))
    {
        throw "Source file not found: $SourceFile"
    }
}

New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null

# Build argument lists for independent modules
$LoadTimeArgs = $CompilerArgs + @(
    "-shared"
    "-DLOADTIME_EXPORTS"
) + $LoadTimeSources + @(
    "-o"
    $LoadTimeDll
    "-Wl,--out-implib,$LoadTimeImportLibrary"
)

$RunTimeArgs = $CompilerArgs + @(
    "-shared"
) + $RunTimeSources + @(
    $RunTimeDef
    "-o"
    $RunTimeDll
)

# Use the Unicode console entry point (wmain) for the application only.
$ApplicationArgs = $CompilerArgs + @("-municode") + $ApplicationSources + @(
    $LoadTimeImportLibrary
    "-o"
    $OutputFile
)

# Deploy toolchain runtime dependencies recursively.
function Copy-RuntimeDependencies
{
    param(
        [string]$Binary,
        [string]$LibraryDir,
        [string]$Destination,
        [System.Collections.Generic.HashSet[string]]$Processed
    )

    $ImportTable = & $ObjdumpExe -p $Binary

    if ($LASTEXITCODE -ne 0)
    {
        throw "Failed to inspect binary: $Binary"
    }

    foreach ($Line in $ImportTable)
    {
        if ($Line -match "DLL Name:\s*(\S+)")
        {
            $DllName = $Matches[1]

            if (!$Processed.Add($DllName.ToLowerInvariant()))
            {
                continue
            }

            $DllPath = Join-Path $LibraryDir $DllName

            if (Test-Path -LiteralPath $DllPath -PathType Leaf)
            {
                $DestinationPath = Join-Path $Destination $DllName

                Copy-Item `
                    -LiteralPath $DllPath `
                    -Destination $DestinationPath `
                    -Force

                Write-Host "Runtime dependency: $DllName"

                Copy-RuntimeDependencies `
                    -Binary $DestinationPath `
                    -LibraryDir $LibraryDir `
                    -Destination $Destination `
                    -Processed $Processed
            }
        }
    }
}

# Build information
Write-Host ""
Write-Host "========================================"
Write-Host "Project:       MarkdownParser"
Write-Host "Compiler:      $CompilerExe"
Write-Host "Architecture:  $Architecture"
Write-Host "Configuration: $Configuration"
Write-Host "Source files:  $($LoadTimeSources.Count + $RunTimeSources.Count + $ApplicationSources.Count)"
Write-Host "Output:        $OutputDir"
Write-Host "========================================"
Write-Host ""

# Save environment
$OriginalPath = $env:PATH

try
{
    # Isolate toolchain environment
    $env:PATH = Get-ToolchainPath -Directories @($Toolchain.CompilerBin)

    # Build the load-time DLL and its import library.
    Write-Host "[1/3] Building loadtime.dll..."
    & $CompilerExe @LoadTimeArgs
    $ExitCode = $LASTEXITCODE

    if ($ExitCode -ne 0)
    {
        Write-Host "Build failed: loadtime.dll" -ForegroundColor Red
        exit $ExitCode
    }

    foreach ($Binary in @($LoadTimeDll, $LoadTimeImportLibrary))
    {
        if (!(Test-Path -LiteralPath $Binary -PathType Leaf))
        {
            throw "Build output not found: $Binary"
        }
    }

    # Build the explicitly loaded DLL using its module-definition file.
    Write-Host "[2/3] Building runtime.dll..."
    & $CompilerExe @RunTimeArgs
    $ExitCode = $LASTEXITCODE

    if ($ExitCode -ne 0)
    {
        Write-Host "Build failed: runtime.dll" -ForegroundColor Red
        exit $ExitCode
    }

    if (!(Test-Path -LiteralPath $RunTimeDll -PathType Leaf))
    {
        throw "Build output not found: $RunTimeDll"
    }

    # Link the application against the load-time import library only.
    Write-Host "[3/3] Building MarkdownParser.exe..."
    & $CompilerExe @ApplicationArgs
    $ExitCode = $LASTEXITCODE

    if ($ExitCode -ne 0)
    {
        Write-Host "Build failed: MarkdownParser.exe" -ForegroundColor Red
        exit $ExitCode
    }

    # Verify the application imports loadtime.dll.
    $Imports = & $ObjdumpExe -p $OutputFile

    if ($LASTEXITCODE -ne 0)
    {
        throw "Failed to inspect binary: $OutputFile"
    }

    if (!($Imports -match '^\s*DLL Name:\s*loadtime\.dll\s*$'))
    {
        throw "The executable does not import loadtime.dll."
    }

    Write-Host "Verified load-time dependency: loadtime.dll"

    if ($Imports -match '^\s*DLL Name:\s*runtime\.dll\s*$')
    {
        throw "The executable must not import runtime.dll."
    }

    Write-Host "Verified absence of static imports from runtime.dll"

    # Inspect all three modules for toolchain runtime dependencies.
    $Processed = New-Object "System.Collections.Generic.HashSet[string]"
    [void]$Processed.Add("loadtime.dll")
    [void]$Processed.Add("runtime.dll")

    foreach ($Binary in @($LoadTimeDll, $RunTimeDll, $OutputFile))
    {
        Copy-RuntimeDependencies `
            -Binary $Binary `
            -LibraryDir $Toolchain.RuntimeBin `
            -Destination $OutputDir `
            -Processed $Processed
    }

    Write-Host ""
    Write-Host "Build completed successfully." -ForegroundColor Green
}
finally
{
    # Restore environment
    $env:PATH = $OriginalPath
}

exit 0
