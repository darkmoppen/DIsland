# Run only from the DIsland setup prompt. Never accept a URL, path or hash from the UI.
param([Parameter(Mandatory=$true)][ValidateSet('Frame','Lively','FFmpeg','Fonts')][string]$Component,[ValidateRange(0,7)][int]$Missing=0)
$ErrorActionPreference='Stop'
$ProgressPreference='SilentlyContinue'
$root = Split-Path -Parent $PSScriptRoot
$cancel = Join-Path $PSScriptRoot 'cancel'
$phase = Join-Path $PSScriptRoot 'progress'
function Report-Phase([string]$message) {
    if (Test-Path -LiteralPath $cancel) { throw 'Cancelled' }
    try { [IO.File]::WriteAllText($phase,$message) } catch [IO.IOException] {}
}
function Receive-Component($url,$file,$limit) {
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
                if ($out.Length -gt $limit) { throw 'Unexpected package size' }
                $mb=[math]::Floor($out.Length/1MB)
                if ($last -ne $mb) { Report-Phase "Downloading $Component  /  $mb MB"; $last=$mb }
            }
        } finally { $out.Dispose(); $source.Dispose() }
    } finally { $response.Close() }
}
function Install-ClockFonts([int]$mask) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $destination = Join-Path $root 'clock-fonts'
    [void][IO.Directory]::CreateDirectory($destination)
    $items = @(
        @{Bit=1; Name='Anurati-Regular.woff'; Url='https://fonts.cdnfonts.com/s/14024/Anurati-Regular.woff'; Hash='E7A9A8C13E5D80C8E6A05BA3FE4CAE0C6A330A7E6174EC9E6182C445A876E835'}
        @{Bit=2; Name='Amanojaku Demo.otf'; Url='https://dl.dafont.com/dl/?f=amanojaku'; Hash='D2E9AD837E6FAD1882503EF5953D240B1CD6B9BAE92A098E22090D12FD2BAE0C'; Notice='Read Me_Personal Use.txt'}
        @{Bit=4; Name='OnsenJapanDemoRegular.ttf'; Url='https://dl.dafont.com/dl/?f=onsen_japan'; Hash='EF16EAAD28ABB2F6F7FDB7BAFEFCC260294EE490F4E192A083022214A935D6CB'; Notice='DEMO - PERSONAL USE ONLY - NoahType.txt'}
    )
    foreach ($item in $items) {
        if (!($mask -band $item.Bit)) { continue }
        Report-Phase ("Downloading " + $item.Name)
        $file = Join-Path $PSScriptRoot $item.Name
        $package = if ($item.Notice) { $file+'.zip' } else { $file }
        Receive-Component $item.Url $package 4MB
        if ($item.Notice) {
            $archive = [IO.Compression.ZipFile]::OpenRead($package)
            try {
                foreach ($name in @($item.Name,$item.Notice)) {
                    $entry = $archive.GetEntry($name)
                    if (!$entry -or $entry.Length -gt 2MB) { exit 12 }
                    [IO.Compression.ZipFileExtensions]::ExtractToFile($entry,(Join-Path $PSScriptRoot $name))
                }
            } finally { $archive.Dispose() }
        }
        if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $item.Hash) { exit 11 }
        Report-Phase ("Saving " + $item.Name)
        foreach ($name in @($item.Notice,$item.Name)) {
            if (!$name) { continue }
            $from = Join-Path $PSScriptRoot $name
            $to = Join-Path $destination $name
            if ([IO.File]::Exists($to)) { [IO.File]::Replace($from,$to,$null) }
            else { [IO.File]::Move($from,$to) }
        }
    }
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
    if ($Component -eq 'Fonts') { Install-ClockFonts $Missing; exit 0 }
    $file = Join-Path $PSScriptRoot 'package.zip'
    if ($Component -eq 'Lively') { $file = Join-Path $PSScriptRoot 'lively-setup.exe' }
    Receive-Component $url $file 320MB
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
