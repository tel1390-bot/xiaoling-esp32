# For more information about build system see
# https://docs.espressif.com/projects/esp-idf/en/latest/api-guides/build-system.html
# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.16)

set(PROJECT_VER "2.2.5")

execute_process(
    COMMAND git rev-parse HEAD
    WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
    OUTPUT_VARIABLE XIAOLING_COMMIT_ID
    OUTPUT_STRIP_TRAILING_WHITESPACE
    ERROR_QUIET)
if(NOT XIAOLING_COMMIT_ID)
    set(XIAOLING_COMMIT_ID "unknown")
endif()
add_compile_definitions(XIAOLING_COMMIT_ID=\"${XIAOLING_COMMIT_ID}\")

# Add this line to disable the specific warning
add_compile_options(-Wno-missing-field-initializers)

message(STATUS "Using sdkconfig defaults for LSPlatform")
set(SDKCONFIG_DEFAULTS "sdkconfig.defaults;sdkconfig.lsplatform;main/boards/common/sdkconfig.defaults")

# Some ESP32-S3 boards use Quad PSRAM while the target-wide defaults use
# Octal PSRAM. Load board-specific defaults before project() so a clean
# configuration selects the hardware settings for the requested board.
if(BOARD_TYPE)
    set(BOARD_SDKCONFIG_DEFAULTS "main/boards/${BOARD_TYPE}/sdkconfig.defaults")
    if(EXISTS "${CMAKE_CURRENT_LIST_DIR}/${BOARD_SDKCONFIG_DEFAULTS}")
        list(APPEND SDKCONFIG_DEFAULTS "${BOARD_SDKCONFIG_DEFAULTS}")
        message(STATUS "Using board sdkconfig defaults: ${BOARD_SDKCONFIG_DEFAULTS}")
    endif()
endif()

set(XIAOLING_VER ${PROJECT_VER})
set(XIAOLING_PROJECT_NAME "xiaoling_v${XIAOLING_VER}")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(${XIAOLING_PROJECT_NAME})

if(XIAOLING_MATRIX_STRIP_DEBUG)
    include("${CMAKE_CURRENT_LIST_DIR}/main/boards/common/qemu/matrix.cmake")
endif()

# 鏅€?idf.py build 鍚屾椂鐢熸垚渚涢噺浜у伐鍏蜂娇鐢ㄧ殑鍏ㄩ噺鐑у綍鍖咃紝浠ュ強鍚庡彴 OTA
# 涓婁紶鎵€闇€鐨勭増鏈?MD5 淇℃伅銆俶erge-bin 浼氳鍙?flash_args锛屽洜姝ゅ寘鍚?bootloader銆?
# 鍒嗗尯琛ㄣ€佸簲鐢ㄥ拰鎵€鏈夊凡閰嶇疆浜嗛暅鍍忕殑璧勬簮鍒嗗尯銆?
set(XIAOLING_OTA_INFO
    "${CMAKE_BINARY_DIR}/xiaoling_v${XIAOLING_VER}_ota_info.txt")
add_custom_target(xiaoling_ota_info
    COMMAND "${PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/scripts/generate_ota_info.py"
            --version "${XIAOLING_VER}"
            --app "${CMAKE_BINARY_DIR}/${PROJECT_NAME}.bin"
            --output "${XIAOLING_OTA_INFO}"
    DEPENDS "${CMAKE_CURRENT_LIST_DIR}/scripts/generate_ota_info.py"
    BYPRODUCTS "${XIAOLING_OTA_INFO}"
    COMMENT "Generating ${XIAOLING_OTA_INFO}"
    VERBATIM)
add_dependencies(xiaoling_ota_info gen_project_binary)

if(TARGET generated_split_resources)
    add_dependencies(merge-bin generated_split_resources)
endif()
if(TARGET generated_default_assets)
    add_dependencies(merge-bin generated_default_assets)
endif()

# 淇濈暀 ESP-IDF 鍘熷浜х墿鍚嶄緵 flash/merge-bin 绛夊唴缃洰鏍囦娇鐢紝鍚屾椂棰濆鐢熸垚甯?
# 鐗堝瀷鍓嶇紑鐨勫彂甯冩枃浠讹紝骞剁敓鎴愬畬鏁?zip 鍜屼粎鍚簲鐢ㄣ€丱TA 淇℃伅銆佸悎骞跺浐浠剁殑
# _test.zip銆侭OARD_NAME 鍦ㄥ彂甯?
# 鏋勫缓涓唬琛ㄥ叿浣撶増鍨嬶紱鏅€?idf.py build 鏈紶鍏ユ椂锛岃剼鏈細浠庣紪璇戝懡浠や腑璇诲彇銆?
add_custom_target(xiaoling_release_artifacts ALL
    COMMAND "${PYTHON}" "${CMAKE_CURRENT_LIST_DIR}/scripts/package_release_artifacts.py"
            --build-dir "${CMAKE_BINARY_DIR}"
            --project-name "${PROJECT_NAME}"
            --board "${BOARD_NAME}"
    DEPENDS "${CMAKE_CURRENT_LIST_DIR}/scripts/package_release_artifacts.py"
    COMMENT "Packaging board-specific Xiaoling release artifacts"
    VERBATIM)
add_dependencies(xiaoling_release_artifacts merge-bin xiaoling_ota_info)

# esp_asrc 1.0.1 鐨勫唴瀛樺垎閰嶆棩蹇椾粛鐢?%d 鎵撳嵃 uint32_t銆?
# 淇濈暀鏍煎紡鍛婅锛屼絾閬垮厤 ESP-IDF 5.4.4 鐨勬柊宸ュ叿閾惧皢渚涘簲鍟嗕唬鐮佸憡璀﹀崌绾т负鏋勫缓閿欒銆?
idf_component_get_property(ESP_ASRC_LIB espressif__esp_asrc COMPONENT_LIB)
target_compile_options(${ESP_ASRC_LIB} PRIVATE -Wno-error=format)
