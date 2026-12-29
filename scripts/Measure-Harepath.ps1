<#
.SYNOPSIS
Time a real Harepath gallery in a fresh process for each visit.
.DESCRIPTION
Local Windows x64 only. Use a flat, stable folder. The first visit is an
extra warm-up for the OS file cache, recorded separately. No saved Harepath
thumbnails or user preferences. The timer includes navigation, listing,
decoding, drawing and reading the complete pages back from the graphics
device. Process start is outside this timer. No paths are saved to the CSV.
.EXAMPLE
.\Measure-Harepath.ps1 -Folder D:\SamplePictures -Runs 5 -FourK
.EXAMPLE
.\scripts\Measure-Harepath.ps1 .\album -App .\out\preview\Harepath.exe -Csv .\visit.csv
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory,Position=0)][string]$Folder,
    [ValidateRange(1,31)][int]$Runs=3,
    [string]$App,
    [switch]$FourK,
    [string]$Csv
)
$ErrorActionPreference='Stop'
Set-StrictMode -Version Latest
if ([Environment]::OSVersion.Platform -ne 'Win32NT') { throw 'Use this script on Windows.' }
$directory=Get-Item -LiteralPath $Folder -Force
if ($directory -isnot [System.IO.DirectoryInfo] -or !$directory.Parent) {
    throw 'Choose a folder below the root of a drive.'
}
if (!$App) {
    $App=Join-Path $PSScriptRoot 'Windows\Harepath.exe'
    if (!(Test-Path -LiteralPath $App -PathType Leaf)) {
        throw 'Pass -App with the full path of a Harepath executable you trust.'
    }
}
$binary=Get-Item -LiteralPath $App -Force
if ($binary -isnot [System.IO.FileInfo] -or $binary.Extension -ne '.exe') {
    throw 'Expected a Harepath executable.'
}
if ($Csv) {
    $destination=$ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Csv)
    if ([IO.Path]::GetExtension($destination) -ne '.csv' -or (Test-Path -LiteralPath $destination)) {
        throw 'Use a new CSV filename.'
    }
}
$sha=(Get-FileHash -LiteralPath $binary.FullName -Algorithm SHA256).Hash
$width=1200
$height=750
$fixed=''
if ($FourK) { $width=3840; $height=2160; $fixed='--fixed-viewport ' }
$start=New-Object Diagnostics.ProcessStartInfo
$start.FileName=$binary.FullName
$start.WorkingDirectory=$binary.DirectoryName
$start.UseShellExecute=$false
$start.CreateNoWindow=$true
$start.RedirectStandardOutput=$true
$start.RedirectStandardError=$true
$literal=$directory.FullName.TrimEnd('\')
$start.Arguments='--no-settings '+$fixed+'--width '+$width+' --height '+$height+' --bench-library "'+$literal+'"'
foreach ($name in 'HAREPATH_BENCH_CACHE','BLOOD_THREADS','HAREPATH_DIRECT_GPU','BLOOD_UI_FORCE_WARP','HAREPATH_VIDEO_CPU') {
    $start.EnvironmentVariables.Remove($name)
}
function Invoke-HarepathVisit {
    param([int]$Index)
    $proc=New-Object Diagnostics.Process
    $proc.StartInfo=$start
    $started=$false
    try {
        $started=$proc.Start()
        if (!$started) { throw 'Could not start Harepath.' }
        $stdout=$proc.StandardOutput.ReadToEndAsync()
        $stderr=$proc.StandardError.ReadToEndAsync()
        if (!$proc.WaitForExit(3650000)) { throw 'The visit timed out.' }
        $text=$stdout.Result+[Environment]::NewLine+$stderr.Result
        if ($proc.ExitCode -ne 0) { throw "Harepath could not complete visit $Index. Exit code $($proc.ExitCode)." }
    } finally {
        if ($started -and !$proc.HasExited) { $proc.Kill(); $proc.WaitForExit() }
        $proc.Dispose()
    }
    $values=@{}
    foreach ($match in [regex]::Matches($text,'\b([a-z_0-9]+)=([0-9]+)\b')) {
        $values[$match.Groups[1].Value]=[long]$match.Groups[2].Value
    }
    foreach ($key in 'entries','pages','covered','last','view_width','view_height','shown_cells','missing_cells',
                      'decoded','fallback','elapsed_us','viewport_us','first_picture_us','disk_hits','disk_writes') {
        if (!$values.ContainsKey($key)) { throw "Missing $key. Use Harepath 0.6.0 or later." }
    }
    if ($values.view_width -ne $width -or $values.view_height -ne $height) {
        throw 'The desktop changed the window size. Try -FourK for a fixed offscreen surface.'
    }
    if ($values.pages -lt 1 -or $values.entries -ne $values.last -or $values.entries -ne $values.covered -or
        $values.disk_hits -or $values.disk_writes -or $values.elapsed_us -le 0) {
        throw 'The visit was incomplete or used saved thumbnails.'
    }
    $phase=if (!$Index) { 'Warm-up' } else { "Run $Index" }
    $seconds=[Math]::Round($values.elapsed_us/1000000.0,6)
    Write-Host ("{0,-8} {1,9:F3} s   {2} entries   {3} pages   {4} drawn cells   {5} missing" -f
        $phase,$seconds,$values.entries,$values.pages,$values.shown_cells,$values.missing_cells)
    [pscustomobject][ordered]@{
        visit=$Index; width=$width; height=$height; entries=$values.entries; pages=$values.pages
        drawn_cells=$values.shown_cells; missing_cells=$values.missing_cells; decode_attempts=$values.decoded
        fallbacks=$values.fallback; first_picture_us=$values.first_picture_us; first_page_us=$values.viewport_us
        elapsed_us=$values.elapsed_us; disk_hits=$values.disk_hits; disk_writes=$values.disk_writes; sha256=$sha
    }
}

Write-Host "Harepath  |  $width x $height  |  no saved thumbnails  |  app already open"
Write-Host 'The OS cache may be warm. The first visit is excluded from the median.'
$records=@(for ($i=0; $i -le $Runs; $i++) { Invoke-HarepathVisit $i })
if ($Csv) {
    $data=($records | ConvertTo-Csv -NoTypeInformation) -join [Environment]::NewLine
    $bytes=[Text.Encoding]::UTF8.GetBytes($data+[Environment]::NewLine)
    $stream=[IO.File]::Open($destination,[IO.FileMode]::CreateNew,[IO.FileAccess]::Write,[IO.FileShare]::None)
    try { $stream.Write($bytes,0,$bytes.Length) } finally { $stream.Dispose() }
}
$first=$records[0]
if ($first.entries -eq 0) { throw 'This folder contains no visible entries.' }
foreach ($row in $records) {
    if ($row.entries -ne $first.entries -or $row.pages -ne $first.pages -or $row.drawn_cells -ne $first.drawn_cells -or
        $row.missing_cells -ne $first.missing_cells) {
        throw 'Coverage changed between visits. Use a stable folder and try again.'
    }
}
$times=@($records | Select-Object -Skip 1 -ExpandProperty elapsed_us | Sort-Object)
$middle=[int][Math]::Floor($Runs/2)
$median=if ($Runs%2) { $times[$middle] } else { ($times[$middle-1]+$times[$middle])/2.0 }
Write-Host ("Median over {0} measured visits  {1:F3} s" -f $Runs,($median/1000000.0))
Write-Host 'Entries include folders and non-media. Drawn cells include overlap on the last page.'
if (@($records | Where-Object { $_.missing_cells -or $_.fallbacks -or $_.decode_attempts -ne $_.entries }).Count) {
    Write-Warning 'Some entries did not produce thumbnails, or requests repeated. Use this as a folder visit time only.'
}
