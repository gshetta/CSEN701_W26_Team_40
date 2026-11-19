cmake_minimum_required(VERSION 3.12)

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(blink C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# Original Milestone 1 LED/button experiment.
add_executable(blink
    main.c
)

target_link_libraries(blink
    pico_stdlib
)

pico_enable_stdio_usb(blink 1)
pico_enable_stdio_uart(blink 0)
pico_add_extra_outputs(blink)

# Standalone button test.
add_executable(button_test
    tests/button_test.c
    drivers/button.c
)

target_include_directories(button_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(button_test pico_stdlib)

pico_enable_stdio_usb(button_test 1)
pico_enable_stdio_uart(button_test 0)
pico_add_extra_outputs(button_test)

# Standalone limit-input test.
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

# Standalone potentiometer test.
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

# Standalone L298N motor test.
add_executable(motor_test
    tests/motor_test.c
    drivers/dc_motor.c
)

target_include_directories(motor_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(motor_test
    pico_stdlib
    hardware_pwm
)

pico_enable_stdio_usb(motor_test 1)
pico_enable_stdio_uart(motor_test 0)
pico_add_extra_outputs(motor_test)

# Standalone ultrasonic test.
add_executable(ultrasonic_test
    tests/ultrasonic_test.c
    drivers/ultrasonic.c
    drivers/led_driver.c
)

target_include_directories(ultrasonic_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(ultrasonic_test
    pico_stdlib
    hardware_pwm
)

pico_enable_stdio_usb(ultrasonic_test 1)
pico_enable_stdio_uart(ultrasonic_test 0)
pico_add_extra_outputs(ultrasonic_test)

# Standalone LCD test.
add_executable(lcd_test
    tests/lcd_test.c
    drivers/lcd.c
)

target_include_directories(lcd_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(lcd_test
    pico_stdlib
    hardware_i2c
)

pico_enable_stdio_usb(lcd_test 1)
pico_enable_stdio_uart(lcd_test 0)
pico_add_extra_outputs(lcd_test)

# Standalone active-buzzer test.
add_executable(buzzer_test
    tests/buzzer_test.c
    drivers/buzzer.c
)

target_include_directories(buzzer_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(buzzer_test pico_stdlib)

pico_enable_stdio_usb(buzzer_test 1)
pico_enable_stdio_uart(buzzer_test 0)
pico_add_extra_outputs(buzzer_test)

# Combined M2 component-test menu.
add_executable(m2_demo
    demo_main.c
    drivers/button.c
    drivers/potentiometer.c
    drivers/dc_motor.c
    drivers/led_driver.c
    drivers/ultrasonic.c
    drivers/lcd.c
    drivers/buzzer.c
)

target_include_directories(m2_demo PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers
)

target_link_libraries(m2_demo
    pico_stdlib
    hardware_adc
    hardware_pwm
    hardware_i2c
)

pico_enable_stdio_usb(m2_demo 1)
pico_enable_stdio_uart(m2_demo 0)
pico_add_extra_outputs(m2_demo)