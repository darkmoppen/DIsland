#requires -Version 5.1
[CmdletBinding(DefaultParameterSetName='Audit')]
param(
    [Parameter(Mandatory=$true,ParameterSetName='Audit')][string]$SourceRoot,
    [Parameter(Mandatory=$true,ParameterSetName='Live')][switch]$LiveCapture,
    [string]$OutputDirectory = (Join-Path ([Environment]::GetFolderPath('Desktop')) 'Disland-Audits'),
    [string]$ReferenceDirectory,
    [switch]$OpenReport,
    [Parameter(ParameterSetName='Audit')]
    [switch]$RunExistingSmoke
)
$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT' -or ![Environment]::UserInteractive) {
    throw 'Run this script in a signed-in, unlocked Windows desktop session.'
}
if ($PSVersionTable.PSEdition -ne 'Desktop' -or ![Environment]::Is64BitProcess) {
    throw 'Launch this runner with 64-bit Windows PowerShell 5.1 (powershell.exe).'
}
$appVersion = 'Running executable'
$mainCppSha256 = $null
if (!$LiveCapture) {
    $resolvedSource = (Resolve-Path -LiteralPath $SourceRoot).ProviderPath
    foreach($part in 'src\main.cpp','build.cmd','VERSION') {
        if (!(Test-Path -LiteralPath (Join-Path $resolvedSource $part) -PathType Leaf)) {
            throw 'SourceRoot must point to the extracted DISLAND-source folder containing build.cmd.'
        }
    }
    $appVersion = (Get-Content -Raw -LiteralPath (Join-Path $resolvedSource 'VERSION')).Trim()
    $mainCppSha256 = (Get-FileHash -LiteralPath (Join-Path $resolvedSource 'src\main.cpp')).Hash
}
$runId = [Guid]::NewGuid().ToString('N').Substring(0,12)
$mainClass = "DIslandAudit$runId"
$name = 'Disland-Audit-' + (Get-Date -Format 'yyyyMMdd-HHmmss') + '-' + $runId.Substring(0,4)
$outputRoot = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputDirectory)
$reportRoot = Join-Path $outputRoot $name
$pictures = Join-Path $reportRoot 'snapshots'
$referenceOut = Join-Path $reportRoot 'references'
$tempRoot = Join-Path ([IO.Path]::GetTempPath()) ("DislandAudit-" + $runId)
$buildRoot = Join-Path $tempRoot 'build'
$stateRoot = Join-Path $tempRoot 'state'
$null = New-Item -ItemType Directory -Force -Path $pictures,$referenceOut,$buildRoot,$stateRoot
$stateDump = Join-Path $stateRoot 'audit.tsv'
$buildLog = Join-Path $reportRoot 'build.log'
'Build has not started.' | Set-Content -LiteralPath $buildLog -Encoding UTF8
Write-Host "Writing audit output to $reportRoot"
$script:records = New-Object 'System.Collections.Generic.List[object]'
$script:mainWindow = [IntPtr]::Zero
$script:process = $null
$script:runIssue = ''
$manifest = [ordered]@{
    schema = 1
    run = $name
    created = (Get-Date).ToString('o')
    appVersion = $appVersion
    mainCppSha256 = $mainCppSha256
    os = [Environment]::OSVersion.VersionString
    captureMode = 'Instrumented source build with synthetic music, battery, weather, network, recording, tasks and Shelf data. Windows shell replacement, global shortcuts and clipboard writes bypassed. Audit-only Settings and widget windows may be raised without taking focus to capture their appearance.'
    monitor = $null
    processMetrics = @()
}
. (Join-Path $PSScriptRoot 'Prepare-DislandAudit.ps1')

function Invoke-Probe([int]$Op,[int]$Value=0) {
    if ($script:process.HasExited) { throw 'The audit Disland process exited.' }
    if (![DislandAuditNative]::IsOwner($script:mainWindow,$script:process.Id)) { throw 'Lost the audit window.' }
    if ([DislandAuditNative]::Send($script:mainWindow,0x804E,$Op,$Value) -ne 1) {
        throw "Disland rejected audit operation $Op with argument $Value."
    }
}

