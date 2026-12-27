# Run only from the DIsland setup prompt. Never accept a URL, path or hash from the UI.
param([Parameter(Mandatory=$true)][ValidateSet('Frame','Lively','FFmpeg')][string]$Component)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$root = Split-Path -Parent $PSScriptRoot
$cancel = Join-Path $PSScriptRoot 'cancel'
$phase = Join-Path $PSScriptRoot 'progress'
function Report-Phase([string]$message) {
    if (Test-Path -LiteralPath $cancel) { throw 'Cancelled' }
    try { [IO.File]::WriteAllText($phase,$message) } catch [IO.IOException] {}
}
switch ($Component) {
    Frame {
        $url='https://github.com/aliumutidiz/frame-rust/releases/download/v3.3.0/frame-rust-v3.3.0-win64-portable.zip'
        $expected='f624b4a0cac1efeb67090083489faa1d7d183e0e1d5f67565ec21516652be137'
        $folder='frame-3.3.0'
        $binary='bin\frame-tools.exe'
    }
    Lively {
        $url='https://github.com/lively-community/lively/releases/download/v2.2.1.0/lively_setup_x86_full_v2210.exe'
        $expected='98f4e96bb8e2c416384eeaf48016eadaea9dce8263b8d212052775ebcf2d7e34'
    }
    FFmpeg {
        $url='https://www.gyan.dev/ffmpeg/builds/packages/ffmpeg-9.1-essentials_build.zip'
        $expected='b9bbbb3acece000cbeec994f856649354e52c773807841e78908374b24d658fd'
        $folder='ffmpeg-9.1'
        $binary='ffmpeg-9.1-essentials_build\bin\ffmpeg.exe'
    }
}
try {
    $file = Join-Path $PSScriptRoot 'package.zip'
    if ($Component -eq 'Lively') { $file = Join-Path $PSScriptRoot 'lively-setup.exe' }
    Report-Phase 'Connecting to the publisher...'
    [Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12
    $request=[Net.HttpWebRequest]::Create($url)
    $request.UserAgent='DIsland optional setup'
    $request.Timeout=20000
    $request.ReadWriteTimeout=20000
    $response=$request.GetResponse()
    try {
        if ($response.ResponseUri.Scheme -ne 'https') { throw 'Insecure redirect' }
        $source=$response.GetResponseStream()
        $out=[IO.File]::Open($file,'CreateNew','Write','None')
        try {
            $buffer=New-Object byte[] 131072
            $last=-1
            while (($n=$source.Read($buffer,0,$buffer.Length)) -gt 0) {
                $out.Write($buffer,0,$n)
                if ($out.Length -gt 320MB) { throw 'Unexpected package size' }
                $mb=[math]::Floor($out.Length/1MB)
                if ($last -ne $mb) { Report-Phase "Downloading $Component  /  $mb MB"; $last=$mb }
            }
        } finally { $out.Dispose(); $source.Dispose() }
    } finally { $response.Close() }
    Report-Phase 'Checking the download against its SHA-256 digest...'
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $expected) { exit 11 }
    if ($Component -eq 'Lively') {
        Report-Phase 'Complete the Lively installer to continue.'
        if (Test-Path -LiteralPath $cancel) { exit 2 }
        $process=Start-Process -FilePath $file -PassThru
        $process.WaitForExit()
        if ($process.ExitCode -ne 0) { exit 2 }
    } else {
        Report-Phase "Extracting $Component..."
        $stage=Join-Path $PSScriptRoot 'unpacked'
        Expand-Archive -LiteralPath $file -DestinationPath $stage
        $exe=Join-Path $stage $binary
        if (!(Test-Path -LiteralPath $exe -PathType Leaf)) { exit 12 }
        if ($Component -eq 'Frame' -and !(Test-Path -LiteralPath (Join-Path $stage 'bin\libmpv-2.dll') -PathType Leaf)) { exit 12 }
        if ($Component -eq 'FFmpeg') {
            Report-Phase 'Checking screen capture and encoder support...'
            $caps=& $exe -hide_banner -devices
            if ($LASTEXITCODE -ne 0 -or !($caps -match '\bgdigrab\b')) { exit 12 }
            $caps=& $exe -hide_banner -encoders
            if ($LASTEXITCODE -ne 0 -or !($caps -match '\blibx264\b') -or !($caps -match '\baac\b')) { exit 12 }
        }
        Report-Phase 'Finishing setup...'
        $dest=Join-Path $root $folder
        if (Test-Path -LiteralPath $dest) { exit 13 }
        [IO.Directory]::Move($stage,$dest)
    }
    exit 0
} catch {
    if (Test-Path -LiteralPath $cancel) { exit 2 }
    exit 10
}
