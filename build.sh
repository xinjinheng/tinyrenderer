#!/bin/bash

# 构建脚本

# 创建构建目录
mkdir -p build
cd build

# 运行CMake
cmake ..

# 构建项目
make

# 检查是否构建成功
if [ $? -eq 0 ]; then
    echo "Build successful!"
    echo "Executable: ./build/tinyrenderer"
else
    echo "Build failed!"
    exit 1
fi