function Read-Probe {
    Invoke-Probe 1
    $state = @{}
    $windows = @{}
    $controls = New-Object 'System.Collections.Generic.List[object]'
    foreach($line in [IO.File]::ReadAllLines($stateDump,[Text.Encoding]::UTF8)) {
        $part = $line.Split([char]9)
        switch ($part[0]) {
            'state' { $state[$part[1]] = $part[2] }
            'window' {
                $windows[$part[1]] = [pscustomobject]@{
                    name=$part[1]; handle=[IntPtr]([long]$part[2])
                    left=[int]$part[3]; top=[int]$part[4]; width=[int]$part[5]; height=[int]$part[6]
                }
            }
            default {
                if ($part.Length -lt 7) { continue }
                $controls.Add([pscustomobject]@{
                    type=$part[0]; surface=$part[1]; left=[int]$part[2]; top=[int]$part[3]
                    right=[int]$part[4]; bottom=[int]$part[5]; text=$part[6]
                })
            }
        }
    }
    [pscustomobject]@{state=$state;windows=$windows;controls=$controls.ToArray()}
}

function Wait-Rendered {
    $clock = [Diagnostics.Stopwatch]::StartNew()
    do {
        Start-Sleep -Milliseconds 65
        $ui = Read-Probe
        if ($ui.state.morph -eq '1') { return $ui }
    } while ($clock.ElapsedMilliseconds -lt 3000)
    throw 'The main Disland surface did not settle within 3 seconds.'
}

function Send-AuditInput([string]$Surface,[uint32]$Message,[long]$WParam=0,[long]$LParam=0) {
    $ui = Read-Probe
    $target = $ui.windows[$Surface]
    if (!$target) { throw "Surface $Surface is hidden." }
    if (![DislandAuditNative]::IsOwner($target.handle,$script:process.Id)) { throw "Lost surface $Surface." }
    $null = [DislandAuditNative]::Send($target.handle,$Message,$WParam,$LParam)
}

function Write-AuditText([string]$Value,[string]$Surface='main') {
    $ui = Read-Probe
    $target = $ui.windows[$Surface]
    if (!$target -or ![DislandAuditNative]::IsOwner($target.handle,$script:process.Id)) { throw "Cannot type into $Surface." }
    foreach($character in $Value.ToCharArray()) {
        $null = [DislandAuditNative]::Send($target.handle,0x102,[int]$character,0)
    }
}

function Find-Button([string]$Surface,[string]$Text,[switch]$TopmostLabel) {
    $ui = Wait-Rendered
    $target = $ui.windows[$Surface]
    if (!$target -or ![DislandAuditNative]::IsOwner($target.handle,$script:process.Id)) { throw "Cannot click $Surface." }
    $buttons = @($ui.controls | Where-Object { $_.surface -eq $Surface -and $_.type -eq 'button' })
    $matches = @($ui.controls | Where-Object { $_.surface -eq $Surface -and $_.type -eq 'label' -and $_.text -ceq $Text })
    $points = @(foreach($label in $matches) {
        for ($index=$buttons.Count-1; $index -ge 0; $index--) {
            $hit=$buttons[$index]
            $left=[Math]::Max($label.left,$hit.left)
            $right=[Math]::Min($label.right,$hit.right)
            $top=[Math]::Max($label.top,$hit.top)
            $bottom=[Math]::Min($label.bottom,$hit.bottom)
            # A footer button can overlap the center of a clipped content label.
            if ($right-$left -lt .7*($label.right-$label.left) -or
                $bottom-$top -lt [Math]::Max(8,.65*($label.bottom-$label.top))) { continue }
            $x=[int](($left+$right)/2)
            $y=[int](($top+$bottom)/2)
            $front=$buttons | Where-Object { $x -gt $_.left -and $x -lt $_.right -and $y -gt $_.top -and $y -lt $_.bottom } | Select-Object -Last 1
            if ($front.left -eq $hit.left -and $front.right -eq $hit.right -and
                $front.top -eq $hit.top -and $front.bottom -eq $hit.bottom) {
                [pscustomobject]@{x=$x;y=$y;handle=$target.handle}
                break
            }
        }
    })
    if ($TopmostLabel -and $points.Count) { return ($points | Sort-Object y,x | Select-Object -First 1) }
    if ($points.Count -gt 1) { throw "Found multiple visible '$Text' buttons on $Surface." }
    if ($points.Count -eq 1) { return $points[0] }
}

function Click-Label([string]$Surface,[string]$Text,[switch]$FindByScrolling,[switch]$TopmostLabel) {
    $point = Find-Button $Surface $Text -TopmostLabel:$TopmostLabel
    if (!$point -and $FindByScrolling) {
        $ui=Read-Probe
        $scope=if($Surface -eq 'settings'){'settings'}else{'main'}
        $op=if($Surface -eq 'settings'){5}else{6}
        $max=[Math]::Ceiling([double]::Parse($ui.state["$scope-max"],[Globalization.CultureInfo]::InvariantCulture))
        for($offset=0; $offset -lt $max -and !$point; $offset+=90){
            Invoke-Probe $op ([int][Math]::Min($max,$offset+90))
            $point=Find-Button $Surface $Text -TopmostLabel:$TopmostLabel
        }
    }
    if (!$point) { throw "No visible '$Text' button on $Surface." }
    [DislandAuditNative]::Click($point.handle,$point.x,$point.y)
}

