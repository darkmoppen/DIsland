param([Parameter(Mandatory=$true)][string]$Binary,[int]$Seconds=12)
$ErrorActionPreference='Stop'
$path=(Resolve-Path -LiteralPath $Binary).Path
if (!$path.StartsWith((Join-Path $env:LOCALAPPDATA 'Temp\opencode\disland-release-'),[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Use an isolated QA executable from check-release-ui.ps1, not a live release.'
}
$p=Start-Process $path -PassThru
try {
    Start-Sleep -Seconds 3
    $p.Refresh()
    if ($p.HasExited) { throw 'The QA executable did not stay running' }
    $cpu=$p.TotalProcessorTime.TotalMilliseconds
    $elapsed=[Diagnostics.Stopwatch]::StartNew()
    Start-Sleep -Seconds $Seconds
    $p.Refresh()
    if ($p.HasExited) { throw 'The QA executable exited during sampling' }
    [pscustomobject]@{
        Binary=$path
        Seconds=[Math]::Round($elapsed.Elapsed.TotalSeconds,2)
        CpuMs=[Math]::Round($p.TotalProcessorTime.TotalMilliseconds-$cpu,1)
        OneCorePercent=[Math]::Round(100*($p.TotalProcessorTime.TotalMilliseconds-$cpu)/$elapsed.Elapsed.TotalMilliseconds,2)
    } | ConvertTo-Json -Compress
} finally {
    $p.Refresh()
    if (!$p.HasExited) {
        # This process was started from an isolated test path by this script.
        $null=$p.CloseMainWindow()
        if (!$p.WaitForExit(2500)) { $p.Kill(); $p.WaitForExit() }
    }
}
