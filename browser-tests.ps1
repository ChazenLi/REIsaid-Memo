$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$fixture=([uri](Resolve-Path .\fixture.html).Path).AbsoluteUri
foreach($exe in @("${env:ProgramFiles(x86)}\Microsoft\Edge\Application\msedge.exe","$env:ProgramFiles\Google\Chrome\Application\chrome.exe","$env:ProgramFiles\Mozilla Firefox\firefox.exe")){
 if(!(Test-Path $exe)){continue}
 $name=[IO.Path]::GetFileNameWithoutExtension($exe)
 $profile=Join-Path $PSScriptRoot ".tools\$name-qa"
 New-Item -ItemType Directory -Path $profile -Force|Out-Null
 $params=@("--user-data-dir=$profile","--no-first-run","--no-default-browser-check","--disable-background-networking","--force-renderer-accessibility=complete","--window-position=-8000,-8000","--disable-backgrounding-occluded-windows","--app=$fixture")
 if($name -eq "firefox"){
  $params=@("-no-remote","-profile",$profile,"-new-window",$fixture)
 }
 $p=Start-Process -FilePath $exe -ArgumentList $params -WindowStyle Hidden -PassThru
 if($name -eq "firefox"){Start-Sleep 4;$owner=Get-CimInstance Win32_Process -Filter "name='firefox.exe'" | Where-Object {$_.CommandLine -like "*$profile*"} | Select-Object -First 1;if($owner){$p=Get-Process -Id $owner.ProcessId}}
 try{
  Write-Output "$name $($p.Id)"
  & .tools\probe.exe $p.Id
 }finally{
  if(!$p.HasExited){
   [void]$p.CloseMainWindow()
   if(!$p.WaitForExit(3000)){
    $owner=Get-CimInstance Win32_Process -Filter "ProcessId=$($p.Id)"
    if($owner.CommandLine.Contains($profile)){Stop-Process -InputObject $p}
   }
  }
 }
}
