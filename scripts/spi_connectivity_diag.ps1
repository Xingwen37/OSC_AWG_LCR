param(
  [string]$Elf = "Appli\build\Debug\AWG_OSC_Appli_spi_connectivity.elf",
  [string]$Nm = "D:\ST\STM32CubeCLT_1.21.0\GNU-tools-for-STM32\bin\arm-none-eabi-nm.exe",
  [string]$Programmer = "STM32_Programmer_CLI",
  [switch]$NoHalt,
  [switch]$AllFrames
)

$ErrorActionPreference = "Stop"

$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$RepoRoot = Split-Path -Parent $ScriptDir

if (-not [System.IO.Path]::IsPathRooted($Elf)) {
  $Elf = Join-Path $RepoRoot $Elf
}

if (-not (Test-Path -LiteralPath $Elf)) {
  throw "ELF not found: $Elf"
}

if (-not (Test-Path -LiteralPath $Nm)) {
  throw "arm-none-eabi-nm not found: $Nm"
}

function Convert-ToUInt32Hex([string]$Text) {
  return [uint32]([Convert]::ToUInt32($Text, 16))
}

function Format-Hex32([uint32]$Value) {
  return ("0x{0:X8}" -f $Value)
}

function Get-SymbolMap {
  $map = @{}
  $nmOutput = & $Nm -n $Elf 2>&1
  if ($LASTEXITCODE -ne 0) {
    throw "nm failed: $($nmOutput -join "`n")"
  }

  foreach ($line in $nmOutput) {
    if ($line -match '^\s*([0-9A-Fa-f]+)\s+\w\s+(g_fpga_spi_conn_\S+)\s*$') {
      $map[$Matches[2]] = Convert-ToUInt32Hex $Matches[1]
    }
  }

  return $map
}

function Require-Symbol($Symbols, [string]$Name) {
  if (-not $Symbols.ContainsKey($Name)) {
    throw "Required symbol is missing from ELF: $Name"
  }
  return [uint32]$Symbols[$Name]
}

function Invoke-Programmer {
  param([string[]]$Arguments)

  $output = & $Programmer @Arguments 2>&1
  if ($LASTEXITCODE -ne 0) {
    throw "STM32_Programmer_CLI failed: $($output -join "`n")"
  }
  return $output
}

function Read-Words32([uint32]$Address, [int]$ByteCount) {
  $args = @("-c", "port=SWD", "mode=HotPlug", "-r32", ("0x{0:X8}" -f $Address), "$ByteCount")
  $output = Invoke-Programmer -Arguments $args
  $words = New-Object System.Collections.Generic.List[uint32]

  foreach ($line in $output) {
    if ($line -match '^\s*0x[0-9A-Fa-f]+\s*:\s*(.*)$') {
      foreach ($token in ($Matches[1].Trim() -split '\s+')) {
        if ($token -match '^[0-9A-Fa-f]{8}$') {
          $words.Add((Convert-ToUInt32Hex $token))
        }
      }
    }
  }

  return ,($words.ToArray())
}

function Read-Bytes8([uint32]$Address, [int]$ByteCount) {
  $args = @("-c", "port=SWD", "mode=HotPlug", "-r8", ("0x{0:X8}" -f $Address), "$ByteCount")
  $output = Invoke-Programmer -Arguments $args
  $bytes = New-Object System.Collections.Generic.List[byte]

  foreach ($line in $output) {
    if ($line -match '^\s*0x[0-9A-Fa-f]+\s*:\s*(.*)$') {
      foreach ($token in ($Matches[1].Trim() -split '\s+')) {
        if ($token -match '^[0-9A-Fa-f]{2}$') {
          $bytes.Add([byte]([Convert]::ToByte($token, 16)))
        }
      }
    }
  }

  return ,($bytes.ToArray())
}

function Read-SymbolWords($Symbols, [string]$Name, [int]$Count) {
  $addr = Require-Symbol $Symbols $Name
  [uint32[]]$values = Read-Words32 $addr ($Count * 4)
  if ($values.Count -lt $Count) {
    throw "Short read for ${Name}: expected $Count words, got $($values.Count)"
  }
  return ,([uint32[]]$values[0..($Count - 1)])
}

function Read-SymbolWord($Symbols, [string]$Name) {
  [uint32[]]$values = Read-SymbolWords $Symbols $Name 1
  return $values[0]
}

function Format-ByteLine([byte[]]$Bytes) {
  return (($Bytes | ForEach-Object { "{0:X2}" -f $_ }) -join " ")
}

