cmake_minimum_required(VERSION 3.24)
project(function_generator_controller_lvgl_f756zg C ASM)

# Porte do firmware com display LVGL (shield MCUFRIEND 8 bits + touch resistivo)
# para a Nucleo-144 STM32F756ZG. A logica de sinal (TIM6, PC8 na dente de serra,
# mid 1560 mV, tabelas RC) e a mesma do projeto function_generator_pcb_serial_test_f756zg.

# opcoes de cpu do cortex-m7 do f756 (fpu so de precisao simples)
set(MCU_FLAGS -mcpu=cortex-m7 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb)

include(cmake/lvgl.cmake)

set(FREERTOS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Middlewares/FreeRTOS-Kernel)
set(CMSIS_CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Core)
set(CMSIS_DEVICE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32F7xx)

add_executable(${PROJECT_NAME}
    Startup/startup_stm32f756xx.s
    BSP/system_clock.c
    BSP/signal_path_gpio.c
    Sources/main.c
    Sources/memory.c
    Control/signal_control.c
    Drivers/analog_self_test.c
    Drivers/diagnostic_uart.c
    Drivers/offset_control.c
    Drivers/waveform_generator.c
    Drivers/display.c
    Drivers/touch.c
    Tasks/signal_control_task.c
    Tasks/serial_control_task.c
    Tasks/ui_task.c
    UI/generator_ui.c
    UI/generator_model.c
    Port/lvgl_port.c
    ${CMSIS_DEVICE_DIR}/Source/Templates/system_stm32f7xx.c
    ${FREERTOS_DIR}/tasks.c
    ${FREERTOS_DIR}/queue.c
    ${FREERTOS_DIR}/list.c
    ${FREERTOS_DIR}/portable/GCC/ARM_CM7/r0p1/port.c
    ${FREERTOS_DIR}/portable/MemMang/heap_4.c
)

set_target_properties(${PROJECT_NAME} PROPERTIES SUFFIX ".elf")

# impede que o gcc transforme os lacos de memory.c em chamadas a elas mesmas
set_source_files_properties(Sources/memory.c PROPERTIES
    COMPILE_OPTIONS "-fno-tree-loop-distribute-patterns")

target_compile_definitions(${PROJECT_NAME} PRIVATE
    STM32F756xx
    USER_VECT_TAB_ADDRESS
)

target_include_directories(${PROJECT_NAME} PRIVATE
    BSP
    Control
    Drivers
    Sources
    Tasks
    UI
    Port
    ${CMSIS_CORE_DIR}/Include
    ${CMSIS_DEVICE_DIR}/Include
    ${FREERTOS_DIR}/include
    ${FREERTOS_DIR}/portable/GCC/ARM_CM7/r0p1
)

target_compile_options(${PROJECT_NAME} PRIVATE
    ${MCU_FLAGS}
    -ffreestanding
    -fno-builtin
    -ffunction-sections
    -fdata-sections
    -Wall
    -Werror
    $<$<COMPILE_LANGUAGE:C>:-std=gnu11>
)

target_link_options(${PROJECT_NAME} PRIVATE
    ${MCU_FLAGS}
    -nostdlib
    -nostartfiles
    -T${CMAKE_CURRENT_SOURCE_DIR}/STM32F756ZGTX_FLASH.ld
    -Wl,-Map=${PROJECT_NAME}.map
    -Wl,--gc-sections
    -Wl,--print-memory-usage
    -static
)

target_link_libraries(${PROJECT_NAME} PRIVATE lvgl_minimal gcc)

add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_SIZE} $<TARGET_FILE:${PROJECT_NAME}>
)
