[CmdletBinding()]
param([string] $Output = 'dist\Harepath.exe', [string] $VideoPrefix)
. (Join-Path $PSScriptRoot 'tools.ps1')
Push-Location -LiteralPath $Root
try {
    Initialize-HarepathProject
    $Arguments = @('scripts\direct3d.py','--output','out\Harepath-console.exe')
    if ($VideoPrefix) {
        Invoke-HarepathBuildStep 'python' @('scripts\video_pack.py','--prefix',$VideoPrefix,'--output',$Output)
        $Arguments += '--video'
    }
    Invoke-HarepathBuildStep 'python' $Arguments
    Invoke-HarepathBuildStep 'python' @('scripts\windows.py','out\Harepath-console.exe',$Output)
    Invoke-HarepathBuildStep 'python' @('tests\smoke.py',$Output)
} finally {
    Pop-Location
}