function Format-Frame([byte[]]$Bytes) {
  $lines = New-Object System.Collections.Generic.List[string]
  for ($i = 0; $i -lt $Bytes.Count; $i += 16) {
    $take = [Math]::Min(16, $Bytes.Count - $i)
    $slice = New-Object byte[] $take
    [Array]::Copy($Bytes, $i, $slice, 0, $take)
    $lines.Add(("  {0:D2}: {1}" -f $i, (Format-ByteLine $slice)))
  }
  return ($lines -join "`n")
}

$phaseNames = @(
  "IDLE",
  "STATUS_BASELINE",
  "BAD_CRC",
  "BAD_MAGIC",
  "BAD_LENGTH",
  "BAD_COMMAND",
  "PARTIAL_FRAME",
  "CORE_ID",
  "READONLY_DECERR",
  "UNMAPPED_DECERR",
  "SCRATCH",
  "WSTRB",
  "BOUNDARY",
  "BRAM_WRITE",
  "BRAM_READ",
  "FINAL_STATUS",
  "PASS",
  "FAIL"
)

$channelNames = @("SPI2", "SPI3", "SPI4", "SPI5")
$channelCount = 4
$lastFrameBytes = 96

$symbols = Get-SymbolMap

if (-not $NoHalt) {
  [void](Invoke-Programmer -Arguments @("-c", "port=SWD", "mode=HotPlug", "-halt"))
}

$sampleCount = Read-SymbolWord $symbols "g_fpga_spi_conn_sample_count"
$result = Read-SymbolWord $symbols "g_fpga_spi_conn_result"
$passMask = Read-SymbolWord $symbols "g_fpga_spi_conn_pass_mask"
$failMask = Read-SymbolWord $symbols "g_fpga_spi_conn_fail_mask"
$requiredItemMask = Read-SymbolWord $symbols "g_fpga_spi_conn_required_item_mask"
$baudPrescaler = Read-SymbolWord $symbols "g_fpga_spi_conn_baud_prescaler"
$wordsTotal = Read-SymbolWord $symbols "g_fpga_spi_conn_words_total"

$phase = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_phase" $channelCount
$halStatus = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_hal_status" $channelCount
$itemPass = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_item_pass_mask" $channelCount
$itemFail = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_item_fail_mask" $channelCount
$mismatch = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_first_mismatch_index" $channelCount
$expected = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_expected" $channelCount
$actual = Read-SymbolWords $symbols "g_fpga_spi_conn_channel_actual" $channelCount
$frameCount = Read-SymbolWords $symbols "g_fpga_spi_conn_frame_count" $channelCount
$byteCount = Read-SymbolWords $symbols "g_fpga_spi_conn_byte_count" $channelCount
$crcErrors = Read-SymbolWords $symbols "g_fpga_spi_conn_crc_errors" $channelCount
$headerErrors = Read-SymbolWords $symbols "g_fpga_spi_conn_header_errors" $channelCount
$lengthErrors = Read-SymbolWords $symbols "g_fpga_spi_conn_length_errors" $channelCount
$lastError = Read-SymbolWords $symbols "g_fpga_spi_conn_last_error" $channelCount
$expectedCrc = Read-SymbolWords $symbols "g_fpga_spi_conn_expected_crc_errors" $channelCount
$expectedHeader = Read-SymbolWords $symbols "g_fpga_spi_conn_expected_header_errors" $channelCount
$expectedLength = Read-SymbolWords $symbols "g_fpga_spi_conn_expected_length_errors" $channelCount
$expectedCmd = Read-SymbolWords $symbols "g_fpga_spi_conn_expected_cmd_errors" $channelCount
$controlReads = Read-SymbolWords $symbols "g_fpga_spi_conn_axil_control_reads" $channelCount
$controlWrites = Read-SymbolWords $symbols "g_fpga_spi_conn_axil_control_writes" $channelCount
$wordsWritten = Read-SymbolWords $symbols "g_fpga_spi_conn_axil_words_written" $channelCount
$wordsRead = Read-SymbolWords $symbols "g_fpga_spi_conn_axil_words_read" $channelCount
$bytesVerified = Read-SymbolWords $symbols "g_fpga_spi_conn_axil_bytes_verified" $channelCount
$retries = Read-SymbolWords $symbols "g_fpga_spi_conn_axil_response_retries" $channelCount

