# Local toolchains are optional. A matching Blood and Clang on PATH work too.
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$BloodDir = Join-Path $Root '.local\bin'
$LlvmDir = Join-Path $Root '.local\llvm\bin'
if (Test-Path -LiteralPath (Join-Path $BloodDir 'blood.exe')) {
    $env:Path = "$BloodDir;$env:Path"
}
if (Test-Path -LiteralPath (Join-Path $LlvmDir 'clang.exe')) {
    $env:Path = "$LlvmDir;$env:Path"
}
if (-not $env:BLOOD_CC) {
    $env:BLOOD_CC = (Get-Command 'clang.exe' -ErrorAction Stop).Source
}
function Invoke-HarepathBuildStep {
    param([string] $Command, [string[]] $Arguments)
    Write-Output "Running $([System.IO.Path]::GetFileName($Command)) $Arguments"
    & $Command @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Command exited with $LASTEXITCODE"
    }
}
function Initialize-HarepathProject {
    New-Item -ItemType Directory -Force -Path (Join-Path $Root 'out') | Out-Null
    # A fresh machine needs the pinned sources and Git provenance receipts
    # before the frozen checks can succeed.
    Invoke-HarepathBuildStep 'blood' @('pkg','fetch')
    Invoke-HarepathBuildStep 'blood' @('--frozen','pkg','fetch')
    # Blood freezes source revisions as well as dependencies. Accept the
    # current revision once, then lint, test and build that exact checkout.
    Invoke-HarepathBuildStep 'blood' @('--all-errors','check')
}
