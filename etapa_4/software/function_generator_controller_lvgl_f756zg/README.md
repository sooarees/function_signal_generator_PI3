# Firmware final para a NUCLEO-F756ZG

Este é o projeto de referência da Etapa 4, com interface LVGL 9.5.0, display RM68090 e touch resistivo, FreeRTOS, controle dos multiplexadores e do offset e senoide por DMA.

A arquitetura, a pinagem de controle, os procedimentos de teste e as instruções de compilação estão no [README de software da Etapa 4](../README.md).

Para compilar, utilize STM32CubeIDE ou CMake 3.24 ou superior, Ninja e GCC para ARM. Na pasta deste projeto, configure com `cmake --preset Release` e compile com `cmake --build --preset Release`.

O CMSIS e o FreeRTOS acompanham os fontes. O CMake obtém o LVGL na revisão fixada em [cmake/lvgl.cmake](./cmake/lvgl.cmake), com verificação SHA-256. Os downloads ficam em `.cache` e os resultados da compilação ficam em `Release`.