$rows = New-Object System.Collections.Generic.List[object]
$overallPass = ($result -eq 1 -and $sampleCount -gt 0 -and $passMask -eq 0xF -and $failMask -eq 0)

for ($i = 0; $i -lt $channelCount; ++$i) {
  $phaseName = if ($phase[$i] -lt $phaseNames.Count) { $phaseNames[$phase[$i]] } else { "UNKNOWN" }
  $channelOk = (($passMask -band (1 -shl $i)) -ne 0) -and
               (($failMask -band (1 -shl $i)) -eq 0) -and
               (($itemPass[$i] -band $requiredItemMask) -eq $requiredItemMask) -and
               ($itemFail[$i] -eq 0) -and
               ($wordsWritten[$i] -eq $wordsTotal) -and
               ($wordsRead[$i] -eq $wordsTotal) -and
               ($bytesVerified[$i] -eq ($wordsTotal * 4))

  if (-not $channelOk) {
    $overallPass = $false
  }

  $rows.Add([pscustomobject]@{
    SPI = $channelNames[$i]
    Result = if ($channelOk) { "PASS" } else { "FAIL" }
    Phase = "$($phase[$i])/$phaseName"
    ItemPass = Format-Hex32 $itemPass[$i]
    ItemFail = Format-Hex32 $itemFail[$i]
    Mismatch = Format-Hex32 $mismatch[$i]
    Expected = Format-Hex32 $expected[$i]
    Actual = Format-Hex32 $actual[$i]
    Frames = $frameCount[$i]
    Bytes = $byteCount[$i]
    WordsW = $wordsWritten[$i]
    WordsR = $wordsRead[$i]
    Verified = $bytesVerified[$i]
    Retry = $retries[$i]
  })
}

Write-Host ""
Write-Host "FPGA SPI connectivity diagnostic"
Write-Host "ELF: $Elf"
Write-Host ("Overall : {0}" -f $(if ($overallPass) { "PASS" } else { "FAIL" }))
Write-Host ("Result  : {0}  SampleCount={1}  PassMask={2}  FailMask={3}" -f $result, $sampleCount, (Format-Hex32 $passMask), (Format-Hex32 $failMask))
Write-Host ("Items   : Required={0}  WordsTotal={1}  BaudPrescaler={2}" -f (Format-Hex32 $requiredItemMask), $wordsTotal, (Format-Hex32 $baudPrescaler))
Write-Host ""
$table = $rows | Format-Table SPI, Result, Phase, ItemPass, ItemFail, Mismatch, Expected, Actual, Frames, Bytes, WordsW, WordsR, Verified, Retry -AutoSize | Out-String -Width 240
Write-Host $table

Write-Host ""
Write-Host "Error counter detail:"
for ($i = 0; $i -lt $channelCount; ++$i) {
  Write-Host ("{0}: HAL={1} CRC={2}/{3} HEADER={4}/{5} LENGTH={6}/{7} CMD_EXPECT={8} LAST_ERR={9} CTRL_R={10} CTRL_W={11}" -f `
    $channelNames[$i], $halStatus[$i], `
    $crcErrors[$i], $expectedCrc[$i], `
    $headerErrors[$i], $expectedHeader[$i], `
    $lengthErrors[$i], $expectedLength[$i], `
    $expectedCmd[$i], $lastError[$i], `
    $controlReads[$i], $controlWrites[$i])
}

$lastTxBase = Require-Symbol $symbols "g_fpga_spi_conn_last_tx"
$lastRxBase = Require-Symbol $symbols "g_fpga_spi_conn_last_rx"

for ($i = 0; $i -lt $channelCount; ++$i) {
  $shouldPrintFrame = $AllFrames -or (($failMask -band (1 -shl $i)) -ne 0) -or ($rows[$i].Result -ne "PASS")
  if ($shouldPrintFrame) {
    $tx = Read-Bytes8 ([uint32]($lastTxBase + ($i * $lastFrameBytes))) $lastFrameBytes
    $rx = Read-Bytes8 ([uint32]($lastRxBase + ($i * $lastFrameBytes))) $lastFrameBytes
    Write-Host ""
    Write-Host ("{0} last TX:" -f $channelNames[$i])
    Write-Host (Format-Frame $tx)
    Write-Host ("{0} last RX:" -f $channelNames[$i])
    Write-Host (Format-Frame $rx)
  }
}

Write-Host ""
if ($overallPass) {
  Write-Host "Final result: PASS"
  exit 0
}

Write-Host "Final result: FAIL"
exit 2
