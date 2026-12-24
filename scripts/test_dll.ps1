# DLL-specific tests. Dot-sourced by test.ps1.
function Test-DllCase
{
    param(
        [string]$Name,
        [scriptblock]$Action
    )

    try
    {
        & $Action
        Write-Host "[PASS] $Name" -ForegroundColor Green
        $script:Passed++
    }
    catch
    {
        Write-Host "[FAIL] $Name" -ForegroundColor Red
        Write-Host $_.Exception.Message
        $script:Failed++
    }
}

function Assert-DllTest
{
    param([bool]$Condition, [string]$Message)

    if (!$Condition)
    {
        throw $Message
    }
}

function Invoke-TestCompiler
{
    param($SelectedToolchain, [string[]]$CompilerArguments)

    $PreviousPath = $env:PATH
    try
    {
        $env:PATH = Get-ToolchainPath -Directories @($SelectedToolchain.CompilerBin)
        & $SelectedToolchain.CompilerExe @CompilerArguments | Out-Host
        if ($LASTEXITCODE -ne 0)
        {
            throw "Failed to build DLL test fixture. Exit code: $LASTEXITCODE"
        }
    }
    finally
    {
        $env:PATH = $PreviousPath
    }
}

function Invoke-DllTests
{
    . (Join-Path $PSScriptRoot "toolchain.ps1")

    $SelectedToolchain = Get-Toolchain -Compiler $Compiler -Architecture $Architecture
    $OutputDir = Split-Path -Parent $Executable
    $IncludeDir = Join-Path $ProjectDir "include"
    $TemporaryDir = Join-Path ([System.IO.Path]::GetTempPath()) ("MarkdownParser-" + [guid]::NewGuid().ToString("N"))
    $OriginalPath = $env:PATH

    try
    {
        New-Item -ItemType Directory -Path $TemporaryDir | Out-Null

        # All destructive tests operate only on temporary copies.
        Copy-Item -LiteralPath $Executable -Destination $TemporaryDir
        Get-ChildItem -LiteralPath $OutputDir -Filter "*.dll" -File | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $TemporaryDir
        }

        $TestExe = Join-Path $TemporaryDir "MarkdownParser.exe"
        $TestRuntime = Join-Path $TemporaryDir "runtime.dll"
        $TestLoadTime = Join-Path $TemporaryDir "loadtime.dll"
        $NativeExe = Join-Path $TemporaryDir "dll_checks.exe"
        $SameArchFixture = Join-Path $TemporaryDir "fixture-same.dll"
        $OtherArchFixture = Join-Path $TemporaryDir "fixture-other.dll"
        $FixtureSource = Join-Path $PSScriptRoot "dll_fixture.cpp"

        $ArchFlag = if ($Architecture -eq "x86") { "-m32" } else { "-m64" }
        $OtherArchitecture = if ($Architecture -eq "x86") { "x64" } else { "x86" }
        $OtherFlag = if ($OtherArchitecture -eq "x86") { "-m32" } else { "-m64" }
        $OtherToolchain = Get-Toolchain -Compiler "gcc" -Architecture $OtherArchitecture

        # Build fixtures and the API test program, not production modules.
        Invoke-TestCompiler -SelectedToolchain $SelectedToolchain -CompilerArguments @(
            "-std=c++20", $ArchFlag, "-I", $IncludeDir,
            (Join-Path $PSScriptRoot "dll_checks.cpp"),
            (Join-Path $ProjectDir "src/app/RuntimeLibrary.cpp"),
            (Join-Path $OutputDir "libloadtime.dll.a"),
            "-o", $NativeExe
        )
        Invoke-TestCompiler -SelectedToolchain $SelectedToolchain -CompilerArguments @(
            "-std=c++20", $ArchFlag, "-shared", $FixtureSource, "-o", $SameArchFixture
        )
        Invoke-TestCompiler -SelectedToolchain $OtherToolchain -CompilerArguments @(
            "-std=c++20", $OtherFlag, "-shared", $FixtureSource, "-o", $OtherArchFixture
        )

        $env:PATH = Get-ToolchainPath -Directories @($SelectedToolchain.RuntimeBin, $SelectedToolchain.CompilerBin)
        Write-Host ""
        Write-Host "Dynamic library tests"

        foreach ($Case in @(
            @{ Name = "Load-time API errors"; Argument = "loadtime-errors" },
            @{ Name = "Independent document handles"; Argument = "independent-documents" },
            @{ Name = "Run-time API exceptions"; Argument = "runtime-errors" },
            @{ Name = "Independent parsing results and bounds"; Argument = "independent-results" },
            @{ Name = "Repeated loading and unloading"; Argument = "repeated-loading" }
        ))
        {
            Test-DllCase -Name $Case.Name -Action {
                $Result = Invoke-Parser -ExecutablePath $NativeExe -Arguments @($Case.Argument)
                Assert-DllTest ($Result.ExitCode -eq 0 -and $Result.Output -eq "" -and $Result.Error -eq "") `
                    "Native test failed. Exit code: $($Result.ExitCode). $($Result.Error)"
            }
        }

        Test-DllCase -Name "Missing loadtime.dll" -Action {
            Move-Item -LiteralPath $TestLoadTime -Destination "$TestLoadTime.disabled"
            try
            {
                $Result = Invoke-Parser -ExecutablePath $TestExe -Arguments @("data/headings.md")
                # STATUS_DLL_NOT_FOUND (0xC0000135) as a signed 32-bit process exit code.
                Assert-DllTest ($Result.ExitCode -eq -1073741515 -and $Result.Output -eq "") `
                    "Expected STATUS_DLL_NOT_FOUND; received $($Result.ExitCode). $($Result.Error)"
            }
            finally
            {
                Move-Item -LiteralPath "$TestLoadTime.disabled" -Destination $TestLoadTime
            }
        }

        Test-DllCase -Name "Missing runtime.dll" -Action {
            Move-Item -LiteralPath $TestRuntime -Destination "$TestRuntime.disabled"
            try
            {
                $Result = Invoke-Parser -ExecutablePath $TestExe -Arguments @("data/headings.md")
                Assert-DllTest ($Result.ExitCode -eq 3 -and $Result.Output -eq "" -and
                    $Result.Error.StartsWith("Failed to load runtime.dll")) `
                    "Unexpected result: $($Result.ExitCode). $($Result.Error)"
            }
            finally
            {
                Move-Item -LiteralPath "$TestRuntime.disabled" -Destination $TestRuntime
            }
        }

        Test-DllCase -Name "Missing runtime export" -Action {
            Move-Item -LiteralPath $TestRuntime -Destination "$TestRuntime.disabled"
            try
            {
                Copy-Item -LiteralPath $SameArchFixture -Destination $TestRuntime
                $Result = Invoke-Parser -ExecutablePath $TestExe -Arguments @("data/headings.md")
                Assert-DllTest ($Result.ExitCode -eq 3 -and $Result.Output -eq "" -and
                    $Result.Error.StartsWith("Failed to resolve runtime.dll function: parseDocument")) `
                    "Unexpected result: $($Result.ExitCode). $($Result.Error)"
            }
            finally
            {
                if (Test-Path -LiteralPath $TestRuntime) { Remove-Item -LiteralPath $TestRuntime -Force }
                Move-Item -LiteralPath "$TestRuntime.disabled" -Destination $TestRuntime
            }
        }

        Test-DllCase -Name "Wrong runtime DLL architecture" -Action {
            Move-Item -LiteralPath $TestRuntime -Destination "$TestRuntime.disabled"
            try
            {
                Copy-Item -LiteralPath $OtherArchFixture -Destination $TestRuntime
                $Result = Invoke-Parser -ExecutablePath $TestExe -Arguments @("data/headings.md")
                Assert-DllTest ($Result.ExitCode -eq 3 -and $Result.Output -eq "" -and
                    $Result.Error.StartsWith("Failed to load runtime.dll (Win32 error: 193)")) `
                    "Expected ERROR_BAD_EXE_FORMAT (193); received $($Result.ExitCode). $($Result.Error)"
            }
            finally
            {
                if (Test-Path -LiteralPath $TestRuntime) { Remove-Item -LiteralPath $TestRuntime -Force }
                Move-Item -LiteralPath "$TestRuntime.disabled" -Destination $TestRuntime
            }
        }
    }
    finally
    {
        $env:PATH = $OriginalPath
        if (Test-Path -LiteralPath $TemporaryDir)
        {
            Remove-Item -LiteralPath $TemporaryDir -Recurse -Force
        }
    }
}
