param(
    [string]$Prefix = (Join-Path $PSScriptRoot '../..'),
    [string]$GpuiPrefix = $Prefix,
    [string]$Work = (Join-Path ([IO.Path]::GetTempPath()) ("gpui-consumer-" + [guid]::NewGuid().ToString('N'))),
    [ValidateSet('clang-cl','cl')][string]$Compiler = 'clang-cl'
)
$ErrorActionPreference = 'Stop'
$prefix = (Resolve-Path -LiteralPath $Prefix).Path
$GpuiPrefix = (Resolve-Path -LiteralPath $GpuiPrefix).Path
$tools = Join-Path $prefix 'share/gpui_kit'
if (Test-Path -LiteralPath $Work) { throw "Use a new work directory: $Work" }
New-Item -ItemType Directory -Path $Work | Out-Null
Copy-Item -LiteralPath "$tools/minimal" -Destination "$Work/app" -Recurse
& "$tools/dev-shell.cmd" cmake -S "$Work/app" -B "$Work/out" -G Ninja "-DCMAKE_CXX_COMPILER=$Compiler" -DCMAKE_BUILD_TYPE=Release -DCMAKE_TRY_COMPILE_CONFIGURATION=Release "-DCMAKE_PREFIX_PATH=$prefix" "-Dgpui_DIR=$GpuiPrefix/lib/cmake/gpui" -DCMAKE_FIND_USE_CMAKE_ENVIRONMENT_PATH=OFF -DCMAKE_FIND_USE_PACKAGE_REGISTRY=OFF -DCMAKE_FIND_USE_SYSTEM_PACKAGE_REGISTRY=OFF
if ($LASTEXITCODE) { throw 'Consumer configuration failed' }
$cache = Get-Content -LiteralPath "$Work/out/CMakeCache.txt"
foreach ($package in 'gpui_kit','gpui','md4c','lunasvg','plutovg','taffy-cpp') {
    $entry = @($cache | Where-Object { $_.StartsWith($package + '_DIR:') })
    if ($entry.Count -ne 1) { throw "Missing $package package directory" }
    $dir = (Resolve-Path -LiteralPath ($entry[0].Split('=',2)[1])).Path
    $expected = if ($package -eq 'gpui') { $GpuiPrefix } else { $prefix }
    if (!$dir.StartsWith($expected + '\',[StringComparison]::OrdinalIgnoreCase)) {
        throw "Foreign dependency $dir"
    }
}
& "$tools/dev-shell.cmd" cmake --build "$Work/out" --parallel 1
if ($LASTEXITCODE) { throw 'Consumer build failed' }
& "$Work/out/kit_minimal.exe"
if ($LASTEXITCODE) { throw 'Installed example failed' }
foreach ($mode in '--check','--native-check') {
    & "$prefix/bin/kit_gallery.exe" $mode
    if ($LASTEXITCODE) { throw "Installed gallery failed $mode" }
}
Write-Output "Installed package verified with $Compiler in $Work"