function Assert-State($Ui,[string]$Key,[string]$Expected) {
    if ([string]$Ui.state[$Key] -cne $Expected) {
        throw "Expected $Key=$Expected. Observed $($Ui.state[$Key])."
    }
}

function Save-AuditFrame($Ui,[string]$Id,[string]$Surface,[string]$Frame='',[int]$Elapsed=-1) {
    $window = $Ui.windows[$Surface]
    if (!$window) { throw "No visible $Surface surface." }
    $suffix = if($Frame){"-$Frame"}else{''}
    $file = "$Id$suffix.png"
    $path = Join-Path $pictures $file
    $x=$window.left; $y=$window.top; $w=$window.width; $h=$window.height
    if ($Surface -eq 'settings') {
        $rect = New-Object DislandAuditNative+Box
        if ([DislandAuditNative]::GetWindowRect($window.handle,[ref]$rect)) {
            $x=$rect.Left; $y=$rect.Top; $w=$rect.Right-$x; $h=$rect.Bottom-$y
        }
    }
    if (!$LiveCapture -and ($Surface -eq 'settings' -or $Surface.StartsWith('widget-'))) {
        [DislandAuditNative]::RaiseForCapture($window.handle,$script:process.Id)
    }
    [DislandAuditNative]::Save($window.handle,$script:process.Id,$x,$y,$w,$h,$path)
    [pscustomobject]@{
        file="snapshots/$file"; requested=$Frame; elapsedMs=$Elapsed
        width=$w; height=$h; sha256=''
        morph=$Ui.state.morph
    }
}

function Add-Manual([string]$Group,[string]$Id,[string]$Title,[string]$Notes) {
    $script:records.Add([pscustomobject]@{
        id=$Id;group=$Group;title=$Title;status='Manual';method='Real Windows / hardware';notes=$Notes
        frames=@();state=@{};inventory=@();reference=''
    })
}

function Add-Case([string]$Group,[string]$Id,[string]$Title,[string]$Surface,[scriptblock]$Setup,
                  [scriptblock]$Check=$null,[string]$Method='Fixture navigation',[string]$Notes='') {
    Write-Host ("  " + $Id)
    $item = [pscustomobject]@{
        id=$Id;group=$Group;title=$Title;status='Captured';method=$Method;notes=$Notes
        frames=@();state=@{};inventory=@();reference=''
    }
    $failure = ''
    try { & $Setup | Out-Null } catch { $failure=$_.Exception.Message }
    try {
        $ui = Wait-Rendered
        $item.state = $ui.state
        $item.inventory = @($ui.controls | Where-Object { $_.surface -eq $Surface })
        if (!$failure -and $Check) {
            try { & $Check $ui | Out-Null; $item.status='Passed' } catch { $failure=$_.Exception.Message }
        }
        $item.frames = @(Save-AuditFrame $ui $Id $Surface)
        $item.frames[0].sha256=(Get-FileHash -LiteralPath (Join-Path $reportRoot $item.frames[0].file)).Hash
    } catch {
        if (!$failure) {
            if ($item.status -ne 'Passed') { $item.status='Blocked' }
            $item.notes = ($item.notes + ' Screenshot unavailable. ' + $_.Exception.Message).Trim()
        }
    }
    if ($failure) { $item.status='Failed'; $item.notes = ($item.notes + ' ' + $failure).Trim() }
    $script:records.Add($item)
    if ($script:process.HasExited) { throw 'The audit Disland process exited during traversal.' }
}

