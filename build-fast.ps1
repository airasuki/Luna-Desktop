param([string]$QtRoot="$PSScriptRoot/qt-sdk")
$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/fast/desktop"
try {
$qt=$QtRoot
$bin="$PSScriptRoot\client\build"
$env:Path="$bin;$env:Path"
New-Item -ItemType Directory -Force -Path $bin | Out-Null
$net="$env:windir\Microsoft.NET\Framework64\v4.0.30319"
$meta="$env:windir\System32\WinMetadata"
& "$net\csc.exe" /nologo /codepage:65001 /optimize "/out:$bin\LunaMedia.exe" "/r:$meta\Windows.Media.winmd" "/r:$meta\Windows.Foundation.winmd" "/r:$net\System.Runtime.WindowsRuntime.dll" "/r:$net\System.Runtime.dll" "/r:$net\System.Threading.Tasks.dll" "$PSScriptRoot\fast\Media.cs" "$PSScriptRoot\fast\CloudAudio.cs"
if($LASTEXITCODE){throw "media"}
$flags=@('-std=gnu++17','-O1','-finput-charset=UTF-8','-fexec-charset=UTF-8','-DQT_NO_DEBUG','-DUNICODE','-D_UNICODE','-D_ENABLE_EXTENDED_ALIGNED_STORAGE',"-I$qt/include","-I$qt/mkspecs/win32-g++")
$units=@('core/ModeManager','core/EmotionSpriteController','core/AudioPlayer','core/BackendClient','ui/CharacterView','ui/ModeMenu','ui/IOOverlay','ui/MainWindow','app/main')
$includes=@()
foreach ($module in 'QtCore','QtGui','QtWidgets','QtNetwork','QtMultimedia'){$flags+="-I$qt/include/$module"}
foreach ($unit in $units) {
  $includes+='#include "'+$unit+'.cpp"'
  if ((Test-Path "$unit.h") -and (Select-String -Path "$unit.h" -Pattern 'Q_OBJECT' -Quiet)){
    $moc="moc_"+(Split-Path $unit -Leaf)+".cpp"
    & "$qt/bin/moc.exe" "$unit.h" -o $moc
    if($LASTEXITCODE){throw "moc $unit"}
    $includes+='#include "'+$moc+'"'
  }
}
$includes | Set-Content unity.cpp -Encoding ascii
Push-Location app
windres.exe app.rc -O coff -o ../icon.o
Pop-Location
g++.exe @flags -mwindows unity.cpp icon.o "-L$qt/lib" -lQt6Widgets -lQt6Multimedia -lQt6Gui -lQt6Network -lQt6Core -lshell32 -luser32 -lcrypt32 -lwtsapi32 -s -o "$bin/luna_diary.exe"
if($LASTEXITCODE){throw "build failed"}


} finally { Pop-Location }
