param(
    [ValidateSet("gcc", "clang")]
    [string]$Compiler = "gcc",

    [ValidateSet("x86", "x64")]
    [string]$Architecture = "x64",

    [ValidateSet("Debug", "Release")]
    [string]$Configuration = "Debug"
)

$ErrorActionPreference = "Stop"

# Project paths
$ProjectDir = Split-Path -Parent $PSScriptRoot
$DataDir = Join-Path $ProjectDir "data"
$BuildDir = Join-Path $ProjectDir "build"

$Executable = Join-Path $BuildDir `
    "$Compiler/$Architecture/$Configuration/MarkdownParser.exe"

if (!(Test-Path -LiteralPath $Executable -PathType Leaf))
{
    Write-Host "Error: executable not found." -ForegroundColor Red
    Write-Host $Executable
    exit 1
}

# Format an expected output line
function Format-Element
{
    param(
        [string]$Type,
        [string]$Content
    )

    return "{0,-12}{1}" -f $Type, $Content
}

# Format an expected ordered list
function Format-List
{
    param(
        [string[]]$Items,
        [bool]$Valid = $true
    )

    $Numbering = if ($Valid) { "valid" } else { "invalid" }

    Format-Element "olst" "[items: $($Items.Count), numbering: $Numbering]"

    foreach ($Item in $Items)
    {
        "    " + (Format-Element "olst_item" $Item)
    }
}

# Suppress Windows loader error dialogs in child processes.
if (-not ("MarkdownParserTest.NativeMethods" -as [type]))
{
    Add-Type -TypeDefinition @'
using System.Runtime.InteropServices;
namespace MarkdownParserTest
{
    public static class NativeMethods
    {
        [DllImport("kernel32.dll")]
        public static extern uint SetErrorMode(uint mode);
    }
}
'@
}

# Execute the application or a native test executable
function Invoke-Parser
{
    param(
        [string[]]$Arguments = @(),
        [string]$ExecutablePath = $Executable
    )

    $StartInfo = New-Object System.Diagnostics.ProcessStartInfo

    $StartInfo.FileName = $ExecutablePath
    $StartInfo.Arguments = $Arguments -join " "
    $StartInfo.WorkingDirectory = $ProjectDir

    $StartInfo.UseShellExecute = $false
    $StartInfo.CreateNoWindow = $true

    $StartInfo.RedirectStandardOutput = $true
    $StartInfo.RedirectStandardError = $true

    $StartInfo.StandardOutputEncoding = [System.Text.Encoding]::UTF8
    $StartInfo.StandardErrorEncoding = [System.Text.Encoding]::UTF8

    $Process = New-Object System.Diagnostics.Process
    $Process.StartInfo = $StartInfo

    try
    {
        $PreviousMode = [MarkdownParserTest.NativeMethods]::SetErrorMode(0x8003)
        try
        {
            [void]$Process.Start()
        }
        finally
        {
            [void][MarkdownParserTest.NativeMethods]::SetErrorMode($PreviousMode)
        }

        $OutputTask = $Process.StandardOutput.ReadToEndAsync()
        $ErrorTask = $Process.StandardError.ReadToEndAsync()

        if (!$Process.WaitForExit(30000))
        {
            $Process.Kill()
            $Process.WaitForExit()
            throw "Process timed out: $ExecutablePath"
        }

        $Process.WaitForExit()

        return [PSCustomObject]@{
            Output   = $OutputTask.GetAwaiter().GetResult()
            Error    = $ErrorTask.GetAwaiter().GetResult()
            ExitCode = $Process.ExitCode
        }
    }
    finally
    {
        $Process.Dispose()
    }
}

# Execute and validate a test case
function Test-Case
{
    param(
        [string]$Name,
        [string[]]$Arguments = @(),
        [string[]]$Expected = @(),
        [int]$ExpectedExitCode = 0,
        [string]$ErrorPrefix = ""
    )

    $Result = Invoke-Parser -Arguments $Arguments

    # Normalize line endings
    $ActualOutput = $Result.Output.Replace("`r`n", "`n")
    $ExpectedOutput = ""

    if ($Expected.Count -gt 0)
    {
        $ExpectedOutput = ($Expected -join "`n") + "`n"
    }

    # Validate stdout
    $OutputValid = $ActualOutput -ceq $ExpectedOutput

    # Validate stderr
    if ($ErrorPrefix -eq "")
    {
        $ErrorValid = $Result.Error -eq ""
    }
    else
    {
        $ErrorValid = $Result.Error.StartsWith($ErrorPrefix)
    }

    # Validate exit code
    $ExitCodeValid = $Result.ExitCode -eq $ExpectedExitCode

    # Test result
    if ($OutputValid -and $ErrorValid -and $ExitCodeValid)
    {
        Write-Host "[PASS] $Name" -ForegroundColor Green
        return $true
    }

    Write-Host "[FAIL] $Name" -ForegroundColor Red

    if (!$OutputValid)
    {
        Write-Host "Expected output:"
        Write-Host $ExpectedOutput

        Write-Host "Actual output:"
        Write-Host $ActualOutput
    }

    if (!$ErrorValid)
    {
        Write-Host "Expected error prefix: $ErrorPrefix"
        Write-Host "Actual error: $($Result.Error)"
    }

    if (!$ExitCodeValid)
    {
        Write-Host "Expected exit code: $ExpectedExitCode"
        Write-Host "Actual exit code: $($Result.ExitCode)"
    }

    return $false
}

