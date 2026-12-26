[CmdletBinding()]
param([string] $Output = 'dist\Vena.exe', [string] $VideoPrefix)
. (Join-Path $PSScriptRoot 'tools.ps1')
Push-Location -LiteralPath $Root
try {
    Initialize-VenaProject
    $Arguments = @('scripts\direct3d.py','--output','out\Vena-console.exe')
    if ($VideoPrefix) {
        Invoke-VenaBuildStep 'python' @('scripts\video_pack.py','--prefix',$VideoPrefix,'--output',$Output)
        $Arguments += '--video'
    }
    Invoke-VenaBuildStep 'python' $Arguments
    Invoke-VenaBuildStep 'python' @('scripts\windows.py','out\Vena-console.exe',$Output)
    Invoke-VenaBuildStep 'python' @('tests\smoke.py',$Output)
} finally {
    Pop-Location
}
