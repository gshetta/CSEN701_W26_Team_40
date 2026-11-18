# Set minimum required version of CMake
cmake_minimum_required(VERSION 3.12)

# Include build functions from Pico SDK
include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

# Set name of project (as PROJECT_NAME) and C/C   standards
project(blink C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Creates a pico-sdk subdirectory in our project for the libraries
pico_sdk_init()

# Tell CMake where to find the executable source file
add_executable(${PROJECT_NAME} 
    main.c
)

# Create map/bin/hex/uf2 files
pico_add_extra_outputs(${PROJECT_NAME})

# Link to pico_stdlib (gpio, time, etc. functions)
target_link_libraries(${PROJECT_NAME} 
    pico_stdlib
)

# Enable usb output, disable uart output
pico_enable_stdio_usb(${PROJECT_NAME} 1)
pico_enable_stdio_uart(${PROJECT_NAME} 0)

# Individual Milestone 2 button test
add_executable(button_test
    tests/button_test.c
    drivers/button.c
)

target_include_directories(button_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(button_test
    pico_stdlib
)

pico_enable_stdio_usb(button_test 1)
pico_enable_stdio_uart(button_test 0)
pico_add_extra_outputs(button_test)

add_executable(limit_switch_test
    tests/limit_switch_test.c
    drivers/button.c
)

target_include_directories(limit_switch_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(limit_switch_test pico_stdlib)

pico_enable_stdio_usb(limit_switch_test 1)
pico_enable_stdio_uart(limit_switch_test 0)
pico_add_extra_outputs(limit_switch_test)

add_executable(potentiometer_test
    tests/potentiometer_test.c
    drivers/potentiometer.c
)

target_include_directories(potentiometer_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(potentiometer_test
    pico_stdlib
    hardware_adc
)

pico_enable_stdio_usb(potentiometer_test 1)
pico_enable_stdio_uart(potentiometer_test 0)
pico_add_extra_outputs(potentiometer_test)

# Main M2 demonstration menu
add_executable(m2_demo
    demo_main.c
    drivers/button.c
    drivers/potentiometer.c
)

target_include_directories(m2_demo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(m2_demo
    pico_stdlib
    hardware_adc
    hardware_pwm
)

pico_enable_stdio_usb(m2_demo 1)
pico_enable_stdio_uart(m2_demo 0)
pico_add_extra_outputs(m2_demo)