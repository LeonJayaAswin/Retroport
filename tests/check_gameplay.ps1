param(
    [Parameter(Mandatory)][string]$Cue,
    [Parameter(Mandatory)][ValidateSet("Crash","SilentHill","RE2")][string]$Game
)
$ErrorActionPreference = 'Stop'
$disc = (Resolve-Path -LiteralPath $Cue).Path
$root = Split-Path $PSScriptRoot -Parent
$cases = @{
    Crash = @('ca567',5361,'crash-input')
    SilentHill = @('511e',3801,'sh-slot-input')
    RE2 = @('ee22',3801,'re2-input')
}
$id,$frames,$scriptName = $cases[$Game]
$steps = Join-Path $PSScriptRoot "$scriptName.txt"
$log = Join-Path $PSScriptRoot "display/$id/pause.log"
$player = Join-Path $root "RetroPortPlayer.exe"
$arguments = '"{0}" {1} --test {2} "{3}" --video-test pause' -f $disc,$id,$frames,$steps
$process = Start-Process -FilePath $player -ArgumentList $arguments -Wait -PassThru
if ($process.ExitCode -ne 0) { throw "Gameplay test failed. See $log" }
$trace = Get-Content -LiteralPath $log -Raw
if ($trace -notmatch 'distinct=1' -or $trace -notmatch 'PASS resumed') { throw "Missing gameplay checks in $log" }
foreach ($index in 1,2) {
    if ($trace -notmatch "PAUSE saved slot $index RAM=(\d+)") { throw "Missing slot $index" }
    $hash = $Matches[1]
    if ($trace -notmatch "PAUSE restored slot $index RAM=$hash\b") { throw "Restore mismatch in slot $index" }
}
"PASS $Game - two distinct previews and two matching restores. $log"
