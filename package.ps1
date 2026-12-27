param([string]$BuildDir='build')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$release='dist\REIsaid-Memo-win64'
New-Item -ItemType Directory -Path $release -Force|Out-Null
$files = @("$BuildDir\REIsaid.exe",'README.md','样本标准差.md','JSON-LICENSE.txt','LLVM-LICENSE.txt','TESTS.md','BUG-REVIEW.md','SOURCES.md','tray.png','frames.png','portraits.png','rei.png','toolbar.png','halo.gif','card.png','formula.png','equations.png','analysis.png','example.png','waiting.png','notice.png','settings.png')
$files += @('memo.png','quick-note.png','memo-ball.png','reminder.png')
$files += @('REI-lines.txt','REI-00.md','daily-example.md','timeline.png','review.png','repeat.png','rest.png','archive.png')
foreach($file in $files){
 Copy-Item -LiteralPath $file -Destination $release
}
$paths = $files | ForEach-Object { Join-Path $release (Split-Path $_ -Leaf) }
Compress-Archive -LiteralPath $paths -DestinationPath "$release.zip" -Force
Get-FileHash "$release.zip","$release\REIsaid.exe"