function Add-Animation([string]$Group,[string]$Id,[string]$Title,[string]$Surface,[scriptblock]$Setup,[scriptblock]$Trigger,[string]$Notes='') {
    Write-Host ("  " + $Id)
    $item = [pscustomobject]@{
        id=$Id;group=$Group;title=$Title;status='Captured';method='Timed desktop samples';notes=$Notes
        frames=@();state=@{};inventory=@();reference=''
    }
    try {
        & $Setup | Out-Null
        $ui = Wait-Rendered
        if ($ui.windows.ContainsKey($Surface)) { $item.frames += Save-AuditFrame $ui $Id $Surface 'before' }
        $clock = [Diagnostics.Stopwatch]::StartNew()
        & $Trigger | Out-Null
        foreach($offset in 0,45,90,160,260,420,700) {
            $left = $offset - $clock.ElapsedMilliseconds
            if ($left -gt 0) { Start-Sleep -Milliseconds $left }
            $ui = Read-Probe
            if (!$ui.windows.ContainsKey($Surface)) { continue }
            $actual = [int]$clock.ElapsedMilliseconds
            try { $item.frames += Save-AuditFrame $ui $Id $Surface ("{0:D3}ms" -f $offset) $actual }
            catch { $item.notes += " Sample at ${offset}ms: $($_.Exception.Message)" }
        }
        $item.state = $ui.state
        $item.inventory = @($ui.controls | Where-Object { $_.surface -eq $Surface })
        foreach($frame in $item.frames){$frame.sha256=(Get-FileHash -LiteralPath (Join-Path $reportRoot $frame.file)).Hash}
        if ($item.frames.Count -lt 2) { $item.status='Blocked'; $item.notes+=' Fewer than two samples were captured.' }
        elseif (@($item.frames.sha256 | Sort-Object -Unique).Count -eq 1) { $item.notes+=' Sample images are identical.' }
    } catch { $item.status='Blocked'; $item.notes += ' ' + $_.Exception.Message }
    $script:records.Add($item)
}

function Add-ScrollViews([string]$Group,[string]$Id,[string]$Title,[string]$Surface,[int]$Op) {
    $ui = Wait-Rendered
    $scope = if($Surface -eq 'settings'){'settings'}else{'main'}
    $max = [Math]::Ceiling([double]::Parse($ui.state["$scope-max"],[Globalization.CultureInfo]::InvariantCulture))
    $window = $ui.windows[$Surface]
    if (!$window -or $max -le 0) { return }
    # Views overlap to retain controls near the boundaries.
    $step = [Math]::Max(65,[Math]::Min(170,[Math]::Floor($window.height/4)))
    $count = 0
    for ($offset=$step; $count -lt 40; $offset+=$step) {
        $seek = [int][Math]::Min($offset,$max)
        $count++
        Add-Case $Group ('{0}-scroll-{1:00}' -f $Id,$count) "$Title (scroll $seek)" $Surface { Invoke-Probe $Op $seek }
        if ($seek -eq $max) { break }
    }
    if($seek -lt $max){ Add-Manual $Group "$Id-scroll-remainder" "$Title continued" "Scroll beyond $seek to review the rest of this section." }
    Invoke-Probe $Op 0
}

function Escape-Html($Value) { [Net.WebUtility]::HtmlEncode([string]$Value) }

function Build-AuditExecutable {
    $workerLog = Join-Path $buildRoot 'build-log.txt'
    $stdout = Join-Path $tempRoot 'build-stdout.log'
    $stderr = Join-Path $tempRoot 'build-stderr.log'
    $start = [Diagnostics.ProcessStartInfo]::new()
    $start.FileName = $env:ComSpec
    $start.Arguments = '/d /c build.cmd /nopause'
    $start.WorkingDirectory = $buildRoot
    $start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.EnvironmentVariables['DI_DIST'] = 'dist'
    $builder = $null
    try {
        Write-Host 'Building the audit copy with the Disland toolchain...'
        $builder = [Diagnostics.Process]::Start($start)
        $consoleOutput = $builder.StandardOutput.ReadToEndAsync()
        $errorOutput = $builder.StandardError.ReadToEndAsync()
        while (!$builder.WaitForExit(15000)) {
            Write-Host 'Disland build is still running...'
        }
        $code = $builder.ExitCode
        [IO.File]::WriteAllText($stdout,$consoleOutput.GetAwaiter().GetResult())
        [IO.File]::WriteAllText($stderr,$errorOutput.GetAwaiter().GetResult())
    } finally {
        if ($builder) { $builder.Dispose() }
        $sections = foreach ($entry in @(
            @{ Name='Compiler and test output'; Path=$workerLog },
            @{ Name='Build console'; Path=$stdout },
            @{ Name='Build standard error'; Path=$stderr }
        )) {
            if (Test-Path -LiteralPath $entry.Path -PathType Leaf) {
                $output = if ($entry.Path -eq $workerLog) {
                    Get-Content -LiteralPath $entry.Path -Raw -ErrorAction SilentlyContinue
                } else {
                    [IO.File]::ReadAllText($entry.Path)
                }
                if ($output) { "=== $($entry.Name) ==="; $output }
            }
        }
        $sections -join "`r`n" | Set-Content -LiteralPath $buildLog -Encoding UTF8
    }
    $exe = Join-Path $buildRoot 'dist\DIsland.exe'
    if ($code -ne 0 -or !(Test-Path -LiteralPath $exe -PathType Leaf)) {
        $lines = @(Get-Content -LiteralPath $buildLog)
        $errors = @($lines | Where-Object {
            $_ -match '(?i)(\b(?:fatal\s+)?error\s+[A-Z]+\d+\b|^\s*ERROR:|PSSecurityException|cannot be loaded because|cannot find the (?:file|path)|was not found)'
        } | Select-Object -Unique -First 8)
        if (!$errors.Count) {
            $errors = @($lines | Where-Object { $_.Trim() } | Select-Object -Last 12)
        }
        foreach ($line in $errors) { Write-Host $line }
        $first = if ($errors.Count) { $errors[0].Trim() } else { 'No diagnostic was printed by the build.' }
        throw "Disland build failed (exit $code). $first Full log: $buildLog"
    }
    return $exe
}

