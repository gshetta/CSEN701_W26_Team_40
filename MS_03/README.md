# Milestone 3 - Team 40
Theme 2, Project 4: Multi-Axis Gesture Authentication

## Contents
- MS_03_Team_40_Code/ - Pico C code (FreeRTOS), CMakeLists.txt, laptop AI (Python).
- MS_03_Team_40_Diagram.slx - updated Stateflow model.
- MS_03_Team_40_Video.mp4 - narrated demo.
- MS_03_Prompts.txt - prompts used.

## Diagram changes (MS_02 -> MS_03)
- New FAULT state (heartbeat/LCD lost, 15 s homing timeout) with faultCode.
- RESET (wrongPressed) returns to IDLE from any stage (rescan in CONFIRM_COUNT) and from FAULT.
- Note box describing how the chart is scheduled as vSupervisorTask under FreeRTOS
  and which RTOS tasks produce its inputs and consume its outputs.

## Build
Set PICO_SDK_PATH and FREERTOS_KERNEL_PATH
(git clone https://github.com/FreeRTOS/FreeRTOS-Kernel), then:

    mkdir build && cd build
    cmake .. -DPICO_BOARD=pico
    make

Flash robotic_arm.uf2. Run the laptop side with
`python vision_bridge.py --camera <index>` (same serial protocol as MS_02).

## RTOS design
| Task | Priority | Period | Stack (words) | Job |
|---|---|---|---|---|
| vActuatorTask | 5 | 10 ms | 512 | Motors + buzzer; limit-switch cut-off; stops on USB loss/RESET |
| vInputTask | 4 | 5 ms | 512 | Buttons (debounced), limit switches, potentiometers |
| vSupervisorTask | 3 | 20 ms | 1024 | State machine (Stateflow chart logic) |
| vSensorTask | 3 | 100 ms | 512 | Ultrasonic; echo timed by GPIO interrupt |
| vCommTask | 2 | 5 ms | 1024 | USB serial with laptop AI; telemetry every 100 ms |
| vDisplayTask | 1 | 250 ms | 1024 | LCD1602 |

Why these priorities: motor safety must never wait for anything else, so
the actuator task is highest. Inputs come next so the supervisor always
sees fresh data. The supervisor runs before user-interface work. The
laptop link tolerates up to 500 ms delay, and the LCD is the least
time-critical. Tasks that use printf/snprintf get 1024-word stacks.

Parallel tasks: sensing, actuation, display and laptop communication run
at the same time (e.g. the limit switch is monitored while a motor moves).
Consecutive behaviour (stages/states) is enforced only by the supervisor's
state machine. All periodic tasks use vTaskDelayUntil; the display blocks
on a semaphore; there are no busy-wait loops (the ultrasonic echo
busy-wait from MS_02 was replaced by an interrupt + queue).

Inter-task communication (no unprotected shared globals):
- q_events (queue): button presses and laptop messages -> supervisor.
- Mailboxes (length-1 queues, xQueueOverwrite/xQueuePeek): distance,
  vision angles, potentiometers, motor commands, motor state, status.
- q_buzzer (queue): beep requests -> actuator.
- q_echo_edges (queue): ultrasonic ISR -> sensor task. The ISR only
  stores a timestamp.
- m_usb (mutex): USB serial output. m_lcd (mutex): I2C/LCD.
- sem_display_refresh (binary semaphore): instant LCD update on state change.
- eg_system (event group): USB connected, LCD ok, limit switches, reset held.
