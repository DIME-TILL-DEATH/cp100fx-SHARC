<#
.SYNOPSIS
  Repeatable Windows NAM host tests and CCES builds for CP100FX SHARC.
.DESCRIPTION
  Run from the repository root. All temporary copies, build products, logs and
  reports are written to ..\SHARC-NAM-tests\<timestamp>\. The checkout itself
  is never used as a build directory and is not modified.
  The script does not inspect Git state, flash hardware, or launch the CCES
  simulator. It builds an isolated standalone simulator harness DXE; running
  that DXE in the Cycle Accurate Simulator remains a manual step.
.EXAMPLE
  .\run-nam-tests.ps1
.EXAMPLE
  .\run-nam-tests.ps1 -CcesExe "D:\CrossCore Embedded Studio 2.12.1\Eclipse\ccesc.exe"
.EXAMPLE
  .\run-nam-tests.ps1 -SkipCCES
#>
[CmdletBinding()]
param(
  [string]$CcesExe = "",
  [string]$MakeExe = "",
  [switch]$SkipHost,
  [switch]$SkipCCES,
  [switch]$NoZip
)

$ErrorActionPreference = "Stop"
$RepoRoot = [System.IO.Path]::GetFullPath($PSScriptRoot)
$SharcDir = Join-Path $RepoRoot "sharc-cces"
$requiredPaths = @(
  ".project",
  ".cproject",
  "tests\nam\Makefile",
  "tests\nam\test_nam_a2_full_pack.py",
  "source\nam\tools\nam_a2_full_pack.py",
  "tests\nam\target\nam_a2_stream_layer_bench.c",
  "source\nam\nam_a2_simd.c",
  "source\nam\nam_a2_simd.h",
  "source\nam\nam_a2_stream_layer.c",
  "source\nam\nam_a2_stream_layer.h"
)
$missingPaths = @($requiredPaths | Where-Object {
  -not (Test-Path -LiteralPath (Join-Path $SharcDir $_) -PathType Leaf)
})
if ($missingPaths.Count -gt 0) {
  throw ("Run from the CP100FX SHARC repository root. Required project/test files are missing: " +
    ($missingPaths -join ", "))
}

$InputSimdSource = Join-Path $SharcDir "source\nam\nam_a2_simd.c"
$InputStreamSource = Join-Path $SharcDir "source\nam\nam_a2_stream_layer.c"
$InputStreamHeader = Join-Path $SharcDir "source\nam\nam_a2_stream_layer.h"
$InputSimdHeader = Join-Path $SharcDir "source\nam\nam_a2_simd.h"
$InputBenchSource = Join-Path $SharcDir "tests\nam\target\nam_a2_stream_layer_bench.c"
$InputFullPackSource = Join-Path $SharcDir "source\nam\tools\nam_a2_full_pack.py"
$InputFullPackTest = Join-Path $SharcDir "tests\nam\test_nam_a2_full_pack.py"
$FullPackSourceHash = (Get-FileHash -LiteralPath $InputFullPackSource -Algorithm SHA256).Hash
$FullPackTestHash = (Get-FileHash -LiteralPath $InputFullPackTest -Algorithm SHA256).Hash
$SimdSourceHash = (Get-FileHash -LiteralPath $InputSimdSource -Algorithm SHA256).Hash
$StreamSourceHash = (Get-FileHash -LiteralPath $InputStreamSource -Algorithm SHA256).Hash
$StreamHeaderHash = (Get-FileHash -LiteralPath $InputStreamHeader -Algorithm SHA256).Hash
$SimdHeaderHash = (Get-FileHash -LiteralPath $InputSimdHeader -Algorithm SHA256).Hash
$BenchSourceHash = (Get-FileHash -LiteralPath $InputBenchSource -Algorithm SHA256).Hash

