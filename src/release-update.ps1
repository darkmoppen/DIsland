# Embedded in the executable. The application runs a local copy on a worker.
param([ValidateSet('Check','Install')] [string]$Mode, [string]$Repository,
      [string]$Version, [string]$Tag, [string]$Digest, [int]$ParentId,
      [string]$Ticket)

function Compare-Stable([string]$a,[string]$b) {
    $left=$a.Split('.'); $right=$b.Split('.')
    for ($i=0;$i -lt 3;$i++) {
        if ($left[$i].Length -ne $right[$i].Length) { return $left[$i].Length.CompareTo($right[$i].Length) }
        $n=[string]::CompareOrdinal($left[$i],$right[$i]); if ($n) { return $n }
    }
    return 0
}
function Select-Update($release,[string]$repo,[string]$installed) {
    $stable='(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)'
    if ($installed -cnotmatch "^$stable\z") { throw 'Invalid installed version.' }
    if ($null -eq $release) { return }
    if ($release.draft -isnot [bool] -or $release.prerelease -isnot [bool]) { throw 'Invalid release metadata.' }
    if ($release.draft -or $release.prerelease -or $release.tag_name -cnotmatch "^v$stable\z") { return }
    if ((Compare-Stable $release.tag_name.Substring(1) $installed) -le 0) { return }
    $assets=@($release.assets | Where-Object { $_.name -ceq 'DIsland.exe' })
    if ($assets.Count -ne 1) { throw 'Release must have exactly one DIsland.exe.' }
    $asset=$assets[0]
    $url="https://github.com/$repo/releases/download/$($release.tag_name)/DIsland.exe"
    if ($asset.state -cne 'uploaded' -or $asset.browser_download_url -cne $url -or
        $asset.digest -cnotmatch '^sha256:[0-9a-f]{64}\z' -or
        [long]$asset.size -lt 1 -or [long]$asset.size -gt 134217728) {
        throw 'Invalid asset URL, size, or GitHub SHA256 digest.'
    }
    [pscustomobject]@{Tag=$release.tag_name; Url=$url; Size=[long]$asset.size; Hash=$asset.digest.Substring(7)}
}
function Assert-AssetRedirect([uri]$url) {
    if ($url.Scheme -ne 'https' -or !$url.IsDefaultPort -or $url.UserInfo -or
        $url.Host -notin 'release-assets.githubusercontent.com','objects.githubusercontent.com') {
        throw 'Unexpected release download redirect.'
    }
}
function Receive-ReleaseData([uri]$url,[IO.Stream]$output,[long]$limit,[bool]$asset) {
    $deadline=[datetime]::UtcNow.AddMinutes(5)
    for ($hop=0;$hop -le 3;$hop++) {
        $req=[Net.HttpWebRequest]::CreateHttp($url)
        $req.AllowAutoRedirect=$false; $req.UserAgent="DIsland/$Version"
        $req.Timeout=15000; $req.ReadWriteTimeout=15000
        if (!$asset) {
            $req.Accept='application/vnd.github+json'
            $req.Headers.Add('X-GitHub-Api-Version','2022-11-28')
        }
        try { $res=$req.GetResponse() } catch [Net.WebException] {
            $response=$_.Exception.Response
            if ($null -ne $response) {
                $code=[int]$response.StatusCode; $response.Dispose()
                if (!$asset -and $code -eq 404) { return $false }
                throw "GitHub returned HTTP $code."
            }
            throw
        }
        try {
            $code=[int]$res.StatusCode
            if ($asset -and $code -in 301,302,303,307,308) {
                $url=[uri]::new($url,$res.Headers['Location'])
                Assert-AssetRedirect $url
                continue
            }
            if ($code -ne 200 -or $res.ContentLength -gt $limit) { throw 'Unexpected or oversized response.' }
            $stream=$res.GetResponseStream(); $buf=New-Object byte[] 65536; $count=0L
            while (($n=$stream.Read($buf,0,$buf.Length)) -gt 0) {
                $count+=$n
                if ($count -gt $limit -or [datetime]::UtcNow -gt $deadline) { throw 'Transfer limit exceeded.' }
                $output.Write($buf,0,$n)
            }
            return $true
        } finally { $res.Dispose() }
    }
    throw 'Too many asset redirects.'
}
function Read-Release([string]$endpoint) {
    $buffer=[IO.MemoryStream]::new()
    try {
        if (Receive-ReleaseData "https://api.github.com/repos/$Repository/releases/$endpoint" $buffer 4194304 $false) {
            return ([Text.Encoding]::UTF8.GetString($buffer.ToArray()) | ConvertFrom-Json)
        }
    } finally { $buffer.Dispose() }
}
function Open-Verified([string]$file,[string]$hash,[long]$size) {
    $stream=[IO.File]::Open($file,'Open','Read','Read')
    try {
        $sha=[Security.Cryptography.SHA256]::Create()
        try {
            if ($stream.Length -ne $size -or [BitConverter]::ToString($sha.ComputeHash($stream)).Replace('-','').ToLowerInvariant() -cne $hash) {
                throw 'Downloaded executable failed SHA256 or size verification.'
            }
        } finally { $sha.Dispose() }
        return ,$stream
    } catch { $stream.Dispose(); throw }
}
function Install-Verified($target,$candidate,$backup,$hash,$size,[scriptblock]$restart) {
    (Open-Verified $candidate $hash $size).Dispose()
    [IO.File]::Move($target,$backup)
    $placed=$false
    try {
        [IO.File]::Move($candidate,$target); $placed=$true
        # Lock out writes/deletion between verifying the final path and startup.
        $lock=Open-Verified $target $hash $size
        try { & $restart } finally { $lock.Dispose() }
    } catch {
        if ($placed) { [IO.File]::Delete($target) }
        [IO.File]::Move($backup,$target)
        throw
    }
    # The new process has acknowledged startup; cleanup is best effort.
    try { [IO.File]::Delete($backup) } catch {}
}
function Start-Updated($target,$ticket) {
    $event=[Threading.EventWaitHandle]::new($false,'ManualReset',"Local\DIsland-started-$ticket")
    try {
        $si=[Diagnostics.ProcessStartInfo]::new($target,"--disland-started=$ticket")
        $si.UseShellExecute=$false; $si.WorkingDirectory=[IO.Path]::GetDirectoryName($target)
        $child=[Diagnostics.Process]::Start($si)
        try {
            $deadline=[datetime]::UtcNow.AddSeconds(60)
            while ($true) {
                if ($child.HasExited) { throw 'Updated executable exited before startup.' }
                if ($event.WaitOne(200)) { return }
                if ([datetime]::UtcNow -ge $deadline) { throw 'Updated executable did not acknowledge startup.' }
            }
        } catch {
            if (!$child.HasExited) { $child.Kill(); $child.WaitForExit(10000) | Out-Null }
            throw
        } finally { $child.Dispose() }
    } finally { $event.Dispose() }
}
function Invoke-ReleaseUpdate {
    if ($Repository -cnotmatch '^[A-Za-z0-9-]+/(?!\.{1,2}\z)[A-Za-z0-9._-]+\z') { throw 'No valid release repository configured.' }
    [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
    if ($Mode -eq 'Check') {
        $release=Read-Release 'latest'
        $choice=Select-Update $release $Repository $Version
        if ($choice) { return "AVAILABLE $($choice.Tag) $($choice.Hash)" }
        if (!$release) { return 'No public release found. Check the configured repository.' }
        return 'No newer stable release.'
    }
    if ($Tag -cnotmatch '^v[0-9]+\.[0-9]+\.[0-9]+\z' -or $Ticket -cnotmatch '^[0-9a-f-]{36}\z') { throw 'Invalid update request.' }
    $choice=Select-Update (Read-Release "tags/$Tag") $Repository $Version
    if (!$choice -or $choice.Tag -cne $Tag -or $choice.Hash -cne $Digest) { throw 'Release changed. Check for updates again.' }
    $parent=[Diagnostics.Process]::GetProcessById($ParentId)
    $null=$parent.Handle  # Pin the process identity before requesting shutdown.
    $target=$parent.MainModule.FileName
    if (!$target) { throw "Could not resolve executable path for process $ParentId (64-bit helper: $([Environment]::Is64BitProcess))." }
    $stage=Join-Path ([IO.Path]::GetDirectoryName($target)) ".disland-update-$Ticket"
    if ([IO.Directory]::Exists($stage)) { throw 'Staging directory already exists.' }
    $null=[IO.Directory]::CreateDirectory($stage)
    $candidate=Join-Path $stage 'download'; $backup=Join-Path $stage 'previous.exe'
    $handoff=$false
    try {
        $file=[IO.File]::Open($candidate,'CreateNew','Write','None')
        try { $null=Receive-ReleaseData $choice.Url $file $choice.Size $true; $file.Flush($true) } finally { $file.Dispose() }
        (Open-Verified $candidate $choice.Hash $choice.Size).Dispose()
        $ready=[Threading.EventWaitHandle]::OpenExisting("Local\DIsland-prepared-$Ticket")
        try { $null=$ready.Set() } finally { $ready.Dispose() }
        $handoff=$true
        if (!$parent.WaitForExit(120000)) { throw 'DIsland did not exit. Update cancelled.' }
        try {
            Install-Verified $target $candidate $backup $choice.Hash $choice.Size { Start-Updated $target $Ticket }
        } catch {
            if ([IO.File]::Exists($backup)) { throw "Could not restore the previous executable. Backup: $backup" }
            $si=[Diagnostics.ProcessStartInfo]::new($target,'--disland-rollback')
            $si.UseShellExecute=$false; $si.WorkingDirectory=[IO.Path]::GetDirectoryName($target)
            [Diagnostics.Process]::Start($si).Dispose()
        }
    } catch {
        if (!$handoff) { throw }
        $folder=Join-Path ([Environment]::GetFolderPath('LocalApplicationData')) 'DIsland'
        [IO.File]::WriteAllText((Join-Path $folder 'update-error.txt'),$_.Exception.Message,[Text.Encoding]::UTF8)
    } finally {
        $parent.Dispose()
        try { [IO.File]::Delete($candidate); [IO.Directory]::Delete($stage) } catch {}
        if ($handoff) {
            try { [IO.File]::Delete($PSCommandPath); [IO.Directory]::Delete($PSScriptRoot) } catch {}
        }
    }
}
if ($Mode) {
    $ErrorActionPreference='Stop'
    try { $result=Invoke-ReleaseUpdate } catch { $result='Update failed: '+$_.Exception.Message }
    if ($result) { [IO.File]::WriteAllText((Join-Path $PSScriptRoot 'result'),$result,[Text.Encoding]::UTF8) }
}
