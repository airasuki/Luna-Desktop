$ErrorActionPreference='Stop'
Push-Location "$PSScriptRoot/fast/desktop"
try {
$qt="$PSScriptRoot/qt-sdk"
$bin="$PSScriptRoot/client/build"
$env:Path="$bin;$env:Path"
$flags=@('-std=gnu++17','-O2','-finput-charset=UTF-8','-fexec-charset=UTF-8','-DQT_NO_DEBUG','-DUNICODE','-D_UNICODE','-D_ENABLE_EXTENDED_ALIGNED_STORAGE',"-I$qt/include","-I$qt/mkspecs/win32-g++")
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
g++.exe @flags -mwindows unity.cpp icon.o "-L$qt/lib" -lQt6Widgets -lQt6Multimedia -lQt6Gui -lQt6Network -lQt6Core -lshell32 -luser32 -lcrypt32 -o "$bin/luna_diary.exe"
if($LASTEXITCODE){throw "build failed"}


} finally { Pop-Location }






