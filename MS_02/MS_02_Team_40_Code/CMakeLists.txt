cmake_minimum_required(VERSION 3.12)

include($ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake)

project(robotic_arm_project C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

function(configure_pico_target target)
    target_include_directories(${target} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/drivers
    )

    target_link_libraries(${target} pico_stdlib)

    pico_enable_stdio_usb(${target} 1)
    pico_enable_stdio_uart(${target} 0)

    pico_add_extra_outputs(${target})
endfunction()

add_executable(blink
    main.c
)
configure_pico_target(blink)

add_executable(button_test
    tests/button_test.c
    drivers/button.c
)
configure_pico_target(button_test)

add_executable(limit_switch_test
    tests/limit_switch_test.c
    drivers/button.c
)
configure_pico_target(limit_switch_test)

add_executable(potentiometer_test
    tests/potentiometer_test.c
    drivers/potentiometer.c
)
configure_pico_target(potentiometer_test)
target_link_libraries(potentiometer_test hardware_adc)

add_executable(motor_test
    tests/motor_test.c
    drivers/dc_motor.c
)
configure_pico_target(motor_test)
target_link_libraries(motor_test hardware_pwm)

add_executable(ultrasonic_test
    tests/ultrasonic_test.c
    drivers/ultrasonic.c
    drivers/led_driver.c
)
configure_pico_target(ultrasonic_test)
target_link_libraries(ultrasonic_test hardware_pwm)

add_executable(lcd_test
    tests/lcd_test.c
    drivers/lcd.c
)
configure_pico_target(lcd_test)
target_link_libraries(lcd_test hardware_i2c)

add_executable(buzzer_test
    tests/buzzer_test.c
    drivers/buzzer.c
)
configure_pico_target(buzzer_test)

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
configure_pico_target(m2_demo)
target_link_libraries(m2_demo
    hardware_adc
    hardware_pwm
    hardware_i2c
)

add_executable(robotic_arm
    system_main.c
    drivers/button.c
    drivers/potentiometer.c
    drivers/dc_motor.c
    drivers/ultrasonic.c
    drivers/lcd.c
    drivers/buzzer.c
)
configure_pico_target(robotic_arm)
target_link_libraries(robotic_arm
    hardware_adc
    hardware_pwm
    hardware_i2c
)