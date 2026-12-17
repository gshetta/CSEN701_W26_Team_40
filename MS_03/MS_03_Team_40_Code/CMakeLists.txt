cmake_minimum_required(VERSION 3.13)

# Pico SDK: set PICO_SDK_PATH to your pico-sdk folder.
include(pico_sdk_import.cmake)

# FreeRTOS: set FREERTOS_KERNEL_PATH to your FreeRTOS-Kernel folder
# (git clone https://github.com/FreeRTOS/FreeRTOS-Kernel).
include(FreeRTOS_Kernel_import.cmake)

project(robotic_arm_rtos C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

add_executable(robotic_arm
    main.c
    task_input.c
    task_sensor.c
    task_supervisor.c
    task_actuator.c
    task_comm.c
    task_display.c
    drivers/button.c
    drivers/potentiometer.c
    drivers/dc_motor.c
    drivers/ultrasonic.c
    drivers/lcd.c
    drivers/buzzer.c
)

target_include_directories(robotic_arm PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(robotic_arm
    pico_stdlib
    hardware_adc
    hardware_pwm
    hardware_i2c
    FreeRTOS-Kernel
    FreeRTOS-Kernel-Heap4
)

# USB backpressure must not hold the communication task for 500 ms.
target_compile_definitions(robotic_arm PRIVATE
    PICO_STDIO_USB_STDOUT_TIMEOUT_US=10000
)

pico_enable_stdio_usb(robotic_arm 1)
pico_enable_stdio_uart(robotic_arm 0)
pico_add_extra_outputs(robotic_arm)
