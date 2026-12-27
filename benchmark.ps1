$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$env:MINT_BIN=(Resolve-Path .\build\REIsaid.exe).Path
$started=Get-Date
$server=Start-Process node -ArgumentList 'test.cjs','--testbench' -WindowStyle Hidden -PassThru -RedirectStandardOutput .tools/bench-server.log
$ready=$false
for($i=0;$i -lt 120;$i++){
    Start-Sleep -Milliseconds 500
    if($server.HasExited){throw 'Failed to run benchmark'}
    if((Test-Path bench.log) -and (Get-Item bench.log).LastWriteTime -ge $started -and (Get-Content bench.log -First 1) -eq 'ready'){$ready=$true;break}
}
if(!$ready){throw 'Benchmark startup timeout'}
$procId=[int](Get-Content .tools/bench-server.log -First 1)
$cpu=(Get-Process -Id $procId).CPU
$clock=[Diagnostics.Stopwatch]::StartNew()
$samples=@()
while($clock.Elapsed.TotalSeconds -lt 300){
    $p=Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter "IDProcess=$procId"
    if(!$p){throw 'Benchmark process exited'}
    $s=[pscustomobject]@{seconds=$clock.Elapsed.TotalSeconds;privateBytes=$p.WorkingSetPrivate;totalBytes=$p.WorkingSet;cpuSeconds=(Get-Process -Id $procId).CPU}
    $s|Export-Csv -NoTypeInformation -Append -Path .tools/idle.csv
    $samples+=$s
    Start-Sleep -Seconds 5
}
$val=$samples|Measure-Object privateBytes -Minimum -Maximum -Average
$result=[pscustomobject]@{
    sha256=(Get-FileHash $env:MINT_BIN).Hash
    seconds=$clock.Elapsed.TotalSeconds
    cpuPercent=100*((Get-Process -Id $procId).CPU-$cpu)/[Environment]::ProcessorCount/$clock.Elapsed.TotalSeconds
    minPrivateMB=$val.Minimum/1e6; maxPrivateMB=$val.Maximum/1e6; avgPrivateMB=$val.Average/1e6
    avgTotalMB=($samples|Measure-Object totalBytes -Average).Average/1e6
    samples=$val.Count
}
$result|ConvertTo-Json|Set-Content benchmark.json
$result|Format-List
