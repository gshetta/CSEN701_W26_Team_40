<div align="center">

<img src="assets/cover.png" alt="Illustrated cover of the Multi-Axis Gesture Authentication prototype" width="100%">

**An interactive two-stage authentication station combining computer vision, real-time embedded control, and physical interaction.**

<img src="https://img.shields.io/badge/Firmware-C-555555?style=flat-square&logo=c" alt="C">
<img src="https://img.shields.io/badge/Vision-Python-3776AB?style=flat-square&logo=python&logoColor=white" alt="Python">
<img src="https://img.shields.io/badge/RTOS-FreeRTOS-267B5C?style=flat-square" alt="FreeRTOS">
<img src="https://img.shields.io/badge/MCU-RP2040-8736BC?style=flat-square&logo=raspberrypi&logoColor=white" alt="RP2040">
<img src="https://img.shields.io/badge/Tracking-OpenCV-6145BD?style=flat-square&logo=opencv&logoColor=white" alt="OpenCV">
<img src="https://img.shields.io/badge/Model-MATLAB%20Stateflow-BC6C25?style=flat-square" alt="MATLAB Stateflow">

[Overview](#overview) · [Demo](#demo) · [System architecture](#system-architecture) · [Engineering](#engineering) · [Build & run](#build--run)

</div>

---

## Overview

**Midnight Museum — Multi-Axis Gesture Authentication** is a team-built embedded escape-room station developed for CSEN 701: Embedded Systems at the German University in Cairo.

The station turns authentication into a physical challenge. A visitor presents the required number of fingers to an overhead camera, meets a distance condition, and manually positions a two-axis robotic arm to match target joint angles. A second challenge follows before the controller commands the reward mechanism.

The project combines firmware, computer vision, concurrent task scheduling, sensors, motor control, and a physical user interface.

**My role:** I was primarily responsible for software implementation and also contributed to hardware integration.

## Demo

<div align="center">

[**Watch the Milestone 3 hardware demonstration**](MS_03/M3%20Demo%20Video.mp4) · [**View the original technical poster**](MS_03/9a1b83ed-237d-45bd-b379-3bc35cc6bf96.jpeg)

</div>

> The cover is an artistic interpretation of the team's prototype. The original demo is the reference for the physical hardware.

### The challenge

| Phase | Interaction |
| :--- | :--- |
| **01 · Recognize** | Present a finger count to the overhead webcam and confirm the reading. |
| **02 · Verify** | Maintain the required distance measured by the ultrasonic sensor. |
| **03 · Position** | Home both joints independently, then use two potentiometers to manually control arm movement. |
| **04 · Authenticate** | Hold both joint angles within the required tolerance. Complete a second stage to trigger the reward motor. |

For the configured clue `213`, the two stages require **2 → 1 fingers**, target angles **20° / 40° → 10° / 20°**, and a target distance of **60 cm**. These are firmware configuration values, not measured performance results.

---

## System architecture

```mermaid
flowchart LR
    CAM["Overhead webcam"] --> VISION["Laptop vision bridge<br/>MediaPipe + OpenCV"]
    VISION <-->|USB CDC serial| PICO["RP2040 / FreeRTOS"]
    SENS["Ultrasonic sensor<br/>Limit switches<br/>Buttons + potentiometers"] --> PICO
    PICO --> MOT["PWM motor drivers<br/>Two arm joints + reward motor"]
    PICO --> UI["LCD + buzzer"]
    VISION --> LOG["Telemetry CSV logs"]
```

The camera is connected to the laptop rather than the Pico. The Python vision bridge reports finger counts and joint-angle measurements over USB CDC serial; the RP2040 coordinates the embedded state machine and hardware control.

## Engineering

### Real-time embedded firmware

Six FreeRTOS tasks separate time-sensitive hardware activities from control logic and communication. The supervisor coordinates the ordered authentication sequence, while higher-priority tasks handle actuation and input sampling.

| Task | Priority | Period / wait | Responsibility |
| :--- | :---: | :--- | :--- |
| Actuator | 5 | 10 ms | Motor PWM, buzzer and stop interlocks |
| Input | 4 | 5 ms | Buttons, switches and potentiometers |
| Supervisor | 3 | 20 ms | Authentication state machine |
| Sensor | 3 | 100 ms | Ultrasonic acquisition |
| Communication | 2 | 5 ms | USB serial and telemetry |
| Display | 1 | Refresh event or 250 ms | LCD feedback |

The tasks are scheduled on one core. Queues, latest-value mailboxes, event flags, semaphores and a mutex support coordination; ultrasonic echo timing uses GPIO interrupts.

### Computer vision

- **Gesture recognition:** MediaPipe hand landmarks, with voting across a scan window to determine finger count.
- **Angle tracking:** OpenCV HSV segmentation identifies the green base, blue middle joint and red tip markers. Geometry and circular smoothing estimate joint angles.
- **Communication:** A Python bridge sends scan results, angles and heartbeat messages to the Pico and saves telemetry CSV logs.

### Hardware and control

| Component | Role |
| :--- | :--- |
| Raspberry Pi Pico / RP2040 | Real-time embedded controller |
| Two DC geared motors + drivers | Two-axis arm movement |
| Potentiometers | Variable-speed manual control |
| Ultrasonic sensor | Distance verification |
| Limit switches | Joint homing and travel interlocks |
| Webcam | Gesture recognition and joint tracking |
| LCD, buttons and buzzer | User interaction and feedback |
| Reward DC motor | Timed reward mechanism command |

Firmware safeguards include camera/distance freshness checks, scan and homing timeouts, independent joint stopping during homing, marker-loss handling, motor direction reversal delay, and a queue-overload fault path. These are implemented safeguards, not a certification of physical safety.

### Model-based design

The [MATLAB Stateflow model](MS_03/MS_03_Team_40_Diagram.slx) represents the authentication stages, joint homing and fault paths. The production-target firmware implements the controller in handwritten C; the Stateflow model is used for design and simulation rather than executing directly on the Pico.

---

## Build & run

The final implementation is in [Milestone 3](MS_03/README.md).

### 1. Build the Pico firmware

Install the Raspberry Pi Pico SDK, ARM GCC, CMake, Ninja and a compatible RP2040 FreeRTOS kernel. The project's milestone documentation records the tested kernel commit `4f7299d6ea746b27a9dd19e87af568e34bd65b15` from the Raspberry Pi FreeRTOS-Kernel repository.

Set `PICO_SDK_PATH` and `FREERTOS_KERNEL_PATH` to your installed SDK and kernel directories.

```bash
cd MS_03/MS_03_Team_40_Code
cmake -S . -B build_m3 -G Ninja -DPICO_BOARD=pico
cmake --build build_m3 --target robotic_arm -j 4
```

The output is `build_m3/robotic_arm.uf2`.

### 2. Run the laptop vision bridge

From the same code directory, use a Python environment compatible with the pinned dependencies.

```bash
python -m pip install -r requirements.txt
python vision_bridge.py --camera 1
```

Replace the camera index with your external webcam index, verify the preview, and select the Pico's serial port. Marker thresholds, angle zero offsets and direction signs must be calibrated for the assembled hardware.

See the [Milestone 3 documentation](MS_03/README.md) for setup details and the project's recorded verification status.

---

## Project structure

```text
MS_01/                       Initial Pico hardware milestone
MS_02/                       Integrated controller + vision milestone
MS_03/
├── MS_03_Team_40_Code/        Final C / FreeRTOS + Python implementation
│   ├── drivers/              Hardware abstraction and drivers
│   ├── task_*.c              Six real-time tasks
│   ├── main.c               Firmware entry point
│   ├── system_config.h      Hardware mapping and challenge parameters
│   ├── vision_bridge.py     Laptop-to-Pico communication
│   ├── finger_count.py      Gesture recognition
│   ├── arm_angles.py        Marker-based angle measurement
│   └── system_logs/         Recorded telemetry
├── MS_03_Team_40_Diagram.slx  Stateflow model
└── README.md                Milestone-specific technical notes
```

## Verification

The final milestone documentation records a successful RP2040 firmware compile and link, selected simulated-device checks, and confirmed Stateflow scan-timeout and unavailable-device scenarios. Physical calibration, sustained operation, and the complete normal hardware sequence still require verification; the hardware demo does not establish full-system validation.

---

<div align="center">

**German University in Cairo · Faculty of Media Engineering and Technology**

CSEN 701 · Embedded Systems · Winter 2026 · Team 40

</div>
