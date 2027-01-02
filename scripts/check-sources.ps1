# GPUI is pinned by Git. The remaining vendored sources are text. Normalize CRLF without removing UTF-8 BOMs.
param([switch]$Update)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot/../third_party").Path
if (!(Test-Path -LiteralPath "$root/gpuic/CMakeLists.txt")) {
    throw 'Initialize GPUI with git submodule update --init --recursive'
}
if (!(Test-Path -LiteralPath "$root/gpuic/include/gpui/capture.h")) {
    throw 'Kit needs the recreated GPUI v0.0.1 with gpui/capture.h. Update the submodule.'
}
if (Test-Path -LiteralPath "$root/../.git") {
    $pin = git -C "$root/.." rev-parse --verify ':third_party/gpuic'
    if ($LASTEXITCODE) { throw 'Missing GPUI submodule entry in the Git index' }
    $head = git -C "$root/gpuic" rev-parse --verify HEAD
    if ($LASTEXITCODE -or $head -ne $pin) {
        throw "Expected GPUI $pin. Run git submodule update --init --recursive"
    }
    # Verify the GPUI inputs used by Kit.
    git -C "$root/gpuic" diff --quiet HEAD -- CMakeLists.txt LICENSE CHANGELOG.md include src cmake docs examples tests/consumer
    if ($LASTEXITCODE) { throw 'GPUI build inputs differ from the pinned release' }
    Write-Output "GPUI $head verified"
}
$manifest = Join-Path $root 'sources.sha256'
$utf8 = [Text.UTF8Encoding]::new($false, $true)
$sha = [Security.Cryptography.SHA256]::Create()
try {
    $names = [string[]]@(Get-ChildItem -LiteralPath "$root/md4c","$root/lunasvg","$root/taffyc","$root/lucide" -Recurse -File -Force |
        Where-Object FullName -ne $manifest |
        ForEach-Object { $_.FullName.Substring($root.Length + 1).Replace('\','/') })
    [Array]::Sort($names, [StringComparer]::Ordinal)
    $records = foreach ($name in $names) {
        $bytes = [IO.File]::ReadAllBytes((Join-Path $root $name))
        $text = $utf8.GetString($bytes).Replace([string][char]13 + [char]10, [string][char]10)
        $hash = [BitConverter]::ToString($sha.ComputeHash($utf8.GetBytes($text))).Replace('-','')
        "$hash  $name"
    }
    if ($Update) {
        [IO.File]::WriteAllLines($manifest, [string[]]$records, $utf8)
    } else {
        $changes = Compare-Object ([IO.File]::ReadAllLines($manifest)) $records -CaseSensitive
        if ($changes) {
            $changes | Format-List
            throw 'Vendored sources differ from third_party/sources.sha256'
        }
        Write-Output "$($names.Count) vendored files verified"
    }
} finally { $sha.Dispose() }
