$ErrorActionPreference='Stop'
Set-Location "$PSScriptRoot/.."
$dir="test-"+[Guid]::NewGuid().ToString('N')
New-Item -ItemType Directory $dir | Out-Null
function Assert-Export([string]$src,[string]$dest,[int]$expected){
 $proc=Start-Process ./RetroPort.exe -ArgumentList "--export `"$src`" `"$dest`"" -WindowStyle Hidden -Wait -PassThru
 if($proc.ExitCode -ne $expected){throw "Unexpected result for $src -> $dest ($($proc.ExitCode))"}
}
$dest="$dir/Tetrade.exe"
Assert-Export games/TETRADE_PSX.cue $dest 0
$sum=(Get-FileHash $dest).Hash
Assert-Export games/TETRADE_PSX.cue $dest 1
if((Get-FileHash $dest).Hash -ne $sum){throw "Overwritten file"}
Assert-Export RetroPort.exe "$dir/windows.exe" 1
'FILE "missing.bin" BINARY',' TRACK 01 MODE2/2352' | Set-Content "$dir/bad.cue" -Encoding ascii
Assert-Export "$dir/bad.cue" "$dir/missing.exe" 1
'FILE "../games/TETRADE_PSX.bin" BINARY',' TRACK 01 MODE2/2352' | Set-Content "$dir/bad.cue" -Encoding ascii
Assert-Export "$dir/bad.cue" "$dir/path.exe" 1
Copy-Item $dest "$dir/damaged.exe"
$f=[IO.File]::OpenWrite((Resolve-Path "$dir/damaged.exe"));$f.Position=$f.Length-41;$f.WriteByte(73);$f.Dispose()
$proc=Start-Process "$dir/damaged.exe" -ArgumentList '--test' -WindowStyle Hidden -Wait -PassThru
if($proc.ExitCode -ne 1 -or !(Select-String "$dir/test.log" -Pattern 'checksum failed')){throw "Corrupt package accepted"}
Write-Output "Export and rejection tests passed in $dir"

