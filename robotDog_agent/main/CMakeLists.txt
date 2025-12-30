# main 组件 CMakeLists.txt

# 收集所有源文件
file(GLOB_RECURSE SRCS
    "*.cpp"
    "agent/*.cpp"
    "execution/*.cpp"
    "hardware/*.cpp"
    "models/*.cpp"
    "motion/*.cpp"
    "network/*.cpp"
    "perception/*.cpp"
    "reasoning/*.cpp"
    "utils/*.cpp"
)

# 注册组件
idf_component_register(
    SRCS ${SRCS}
    INCLUDE_DIRS "."
    REQUIRES 
        esp_http_server
        esp_http_client
        esp_wifi
        nvs_flash
        esp_netif
        esp_event
        driver
        esp_timer
        json
        mqtt
        esp_websocket_client
        esp_adc
)

# 设置 C++ 标准
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD 11)
set_property(TARGET ${COMPONENT_LIB} PROPERTY CXX_STANDARD_REQUIRED ON)
