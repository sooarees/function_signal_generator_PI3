include(FetchContent)
set(FETCHCONTENT_BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.cache")
# o zip do lvgl (~100 MB) e baixado uma vez para .cache/downloads.
# se o arquivo ja estiver la com o mesmo hash, o download e pulado
# (pode copiar .cache/downloads/lvgl-v9.5.0.zip do projeto antigo).
FetchContent_Declare(lvgl
    URL https://codeload.github.com/lvgl/lvgl/zip/85aa60d18b3d5e5588d7b247abf90198f07c8a63
    URL_HASH SHA256=d2076c049473a4983ec1be1b894cc7d8cd0e65e86f13386c775c4333e08db4b5
    DOWNLOAD_DIR "${FETCHCONTENT_BASE_DIR}/downloads"
    DOWNLOAD_NAME lvgl-v9.5.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SOURCE_SUBDIR unused_by_this_project
)
FetchContent_MakeAvailable(lvgl)

# Selected LVGL subsystems. Demos, other MCUs, OS ports and unused widgets
# are not compiled. Keep this list in sync with Config/lv_conf.h.
set(LV_SRC "${lvgl_SOURCE_DIR}/src")
set(LVGL_SOURCES "${LV_SRC}/lv_init.c")
foreach(subdir core display indev misc tick)
    file(GLOB_RECURSE part CONFIGURE_DEPENDS "${LV_SRC}/${subdir}/*.c")
    list(APPEND LVGL_SOURCES ${part})
endforeach()
foreach(subdir draw draw/convert draw/sw draw/sw/blend font stdlib)
    file(GLOB part CONFIGURE_DEPENDS "${LV_SRC}/${subdir}/*.c")
    if(subdir STREQUAL "font")
        list(FILTER part EXCLUDE REGEX "lv_font_(montserrat|unscii|dejavu|source_han)_")
    endif()
    list(APPEND LVGL_SOURCES ${part})
endforeach()
foreach(subdir stdlib/builtin widgets/label widgets/button widgets/bar widgets/slider widgets/line)
    file(GLOB part CONFIGURE_DEPENDS "${LV_SRC}/${subdir}/*.c")
    list(APPEND LVGL_SOURCES ${part})
endforeach()
list(APPEND LVGL_SOURCES
    "${LV_SRC}/font/fmt_txt/lv_font_fmt_txt.c"
    "${LV_SRC}/font/lv_font_montserrat_14.c"
    "${LV_SRC}/font/lv_font_montserrat_12.c"
    "${LV_SRC}/font/lv_font_montserrat_20.c"
    "${LV_SRC}/font/lv_font_montserrat_28.c"
    "${LV_SRC}/layouts/lv_layout.c"
    "${LV_SRC}/themes/lv_theme.c"
    "${LV_SRC}/osal/lv_os.c"
    "${LV_SRC}/osal/lv_os_none.c"
    "${LV_SRC}/libs/bin_decoder/lv_bin_decoder.c"
)
add_library(lvgl_minimal STATIC ${LVGL_SOURCES})
target_include_directories(lvgl_minimal PUBLIC "${lvgl_SOURCE_DIR}" Config)
target_compile_definitions(lvgl_minimal PUBLIC LV_CONF_INCLUDE_SIMPLE LV_KCONFIG_IGNORE)
target_compile_options(lvgl_minimal PRIVATE -Wall)
target_compile_options(lvgl_minimal PRIVATE
    ${MCU_FLAGS}
    -ffunction-sections -fdata-sections -fno-common -Os)
