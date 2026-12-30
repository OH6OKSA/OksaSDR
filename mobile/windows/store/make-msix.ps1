<#
.SYNOPSIS
    Makes OksaSDR's Microsoft Store package (.msix) from the folder that goes
    into the Windows zip (roadmap 526).

.DESCRIPTION
    The app's files are copied as they are; the manifest (AppxManifest.xml.in)
    and the icons (Assets, made by resources/branding/source/make-icons.sh)
    are added, and makeappx packs them. The package is not signed: the Store
    signs it.

    The version comes from OksaSDR.exe, "1.1 (build 283)": the package is
    1.1.283.0, four numbers, the last one the Store's own (always 0).

    The identity comes from identity.env. With -Test (or an empty identity.env)
    the package is a TEST one: its name says so, it has an identity of its own
    and the Store does not take it.

    Runs in Windows PowerShell 5.1 and PowerShell 7. Needs makeappx.exe and
    makepri.exe of the Windows SDK (on PATH, in -ToolsDir or in the SDK's own
    folder).

.EXAMPLE
    .\mobile\windows\store\make-msix.ps1 -AppDir pkg\OksaSDR -OutDir msix
    makes msix\OksaSDR-windows-1.1-283-x64.msix, version 1.1.283.0
#>
[CmdletBinding()]
param(
    # The folder with OksaSDR.exe in it.
    [Parameter(Mandatory = $true)][string]$AppDir,
    [Parameter(Mandatory = $true)][string]$OutDir,
    [string]$ToolsDir = "",
    [string]$IdentityFile = "",
    # A test package's Publisher: the same as its test certificate's subject.
    [string]$TestPublisher = "CN=OksaSDR Test",
    [switch]$Test
)
$ErrorActionPreference = "Stop"
$here = $PSScriptRoot
$full = { param($p) $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($p) }

# --- The app and its version: four numbers, the last one 0 (the Store's own),
# one number on every platform: 1.1 (283) is 1.1.283.0.
$app = & $full $AppDir
$out = & $full $OutDir
if (-not (Test-Path -LiteralPath (Join-Path $app "OksaSDR.exe"))) { throw "no OksaSDR.exe in $app" }
$shown = (Get-Item -LiteralPath (Join-Path $app "OksaSDR.exe")).VersionInfo.FileVersion
if ($shown -notmatch '^([1-9]\d*)\.(\d+) \(build ([1-9]\d*)\)$') { throw "OksaSDR.exe says '$shown', not a version such as '1.1 (build 283)'" }
$Version = "$($Matches[1]).$($Matches[2])"
$Build = $Matches[3]
foreach ($n in $Matches[1], $Matches[2], $Matches[3]) { if ([long]$n -gt 65535) { throw "$n is over 65535, the most a package's version takes" } }
$four = "$Version.$Build.0"

# --- The identity.
if (-not $IdentityFile) { $IdentityFile = Join-Path $here "identity.env" }
$id = @{}
Get-Content -LiteralPath $IdentityFile -Encoding UTF8 | ForEach-Object {
    if ($_ -match '^\s*([A-Z_]+)="([^"]*)"\s*$') { $id[$Matches[1]] = $Matches[2] }
}
$keys = "STORE_IDENTITY_NAME", "STORE_PUBLISHER", "STORE_PUBLISHER_DISPLAY_NAME"
$given = @($keys | Where-Object { $id[$_] })
if ($given.Count -ne 0 -and $given.Count -ne $keys.Count) {
    throw "identity.env has $($given -join ', ') but not all three of $($keys -join ', ')"
}
if ($Test -or $given.Count -eq 0) {
    $Test = $true
    $id = @{ STORE_IDENTITY_NAME = "OksaSDR.Test"; STORE_PUBLISHER = $TestPublisher; STORE_PUBLISHER_DISPLAY_NAME = "OksaSDR test package" }
}
if ($id.STORE_IDENTITY_NAME -notmatch '^[-.A-Za-z0-9]{3,50}$') { throw "STORE_IDENTITY_NAME '$($id.STORE_IDENTITY_NAME)' is not a package name (3-50 of A-Z a-z 0-9 . -)" }
if ($id.STORE_PUBLISHER -notmatch '^CN=') { throw "STORE_PUBLISHER '$($id.STORE_PUBLISHER)' does not begin with CN=" }

