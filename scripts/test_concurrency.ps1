# Concurrent processing tests. Dot-sourced by test.ps1.

function Test-ConcurrencyCase
{
    param(
        [string]$Name,
        [string[]]$Arguments = @(),
        [string[]]$Expected = @(),
        [int]$ExpectedExitCode = 0,
        [string]$ErrorPrefix = ""
    )

    $Success = Test-Case `
        -Name $Name `
        -Arguments $Arguments `
        -Expected $Expected `
        -ExpectedExitCode $ExpectedExitCode `
        -ErrorPrefix $ErrorPrefix

    if ($Success)
    {
        $script:Passed++
    }
    else
    {
        $script:Failed++
    }
}

function Invoke-ConcurrencyTests
{
    Write-Host ""
    Write-Host "Concurrent document processing tests"

    # Test an empty directory.
    $EmptyDir = Join-Path $TestRoot "empty"

    New-Item -ItemType Directory -Path $EmptyDir | Out-Null

    Test-ConcurrencyCase `
        -Name "Empty directory" `
        -Arguments @($EmptyDir) `
        -Expected @("No Markdown documents found.")

    # Test extension filtering and deterministic ordering.
    $MixedDir = Join-Path $TestRoot "mixed"

    New-Item -ItemType Directory -Path $MixedDir | Out-Null

    New-Item -ItemType Directory `
        -Path (Join-Path $MixedDir "nested") | Out-Null

    New-Item -ItemType Directory `
        -Path (Join-Path $MixedDir "folder.md") | Out-Null

    Copy-Item "$DataDir/ordered_lists.md" "$MixedDir/03_lists.markdown"
    Copy-Item "$DataDir/paragraphs.md" "$MixedDir/02_paragraphs.MD"
    Copy-Item "$DataDir/headings.md" "$MixedDir/01_headings.md"
    Copy-Item "$DataDir/empty.md" "$MixedDir/04_empty.md"

    Set-Content "$MixedDir/ignored.txt" "# Ignored document"
    Set-Content "$MixedDir/nested/ignored.md" "# Nested document"

    $MixedExpected = @(
        Format-Document "01_headings.md" $Tests["headings.md"]
        Format-Document "02_paragraphs.MD" $Tests["paragraphs.md"]
        Format-Document "03_lists.markdown" $Tests["ordered_lists.md"]
        Format-Document "04_empty.md" $Tests["empty.md"]
        Format-Summary 4 4 0
    )

    Test-ConcurrencyCase `
        -Name "Extension filtering and document ordering" `
        -Arguments @($MixedDir) `
        -Expected $MixedExpected

    # Test spaces and Unicode in directory and file names.
    $PathCases = @(
        @{
            Name = "Path with spaces"
            Directory = "path with spaces"
            File = "headings.md"
        },
        @{
            Name = "Cyrillic directory"
            Directory = "кириллица"
            File = "headings.md"
        },
        @{
            Name = "Cyrillic filename"
            Directory = "unicode"
            File = "заголовки.md"
        }
    )

    foreach ($Case in $PathCases)
    {
        $CaseDir = Join-Path $TestRoot $Case.Directory

        New-Item -ItemType Directory -Path $CaseDir | Out-Null

        Copy-Item -LiteralPath "$DataDir/headings.md" `
            -Destination (Join-Path $CaseDir $Case.File)

        $Expected = @(
            Format-Document $Case.File $Tests["headings.md"]
            Format-Summary 1 1 0
        )

        Test-ConcurrencyCase `
            -Name $Case.Name `
            -Arguments @($CaseDir) `
            -Expected $Expected
    }

    # Verify exception handling and partial success.
    $ErrorDir = Join-Path $TestRoot "errors"

    New-Item -ItemType Directory -Path $ErrorDir | Out-Null

    Copy-Item "$DataDir/headings.md" "$ErrorDir/01_headings.md"
    Copy-Item "$DataDir/paragraphs.md" "$ErrorDir/02_locked.md"
    Copy-Item "$DataDir/ordered_lists.md" "$ErrorDir/03_lists.md"

    $LockedPath = Join-Path $ErrorDir "02_locked.md"

    $Lock = [System.IO.File]::Open(
        $LockedPath,
        [System.IO.FileMode]::Open,
        [System.IO.FileAccess]::ReadWrite,
        [System.IO.FileShare]::None
    )

    try
    {
        $Expected = @(
            Format-Document "01_headings.md" $Tests["headings.md"]
            Format-Document "03_lists.md" $Tests["ordered_lists.md"]
            Format-Summary 3 2 1
        )

        Test-ConcurrencyCase `
            -Name "Locked document and partial success" `
            -Arguments @($ErrorDir) `
            -Expected $Expected `
            -ExpectedExitCode 2 `
            -ErrorPrefix "Document error [02_locked.md]:"
    }
    finally
    {
        $Lock.Dispose()
    }

    # Verify that the previously locked document is readable.
    $Expected = @(
        Format-Document "01_headings.md" $Tests["headings.md"]
        Format-Document "02_locked.md" $Tests["paragraphs.md"]
        Format-Document "03_lists.md" $Tests["ordered_lists.md"]
        Format-Summary 3 3 0
    )

    Test-ConcurrencyCase `
        -Name "Processing after unlocking" `
        -Arguments @($ErrorDir) `
        -Expected $Expected

    # Stress test with more documents than worker threads.
    $StressDir = Join-Path $TestRoot "stress"

    New-Item -ItemType Directory -Path $StressDir | Out-Null

    $StressExpected = @(
        for ($Index = 1; $Index -le 100; $Index++)
        {
            $Name = "document_{0:D3}.md" -f $Index

            Copy-Item "$DataDir/combined.md" `
                (Join-Path $StressDir $Name)

            Format-Document $Name $Tests["combined.md"]
        }

        Format-Summary 100 100 0
    )

    Test-ConcurrencyCase `
        -Name "Stress test: 100 documents" `
        -Arguments @($StressDir) `
        -Expected $StressExpected

    # Verify deterministic output across repeated runs.
    for ($Index = 1; $Index -le 20; $Index++)
    {
        Test-ConcurrencyCase `
            -Name "Deterministic output: run $Index" `
            -Arguments @($MixedDir) `
            -Expected $MixedExpected
    }
}
