$ErrorActionPreference = 'Stop'
# The release executable and its System32 PowerShell helper are x64. VS's
# bundled 32-bit ctest otherwise starts a WOW64 host for an AnyCPU fixture.
if ([Environment]::Is64BitOperatingSystem -and ![Environment]::Is64BitProcess) {
    & "$env:WINDIR\Sysnative\WindowsPowerShell\v1.0\powershell.exe" -NoProfile -ExecutionPolicy RemoteSigned -File $PSCommandPath
    exit $LASTEXITCODE
}
. "$PSScriptRoot\..\src\release-update.ps1"
function Assert($condition, $message) { if (!$condition) { throw $message } }
function Reject([scriptblock]$action) {
    try { & $action | Out-Null } catch { return }
    throw "Expected rejection: $action"
}
$repository = 'fixture/project'
$digest = 'sha256:' + ('a' * 64)
function Fixture {
    [pscustomobject]@{tag_name='v1.10.0'; draft=$false; prerelease=$false; assets=@(
        [pscustomobject]@{name='DIsland.exe'; state='uploaded'; size=3; digest=$digest
            browser_download_url="https://github.com/$repository/releases/download/v1.10.0/DIsland.exe"}
    )}
}
Assert ($null -eq (Select-Update $null $repository '1.0.0')) 'Empty feed'
Assert ((Select-Update (Fixture) $repository '1.9.9').Tag -ceq 'v1.10.0') 'Numeric version order'
foreach ($v in '1.10.0','2.0.0') { Assert ($null -eq (Select-Update (Fixture) $repository $v)) 'Old or equal' }
foreach ($tag in '1.11.0','v01.11.0','v1.11.0-rc.1','v1.11.0+build','v1.11') {
    $r=Fixture; $r.tag_name=$tag
    Assert ($null -eq (Select-Update $r $repository '1.0.0')) "Unstable tag $tag"
}
foreach ($flag in 'draft','prerelease') {
    $r=Fixture; $r.$flag=$true
    Assert ($null -eq (Select-Update $r $repository '1.0.0')) $flag
}
$r=Fixture; $r.assets=@(); Reject { Select-Update $r $repository '1.0.0' }
$r=Fixture; $r.assets+= $r.assets[0]; Reject { Select-Update $r $repository '1.0.0' }
$r=Fixture; $r.assets[0].digest=$null; Reject { Select-Update $r $repository '1.0.0' }
$r=Fixture; $r.assets[0].browser_download_url='https://github.com/another/repo/releases/download/v1.10.0/DIsland.exe'
Reject { Select-Update $r $repository '1.0.0' }
foreach ($url in 'http://release-assets.githubusercontent.com/a','https://release-assets.githubusercontent.com.evil.test/a',
    'https://evil@release-assets.githubusercontent.com/a','https://release-assets.githubusercontent.com:8080/a') {
    Reject { Assert-AssetRedirect ([uri]$url) }
}
Assert-AssetRedirect ([uri]'https://release-assets.githubusercontent.com/github-production-release-asset/abc?sig=fixture')
$root=Join-Path ([IO.Path]::GetTempPath()) ('DIsland-update-test-'+[guid]::NewGuid())
[IO.Directory]::CreateDirectory($root) | Out-Null
try {
    $target=Join-Path $root 'portable with spaces.exe'
    $candidate=Join-Path $root 'candidate'
    $backup=Join-Path $root 'backup'
    [IO.File]::WriteAllText($target,'old')
    [IO.File]::WriteAllText($candidate,'abc')
    $hash='ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad'
    Reject { Install-Verified $target $candidate $backup ('f'*64) 3 { throw 'must not start' } }
    Assert (([IO.File]::ReadAllText($target)) -ceq 'old') 'Corrupt download changed original'
    Reject { Install-Verified $target $candidate $backup $hash 4 { throw 'must not start' } }
    $script:attempts=0
    Reject { Install-Verified $target $candidate $backup $hash 3 { $script:attempts++; throw 'new process failed startup' } }
    Assert (($script:attempts -eq 1) -and ([IO.File]::ReadAllText($target) -ceq 'old')) 'Rollback after failed restart'
    [IO.File]::WriteAllText($candidate,'abc')
    Install-Verified $target $candidate $backup $hash 3 { Assert ([IO.File]::ReadAllText($target) -ceq 'abc') 'Started wrong image' }
    Assert (([IO.File]::ReadAllText($target) -ceq 'abc') -and !(Test-Path $backup)) 'Successful commit'

    # Exercise the actual Windows launch/acknowledgement protocol without starting DIsland.
    $fixture=Join-Path $root 'fixture.exe'
    Add-Type -OutputAssembly $fixture -OutputType WindowsApplication -TypeDefinition @'
using System;
using System.IO;
using System.Threading;
public static class UpdateFixture {
    public static int Main(string[] args) {
        if (args.Length == 2 && args[0] == "--fixture-parent") {
            using (var prepared = EventWaitHandle.OpenExisting(@"Local\DIsland-prepared-" + args[1]))
            using (var started = EventWaitHandle.OpenExisting(@"Local\DIsland-test-parent-" + args[1])) {
                started.Set();
                return prepared.WaitOne(60000) ? 0 : 6;
            }
        }
        const string prefix = "--disland-started=";
        if (args.Length != 1 || !args[0].StartsWith(prefix) || File.Exists("fail-start")) return 7;
        string id = args[0].Substring(prefix.Length);
        using (var ready = EventWaitHandle.OpenExisting(@"Local\DIsland-started-" + id))
        using (var done = EventWaitHandle.OpenExisting(@"Local\DIsland-test-done-" + id)) {
            File.WriteAllText("fixture.pid", System.Diagnostics.Process.GetCurrentProcess().Id.ToString());
            ready.Set();
            return done.WaitOne(10000) ? 0 : 8;
        }
    }
}
'@
    $fixtureHash=(Get-FileHash -Algorithm SHA256 $fixture).Hash.ToLowerInvariant()
    $size=(Get-Item $fixture).Length
    $ticket=[guid]::NewGuid().ToString()
    $done=[Threading.EventWaitHandle]::new($false,'ManualReset',"Local\DIsland-test-done-$ticket")
    try {
        $null=New-Item -Type File (Join-Path $root 'fail-start')
        [IO.File]::Copy($fixture,$candidate)
        Reject { Install-Verified $target $candidate $backup $fixtureHash $size { Start-Updated $target $ticket } }
        Assert ([IO.File]::ReadAllText($target) -ceq 'abc') 'Failed process startup did not restore previous bytes'
        [IO.File]::Delete((Join-Path $root 'fail-start'))
        # Real handoff from an executing fixture. Only GitHub transport is substituted.
        # A copy of the embedded script owns its own disposable working directory.
        [IO.File]::Copy($fixture,$target,$true)
        $copy=Join-Path $root 'helper'
        $null=[IO.Directory]::CreateDirectory($copy)
        Copy-Item "$PSScriptRoot\..\src\release-update.ps1" "$copy\release.ps1"
        $prepared=[Threading.EventWaitHandle]::new($false,'ManualReset',"Local\DIsland-prepared-$ticket")
        $started=[Threading.EventWaitHandle]::new($false,'ManualReset',"Local\DIsland-test-parent-$ticket")
        $original=[Diagnostics.Process]::Start($target,"--fixture-parent $ticket")
        try {
            Assert ($started.WaitOne(15000)) 'Parent fixture did not initialize'
            & {
                param($RunTicket)
                . "$copy\release.ps1"
                $Mode='Install'; $Ticket=$RunTicket; $ParentId=$original.Id
                $Repository='fixture/project'; $Version='1.0.0'; $Tag='v1.10.0'; $Digest=$fixtureHash
                $metadata=Fixture
                $metadata.assets[0].digest="sha256:$fixtureHash"
                $metadata.assets[0].size=$size
                function Read-Release($endpoint) {
                    Assert ($endpoint -ceq "tags/$Tag") 'Did not recheck the confirmed tag'
                    return $metadata
                }
                function Receive-ReleaseData($uri,$destination,$limit,$asset) {
                    Assert ($asset -and $limit -eq $metadata.assets[0].size -and
                        $uri -ceq $metadata.assets[0].browser_download_url) 'Wrong download'
                    $destination.Write($payload,0,$payload.Length)
                    return $true
                }
                $payload=[byte[]]@(1,2,3)
                Reject { Invoke-ReleaseUpdate }
                Assert (!$prepared.WaitOne(0) -and !$original.HasExited) 'Bad download requested shutdown'
                $payload=[IO.File]::ReadAllBytes($fixture)
                Invoke-ReleaseUpdate
            } $ticket
            Assert ($original.HasExited -and $original.ExitCode -eq 0) 'Original did not acknowledge handoff'
            Assert (!(Test-Path $copy)) 'Helper workspace was not removed'
        } finally {
            if (!$original.HasExited) { $original.Kill(); $original.WaitForExit() }
            $original.Dispose(); $prepared.Dispose(); $started.Dispose()
        }
        $child=[Diagnostics.Process]::GetProcessById([int][IO.File]::ReadAllText((Join-Path $root 'fixture.pid')))
        try {
            $null=$child.Handle
            $null=$done.Set()
            Assert ($child.WaitForExit(5000)) 'Replacement process did not finish'
            Assert ($child.ExitCode -eq 0) "Replacement process exited with $($child.ExitCode)"
        } finally { $child.Dispose() }
    } finally { $null=$done.Set(); $done.Dispose() }
} finally { [IO.Directory]::Delete($root,$true) }
'Release update tests passed.'
