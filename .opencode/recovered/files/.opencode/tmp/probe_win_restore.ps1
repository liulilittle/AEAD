# probe_win_restore.ps1 -- read-only Windows restore-point / opencode storage probe
$ErrorActionPreference = 'SilentlyContinue'
Write-Output "NOW: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"

Write-Output "`n===== A. Windows System Restore Points (NOT vssadmin shadows) ====="
try {
  $rp = Get-ComputerRestorePoint
  if ($rp) { $rp | Select-Object SequenceNumber, Description, CreationTime, RestorePointType | Format-Table -AutoSize | Out-String -Width 200 }
  else { Write-Output "  (no restore points returned / feature off / not elevated)" }
} catch { Write-Output "  Get-ComputerRestorePoint error: $($_.Exception.Message)" }

Write-Output "`n===== B. vssadmin list shadows (full, all volumes) ====="
vssadmin list shadows 2>&1 | Out-String -Width 200

Write-Output "`n===== C. Recycle Bin full enumeration (F: and C:) ====="
foreach ($rb in @('F:\$RECYCLE.BIN','C:\$RECYCLE.BIN')) {
  Write-Output "-- $rb --"
  Get-ChildItem -LiteralPath $rb -Force -Recurse -ErrorAction SilentlyContinue |
    Select-Object -First 40 FullName, Length, LastWriteTime | Format-Table -AutoSize | Out-String -Width 200
}

Write-Output "`n===== D. opencode / goal plugin storage (session data may hold file snapshots) ====="
$roots = @(
  "$env:APPDATA\opencode", "$env:LOCALAPPDATA\opencode", "$env:USERPROFILE\.config\opencode",
  "$env:USERPROFILE\.local\share\opencode", "$env:USERPROFILE\.opencode",
  "$env:LOCALAPPDATA\Temp\opencode", "$env:TEMP"
)
foreach ($r in $roots) {
  if (Test-Path -LiteralPath $r) {
    Write-Output "-- $r --"
    Get-ChildItem -LiteralPath $r -Force -ErrorAction SilentlyContinue |
      Select-Object -First 25 Name, Length, LastWriteTime | Format-Table -AutoSize | Out-String -Width 200
  }
}

Write-Output "`n===== E. any file on C: named sve2_kernels.c / sp241 / aead backup (bounded) ====="
$dirs = @("$env:USERPROFILE", "$env:APPDATA", "$env:LOCALAPPDATA")
foreach ($d in $dirs) {
  Write-Output "-- $d --"
  Get-ChildItem -LiteralPath $d -Recurse -Force -File -ErrorAction SilentlyContinue -Filter 'sve2_kernels.c' |
    Select-Object -First 10 FullName, Length | Format-Table -AutoSize | Out-String -Width 200
}

Write-Output "`n===== F. F:\AEAD Previous Versions (shell namespace) ====="
try {
  $sh = New-Object -ComObject Shell.Application
  $f = $sh.Namespace('F:\AEAD')
  if ($f) { $f.Items() | ForEach-Object { Write-Output "  $($_.Name)" } }
} catch { Write-Output "  shell probe failed: $($_.Exception.Message)" }

Write-Output "`nDONE"

