param([string]$Repo = "$HOME\rusefi-s3", [string]$Output = "$HOME\Downloads\rusefi-pinned-dependencies.zip")
$ErrorActionPreference = "Stop"
$paths = @("firmware/ext/lua", "firmware/controllers/lua/luaaa", "firmware/controllers/can/wideband_firmware", "firmware/ext/magic_enum")
$pins = @("037aa8bd0741c66ef886f12170987a94aaeaa602", "29def3243f6a6c13bdfaf248a9ee52f2e4b72364", "f96da648d6308b5e80f386ff64111c0bd61ce457", "7d87efb4a3dddbbe8caa9ca14eff05ede1102ab8")
function Check-Git { if ($LASTEXITCODE -ne 0) { throw "Git command failed ($LASTEXITCODE)" } }
$root = (Resolve-Path $Repo).Path
$stage = Join-Path ([System.IO.Path]::GetTempPath()) ([guid]::NewGuid().ToString())
New-Item -ItemType Directory -Path $stage | Out-Null
try {
  for ($i=0; $i -lt $paths.Count; $i++) {
    $path = $paths[$i]
    $expected = $pins[$i]
    $tree = git -C $root ls-tree HEAD -- $path
    Check-Git
    if ($tree -notmatch "^160000 commit $expected\s") { throw "Unexpected gitlink: $path; use the pinned esp32s3-port checkout" }
    git -C $root submodule update --init --recursive -- $path
    Check-Git
    $sub = Join-Path $root $path
    $actual = (git -C $sub rev-parse HEAD).Trim()
    Check-Git
    if ($actual -ne $expected) { throw "Unexpected submodule revision: $path" }
    $dest = Join-Path $stage $path
    New-Item -ItemType Directory -Path $dest -Force | Out-Null
    $tempZip = Join-Path $stage "submodule.zip"
    git -C $sub archive --format=zip -o $tempZip $expected
    Check-Git
    Expand-Archive -LiteralPath $tempZip -DestinationPath $dest
    Remove-Item -LiteralPath $tempZip
  }
  Compress-Archive -Path (Join-Path $stage "firmware") -DestinationPath $Output -Force
  Get-FileHash -Algorithm SHA256 $Output
  Write-Host "Upload $Output to the offline development chat."
} finally { Remove-Item -LiteralPath $stage -Recurse -Force }
