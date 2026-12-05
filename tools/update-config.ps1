param([Parameter(Mandatory)] [string]$OutputDirectory, [string]$Repository=$env:DISLAND_RELEASE_REPOSITORY)
$ErrorActionPreference='Stop'
$version=([IO.File]::ReadAllText("$PSScriptRoot\..\VERSION")).Trim()
if ($version -cnotmatch '^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)\z') { throw 'VERSION must contain stable X.Y.Z' }
if ($version.Split('.') | Where-Object { $_.Length -gt 5 -or [int]$_ -gt 65535 }) { throw 'Windows VERSIONINFO components must fit in 16 bits.' }
if ($Repository -and $Repository -cnotmatch '^[A-Za-z0-9-]+/(?!\.{1,2}\z)[A-Za-z0-9._-]+\z') { throw 'DISLAND_RELEASE_REPOSITORY must be owner/repo.' }
$null=[IO.Directory]::CreateDirectory($OutputDirectory)
$definition=@"
#define DISLAND_VERSION "$version"
#define DISLAND_VERSION_W L"$version"
#define DISLAND_VERSION_TUPLE $($version.Replace('.',',')),0
#define DISLAND_REPO_W L"$Repository"
"@
[IO.File]::WriteAllText((Join-Path $OutputDirectory 'update-config.h'),$definition+"`r`n",[Text.Encoding]::ASCII)
