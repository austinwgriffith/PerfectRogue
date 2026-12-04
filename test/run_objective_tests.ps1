param(
    [string]$Executable = (Join-Path $PSScriptRoot '../build-win/pd.x86_64.exe')
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '../..')).Path
$exe = (Resolve-Path -LiteralPath $Executable).Path
$data = Join-Path $root 'data'
$fixtures = Join-Path $PSScriptRoot 'objective-fixtures'
$results = Join-Path $root ("artifacts/objective-regression/" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
$originalPath = $env:Path
$failed = 0

try {
    # The build executable loads the same runtime DLLs as the installed game.
    $env:Path = "$root;$originalPath"
    foreach ($stage in @('27', '2f')) {
        foreach ($crowded in @($false, $true)) {
            $mode = if ($crowded) { 'crowded' } else { 'normal' }
            $case = "stage-$stage-$mode"
            $run = (New-Item -ItemType Directory -Path (Join-Path $results $case) -Force).FullName
            Set-Content -LiteralPath (Join-Path $run 'pd.ini') -Value @(
                '[Mod]'
                'RandomizerSeed=1643527607'
                'RandomizerVersion=21'
                'RandomizerEndless=0'
            )
            $arguments = @(
                '--portable', '--log', '--no-sound', '--boot-stage', "0x$stage",
                '--basedir', ('"{0}"' -f $data), '--moddir', ('"{0}"' -f $fixtures),
                '--savedir', ('"{0}"' -f $run), '--selftest-objective', 'objective-test'
            )
            if ($crowded) { $arguments += '--selftest-objective-crowded' }

            $process = Start-Process -FilePath $exe -ArgumentList $arguments -WorkingDirectory $run -PassThru -WindowStyle Hidden
            $finished = $process.WaitForExit(45000)
            if (!$finished -and !$process.HasExited) {
                Stop-Process -InputObject $process
                $process.WaitForExit()
            }
            $log = Join-Path $run 'pd.log'
            $summary = if (Test-Path -LiteralPath $log) {
                Select-String -LiteralPath $log -Pattern 'SELFTEST RESULT' | Select-Object -Last 1
            }
            if ($finished -and $process.ExitCode -eq 0 -and $summary.Line -match 'passed 1 failed 0$' -and
                    !(Select-String -LiteralPath $log -Pattern 'RECOVERED|FATAL|EXCEPTION' -Quiet)) {
                Write-Output "PASS $case"
            } else {
                $failed++
                Write-Output "FAIL $case"
                if ($summary) { Write-Output $summary.Line }
            }
        }
    }
} finally {
    $env:Path = $originalPath
}

Write-Output "Logs saved to $results"
exit $failed