# --- The tools.
function Find-Tool([string]$name) {
    if ($ToolsDir) {
        $t = Join-Path (& $full $ToolsDir) $name
        if (Test-Path -LiteralPath $t) { return $t }
        throw "no $name in $ToolsDir"
    }
    $c = Get-Command $name -ErrorAction SilentlyContinue
    if ($c) { return $c.Source }
    $kits = Join-Path ${env:ProgramFiles(x86)} "Windows Kits\10\bin"
    $t = Get-ChildItem -LiteralPath $kits -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -match '^10\.' } | Sort-Object { [version]$_.Name } -Descending |
        ForEach-Object { Join-Path $_.FullName "x64\$name" } | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
    if ($t) { return $t }
    throw "no $name here: it comes with the Windows SDK"
}
$makeappx = Find-Tool "makeappx.exe"
$makepri = Find-Tool "makepri.exe"

# --- The package's folder: the app, the icons, the manifest.
New-Item -ItemType Directory -Force $out | Out-Null
$root = Join-Path $out "root"
$pri = Join-Path $out "pri"
foreach ($d in $root, $pri) {
    if (Test-Path -LiteralPath $d) { Remove-Item -LiteralPath $d -Recurse -Force }
    New-Item -ItemType Directory $d | Out-Null
}
Copy-Item -Path (Join-Path $app "*") -Destination $root -Recurse
Copy-Item -LiteralPath (Join-Path $here "Assets") -Destination $root -Recurse
$text = [IO.File]::ReadAllText((Join-Path $here "AppxManifest.xml.in"))
$fill = @{ IDENTITY_NAME = $id.STORE_IDENTITY_NAME; PUBLISHER = $id.STORE_PUBLISHER
           PUBLISHER_DISPLAY_NAME = $id.STORE_PUBLISHER_DISPLAY_NAME; VERSION = $four }
# The comment on top is about the template: its @...@ is no value.
$text = [regex]::Replace($text, '(?s)<!-- OksaSDR in the Microsoft Store.*?-->\s*', '', 'None')
foreach ($k in $fill.Keys) { $text = $text.Replace("@$k@", [Security.SecurityElement]::Escape($fill[$k])) }
if ($text -match '@[A-Z_]+@') { throw "the manifest has $($Matches[0]) left" }
$manifest = Join-Path $root "AppxManifest.xml"
[IO.File]::WriteAllText($manifest, $text, (New-Object Text.UTF8Encoding $false))

# --- resources.pri: without it Windows finds only a file of exactly the name
# in the manifest, not Square44x44Logo.scale-200.png and the others. From a
# folder with the icons alone, so the app's 1,470 files stay out of it, and
# in one file (a package without a bundle has no parts by scale).
Copy-Item -LiteralPath (Join-Path $root "Assets") -Destination $pri -Recurse
$config = Join-Path $out "priconfig.xml"
& $makepri createconfig /cf $config /dq en-US /pv 10.0.0 /o | Out-Null
if ($LASTEXITCODE -ne 0) { throw "makepri createconfig failed ($LASTEXITCODE)" }
$x = New-Object Xml.XmlDocument
$x.Load($config)
$parts = $x.SelectSingleNode("/resources/packaging")
if ($parts) { [void]$parts.ParentNode.RemoveChild($parts) }
$x.Save($config)
& $makepri new /pr $pri /cf $config /mn $manifest /of (Join-Path $root "resources.pri") /o | Out-Null
if ($LASTEXITCODE -ne 0) { throw "makepri new failed ($LASTEXITCODE)" }

# --- The package. makeappx checks the manifest against its schema.
$name = "OksaSDR-windows-$Version-$Build-x64" + $(if ($Test) { "-TEST" } else { "" })
$msix = Join-Path $out "$name.msix"
$log = & $makeappx pack /d $root /p $msix /h SHA256 /o
if ($LASTEXITCODE -ne 0) { $log | Select-Object -Last 40; throw "makeappx failed ($LASTEXITCODE)" }
Remove-Item -LiteralPath $pri, $config -Recurse -Force
"{0}: {1:N1} MB, version {2}, {3} ({4}){5}" -f (Split-Path $msix -Leaf), ((Get-Item -LiteralPath $msix).Length / 1MB), $four,
    $id.STORE_IDENTITY_NAME, $id.STORE_PUBLISHER, $(if ($Test) { " - a TEST package, not for the Store" } else { "" })
