
function Get-Toolchain
{
    param(
        [ValidateSet("gcc", "clang")]
        [string]$Compiler = "gcc",

        [ValidateSet("x86", "x64")]
        [string]$Architecture = "x64"
    )

    switch ("$Compiler/$Architecture")
    {
        "gcc/x64"
        {
            $CompilerBin = "C:\msys64\ucrt64\bin"
            $CompilerExe = Join-Path $CompilerBin "g++.exe"
            $RuntimeBin = $CompilerBin
        }

        "gcc/x86"
        {
            $CompilerBin = "C:\msys64\mingw32\bin"
            $CompilerExe = Join-Path $CompilerBin "g++.exe"
            $RuntimeBin = $CompilerBin
        }

        "clang/x64"
        {
            $CompilerBin = "C:\msys64\ucrt64\bin"
            $CompilerExe = Join-Path $CompilerBin "clang++.exe"
            $RuntimeBin = $CompilerBin
        }

        "clang/x86"
        {
            $CompilerBin = "C:\llvm-mingw\bin"
            $CompilerExe = Join-Path $CompilerBin `
                "i686-w64-mingw32-clang++.exe"

            $RuntimeBin = "C:\llvm-mingw\i686-w64-mingw32\bin"
        }
    }

    if (!(Test-Path -LiteralPath $CompilerExe -PathType Leaf))
    {
        throw "Compiler not found: $CompilerExe"
    }

    return [PSCustomObject]@{
        Compiler     = $Compiler
        Architecture = $Architecture
        CompilerExe  = $CompilerExe
        CompilerBin  = $CompilerBin
        RuntimeBin   = $RuntimeBin
    }
}

function Get-ToolchainPath
{
    param(
        [string[]]$Directories
    )

    # Known toolchain directories
    $ToolchainDirectories = @(
        "C:\msys64\ucrt64\bin"
        "C:\msys64\mingw32\bin"
        "C:\msys64\mingw64\bin"
        "C:\msys64\clang64\bin"
        "C:\msys64\clang32\bin"
        "C:\llvm-mingw\bin"
        "C:\llvm-mingw\i686-w64-mingw32\bin"
        "C:\llvm-mingw\x86_64-w64-mingw32\bin"
    )

    # Remove conflicting toolchain directories from PATH
    $RemainingDirectories = @(
        $env:Path -split ";" | Where-Object {
            $Directory = $_.Trim().Trim('"').TrimEnd([char[]]"\/")

            $Directory -ne "" -and
            $ToolchainDirectories -notcontains $Directory
        }
    )

    # Add selected toolchain directories
    return (($Directories + $RemainingDirectories) -join ";")
}
