param([string]$Build='build-preview/windows')
$ErrorActionPreference = 'Stop'
Push-Location "$PSScriptRoot/.."
try {
    & "$PSScriptRoot/check-sources.ps1"
    & ./build.cmd cmake -S . -B $Build --fresh -G Ninja -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl -DCMAKE_BUILD_TYPE=Release -DGPUI_WINDOWS=ON -DTAFFY_BUILD_TESTS=ON -DBUILD_TESTING=ON
    if ($LASTEXITCODE) { throw 'Configure failed' }
    & ./build.cmd cmake --build $Build --parallel 1
    if ($LASTEXITCODE) { throw 'Build failed' }
    & ./build.cmd ctest --test-dir $Build --parallel 1 --output-on-failure --no-tests=error --output-junit results.xml
    if ($LASTEXITCODE) { throw 'Tests failed' }
    & ./build.cmd cmake --build $Build --target coverage --parallel 1
    if ($LASTEXITCODE) { throw 'Coverage failed' }
    & "$PSScriptRoot/test-install.ps1" -Build $Build
} finally { Pop-Location }
