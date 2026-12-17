# Milestone 3 — Team 40

Theme 2, Project 4: Multi-Axis Gesture Authentication

## Contents

- `MS_03_Team_40_Code/` — Pico C firmware, FreeRTOS configuration, drivers, CMake and laptop Python vision code.
- `MS_03_Team_40_Diagram.slx` — updated Stateflow model.
- `MS_03_Team_40_TestSetup.m` — simulation setup.
- `MS_03_Prompts.txt` — prompts used.
- Required video filename: `MS_03_Team_40_Video.mp4`.

## System behavior

Start begins a five-second finger scan. Enroll confirms the detected count. Reset requests another scan during confirmation; elsewhere it returns the controller to Idle.

For clue 213:

- Stage 1 requires two fingers and target angles of 20° and 40°.
- Stage 2 requires one finger and target angles of 10° and 20°.
- Required distance is 60 cm, with a ±5 cm tolerance.
- Distance must remain valid for one second before homing.
- Each joint stops independently when its home switch activates.
- Target angles must remain within ±2° for three seconds.
- Stage completion pauses for one second.
- Completing both stages operates the reward motor for two seconds.

The firmware checks camera heartbeat freshness, distance freshness, LCD availability, scan timeout and homing timeout. Missing angle markers pause manual motor commands.

## Stateflow model

The model represents sequential authentication stages and concurrent joint homing. Its target-angle and target-distance functions contain implemented calculations.

M3 changes include:

- FAULT state and fault codes.
- Camera/LCD availability inputs.
- Eight-second scan timeout and fifteen-second homing timeout.
- Updated confirmation, Reset and stage-pause behavior.
- Simulation displays, lamps and scope output.

The Pico firmware implements the controller in handwritten C within `vSupervisorTask`. The uploaded Stateflow model is a simulation/design model; it is not automatically executing on the Pico.

## Build

Use the Pico SDK, ARM GCC, CMake, Ninja and a compatible FreeRTOS kernel.

Tested FreeRTOS source:
https://github.com/raspberrypi/FreeRTOS-Kernel

Tested commit:
`4f7299d6ea746b27a9dd19e87af568e34bd65b15`

Set `PICO_SDK_PATH` and `FREERTOS_KERNEL_PATH` to your local SDK and kernel folders.

From `MS_03_Team_40_Code`, run in PowerShell:

```powershell
cmake -S . -B build_m3 -G Ninja -DPICO_BOARD=pico
cmake --build build_m3 --target robotic_arm -j 4
```

If picotool is installed at the location used on our development computer, configure with:

```powershell
cmake -S . -B build_m3 -G Ninja -DPICO_BOARD=pico -Dpicotool_DIR="C:/VSARM/picotool-tools/picotool"
```

Output firmware:

```text
build_m3/robotic_arm.uf2
```

The generated `build_m3/` folder is excluded from version control.

## Laptop vision

Install dependencies using the intended Python environment:

```powershell
python -m pip install -r requirements.txt
python vision_bridge.py --camera 1
```

Replace camera index `1` with the verified external webcam index. Confirm the preview and select the Pico COM port.

The camera connects to the laptop. The laptop communicates with the Pico through USB CDC serial.

Configured marker order:

- Base: green.
- Middle joint: blue.
- Arm tip: red.

Marker thresholds, angle zero offsets and direction signs require calibration on the assembled arm.

The bridge performs finger-count voting, measures marker angles and saves telemetry CSV files in `system_logs/`. Duplicate scan requests do not restart an active scan; completed results can be retransmitted.

## RTOS design

Higher task-priority numbers indicate greater urgency.

| Task | Priority | Period / wait | Stack words | Responsibility |
|---|---:|---|---:|---|
| `vActuatorTask` | 5 | 10 ms | 512 | Motors, buzzer and motor-stop interlocks |
| `vInputTask` | 4 | 5 ms | 512 | Buttons, limit switches and potentiometers |
| `vSupervisorTask` | 3 | 20 ms | 1024 | Controller state machine |
| `vSensorTask` | 3 | 100 ms | 512 | Ultrasonic acquisition using GPIO interrupts |
| `vCommTask` | 2 | 5 ms | 1024 | USB reception/transmission and 100 ms telemetry |
| `vDisplayTask` | 1 | Refresh semaphore or 250 ms | 1024 | LCD messages |

Actuation and input acquisition receive higher priorities than supervisory and display work. Stack sizes provide initial allowance for formatted output; runtime stack headroom and timing still require measurement on hardware.

Independent activities run as separate scheduled tasks on one core. Ordered stages are enforced by the supervisor. Tasks use RTOS delays or blocking waits. Echo acquisition uses interrupt timestamps and a bounded queue wait.

Limit-switch response includes debounce and task scheduling; it is not an instantaneous physical stop.

## Inter-task communication

- `q_events`: ordinary button and scan-result events.
- `q_usb_tx`: complete outgoing protocol lines; only the communication task writes USB.
- Length-one mailboxes: latest distance, vision, potentiometer, motor-command, applied-command and status data.
- `q_buzzer`: buzzer requests.
- `q_echo_edges`: ultrasonic interrupt timestamps.
- `m_lcd`: LCD/I²C mutex.
- `sem_display_refresh`: requests an earlier display refresh.
- `eg_system`: connection, LCD, limit-switch, Reset and overload flags.

Reset and laptop reconnection use retained flags independent of the ordinary event queue. Queue overload triggers a stop/fault path. The allocated `m_usb` mutex is retained in the code but is no longer used to serialize output.

Fatal allocation and stack-overflow handlers force motor-enable pins low before halting.

## Verification status

The updated firmware compiled and linked successfully for Raspberry Pi Pico/RP2040. Selected startup, Reset, communication and ultrasonic behaviors were also checked using simulated devices.

The Stateflow scan-timeout and camera/LCD unavailable-at-start checks were confirmed. The latest complete normal-sequence simulation remains unverified.

Physical integration, calibration, motor stopping, sustained camera operation and the complete hardware sequence require testing. A successful build or simulation does not establish successful physical operation.
