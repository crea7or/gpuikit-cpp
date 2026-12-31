param([string]$Build='build-preview/windows')
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $Build).Path
$work = Join-Path $build ('install-' + [guid]::NewGuid().ToString('N'))
$stage = Join-Path $work 'stage'
New-Item -ItemType Directory -Path $work | Out-Null
& "$PSScriptRoot/../build.cmd" cmake --install $build --config Release --prefix $stage
if ($LASTEXITCODE) { throw 'Install failed' }

# Check relocation independently of the configured installation prefix.
$prefix = Join-Path $work 'Relocated SDK'
Rename-Item -LiteralPath $stage -NewName 'Relocated SDK'
& "$PSScriptRoot/../tests/package.ps1" -Prefix $prefix
foreach ($compiler in 'cl','clang-cl') {
    & "$prefix/share/gpui_kit/verify-install.ps1" -Compiler $compiler -Work "$work/consumer-$compiler"
}
& "$PSScriptRoot/../build.cmd" cmake -S "$PSScriptRoot/../tests/consumer" -B "$work/legacy" -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$prefix" -DTEST_LEGACY_GPUI=ON
if ($LASTEXITCODE) {throw 'Legacy GPUI compatibility check failed'}
foreach($order in 'ON','OFF'){
    $target=Join-Path $work "check-$order"
    & "$PSScriptRoot/../build.cmd" cmake -S "$PSScriptRoot/../tests/consumer" -B $target -G Ninja -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=$prefix" "-DGPUI_FIRST=$order"
    if ($LASTEXITCODE) {throw 'Integration configuration failed'}
    & "$PSScriptRoot/../build.cmd" cmake --build $target --parallel 1
    if ($LASTEXITCODE) {throw 'Integration build failed'}
    & "$target/consumer.exe"
    if ($LASTEXITCODE) {throw 'Integration run failed'}
}
Write-Output "Verified installed SDK in $prefix"