$OutputBase = Join-Path (Split-Path -Parent $RepoRoot) "SHARC-NAM-tests"
$RunId = Get-Date -Format "yyyyMMdd_HHmmss"
$RunRoot = Join-Path $OutputBase $RunId
$LogsDir = Join-Path $RunRoot "logs"
$ArtifactsDir = Join-Path $RunRoot "artifacts"
$StagingDir = Join-Path $RunRoot "staging"
New-Item -ItemType Directory -Force -Path $LogsDir, $ArtifactsDir, $StagingDir | Out-Null
$script:Results = New-Object System.Collections.Generic.List[object]
$inputManifest = @(
  "Checkout nam_a2_simd.c SHA256: $SimdSourceHash"
  "Checkout nam_a2_simd.h SHA256: $SimdHeaderHash"
  "Checkout nam_a2_stream_layer.c SHA256: $StreamSourceHash"
  "Checkout nam_a2_stream_layer.h SHA256: $StreamHeaderHash"
  "Checkout streaming-layer target harness SHA256: $BenchSourceHash"
  "Checkout HX-style full packer SHA256: $FullPackSourceHash"
  "Checkout HX-style full packer test SHA256: $FullPackTestHash"
)
[System.IO.File]::WriteAllLines((Join-Path $RunRoot "build-inputs.txt"), $inputManifest, (New-Object System.Text.UTF8Encoding($false)))

function Add-Result {
  param([string]$Name, [string]$Status, [string]$Details)
  $script:Results.Add([pscustomobject]@{ Name=$Name; Status=$Status; Details=$Details }) | Out-Null
  Write-Host ("[{0}] {1} - {2}" -f $Status, $Name, $Details)
}

function Copy-DirectoryContents {
  param([string]$Source, [string]$Destination)
  New-Item -ItemType Directory -Force -Path $Destination | Out-Null
  Get-ChildItem -LiteralPath $Source -Force | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $Destination -Recurse -Force
  }
}

function Resolve-CommandPath {
  param([string]$Name)
  if ([string]::IsNullOrWhiteSpace($Name)) { return $null }
  if (Test-Path -LiteralPath $Name -PathType Leaf) { return (Resolve-Path -LiteralPath $Name).Path }
  $cmd = Get-Command $Name -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($cmd) {
    if ($cmd.Path) { return $cmd.Path }
    if ($cmd.Source) { return $cmd.Source }
  }
  return $null
}

function Quote-WindowsArgument {
  param([string]$Value)
  if ($null -eq $Value) { return '""' }
  return '"' + $Value.Replace('"', '\"') + '"'
}

