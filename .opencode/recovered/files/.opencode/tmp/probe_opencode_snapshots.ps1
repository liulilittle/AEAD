# probe_opencode_snapshots.ps1 -- dig opencode's OWN snapshot/storage dirs.
# These are the most likely holding places if a "cleanup" moved AEAD files.
$ErrorActionPreference = 'SilentlyContinue'
Write-Output "NOW: $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')"

$dirs = @(
  'C:\Users\liulilte\AppData\Local\Temp\opencode\snap_frozen',
  'C:\Users\liulilte\.local\share\opencode\snapshot',
  'C:\Users\liulilte\.local\share\opencode\storage',
  'C:\Users\liulilte\.local\share\opencode\repos',
  'C:\Users\liulilte\.local\share\opencode\tool-output',
  'C:\Users\liulilte\AppData\Local\Temp\opencode\temp',
  'C:\Users\liulilte\AppData\Local\Temp\opencode\ui_audit'
)
foreach ($d in $dirs) {
  Write-Output "`n===== $d ====="
  if (-not (Test-Path -LiteralPath $d)) { Write-Output "  (absent)"; continue }
  $items = Get-ChildItem -LiteralPath $d -Force -ErrorAction SilentlyContinue
  Write-Output "  top-level entries: $($items.Count)"
  $items | Select-Object -First 30 Name, Length, LastWriteTime, Mode | Format-Table -AutoSize | Out-String -Width 220
  # recursive AEAD / sve2 / sp241 file-name hits (bounded)
  Write-Output "  -- recursive name hits (aead/sve2/sp241/sha256/arm) --"
  Get-ChildItem -LiteralPath $d -Recurse -Force -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match 'aead|sve2|sp241|sha256|arm_internal|sve2_kernels' } |
    Select-Object -First 25 FullName, Length | Format-Table -AutoSize | Out-String -Width 220
  Write-Output "  -- any CMakeLists / .c / .h anywhere inside? (count + sample) --"
  $code = Get-ChildItem -LiteralPath $d -Recurse -Force -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Extension -in @('.c','.h','.cpp','.hpp') -or $_.Name -eq 'CMakeLists.txt' }
  Write-Output "  code files: $($code.Count)"
  $code | Select-Object -First 10 FullName, Length | Format-Table -AutoSize | Out-String -Width 220
}

Write-Output "`n===== b258-root-only.json content (F: root, fresh 09:01) ====="
Get-Content -LiteralPath 'F:\b258-root-only.json' -ErrorAction SilentlyContinue

Write-Output "`n===== F:\AEAD Previous Versions via vssadmin (F: volume specifically) ====="
vssadmin list shadows /For=F: 2>&1 | Out-String -Width 200

Write-Output "`n===== sqlite3 availability + opencode.db tables ====="
$sq = Get-Command sqlite3 -ErrorAction SilentlyContinue
if ($sq) {
  Write-Output "  sqlite3: $($sq.Source)"
  & sqlite3 'C:\Users\liulilte\.local\share\opencode\opencode.db' '.tables' 2>&1 | Out-String -Width 200
} else { Write-Output "  sqlite3 NOT on PATH" }

Write-Output "`nDONE"