# Expected test results
$Tests = [ordered]@{

    "headings.md" = @(
        Format-Element "header" "Heading level 1"
        Format-Element "header" "Heading level 2"
        Format-Element "header" "Heading level 3"
        Format-Element "header" "Heading level 4"
        Format-Element "header" "Heading level 5"
        Format-Element "header" "Heading level 6"
    )

    "paragraphs.md" = @(
        Format-Element "paragraph" "First paragraph."
        Format-Element "paragraph" "Second paragraph consists of three separate lines in the source document."
        Format-Element "paragraph" "Third paragraph."
    )

    "ordered_lists.md" = @(
        Format-List -Items @(
            "1. First item"
            "2. Second item"
            "3. Third item"
        )

        Format-List -Items @(
            "1. Apple"
            "2. Banana"
            "3. Orange"
            "4. Lemon"
        )
    )

    "invalid_numbering.md" = @(
        Format-List -Valid $false -Items @(
            "1. First item"
            "3. Third item"
            "4. Fourth item"
        )

        Format-List -Valid $false -Items @(
            "2. Second item"
            "3. Third item"
        )

        Format-List -Valid $false -Items @(
            "1. First item"
            "2. Second item"
            "4. Fourth item"
        )
    )

    "list_restart.md" = @(
        Format-List -Items @(
            "1. First item of first list"
            "2. Second item of first list"
        )

        Format-List -Items @(
            "1. First item of second list"
            "2. Second item of second list"
        )
    )

    "nested_lists.md" = @(
        Format-List -Items @(
            "1. First item"
            "2. Second item"
            "3. Third item"
        )
    )

    "unsupported.md" = @(
        Format-Element "header" "Supported heading"
        Format-Element "paragraph" "Supported paragraph."
    )

    "combined.md" = @(
        Format-Element "header" "Programming technologies"
        Format-Element "paragraph" "This document contains different Markdown elements."
        Format-Element "header" "Programming languages"

        Format-List -Items @(
            "1. C"
            "2. C++"
            "3. Python"
        )

        Format-Element "header" "Conclusion"
        Format-Element "paragraph" "Final paragraph."
    )

    "empty.md" = @()
}

# Test counters
$Passed = 0
$Failed = 0

# Test information
Write-Host ""
Write-Host "========================================"
Write-Host "Project:       MarkdownParser"
Write-Host "Compiler:      $Compiler"
Write-Host "Architecture:  $Architecture"
Write-Host "Configuration: $Configuration"
Write-Host "========================================"
Write-Host ""

# Functional testing
foreach ($Test in $Tests.GetEnumerator())
{
    $FileName = $Test.Key
    $FilePath = Join-Path $DataDir $FileName

    if (!(Test-Path -LiteralPath $FilePath -PathType Leaf))
    {
        Write-Host "[FAIL] Missing test file: $FileName" -ForegroundColor Red
        $Failed++
        continue
    }

    $Success = Test-Case `
        -Name $FileName `
        -Arguments @("data/$FileName") `
        -Expected $Test.Value

    if ($Success)
    {
        $Passed++
    }
    else
    {
        $Failed++
    }
}

# Test missing document
$MissingFile = "data/__missing_test_file__.md"

if (Test-Path -LiteralPath (Join-Path $ProjectDir $MissingFile))
{
    throw "The missing-file test path already exists."
}

if (Test-Case `
    -Name "Missing document" `
    -Arguments @($MissingFile) `
    -ExpectedExitCode 2 `
    -ErrorPrefix "Failed to open document:")
{
    $Passed++
}
else
{
    $Failed++
}

# Test missing argument
if (Test-Case `
    -Name "Missing argument" `
    -ExpectedExitCode 1 `
    -ErrorPrefix "Usage:")
{
    $Passed++
}
else
{
    $Failed++
}

# Test excessive arguments
if (Test-Case `
    -Name "Too many arguments" `
    -Arguments @("data/example.md", "data/headings.md") `
    -ExpectedExitCode 1 `
    -ErrorPrefix "Usage:")
{
    $Passed++
}
else
{
    $Failed++
}

# DLL-specific testing
. (Join-Path $PSScriptRoot "test_dll.ps1")
Invoke-DllTests

# Final test results
Write-Host ""
Write-Host "========================================"
Write-Host "Total tests: $($Passed + $Failed)"
Write-Host "Passed:      $Passed" -ForegroundColor Green

if ($Failed -gt 0)
{
    Write-Host "Failed:      $Failed" -ForegroundColor Red
}
else
{
    Write-Host "Failed:      0" -ForegroundColor Green
}

Write-Host "========================================"
Write-Host ""

if ($Failed -gt 0)
{
    Write-Host "Testing failed." -ForegroundColor Red
    exit 1
}

Write-Host "All tests passed successfully." -ForegroundColor Green

exit 0
