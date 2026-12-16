$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$ProjectRoot = Split-Path -Parent $ScriptDir
$ModelsDir = Join-Path $ProjectRoot "models\buffalo_l"
$ZipPath = Join-Path $ModelsDir "buffalo_l.zip"
$Url = "https://github.com/deepinsight/insightface/releases/download/v0.7/buffalo_l.zip"

New-Item -ItemType Directory -Force -Path $ModelsDir | Out-Null

$DetPath = Join-Path $ModelsDir "det_10g.onnx"
$RecPath = Join-Path $ModelsDir "w600k_r50.onnx"

if ((Test-Path $DetPath) -and (Test-Path $RecPath)) {
    Write-Host "Models already present in $ModelsDir"
    exit 0
}

Write-Host "Downloading InsightFace buffalo_l from $Url..."
Invoke-WebRequest -Uri $Url -OutFile $ZipPath

Write-Host "Extracting archive..."
$TempDir = Join-Path $ModelsDir "_tmp_extract"
Expand-Archive -Path $ZipPath -DestinationPath $TempDir -Force

Get-ChildItem -Path $TempDir -Recurse -Include "det_10g.onnx", "w600k_r50.onnx" | ForEach-Object {
    Copy-Item $_.FullName -Destination $ModelsDir -Force
}

Remove-Item -Recurse -Force $TempDir
Remove-Item -Force $ZipPath

Write-Host "Done. Installed:"
Get-Item $DetPath, $RecPath | Format-Table Name, Length