function Invoke-LoggedProcess {
  param([string]$Name, [string]$Executable, [string[]]$Arguments, [string]$WorkingDirectory, [string]$LogPath)

  $psi = New-Object System.Diagnostics.ProcessStartInfo
  $psi.FileName = $Executable
  $psi.Arguments = (($Arguments | ForEach-Object { Quote-WindowsArgument ([string]$_) }) -join " ")
  $psi.WorkingDirectory = $WorkingDirectory
  $psi.UseShellExecute = $false
  $psi.CreateNoWindow = $true
  $psi.RedirectStandardOutput = $true
  $psi.RedirectStandardError = $true

  $logWriter = New-Object System.IO.StreamWriter($LogPath, $false, (New-Object System.Text.UTF8Encoding($false)))
  $logWriter.AutoFlush = $true
  $logWriter.WriteLine("STEP: $Name")
  $logWriter.WriteLine("COMMAND: $Executable $($psi.Arguments)")
  $logWriter.WriteLine("WORKDIR: $WorkingDirectory")
  $logWriter.WriteLine("STARTED: $((Get-Date).ToString('yyyy-MM-dd HH:mm:ss zzz'))")

  $process = New-Object System.Diagnostics.Process
  $process.StartInfo = $psi
  $clock = [System.Diagnostics.Stopwatch]::StartNew()
  $lastHeartbeat = [DateTime]::UtcNow

  Write-Host ""
  Write-Host "[START] $Name"
  Write-Host "        EXE: $Executable"
  Write-Host "        DIR: $WorkingDirectory"
  Write-Host "        LOG: $LogPath"

  try {
    try {
      if (-not $process.Start()) {
        throw "Process.Start() returned false for '$Executable'."
      }
    } catch {
      $startError = $_.Exception.ToString()
      $logWriter.WriteLine("START_ERROR: $startError")
      Write-Host "[START-FAIL] $Name" -ForegroundColor Red
      Write-Host $startError
      throw
    }

    # Drain both redirected streams concurrently to prevent pipe-buffer deadlocks.
    # This avoids PowerShell DataReceived event callbacks and their delegate lifetime.
    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()

    while (-not $process.HasExited) {
      $null = $process.WaitForExit(1000)
      if (([DateTime]::UtcNow - $lastHeartbeat).TotalSeconds -ge 15) {
        $cpu = "n/a"
        try { $cpu = $process.TotalProcessorTime.ToString() } catch { }
        $heartbeat = "[RUNNING] $Name | elapsed=$([int]$clock.Elapsed.TotalSeconds)s | process CPU=$cpu"
        Write-Host $heartbeat -ForegroundColor Cyan
        $logWriter.WriteLine($heartbeat)
        $lastHeartbeat = [DateTime]::UtcNow
      }
    }

    $process.WaitForExit()
    $stdout = $stdoutTask.Result
    $stderr = $stderrTask.Result

    $logWriter.WriteLine("===== STDOUT =====")
    if (-not [string]::IsNullOrEmpty($stdout)) {
      $logWriter.Write($stdout)
      if (-not $stdout.EndsWith([Environment]::NewLine)) { $logWriter.WriteLine() }
      Write-Host $stdout.TrimEnd()
    }
    $logWriter.WriteLine("===== STDERR =====")
    if (-not [string]::IsNullOrEmpty($stderr)) {
      $logWriter.Write($stderr)
      if (-not $stderr.EndsWith([Environment]::NewLine)) { $logWriter.WriteLine() }
      Write-Host $stderr.TrimEnd() -ForegroundColor Yellow
    }

    $exitCode = [int]$process.ExitCode
    $logWriter.WriteLine("EXIT_CODE: $exitCode")
    $logWriter.WriteLine("ELAPSED_SECONDS: $([math]::Round($clock.Elapsed.TotalSeconds, 1))")
    if ($exitCode -eq 0) {
      Write-Host "[EXIT] $Name completed successfully in $([int]$clock.Elapsed.TotalSeconds)s"
    } else {
      Write-Host "[EXIT-FAIL] $Name exit code $exitCode" -ForegroundColor Red
    }
    return $exitCode
  } catch {
    $processError = $_.Exception.ToString()
    $logWriter.WriteLine("PROCESS_ERROR: $processError")
    Write-Host "[PROCESS-FAIL] $Name" -ForegroundColor Red
    Write-Host $processError
    throw
  } finally {
    $logWriter.Dispose()
    $process.Dispose()
  }
}
function Find-CcesExecutable {
  param([string]$ExplicitPath)
  if (-not [string]::IsNullOrWhiteSpace($ExplicitPath)) {
    if (Test-Path -LiteralPath $ExplicitPath -PathType Leaf) { return (Resolve-Path $ExplicitPath).Path }
    throw "CCES executable not found: $ExplicitPath"
  }

  $exeNames = @("ccesc.exe", "eclipsec.exe")
  foreach ($envName in @("CCES_EXE", "CCES_HOME", "ADI_CCES_HOME")) {
    $value = [Environment]::GetEnvironmentVariable($envName)
    if ([string]::IsNullOrWhiteSpace($value)) { continue }
    if (Test-Path -LiteralPath $value -PathType Leaf) {
      if ($exeNames -contains (Split-Path -Leaf $value).ToLowerInvariant()) { return (Resolve-Path $value).Path }
    } elseif (Test-Path -LiteralPath $value -PathType Container) {
      foreach ($exeName in $exeNames) {
        $found = Get-ChildItem -LiteralPath $value -Filter $exeName -File -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { return $found.FullName }
      }
    }
  }

  foreach ($exeName in $exeNames) {
    $fromPath = Resolve-CommandPath $exeName
    if ($fromPath) { return $fromPath }
  }

  $roots = @()
  $pf = [Environment]::GetFolderPath("ProgramFiles")
  $pf86 = [Environment]::GetEnvironmentVariable("ProgramFiles(x86)")
  if ($pf) { $roots += (Join-Path $pf "Analog Devices") }
  if ($pf86) { $roots += (Join-Path $pf86 "Analog Devices") }
  $roots += "C:\Analog Devices"
  foreach ($root in $roots) {
    if (Test-Path -LiteralPath $root -PathType Container) {
      foreach ($exeName in $exeNames) {
        $found = Get-ChildItem -LiteralPath $root -Filter $exeName -File -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { return $found.FullName }
      }
    }
  }
  return $null
}
function Invoke-CcesConfiguration {
  param([string]$CcesPath, [string]$ProjectDir, [string]$WorkspaceDir, [string]$Configuration, [string]$LogPath, [string]$ArtifactLabel)
  $configurationDir = Join-Path $ProjectDir $Configuration
  if (Test-Path -LiteralPath $configurationDir) { Remove-Item -LiteralPath $configurationDir -Recurse -Force }
  # CCES 2.12.1 requires the ADI headless builder. The generic Eclipse CDT
  # headlessbuild application can stall during startup; this invocation was
  # verified manually on the target host.
  $ccArgs = @("-nosplash", "-consoleLog", "-application", "com.analog.crosscore.headlesstools",
    "-data", $WorkspaceDir, "-project", $ProjectDir, "-cleanBuild", $Configuration)
  $exitCode = Invoke-LoggedProcess -Name "$ArtifactLabel $Configuration" -Executable $CcesPath -Arguments $ccArgs -WorkingDirectory $ProjectDir -LogPath $LogPath
  $dxe = Join-Path (Join-Path $ProjectDir $Configuration) "cp100fx_sharc.dxe"
  if ($exitCode -ne 0) {
    Add-Result "$ArtifactLabel $Configuration" "FAIL" "CCES exit code $exitCode; see $LogPath"
    return $false
  }
  if (-not (Test-Path -LiteralPath $dxe -PathType Leaf)) {
    Add-Result "$ArtifactLabel $Configuration" "FAIL" "CCES returned 0 but DXE not found: $dxe; see $LogPath"
    return $false
  }
  Add-Result "$ArtifactLabel $Configuration" "PASS" "DXE created; see $LogPath"
  return $true
}