function Invoke-LiveCapture {
    $running = @(Get-Process -Name DIsland -ErrorAction SilentlyContinue)
    if ($running.Count -ne 1) { throw 'Start one copy of DIsland before running -LiveCapture.' }
    $script:process = $running[0]
    $manifest.captureMode = 'Manually selected views from the running Disland executable. No build, control traversal, or assertions are performed in this mode.'
    $version = $script:process.FileVersionInfo.FileVersion
    if ($version) { $manifest.appVersion = $version }
    $script:mainWindow = [DislandAuditNative]::Find($script:process.Id,'DIslandMain')
    'Live capture used the running app. No build was run.' | Set-Content -LiteralPath $buildLog -Encoding UTF8
    Write-Host 'Use labels such as dashboard, music-playing, shelf, or settings. After entering a label, you have 6 seconds to show that screen in Disland.'
    $sequence = 0
    while (!$script:process.HasExited) {
        $label = Read-Host 'Screenshot label (blank to finish)'
        if ([string]::IsNullOrWhiteSpace($label)) { break }
        $sequence++
        $slug = ($label.ToLowerInvariant() -replace '[^a-z0-9-]+','-').Trim('-')
        if ($slug.Length -gt 50) { $slug = $slug.Substring(0,50).TrimEnd('-') }
        if (!$slug) { $slug = 'view' }
        $id = if ($script:records.id -contains $slug) { "live-$sequence-$slug" } else { $slug }
        Write-Host "Open '$label' in Disland and move this console out of the way..."
        Start-Sleep -Seconds 6
        $entry = [pscustomobject]@{
            id=$id;group='Live screenshots';title=$label;status='Blocked';method='Manual screenshots'
            notes='';frames=@();state=@{};inventory=@();reference=''
        }
        $index=0
        foreach ($surface in [DislandAuditNative]::VisibleSurfaces($script:process.Id)) {
            $index++
            $bounds=$surface.Bounds
            $ui = @{ windows=@{ live=@{ handle=$surface.Handle;left=$bounds.Left;top=$bounds.Top;width=($bounds.Right-$bounds.Left);height=($bounds.Bottom-$bounds.Top) } }; state=@{} }
            try {
                $entry.frames += Save-AuditFrame $ui "$id-$index" 'live'
            } catch {
                $entry.notes += "$($surface.ClassName): $($_.Exception.Message) "
            }
        }
        if ($entry.frames.Count) { $entry.status='Captured' }
        elseif (!$entry.notes) { $entry.notes='No visible Disland window was found.' }
        $script:records.Add($entry)
        Write-Host ("Saved {0} image(s) for {1}. {2}" -f $entry.frames.Count,$label,$entry.notes)
    }
    if (!@($script:records | Where-Object { $_.frames.Count }).Count) {
        $script:runIssue = 'No Disland screenshots were captured in this session.'
    }
}

