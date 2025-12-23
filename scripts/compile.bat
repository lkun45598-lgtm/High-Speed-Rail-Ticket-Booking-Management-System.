@echo off
REM 高铁订票管理系统 - Windows编译脚本
REM 适用于 Visual C++ (cl) 或 MinGW (gcc)
chcp 65001 >nul
setlocal

REM 切换到仓库根目录（脚本所在目录的上一级）
pushd "%~dp0.."
if not exist bin mkdir bin

echo ========================================
echo 高铁订票管理系统 - 编译脚本
echo ========================================
echo.

REM 检查是否有gcc编译器
where gcc >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    echo 使用 GCC 编译器...
    gcc -Iinclude -o bin\train_booking.exe ^
        src\main.c src\ticket.c src\order.c src\waiting.c src\passenger.c src\utils.c src\storage.c src\auth.c ^
        -Wall -Wextra
    if %ERRORLEVEL% EQU 0 (
        echo.
        echo 编译成功! 可执行文件: bin\train_booking.exe
        echo.
        echo 运行程序请输入: run.bat
        echo ========================================
    ) else (
        echo.
        echo 编译失败! 请检查错误信息。
        echo ========================================
    )
) else (
    REM 检查是否有cl编译器 (Visual C++)
    where cl >nul 2>nul
    if %ERRORLEVEL% EQU 0 (
        echo 使用 Visual C++ 编译器...
        cl /nologo /I include /Fe:bin\train_booking.exe /Fo:bin\ ^
            src\main.c src\ticket.c src\order.c src\waiting.c src\passenger.c src\utils.c src\storage.c src\auth.c
        if %ERRORLEVEL% EQU 0 (
            echo.
            echo 编译成功! 可执行文件: bin\train_booking.exe
            echo.
            echo 运行程序请输入: run.bat
            echo ========================================
        ) else (
            echo.
            echo 编译失败! 请检查错误信息。
            echo ========================================
        )
    ) else (
        echo 错误: 未找到C编译器 (gcc 或 cl)
        echo 请安装 MinGW 或 Visual Studio
        echo ========================================
    )
)

popd
pause
