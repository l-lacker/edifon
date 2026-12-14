# Copies Yamaha's voice libraries into <Bin>\voices\<library>\ (see fetch-voices.cmd and docs\dev\voices.md).
#
# Each library is gathered from every folder of the reference material whose name starts with the library's name
# (the libraries ship on their own and inside the authoring tools, in English and Japanese editions). Files are
# copied flat; a file whose content is already in the library is skipped, and a different file with a name that
# is taken gets "-2", "-3" before its extension. The default voice files of the authoring tools go to "Default".
param([Parameter(Mandatory = $true)][string]$Bin)

$ErrorActionPreference = 'Stop'
$src = $env:EDIFON_VOICES_SRC
if (-not $src) { $src = 'D:\GitHub\edifon-ref' }
if (-not (Test-Path -LiteralPath $src -PathType Container)) {
    Write-Error "The reference material is not at $src. Set EDIFON_VOICES_SRC to the folder that holds yamaha\ and installed\."
    exit 1
}
if (-not (Test-Path -LiteralPath $Bin -PathType Container)) {
    Write-Error "The build folder $Bin does not exist. Build first, then pass its bin folder."
    exit 1
}
$roots = @('yamaha', 'installed') | ForEach-Object { Join-Path $src $_ } | Where-Object { Test-Path -LiteralPath $_ -PathType Container }
$dest = Join-Path $Bin 'voices'
$voiceExt = @('.vma', '.vm3', '.vm5', '.sm3', '.sm5')
$libraries = @('VLF-MA2', 'VLF-MA3', 'VLP-MA3', 'VLP-MA5', 'VLW-MA3', 'VLA-MA5', 'VLD-MA2', 'VLD-MA3', 'SVL-MA2')

$seen = @{}  # library -> set of SHA-256 already copied

function Copy-Voice([System.IO.FileInfo]$file, [string]$library) {
    $folder = Join-Path $dest $library
    if (-not (Test-Path -LiteralPath $folder)) { New-Item -ItemType Directory -Path $folder | Out-Null }
    if (-not $seen.ContainsKey($library)) {
        $seen[$library] = @{}
        Get-ChildItem -LiteralPath $folder -File | ForEach-Object { $seen[$library][(Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash] = $true }
    }
    $hash = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
    if ($seen[$library].ContainsKey($hash)) { return $false }
    $name = $file.Name
    $target = Join-Path $folder $name
    $n = 2
    while (Test-Path -LiteralPath $target) {
        $name = [System.IO.Path]::GetFileNameWithoutExtension($file.Name) + "-$n" + $file.Extension
        $target = Join-Path $folder $name
        $n++
    }
    Copy-Item -LiteralPath $file.FullName -Destination $target
    $seen[$library][$hash] = $true
    return $true
}

$total = 0
foreach ($lib in $libraries) {
    $copied = 0
    $dirs = foreach ($r in $roots) { Get-ChildItem -LiteralPath $r -Directory -Recurse | Where-Object { $_.Name -like "$lib*" } }
    # a library folder inside another of the same name is reached through the outer one already
    $dirs = $dirs | Where-Object { $d = $_; -not ($dirs | Where-Object { $_.FullName -ne $d.FullName -and $d.FullName.StartsWith($_.FullName + '\') }) }
    foreach ($d in $dirs) {
        Get-ChildItem -LiteralPath $d.FullName -File -Recurse | Where-Object { $voiceExt -contains $_.Extension.ToLowerInvariant() } | ForEach-Object {
            if (Copy-Voice $_ $lib) { $copied++ }
        }
    }
    Write-Output ("{0,-8} {1,5} files from {2} folders" -f $lib, $copied, @($dirs).Count)
    $total += $copied
}

# The default voice lists the authoring tools install: fm_temp.vma (ATS-MA2's General MIDI set), DefMA3_*.vm3,
# DefMA5_*.vm5, default.m7p.
$copied = 0
foreach ($r in $roots) {
    Get-ChildItem -LiteralPath $r -File -Recurse | Where-Object {
        $_.Name -like 'fm_temp*.vma' -or $_.Name -like 'Def*.vm3' -or $_.Name -like 'Def*.vm5' -or $_.Name -like 'default.m7p'
    } | ForEach-Object { if (Copy-Voice $_ 'Default') { $copied++ } }
}
Write-Output ("{0,-8} {1,5} files" -f 'Default', $copied)
$total += $copied
Write-Output "$total files copied to $dest"
