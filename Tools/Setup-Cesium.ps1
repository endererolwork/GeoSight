<#
.SYNOPSIS
  Downloads the prebuilt Cesium for Unreal plugin for UE 5.3 into Plugins/CesiumForUnreal.

.DESCRIPTION
  Fab only installs Cesium into currently supported engine versions. GeoSight targets UE 5.3,
  whose last Cesium release is v2.17.0, so the plugin is pulled from the official GitHub
  release instead and kept out of git (Plugins/CesiumForUnreal/ is git-ignored).

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File Tools/Setup-Cesium.ps1
#>
[CmdletBinding()]
param(
    [string]$Version = "2.17.0",
    [string]$EngineTag = "53",
    [switch]$Force
)

$ErrorActionPreference = "Stop"
$ProgressPreference = "SilentlyContinue"   # Invoke-WebRequest is very slow with the progress bar.

$projectRoot = Split-Path -Parent $PSScriptRoot
$pluginsDir  = Join-Path $projectRoot "Plugins"
$pluginDir   = Join-Path $pluginsDir "CesiumForUnreal"
$asset       = "CesiumForUnreal-$EngineTag-v$Version.zip"
$url         = "https://github.com/CesiumGS/cesium-unreal/releases/download/v$Version/$asset"
$zipPath     = Join-Path ([IO.Path]::GetTempPath()) $asset

if ((Test-Path (Join-Path $pluginDir "CesiumForUnreal.uplugin")) -and -not $Force) {
    Write-Host "Cesium for Unreal already present in $pluginDir (use -Force to reinstall)."
    exit 0
}

if (-not (Test-Path $zipPath)) {
    Write-Host "Downloading $url (~1 GB)..."
    Invoke-WebRequest -Uri $url -OutFile $zipPath -UseBasicParsing
}

$staging = Join-Path ([IO.Path]::GetTempPath()) ("cesium-" + [guid]::NewGuid())
Write-Host "Extracting..."
Expand-Archive -Path $zipPath -DestinationPath $staging

# The archive contains a single CesiumForUnreal/ folder; find the .uplugin to be safe.
$uplugin = Get-ChildItem $staging -Recurse -Filter "CesiumForUnreal.uplugin" | Select-Object -First 1
if (-not $uplugin) { throw "CesiumForUnreal.uplugin not found in $asset" }

if (Test-Path $pluginDir) { Remove-Item $pluginDir -Recurse -Force }
New-Item -ItemType Directory -Force $pluginsDir | Out-Null
Move-Item $uplugin.Directory.FullName $pluginDir
Remove-Item $staging -Recurse -Force

Write-Host "Installed Cesium for Unreal v$Version (UE $EngineTag) to $pluginDir"