function Collect-CcesArtifacts {
  param([string]$ProjectDir, [string]$Destination)
  New-Item -ItemType Directory -Force -Path $Destination | Out-Null
  $extensions = @(".dxe", ".ldr", ".map", ".asm", ".s", ".lst", ".xml")
  Get-ChildItem -LiteralPath $ProjectDir -Recurse -File -ErrorAction SilentlyContinue |
    Where-Object { $extensions -contains $_.Extension.ToLowerInvariant() } |
    ForEach-Object {
      $relative = $_.FullName.Substring($ProjectDir.Length).TrimStart('\', '/')
      $target = Join-Path $Destination $relative
      New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
      Copy-Item -LiteralPath $_.FullName -Destination $target -Force
    }
}

Write-Host ""
Write-Host "CP100FX SHARC NAM test run"
Write-Host "Repository: $RepoRoot"
Write-Host "Output:     $RunRoot"
Write-Host "Checkout is not used as a build directory."
Write-Host ""

# Host tests run from a disposable copy. make clean cannot touch the checkout.
if ($SkipHost) {
  Add-Result "Host tests" "SKIPPED" "Disabled by -SkipHost"
} else {
  $makePath = if ($MakeExe) { Resolve-CommandPath $MakeExe } else {
    $candidate = Resolve-CommandPath "mingw32-make.exe"
    if (-not $candidate) { $candidate = Resolve-CommandPath "make.exe" }
    if (-not $candidate) { $candidate = Resolve-CommandPath "make" }
    $candidate
  }
  $pythonPath = Resolve-CommandPath "python.exe"
  if (-not $pythonPath) { $pythonPath = Resolve-CommandPath "python" }

  if (-not $makePath) {
    Add-Result "Host tests" "FAIL" "GNU Make not found. Add mingw32-make.exe to PATH or pass -MakeExe."
  } elseif (-not $pythonPath) {
    Add-Result "Host tests" "FAIL" "python.exe not found in PATH; converter unit tests require Python."
  } else {
    $hostTree = Join-Path $StagingDir "host"
    Copy-DirectoryContents -Source $SharcDir -Destination $hostTree
    $stagedFullPackSourceHash = (Get-FileHash -LiteralPath (Join-Path $hostTree "source\nam\tools\nam_a2_full_pack.py") -Algorithm SHA256).Hash
    $stagedFullPackTestHash = (Get-FileHash -LiteralPath (Join-Path $hostTree "tests\nam\test_nam_a2_full_pack.py") -Algorithm SHA256).Hash
    if ($stagedFullPackSourceHash -ne $FullPackSourceHash -or $stagedFullPackTestHash -ne $FullPackTestHash) {
      throw "Staged HX-style packer sources do not match the checkout inputs."
    }
    Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged HX-style full packer SHA256: $stagedFullPackSourceHash"
    Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged HX-style full packer test SHA256: $stagedFullPackTestHash"
    $testDir = Join-Path $hostTree "tests\nam"
    $oldPath = $env:PATH
    $env:PATH = (Split-Path -Parent $pythonPath) + ";" + $env:PATH
    try {
      $hostLog = Join-Path $LogsDir "host-clean-test.log"
      $hostExit = Invoke-LoggedProcess -Name "Host clean test" -Executable $makePath -Arguments @("-C", $testDir, "clean", "test") -WorkingDirectory $RepoRoot -LogPath $hostLog
      if ($hostExit -eq 0) { Add-Result "Host clean test" "PASS" "C and Python NAM tests passed; see $hostLog" }
      else { Add-Result "Host clean test" "FAIL" "Exit code $hostExit; see $hostLog" }

      $ubsanLog = Join-Path $LogsDir "host-sanitize-ubsan.log"
      $ubsanExit = Invoke-LoggedProcess -Name "Host UBSan" -Executable $makePath -Arguments @("-C", $testDir, "sanitize-ubsan") -WorkingDirectory $RepoRoot -LogPath $ubsanLog
      if ($ubsanExit -eq 0) { Add-Result "Host UBSan" "PASS" "UBSan target passed; see $ubsanLog" }
      else { Add-Result "Host UBSan" "FAIL" "Exit code $ubsanExit; see $ubsanLog" }
    } catch {
      Add-Result "Host tests" "FAIL" $_.Exception.Message
    } finally {
      $env:PATH = $oldPath
    }
  }
}

if ($SkipCCES) {
  Add-Result "CCES builds" "SKIPPED" "Disabled by -SkipCCES"
  Add-Result "Target harness simulator run" "SKIPPED" "CCES was skipped"
} else {
  try {
    $ccesPath = Find-CcesExecutable -ExplicitPath $CcesExe
    if (-not $ccesPath) {
      Add-Result "CCES builds" "FAIL" "ccesc.exe/eclipsec.exe not found. Pass -CcesExe or set CCES_EXE / CCES_HOME."
      Add-Result "Target harness simulator run" "SKIPPED" "No CCES executable"
    } else {
      Add-Result "CCES executable" "INFO" $ccesPath

      # Full application project, copied so Debug/Release outputs stay under the report folder.
      $appProject = Join-Path $StagingDir "cces-app"
      Copy-DirectoryContents -Source $SharcDir -Destination $appProject
      $appWorkspace = Join-Path $StagingDir "workspace-app"
      $null = Invoke-CcesConfiguration -CcesPath $ccesPath -ProjectDir $appProject -WorkspaceDir $appWorkspace -Configuration "Debug" -LogPath (Join-Path $LogsDir "cces-app-debug.log") -ArtifactLabel "CCES application"
      $null = Invoke-CcesConfiguration -CcesPath $ccesPath -ProjectDir $appProject -WorkspaceDir $appWorkspace -Configuration "Release" -LogPath (Join-Path $LogsDir "cces-app-release.log") -ArtifactLabel "CCES application"
      Collect-CcesArtifacts -ProjectDir $appProject -Destination (Join-Path $ArtifactsDir "cces-app")

      # Standalone streaming-layer harness. Keep generated system/LDF; remove application sources.
      $benchProject = Join-Path $StagingDir "cces-stream-layer"
      Copy-DirectoryContents -Source $SharcDir -Destination $benchProject
      $sourceDir = Join-Path $benchProject "source"
      if (Test-Path -LiteralPath $sourceDir) { Remove-Item -LiteralPath $sourceDir -Recurse -Force }
      $namDir = Join-Path $sourceDir "nam"
      New-Item -ItemType Directory -Force -Path $namDir | Out-Null
      foreach ($file in @("nam_a2_simd.c", "nam_a2_simd.h", "nam_a2_stream_layer.c", "nam_a2_stream_layer.h")) {
        Copy-Item (Join-Path $SharcDir ("source\nam\" + $file)) $namDir
      }
      $benchSource = Get-Content -LiteralPath $InputBenchSource -Raw
      $benchFile = Join-Path $namDir "nam_a2_stream_layer_bench.c"
      [System.IO.File]::WriteAllText($benchFile, $benchSource, (New-Object System.Text.UTF8Encoding($false)))

      $stagedSimdHash = (Get-FileHash -LiteralPath (Join-Path $benchProject "source\nam\nam_a2_simd.c") -Algorithm SHA256).Hash
      $stagedStreamHash = (Get-FileHash -LiteralPath (Join-Path $benchProject "source\nam\nam_a2_stream_layer.c") -Algorithm SHA256).Hash
      $stagedSimdHeaderHash = (Get-FileHash -LiteralPath (Join-Path $benchProject "source\nam\nam_a2_simd.h") -Algorithm SHA256).Hash
      $stagedStreamHeaderHash = (Get-FileHash -LiteralPath (Join-Path $benchProject "source\nam\nam_a2_stream_layer.h") -Algorithm SHA256).Hash
      $stagedBenchHash = (Get-FileHash -LiteralPath $benchFile -Algorithm SHA256).Hash
      if ($stagedSimdHash -ne $SimdSourceHash -or $stagedStreamHash -ne $StreamSourceHash -or
          $stagedSimdHeaderHash -ne $SimdHeaderHash -or $stagedStreamHeaderHash -ne $StreamHeaderHash -or
          (Get-Content -LiteralPath $benchFile -Raw) -cne (Get-Content -LiteralPath $InputBenchSource -Raw)) {
        throw "Staged streaming-layer harness sources do not match the checkout inputs."
      }
      Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged nam_a2_simd.c SHA256: $stagedSimdHash"
      Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged nam_a2_stream_layer.c SHA256: $stagedStreamHash"
      Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged nam_a2_simd.h SHA256: $stagedSimdHeaderHash"
      Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged nam_a2_stream_layer.h SHA256: $stagedStreamHeaderHash"
      Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Staged streaming-layer harness SHA256: $stagedBenchHash"

      $benchWorkspace = Join-Path $StagingDir "workspace-stream-layer"
      $benchDebug = Invoke-CcesConfiguration -CcesPath $ccesPath -ProjectDir $benchProject -WorkspaceDir $benchWorkspace -Configuration "Debug" -LogPath (Join-Path $LogsDir "cces-stream-layer-debug.log") -ArtifactLabel "CCES streaming-layer harness"
      $benchRelease = Invoke-CcesConfiguration -CcesPath $ccesPath -ProjectDir $benchProject -WorkspaceDir $benchWorkspace -Configuration "Release" -LogPath (Join-Path $LogsDir "cces-stream-layer-release.log") -ArtifactLabel "CCES streaming-layer harness"
      Collect-CcesArtifacts -ProjectDir $benchProject -Destination (Join-Path $ArtifactsDir "cces-stream-layer")
      $benchDxe = Join-Path (Join-Path $benchProject "Release") "cp100fx_sharc.dxe"
      if (-not (Test-Path -LiteralPath $benchDxe -PathType Leaf)) { throw "Release streaming-layer DXE is missing: $benchDxe" }
      $benchDxeHash = (Get-FileHash -LiteralPath $benchDxe -Algorithm SHA256).Hash
      $publishedDxe = Join-Path (Join-Path $ArtifactsDir "cces-stream-layer\Release") "cp100fx_sharc.dxe"
      Add-Content -LiteralPath (Join-Path $RunRoot "build-inputs.txt") "Streaming-layer Release DXE SHA256: $benchDxeHash"
      Write-Host "SIMULATOR DXE: $publishedDxe"
      Write-Host "SIMULATOR DXE SHA256: $benchDxeHash"

      $simInfo = @"
Load this Release DXE in CCES:
  artifacts\cces-stream-layer\Release\cp100fx_sharc.dxe

Select ADSP-21489 Cycle Accurate Simulator and run to completion. Save the complete console output.
Expected output includes:
  CHECK streaming_layer taps=6 dilation=3 PASS ...
  CHECK streaming_layer taps=15 dilation=13 PASS ...
  magic=0x4e415354 build_id=0x53545231 version=1 status=2 checks=...
  failure_taps=0 dilation=0 code=0 frame=0 channel=0
  cycles taps=6 min=... avg=... max=... cycles/sample
  cycles taps=15 min=... avg=... max=... cycles/sample
  A2 streaming-layer target tests: PASS

The volatile result block g_nam_a2_stream_layer_results is also available in CCES Expressions:
  magic == 0x4e415354 marks completed execution
  status == 2 means numerical checks passed; status == 3 means failure
  checks_completed counts output/sum/history comparisons
  failure_taps/dilation/code/frame/channel identify the first failure
  cycles[0] and cycles[1] contain min/average/max cycles per layer sample

A successful build is NOT a simulator pass. The DXE must run to completion and report status=2.
"@
      [System.IO.File]::WriteAllText((Join-Path $ArtifactsDir "SIMULATOR_REQUIRED.txt"), $simInfo, (New-Object System.Text.UTF8Encoding($false)))
      if ($benchDebug -and $benchRelease) {
        Add-Result "Target streaming-layer simulator run" "BUILT_NOT_RUN" "Standalone Debug/Release DXE built. Run Release DXE manually in CCES Simulator; see artifacts\SIMULATOR_REQUIRED.txt."
      } else {
        Add-Result "Target streaming-layer simulator run" "BLOCKED" "Standalone harness did not build; see CCES streaming-layer logs."
      }
    }
  } catch {
    Add-Result "CCES builds" "FAIL" $_.Exception.Message
  }
}

$summaryLines = New-Object System.Collections.Generic.List[string]
$summaryLines.Add("CP100FX SHARC NAM test report")
$summaryLines.Add("Run: $RunId")
$summaryLines.Add("Repository path: $RepoRoot")
$summaryLines.Add("Generated: $((Get-Date).ToString('yyyy-MM-dd HH:mm:ss zzz'))")
$summaryLines.Add("")
foreach ($result in $script:Results) {
  $summaryLines.Add(("[{0}] {1}: {2}" -f $result.Status, $result.Name, $result.Details))
}
$summaryLines.Add("")
$summaryLines.Add("Logs: logs\")
$summaryLines.Add("Artifacts: artifacts\")
$summaryLines.Add("Staging copies: staging\")
$summaryLines.Add("The repository checkout was not used as a build directory.")
$summaryPath = Join-Path $RunRoot "summary.txt"
[System.IO.File]::WriteAllLines($summaryPath, $summaryLines.ToArray(), (New-Object System.Text.UTF8Encoding($false)))

if (-not $NoZip) {
  $zipPath = Join-Path $OutputBase ($RunId + ".zip")
  if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath -Force }
  Compress-Archive -Path (Join-Path $RunRoot "*") -DestinationPath $zipPath -CompressionLevel Optimal
  Write-Host ""
  Write-Host "ZIP report: $zipPath"
}

$failed = @($script:Results | Where-Object { $_.Status -eq "FAIL" -or $_.Status -eq "BLOCKED" }).Count -gt 0
$builtNotRun = @($script:Results | Where-Object { $_.Status -eq "BUILT_NOT_RUN" }).Count -gt 0
Write-Host ""
Write-Host "Summary: $summaryPath"
if ($builtNotRun) { Write-Host "NOTE: Target simulator harness is built but requires a manual CCES Cycle Accurate Simulator run." }
if ($failed) {
  Write-Host "One or more checks failed. Review summary.txt and logs."
  exit 1
}
Write-Host "Automated checks completed. Review the simulator step before accepting the streaming-layer baseline."
exit 0
