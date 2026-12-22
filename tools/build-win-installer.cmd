@echo off
cd /d "E:\DSHWorkspace\离线跨平台音频转文字&歌词生成软件_开发说明书"
"E:\DSHWorkspace\_deps\tools\nsis\nsis-3.11\Bin\makensis.exe" /INPUTCHARSET UTF8 packaging\windows\installer.nsi > build\nsis-build.log 2>&1
echo NSIS_EXIT=%ERRORLEVEL%

