# Author, cook, and package either Multi-Ping Blueprint with Unreal Engine 4.27.2.
#Requires -Version 7.4
[CmdletBinding()]
param(
    [string]$EngineRoot = (Join-Path $env:ProgramFiles 'Epic Games\UE_4.27'),
    [string]$BuildRoot = 'D:\DRGModBuild\MultiPing',
    [switch]$HostSharing,
    [ValidateRange(1,12)][int]$Capacity = 3,
    [ValidateRange(1,300)][int]$Lifetime = 20,
    [ValidatePattern('^\d+\.\d+\.\d+$')][string]$Version = '0.2.0'
)

$ErrorActionPreference = 'Stop'
$PSNativeCommandUseErrorActionPreference = $false
# Keep generated assets outside the source checkout.
$root = Split-Path $PSScriptRoot -Parent
# Must match both the Blueprint package directory and the Pak filename.
$moduleName = 'MultiPing'
# This editor project contains only the generator and its FSD declarations.
$source = Join-Path $root 'engine/FSD'
# Reuse intermediate objects between builds.
$workspace = Join-Path $BuildRoot 'FSD'
# Run every editor stage against the same scratch project.
$project = Join-Path $workspace 'FSD.uproject'
# Isolate stage logs and cooked assets for this invocation.
$run = Join-Path $BuildRoot ('evidence-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
# Use the same engine for compilation, cooking and packaging.
$tools = Join-Path $EngineRoot 'Engine'
# Commandlet host for the editor-only generator.
$editor = Join-Path $tools 'Binaries/Win64/UE4Editor-Cmd.exe'
# Package and validate the cooked Windows build.
$unrealPak = Join-Path $tools 'Binaries/Win64/UnrealPak.exe'
# Only verified ZIPs leave the scratch workspace.
$dist = Join-Path $root 'dist'
# Record whether this package also retains stock markers on the listen server.
$variant = if ($HostSharing) { "Host" } else { "Client" }
$null = New-Item -ItemType Directory -Path $workspace,$run,$dist -Force
Copy-Item -LiteralPath (Join-Path $source 'FSD.uproject'),(Join-Path $source 'Source') -Destination $workspace -Recurse -Force
${env:UE-LocalDataCachePath} = Join-Path $BuildRoot 'DerivedDataCache'
Write-Host "Build evidence: $run"

# Preserve tool output for diagnosis and stop immediately on a failed build stage.
function Invoke-BuildStage([string]$ToolPath, [string]$Stage, [string[]]$ToolArguments) {
    $log = Join-Path $run "$Stage.log"
    & $ToolPath @ToolArguments *> $log
    if ($LASTEXITCODE -ne 0) {
        Get-Content -LiteralPath $log -Tail 35 | Write-Host
        throw "$Stage failed. See $log"
    }
}

Invoke-BuildStage (Join-Path $tools 'Build/BatchFiles/Build.bat') 'compile' @('FSDEditor','Win64','Development',
    "-Project=$project",'-WaitMutex','-NoHotReloadFromIDE')
# Run the commandlets without starting a renderer.
$common = @($project,'-unattended','-nullrhi','-nosplash','-nosound','-nocrashreports')
Invoke-BuildStage $editor 'author' ($common + @('-run=MultiPingAuthor',"-Capacity=$Capacity","-Lifetime=$Lifetime","-Variant=$variant","-abslog=$run/author-editor.log"))
if (!(Select-String -LiteralPath "$run/author-editor.log" -SimpleMatch 'MULTIPING_GENERATED' -Quiet)) {
    throw "The authoring commandlet did not save InitCave. See $run/author-editor.log"
}

$cooked = Join-Path $run 'Cooked'
Invoke-BuildStage $editor 'cook' ($common + @('-run=Cook','-TargetPlatform=WindowsNoEditor','-NoDefaultMaps',
    '-NoGameAlwaysCook','-unversioned',"-CookDir=$workspace/Content/$moduleName", "-OutputDir=$cooked", "-abslog=$run/cook-editor.log"))
$cookedRoot = Join-Path $cooked 'FSD'
$registry = Join-Path $run 'AssetRegistry.bin'
Invoke-BuildStage $editor 'registry' ($common + @('-DDC=NoShared','-run=MultiPingAuthor',"-RegistryInput=$cookedRoot/AssetRegistry.bin",
    "-RegistryOutput=$registry","-abslog=$run/registry-editor.log"))

# Pack only the owned assets. The stock laser pointer stays untouched.
$files = [ordered]@{'AssetRegistry.bin' = $registry}
foreach ($asset in 'InitCave','WBP_Ping') {
    foreach ($extension in 'uasset','uexp','ubulk') {
        $relative = "Content/$moduleName/$asset.$extension"
        $file = Join-Path $cookedRoot $relative
        if ($extension -ne 'ubulk' -or (Test-Path -LiteralPath $file)) { $files[$relative] = $file }
    }
}
$response = Join-Path $run 'pack.txt'
$files.GetEnumerator() | ForEach-Object {
    if (!(Test-Path -LiteralPath $_.Value -PathType Leaf)) { throw "Missing $($_.Value)" }
    '"{0}" "../../../FSD/{1}"' -f $_.Value, $_.Key
} | Set-Content -LiteralPath $response -Encoding utf8NoBOM
$pak = Join-Path $run "${moduleName}_P.pak"
Invoke-BuildStage $unrealPak 'pack' @($pak,"-Create=$response",'-abslog=NUL')
Invoke-BuildStage $unrealPak 'verify' @($pak,'-Verify','-abslog=NUL')
Invoke-BuildStage $unrealPak 'list' @($pak,'-List','-abslog=NUL')
$list = Get-Content -LiteralPath "$run/list.log" -Raw
$entries = [regex]::Matches($list, '"([^"\r\n]+)" offset: \d+, size: \d+ bytes') | ForEach-Object { $_.Groups[1].Value }
if ($list -notmatch '(?m)\bMount point \.\./\.\./\.\./FSD/\r?$' -or
    (Compare-Object @($files.Keys) @($entries) -CaseSensitive) -or
    !(Select-String -LiteralPath "$run/verify.log" -SimpleMatch "healthy, $($files.Count) files checked." -Quiet)) {
    throw "Unexpected Pak mount, contents or integrity. See $run."
}

# Create a single ZIP with the Pak at root and verify the archived payload hashes.
$zipName = "$moduleName-$variant-v$Version.zip"
$zip = Join-Path $run $zipName
$payloads = [ordered]@{"${moduleName}_P.pak" = $pak; 'LICENSES.txt' = (Join-Path $root 'LICENSE')}
$archive = [IO.Compression.ZipFile]::Open($zip, 'Create')
try {
    foreach ($entry in $payloads.GetEnumerator()) {
        $null = [IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive, $entry.Value, $entry.Key)
    }
} finally { $archive.Dispose() }
$archive = [IO.Compression.ZipFile]::OpenRead($zip)
try {
    if (Compare-Object @($payloads.Keys) @($archive.Entries.FullName) -CaseSensitive) { throw 'Unexpected ZIP entries.' }
    foreach ($entry in $archive.Entries) {
        $stream = $entry.Open()
        try {
            if ((Get-FileHash -InputStream $stream).Hash -cne (Get-FileHash -LiteralPath $payloads[$entry.FullName]).Hash) {
                throw "Invalid ZIP payload: $($entry.FullName)"
            }
        } finally { $stream.Dispose() }
    }
} finally { $archive.Dispose() }
$release = Join-Path $dist $zipName
Copy-Item -LiteralPath $zip -Destination $release -Force
Get-FileHash -LiteralPath $release,$pak -Algorithm SHA256
