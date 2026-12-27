param([string]$OutDir="build")
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$compiler=Get-ChildItem .tools -Filter clang++.exe -Recurse | Select-Object -First 1
if(!$compiler){throw 'Place LLVM-MinGW in .tools'}
New-Item -ItemType Directory $OutDir -Force | Out-Null
$rc=Join-Path $compiler.DirectoryName "x86_64-w64-mingw32-windres.exe"
& $rc -i portraits.rc -o "$OutDir/portraits.o" -O coff
if ($LASTEXITCODE) { throw "Resource build failed" }
& $compiler.FullName -std=c++20 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 -DNOMINMAX -Os -Wall -Wextra -static -s -mwindows -municode main.cpp "$OutDir/portraits.o" -o "$OutDir/REIsaid.exe" -ld2d1 -ldwrite -ldwmapi -lole32 -loleaut32 -luuid -lwinhttp -lcrypt32 -lgdi32 -lwindowscodecs -lshell32 -lcomctl32 -lcomdlg32 -lshlwapi
if ($LASTEXITCODE) {throw 'Compilation failed'}
