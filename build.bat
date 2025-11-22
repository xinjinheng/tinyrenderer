@echo off

REM 构建脚本

REM 创建构建目录
if not exist build mkdir build
cd build

REM 运行CMake
cmake ..

REM 构建项目
cmake --build . --config Release

REM 检查是否构建成功
if %errorlevel% equ 0 (
    echo Build successful!
    echo Executable: .\build\Release\tinyrenderer.exe
) else (
    echo Build failed!
    exit /b 1
)
