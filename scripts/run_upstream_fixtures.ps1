param(
    [string]$FixturesDir = "",
    [string]$TestBinary = "",
    [string]$UpstreamRepo = "https://github.com/amll-dev/applemusic-like-lyrics.git",
    [string]$Commit = "0349d693"
)

$ErrorActionPreference = "Stop"

$RepoRoot = Split-Path -Parent $PSScriptRoot
if ([string]::IsNullOrWhiteSpace($TestBinary)) {
    $TestBinary = Join-Path $RepoRoot "build\Release\amll_parser_test.exe"
}
if (-not (Test-Path $TestBinary)) {
    throw "Test binary not found: $TestBinary. Please build the project first."
}

$TempDir = $null
try {
    if ([string]::IsNullOrWhiteSpace($FixturesDir)) {
        $TempDir = Join-Path ([System.IO.Path]::GetTempPath()) ("amll-upstream-" + [System.Guid]::NewGuid().ToString("N"))
        New-Item -ItemType Directory -Path $TempDir | Out-Null
        git clone --filter=blob:none --no-checkout $UpstreamRepo $TempDir
        git -C $TempDir sparse-checkout init --cone
        git -C $TempDir sparse-checkout set packages/ttml/tests/fixtures
        git -C $TempDir checkout $Commit
        $FixturesDir = Join-Path $TempDir "packages\ttml\tests\fixtures"
    }

    Write-Host "Running upstream fixture verification against: $FixturesDir"
    & $TestBinary --upstream-fixtures $FixturesDir
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}
finally {
    if ($TempDir -and (Test-Path $TempDir)) {
        Remove-Item -Recurse -Force $TempDir
    }
}