function Write-Report {
    $all = $script:records.ToArray()
    if ($ReferenceDirectory) {
        foreach($item in $all) {
            $source = Join-Path $ReferenceDirectory ($item.id + '.png')
            if (Test-Path -LiteralPath $source -PathType Leaf) {
                $file = $item.id+'.png'
                Copy-Item -LiteralPath $source -Destination (Join-Path $referenceOut $file)
                $item.reference = "references/$file"
            }
        }
    }
    $manifest['runIssue'] = $script:runIssue
    $manifest['cases'] = $all
    $manifest | ConvertTo-Json -Depth 11 | Set-Content -LiteralPath (Join-Path $reportRoot 'coverage.json') -Encoding UTF8
    $rows = @(foreach($item in $all) {
        $labelCount = @($item.inventory | Where-Object type -eq 'label').Count
        $buttonCount = @($item.inventory | Where-Object type -eq 'button').Count
        $sliderCount = @($item.inventory | Where-Object type -eq 'slider').Count
        [pscustomobject]@{ Id=$item.id; Area=$item.group; Scenario=$item.title; Status=$item.status
            Method=$item.method; Images=$item.frames.Count; Labels=$labelCount; ClickRegions=$buttonCount; Sliders=$sliderCount; Notes=$item.notes }
    })
    $rows | Export-Csv -LiteralPath (Join-Path $reportRoot 'coverage.csv') -Encoding UTF8 -NoTypeInformation
    $html = New-Object Text.StringBuilder
    $null = $html.AppendLine(@'
<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Disland UI audit</title><style>
*{box-sizing:border-box}body{max-width:1230px;margin:auto;padding:30px;background:#14181d;color:#ebf0f5;font:15px/1.55 system-ui,sans-serif}
a{color:#a9d6ff}h1,h2,h3{line-height:1.18}h1{font-size:38px;margin:0 0 10px}h2{margin-top:34px}
nav ul{display:flex;flex-wrap:wrap;gap:8px 24px;padding:0;list-style:none}article{background:#1e252d;border:1px solid #344151;border-radius:12px;padding:15px;margin:10px 0}
article h3{margin:0 0 8px}.status{font-weight:700}.Passed{color:#a1dfb7}.Captured{color:#b4d6ff}.Blocked,.Manual{color:#f5d39a}.Failed{color:#ffada9}
.gallery{display:flex;flex-wrap:wrap;gap:12px;margin:16px 0}figure{flex:1 1 260px;max-width:100%;margin:0;min-width:0}
.gallery.animation figure{flex:1 1 190px;max-width:48%}img{display:block;max-width:100%;height:auto;max-height:490px;object-fit:contain;object-position:left top;border:1px solid #465363;border-radius:5px}
figcaption{font-size:.83rem;color:#bdcbd9;margin-top:5px}code{overflow-wrap:anywhere}summary{cursor:pointer}small{color:#c0cbd8}
table{border-collapse:collapse;width:100%;text-align:left}th,td{padding:6px 10px;border-bottom:1px solid #465363} .warning{border-left:4px solid #ffada9;padding-left:12px}
</style></head><body><header><h1>Disland UI audit</h1>
'@)
    $null = $html.AppendLine("<p>$(Escape-Html $manifest.appVersion) &middot; $(Escape-Html $manifest.os) &middot; $(Escape-Html $manifest.created)</p>")
    if($script:runIssue){$null=$html.AppendLine("<p class='warning'>$(Escape-Html $script:runIssue)</p>")}
    $null=$html.AppendLine('<p><a href="coverage.csv">Coverage table</a> &middot; <a href="coverage.json">State and control inventory</a> &middot; <a href="build.log">Build log</a></p>')
    $null=$html.AppendLine('<p><strong>Passed</strong> means an explicit assertion matched. <strong>Captured</strong> means visual evidence is available. <strong>Failed</strong> means an attempted action or assertion failed. <strong>Blocked</strong> means usable evidence could not be captured. <strong>Manual</strong> gives a remaining real-system check. Pixel similarity and design quality require review.</p>')
    $null=$html.AppendLine("<p>$(Escape-Html $manifest.captureMode) Captures are cropped from the live desktop. A transparent surface may include wallpaper or another window. Drawn text inventory may contain partially clipped labels.</p>")
    if($manifest.processMetrics.Count){
        $null=$html.AppendLine('<h2>Idle sample</h2><table><thead><tr><th>State</th><th>Wall seconds</th><th>CPU milliseconds</th><th>Working set MiB</th></tr></thead><tbody>')
        foreach($sample in $manifest.processMetrics){
            $null=$html.AppendLine("<tr><td>$(Escape-Html $sample.state)</td><td>$($sample.seconds)</td><td>$($sample.cpuMilliseconds)</td><td>$($sample.workingSetMiB)</td></tr>")
        }
        $null=$html.AppendLine('</tbody></table>')
    }
    $null=$html.AppendLine('<h2>Coverage</h2><table><thead><tr><th>Status</th><th>Scenarios</th></tr></thead><tbody>')
    foreach($status in 'Passed','Captured','Failed','Blocked','Manual'){
        $n=@($all | Where-Object status -eq $status).Count
        $null=$html.AppendLine("<tr><td class='$status'>$status</td><td>$n</td></tr>")
    }
    $null=$html.AppendLine('</tbody></table><h2>Comparison</h2><p>Use the matching scenario ID to align the original app, approved preview, or Caelestia reference with each capture. Compare panel footprint, hierarchy, typography, hit targets, clipping, motion timing and the user flow. Animation timestamps show when the script requested the screen sample. They are approximate.</p><nav><ul>')
    $groups = @($all | Group-Object group)
    for($i=0;$i -lt $groups.Count;$i++){ $null=$html.AppendLine("<li><a href='#area-$i'>$(Escape-Html $groups[$i].Name)</a></li>") }
    $null=$html.AppendLine('</ul></nav>')
    for($i=0;$i -lt $groups.Count;$i++){
        $area = $groups[$i]
        $null=$html.AppendLine("<section id='area-$i'><h2>$(Escape-Html $area.Name)</h2>")
        foreach($item in $area.Group){
            $id=Escape-Html $item.id
            $null=$html.AppendLine("<article id='$id'><h3>$(Escape-Html $item.title)</h3><p><span class='status $($item.status)'>$($item.status)</span> &middot; $(Escape-Html $item.method) &middot; <a href='#$id'><code>$id</code></a></p>")
            if($item.notes){$null=$html.AppendLine("<p>$(Escape-Html $item.notes)</p>")}
            if($item.frames.Count -or $item.reference){
                $class=if($item.frames.Count -gt 1){'gallery animation'}else{'gallery'}
                $null=$html.AppendLine("<div class='$class'>")
                foreach($frame in $item.frames){
                    $alt=if($frame.elapsedMs -ge 0){"$($frame.requested) target, $($frame.elapsedMs) ms sampled, morph $($frame.morph)"}elseif($frame.requested){'Before interaction'}else{'Disland capture'}
                    $null=$html.AppendLine("<figure><a href='$($frame.file)'><img loading='lazy' alt='$(Escape-Html $alt)' src='$($frame.file)'></a><figcaption>$(Escape-Html $alt)</figcaption></figure>")
                }
                if($item.reference){ $null=$html.AppendLine("<figure><a href='$($item.reference)'><img loading='lazy' alt='Supplied reference' src='$($item.reference)'></a><figcaption>Supplied reference</figcaption></figure>") }
                $null=$html.AppendLine('</div>')
            }
            if($item.inventory.Count){
                $labels=@($item.inventory | Where-Object type -eq 'label' | ForEach-Object text | Sort-Object -Unique)
                $buttons=@($item.inventory | Where-Object type -eq 'button').Count
                $sliders=@($item.inventory | Where-Object type -eq 'slider').Count
                $null=$html.AppendLine("<details><summary>$buttons click regions, $sliders slider regions, $($labels.Count) drawn labels</summary><p>$(Escape-Html ($labels -join ' · '))</p></details>")
            }
            $null=$html.AppendLine('</article>')
        }
        $null=$html.AppendLine('</section>')
    }
    $null=$html.AppendLine('</body></html>')
    $reportPath = Join-Path $reportRoot 'report.html'
    [IO.File]::WriteAllText($reportPath,$html.ToString(),[Text.Encoding]::UTF8)
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $bundle = Join-Path $outputRoot ($name+'.zip')
    [IO.Compression.ZipFile]::CreateFromDirectory($reportRoot,$bundle,[IO.Compression.CompressionLevel]::Optimal,$true)
    $captureCount = @($all | ForEach-Object { $_.frames } | Where-Object { $_ }).Count
    Write-Host "`nScreenshots saved: $captureCount"
    foreach ($path in $reportPath,$buildLog,$bundle) {
        $item=Get-Item -LiteralPath $path
        Write-Host ("{0}  ({1} bytes)" -f $item.FullName,$item.Length)
    }
    if ($OpenReport) {
        try { Invoke-Item -LiteralPath $reportPath }
        catch { Write-Warning "Could not open the report automatically: $($_.Exception.Message)" }
    }
}

. (Join-Path $PSScriptRoot 'DislandAuditCases.ps1')

try {
    Add-Type -AssemblyName System.Drawing
    if (!('DislandAuditNative' -as [type])) {
        Add-Type -Path (Join-Path $PSScriptRoot 'DislandAuditNative.cs') -ReferencedAssemblies 'System.Drawing.dll'
    }
    [DislandAuditNative]::UsePhysicalPixels()
    if ($LiveCapture) {
        Invoke-LiveCapture
    } else {
        Write-Host 'Preparing an isolated copy of Disland...'
        Prepare-AuditSource
        $bitmap = [Drawing.Bitmap]::new(640,400)
        try {
            $graphics = [Drawing.Graphics]::FromImage($bitmap)
            try {
                $brush = [Drawing.Drawing2D.LinearGradientBrush]::new(
                    [Drawing.Rectangle]::new(0,0,640,400),
                    [Drawing.Color]::FromArgb(36,52,75),[Drawing.Color]::FromArgb(89,133,114),[single]45)
                try { $graphics.FillRectangle($brush,0,0,640,400) } finally { $brush.Dispose() }
                $graphics.FillEllipse([Drawing.Brushes]::Moccasin,432,64,89,89)
                $graphics.FillEllipse([Drawing.Brushes]::MidnightBlue,10,186,710,350)
            } finally { $graphics.Dispose() }
            $photo = Join-Path $stateRoot 'Sample photo.png'
            $bitmap.Save($photo,[Drawing.Imaging.ImageFormat]::Png)
        } finally { $bitmap.Dispose() }
        # Test both wallpaper tones without setting the user's desktop.
        foreach($sample in 'Light sky.png','Deep sea.png'){
            $bitmap=[Drawing.Bitmap]::new(240,144)
            try {
                $g=[Drawing.Graphics]::FromImage($bitmap)
                try {
                    $color=if($sample -eq 'Light sky.png'){[Drawing.Color]::FromArgb(173,211,249)}else{[Drawing.Color]::FromArgb(24,55,104)}
                    $g.Clear($color)
                    $g.FillRectangle([Drawing.Brushes]::OrangeRed,0,0,27,144)
                } finally { $g.Dispose() }
                $bitmap.Save((Join-Path $stateRoot $sample),[Drawing.Imaging.ImageFormat]::Png)
            } finally { $bitmap.Dispose() }
        }
        'Sample file for the Disland audit.' | Set-Content -LiteralPath (Join-Path $stateRoot 'Sample notes.txt') -Encoding UTF8
        @"
[DIsland]
username=Disland Audit
greeting=Hello
photo=$photo
profile=$photo
wallRoot=$stateRoot
weatherCity=Example City
navLabels=1
closeOutside=0
autoHide=0
animations=1
clipboard=1
clipboardRich=1
"@ | Set-Content -LiteralPath (Join-Path $stateRoot 'settings.ini') -Encoding Unicode
        $exe = Build-AuditExecutable
        $script:process = Start-Process -FilePath $exe -WorkingDirectory (Split-Path -Parent $exe) -PassThru
        $wait = [Diagnostics.Stopwatch]::StartNew()
        do {
            Start-Sleep -Milliseconds 120
            $script:mainWindow = [DislandAuditNative]::Find($script:process.Id,$mainClass)
        } while ($script:mainWindow -eq [IntPtr]::Zero -and !$script:process.HasExited -and $wait.Elapsed.TotalSeconds -lt 15)
        if($script:mainWindow -eq [IntPtr]::Zero) { throw 'Disland did not create its main window within 15 seconds.' }
        $monitor = [DislandAuditNative]::Monitor($script:mainWindow)
        $manifest.monitor = @{width=$monitor.Right-$monitor.Left;height=$monitor.Bottom-$monitor.Top}
        Invoke-DislandCases
    }
} catch {
    $script:runIssue = $_.Exception.Message
    Write-Warning $script:runIssue
} finally {
    if (!$LiveCapture -and $script:process -and !$script:process.HasExited) {
        if ($script:mainWindow -ne [IntPtr]::Zero -and [DislandAuditNative]::IsOwner($script:mainWindow,$script:process.Id)) {
            $null=[DislandAuditNative]::PostMessage($script:mainWindow,0x0010,[IntPtr]::Zero,[IntPtr]::Zero)
        }
        if (!$script:process.WaitForExit(4000)) { $script:process.Kill(); $null=$script:process.WaitForExit(4000) }
    }
    Add-DislandManualCases
    if($RunExistingSmoke -and !$script:runIssue) {
        $smoke = Join-Path $resolvedSource 'tests\check-release-ui.ps1'
        if(Test-Path -LiteralPath $smoke -PathType Leaf) {
            Write-Host 'Running the existing release UI smoke test...'
            $smokeLog=Join-Path $reportRoot 'release-smoke.log'
            try {
                & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $smoke -SourceRoot $resolvedSource > $smokeLog 2>&1
                $smokePassed=$LASTEXITCODE -eq 0
                $smokeNote="Exit code $LASTEXITCODE. See release-smoke.log."
            } catch {
                $smokePassed=$false
                $smokeNote=$_.Exception.Message
            }
            $script:records.Add([pscustomobject]@{
                id='release-smoke';group='Existing tests';title='Release UI smoke test'
                status=$(if($smokePassed){'Passed'}else{'Failed'})
                method='Existing source test';notes=$smokeNote
                frames=@();state=@{};inventory=@();reference=''
            })
        } else { Add-Manual 'Existing tests' 'release-smoke' 'Release UI smoke test' 'This source tree does not contain tests\check-release-ui.ps1.' }
    }
    try { Write-Report }
    finally { Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue }
}
if ($script:runIssue) { exit 1 }
