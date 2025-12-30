# robotDog Agent - ESP-IDF Project
cmake_minimum_required(VERSION 3.16)

# 设置项目名称和支持的芯片
set(SUPPORTED_TARGETS esp32 esp32s3)

# 包含 ESP-IDF 构建系统
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# 定义项目
project(robotDog_agent)
