param([Parameter(Mandatory=$true)][string]$Prefix)
$ErrorActionPreference='Stop'
$prefix=(Resolve-Path -LiteralPath $Prefix).Path
foreach($file in 'bin/kit_gallery.exe','include/gpui_kit/kit.h',
    'include/gpui_kit/display.h','include/gpui_kit/indicators.h','include/gpui_kit/settings.h','include/gpui_kit/composition.h','include/gpui_kit/overlays.h','include/gpui_kit/data.h','include/gpui_kit/calendar.h','include/gpui_kit/editing.h','include/gpui_kit/diff.h','include/gpui_kit/dock.h','include/gpui_kit/chart.h','share/doc/gpui_kit/lucide/LICENSE',
    'lib/pkgconfig/md4c.pc','lib/pkgconfig/lunasvg.pc','lib/pkgconfig/plutovg.pc',
    'share/doc/gpui_kit/docs/licenses/LICENSE-APACHE','share/doc/gpui_kit/LICENSE',
    'share/doc/gpui_kit/docs/preview.md','share/doc/gpui_kit/docs/api.md',
    'share/doc/gpui_kit/README.md','share/doc/gpui/LICENSE','share/taffy-cpp/LICENSE',
    'share/doc/gpui_kit/MD4C/LICENSE.md','share/doc/gpui_kit/LUNASVG/LICENSE',
    'share/doc/gpui_kit/plutovg/LICENSE','share/gpui_kit/minimal/CMakeLists.txt',
    'share/gpui_kit/minimal/main.cpp','share/gpui_kit/dev-shell.cmd','share/gpui_kit/verify-install.ps1'){
    if(!(Test-Path -LiteralPath "$prefix/$file" -PathType Leaf)){throw "Missing $file"}
}
foreach($file in Get-ChildItem -LiteralPath $prefix -File -Recurse) {
    $relative=$file.FullName.Substring($prefix.Length+1)
    if($relative -match '(^|\\)(internal|plans|build|reference)(\\|$)|\.(log|obj|profraw|zip)$'){throw $relative}
    # Match drive paths without mistaking the end of https:// for a drive.
    if($file.Extension -in '.cmake','.pc' -and (Select-String -LiteralPath $file.FullName -Pattern '(?i)[a-z]:(?:\\|/(?!/))')){
        throw "Non-relocatable package file $relative"
    }
    if($file.Extension -eq '.pc' -and !(Select-String -LiteralPath $file.FullName -Pattern '^prefix=\$\{pcfiledir\}/\.\./\.\./?$')){
        throw "Unexpected pkg-config prefix in $relative"
    }
}
foreach ($license in 'gpui','gpui_kit') {
    $notice = Get-Content -LiteralPath "$prefix/share/doc/$license/LICENSE" -Raw
    if ($notice -notmatch 'Copyright' -or $notice -notmatch 'Permission is hereby granted') {
        throw "Check the license attribution in the $license license"
    }
}
$version=Get-Content -LiteralPath "$prefix/share/doc/gpui_kit/kit-version.txt" -Raw
if($version.Trim() -ne '0.0.1'){throw 'Wrong version'}
foreach($file in Get-ChildItem -LiteralPath "$prefix/share/doc/gpui_kit" -Recurse -Filter *.md){
    foreach($link in [regex]::Matches([IO.File]::ReadAllText($file.FullName),'\]\((?!https?:)([^)]+)\)')){
        if(!(Test-Path -LiteralPath (Join-Path $file.DirectoryName $link.Groups[1].Value))){throw "Broken link $link"}
    }
}
Write-Output 'SDK contents and documentation verified'
