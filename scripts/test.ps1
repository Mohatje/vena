[CmdletBinding()]
param([switch] $Release, [switch] $Sanitize)
. (Join-Path $PSScriptRoot 'tools.ps1')
Push-Location -LiteralPath $Root
try {
    Initialize-HarepathProject
    Invoke-HarepathBuildStep 'blood' @('--frozen','lint','harepath')
    $TestArgs = @('--frozen','test','--timeout','90')
    if ($Sanitize -and $Release) { throw 'Choose either -Sanitize or -Release for this run' }
    $env:BLOOD_NO_VERDICT_CACHE = '1'
    if ($Sanitize) {
        Invoke-HarepathBuildStep 'python' @('tests/asan.py')
        $Resource = & $env:BLOOD_CC -print-resource-dir
        $env:Path = "$Resource\lib\windows;$env:Path"
    } elseif ($Release) {
        Invoke-HarepathBuildStep 'python' @('scripts/direct3d.py','--test')
    } else {
        Invoke-HarepathBuildStep 'blood' $TestArgs
    }

    $Flags = @('-std=c23','-D_WIN32_WINNT=0x0A00','-DUNICODE','-D_UNICODE','-DCOBJMACROS','-Wall','-Wextra','-Werror')
    $Libs = @('-lshell32','-lole32','-luuid','-ladvapi32','-luser32','-lcomctl32')
    if ($Sanitize) { $Flags += @('-fsanitize=address','-fuse-ld=lld') }
    foreach ($Case in @('shell','clipboard','guard','enum','read','notify','caption','shortcut','file_icon','recycle','decoder','terminal','launch')) {
        $Sources = @('native/windows.c',"tests/$($Case)_win.c")
        if ($Case -in @('notify','shell','caption')) { $Sources += @('native/changes_win.c','native/progress.c') }
        if ($Case -in @('guard','recycle')) { $Sources += 'native/progress.c' }
        if ($Case -eq 'file_icon') { $Sources += @('native/media_win.c','-lwindowscodecs','-lgdi32') }
        if ($Case -in @('terminal','read')) { $Sources = @("tests/$($Case)_win.c") }
        if ($Case -eq 'decoder') { $Sources = @('tests/decoder_win.c','-lmfuuid','-lstrmiids','-lwmcodecdspuuid','-lwinmm') }
        if ($Case -eq 'recycle') { $Sources += @('native/changes_win.c','native/trash_win.c') }
        $Exe = Join-Path $Root "out\$($Case)_test.exe"
        if ($Case -eq 'launch') {
            $Sources += @('-Wl,/subsystem:windows','-Wl,/entry:mainCRTStartup')
            $Exe = Join-Path $Root ("out\Harepath launch " + [char]0x6F22 + [char]0x5B57 + ".exe")
        }
        Invoke-HarepathBuildStep $env:BLOOD_CC ($Flags + $Sources + $Libs + @('-o',$Exe))
        # The shell test binds two immutable project sources by relative path.
        # The other tests create their temporary paths under out.
        if ($Case -eq 'launch') {
            $Probe = Start-Process -FilePath $Exe -ArgumentList '--parent' -WindowStyle Hidden -Wait -PassThru
            if ($Probe.ExitCode -ne 0) { throw "Shell probe exited with $($Probe.ExitCode)" }
            Write-Output 'Shell and Win+E launches with Unicode and spaces passed.'
        }
        elseif ($Case -eq 'shell') { Invoke-HarepathBuildStep $Exe @() }
        else {
            Push-Location -LiteralPath (Join-Path $Root 'out')
            try { Invoke-HarepathBuildStep $Exe @() } finally { Pop-Location }
        }
    }
} finally {
    Pop-Location
}
