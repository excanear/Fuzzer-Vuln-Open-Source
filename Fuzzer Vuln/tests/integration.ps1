# Runs the real executables. Called by: mingw32-make test
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$work = Join-Path ([IO.Path]::GetTempPath()) "fuzzervuln test $PID"   # Has spaces on purpose
$script:failures = 0
New-Item -ItemType Directory $work | Out-Null

function Assert-True($name, $condition, $details) {
    if ($condition) { Write-Host "ok      $name" }
    else { Write-Host "FAILED  $name`n$details"; $script:failures++ }
}

function Get-Files($path) { @(Get-ChildItem $path -File -ErrorAction SilentlyContinue) }

# Starts the fuzzer in its own directory
function Start-Fuzzer($name, $arguments, $mode) {
    $dir = Join-Path $work $name
    New-Item -ItemType Directory -Force $dir | Out-Null
    $env:TEST_MODE = $mode
    $env:TEST_LOG = Join-Path $dir 'inputs.log'
    $p = Start-Process "$root\fuzzer_engine.exe" $arguments -WorkingDirectory $dir -PassThru -WindowStyle Hidden `
        -RedirectStandardError "$dir\err.txt" -RedirectStandardOutput "$dir\out.txt"
    $null = $p.Handle   # Without this, ExitCode is empty
    [pscustomobject]@{ Dir = $dir; Process = $p }
}

# Waits for it and returns the exit code and output
function Wait-Fuzzer($run) {
    $p = $run.Process
    $dir = $run.Dir
    $finished = $p.WaitForExit(400000)   # Slow CI machines need over a minute
    if (-not $finished) { $p.Kill(); $p.WaitForExit() }
    [pscustomobject]@{ Dir = $dir; Code = $p.ExitCode; Finished = $finished; Output = (Get-Content "$dir\err.txt" -Raw) }
}

function Invoke-Fuzzer($name, $arguments, $mode) { Wait-Fuzzer (Start-Fuzzer $name $arguments $mode) }

$target = "`"$root\build\test_target.exe`""
try {
    # The README example: finds the planted crash from "Hello World"
    $examples = 'example_target', 'auto_target'
    $runs = @{}
    foreach ($t in $examples) {
        $runs[$t] = Start-Fuzzer $t "`"$root\$t.exe`" corpus --seed 1 --stop-on-crash --max-execs 10000"
    }
    foreach ($t in $examples) {
        $r = Wait-Fuzzer $runs[$t]
        $crash = Get-Files "$($r.Dir)\corpus\crashes"
        Assert-True "$t`: crash found" ($r.Code -eq 0 -and $crash.Count -eq 1) $r.Output
        if ($crash.Count) {
            & "$root\$t.exe" $crash[0].FullName | Out-Null
            Assert-True "$t`: saved input reproduces the crash" ($LASTEXITCODE -eq 0xC0000005 -or $LASTEXITCODE -eq -1073741819) $LASTEXITCODE
        }
    }

    New-Item -ItemType Directory "$work\seeds\my corpus\seeds" | Out-Null
    [IO.File]::WriteAllText("$work\seeds\my corpus\seeds\s.txt", 'XYZ')
    $r = Invoke-Fuzzer 'seeds' "$target `"my corpus`" --max-execs 20"
    $log = Get-Content "$($r.Dir)\inputs.log"
    Assert-True 'user seeds are used, unmodified first' ($log[0] -eq '58595a' -and $log.Count -eq 20) $r.Output
    Assert-True 'temporary input is removed' (-not (Get-ChildItem "$($r.Dir)\my corpus" -Filter '.cur_input*')) ''

    $r = Invoke-Fuzzer 'crash' "$target other --max-execs 5" 'crash'
    Assert-True 'crash saved in a corpus directory that did not exist' ((Get-Files "$($r.Dir)\other\crashes").Count -eq 1) $r.Output

    $r = Invoke-Fuzzer 'exit1' "$target corpus --max-execs 5" 'exit1'
    Assert-True 'exit code 1 is not a crash' ($r.Code -eq 0 -and (Get-Files "$($r.Dir)\corpus\crashes").Count -eq 0) $r.Output

    $r = Invoke-Fuzzer 'hang' "$target corpus --timeout 200 --max-execs 3" 'hang'
    Assert-True 'timeout is a hang, not a crash' ((Get-Files "$($r.Dir)\corpus\hangs").Count -eq 1 -and (Get-Files "$($r.Dir)\corpus\crashes").Count -eq 0) $r.Output

    $r = Invoke-Fuzzer 'missing' 'does_not_exist.exe corpus'
    Assert-True 'missing target is an error' ($r.Finished -and $r.Code -eq 1 -and $r.Output -match 'Target not found') $r.Output

    $r = Invoke-Fuzzer 'option' "$target corpus --tiemout 5"
    Assert-True 'unknown option is an error' ($r.Code -eq 1 -and $r.Output -match 'Unknown option') $r.Output

    $r = Invoke-Fuzzer 'dry' "$target corpus --dry-run --max-execs 20"
    Assert-True 'dry run does not run the target' ($r.Code -eq 0 -and -not (Test-Path "$($r.Dir)\inputs.log")) $r.Output

    New-Item -ItemType Directory "$work\ini" | Out-Null
    Set-Content "$work\ini\fuzzer_config.ini" "[General]`nMaxExecs = 7"
    $env:FUZZER_CORPUS_DIR = 'from_env'
    $r = Invoke-Fuzzer 'ini' $target
    Remove-Item Env:FUZZER_CORPUS_DIR
    Assert-True '.ini and environment are read' ((Get-Content "$($r.Dir)\inputs.log").Count -eq 7 -and (Test-Path "$($r.Dir)\from_env")) $r.Output
}
finally {
    Remove-Item Env:TEST_MODE, Env:TEST_LOG -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $work
}

if ($script:failures) { Write-Host "$($script:failures) integration test(s) FAILED"; exit 1 }
Write-Host 'Integration tests passed'
