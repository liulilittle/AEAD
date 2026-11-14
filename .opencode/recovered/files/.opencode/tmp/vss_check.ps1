# Read-only recovery probe for F:\AEAD tree-wipe (2026-11-11 12:57).
# NO restore, NO delete. Pure observation.
$ErrorActionPreference = 'SilentlyContinue'

Write-Output "== Get-VolumeShadowCopy (F: / C:) =="
Get-VolumeShadowCopy | Where-Object { $_.ParentVolume -match 'F:|C:' } |
  Format-Table -AutoSize ParentVolume,Volume,CreationTime,Valid | Out-String

Write-Output "== vssadmin list shadows (F:) =="
cmd /c 'vssadmin list shadows' 2>&1 | Select-Object -First 40

Write-Output "== F:\$RECYCLE.BIN =="
$rb = 'F:\$RECYCLE.BIN'
if (Test-Path $rb) {
  $chks = Get-ChildItem -Recurse -Filter '*.chk' $rb
  Write-Output ("chk count: " + @($chks).Count)
  Write-Output ("recycle bytes: " + (Get-ChildItem -Recurse -File $rb | Measure-Object Length -Sum).Sum)
} else { Write-Output "no recycle bin" }

Write-Output "== F:\ top-level now =="
Get-ChildItem -Force 'F:\' | Select-Object -ExpandProperty Name

Write-Output "== F:\AEAD now =="
if (Test-Path 'F:\AEAD') { Get-ChildItem -Force 'F:\AEAD' | Select-Object Name,LastWriteTime }
else { Write-Output "F:\AEAD missing entirely" }

Write-Output "== done =="

