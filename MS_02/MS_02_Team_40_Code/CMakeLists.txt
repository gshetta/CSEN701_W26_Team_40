cmake_minimum_required(VERSION 3.12)
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(robotic_arm_project C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

add_executable(robotic_arm
    system_main.c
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
    pico_stdlib hardware_adc hardware_pwm hardware_i2c
)
pico_enable_stdio_usb(robotic_arm 1)
pico_enable_stdio_uart(robotic_arm 0)
pico_add_extra_outputs(robotic_arm)
