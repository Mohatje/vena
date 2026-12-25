[CmdletBinding()]
param([string] $Output = 'dist\Vena.exe')
. (Join-Path $PSScriptRoot 'tools.ps1')
Push-Location -LiteralPath $Root
try {
    Initialize-VenaProject
    Invoke-VenaBuildStep 'blood' @('--frozen','build','--release','-o','out\Vena-console.exe')
    Invoke-VenaBuildStep 'python' @('scripts\windows.py','out\Vena-console.exe',$Output)
    Invoke-VenaBuildStep 'python' @('tests\smoke.py',$Output)
} finally {
    Pop-Location
}
