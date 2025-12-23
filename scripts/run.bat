@echo off
chcp 65001 >nul
cls
setlocal
pushd "%~dp0.."
if not exist bin\\train_booking.exe (
  echo 错误: 未找到 bin\\train_booking.exe
  echo 请先运行 scripts\\compile.bat 或根目录的 compile.bat
  popd
  pause
  exit /b 1
)

REM 以仓库根目录作为工作目录，确保 data\\ 下文件可被找到/写入
bin\\train_booking.exe
popd
pause
