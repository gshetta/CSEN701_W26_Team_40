import argparse
import csv
import math
import time

from collections import Counter
from datetime import datetime
from pathlib import Path

import cv2
import mediapipe as mp
import serial

from serial.tools import list_ports

from arm_angles import (
    MARKERS,
    DRAW_COLORS,
    find_marker,
    compute_angles,
)
from finger_count import count_fingers


def wrap(degrees):
    return (degrees + 180.0) % 360.0 - 180.0


def circular_smooth(previous, current, fraction=0.4):
    if previous is None:
        return current

    return wrap(
        previous + fraction * wrap(current - previous)
    )


def select_port(requested):
    if requested:
        return requested

    ports = list(list_ports.comports())

    if not ports:
        raise RuntimeError(
            "No serial ports found. Connect the Pico "
            "running robotic_arm firmware."
        )

    for index, port in enumerate(ports):
        print(
            f"{index}: {port.device} - {port.description}"
        )

    while True:
        try:
            index = int(
                input("Select the Pico port number from the list: ")
            )

            if 0 <= index < len(ports):
                return ports[index].device

        except ValueError:
            pass

        print("Choose one of the listed numbers.")


def verify_camera(cap):
    print("Check the preview.")
    print("Press q in the preview window to close it.")

    while True:
        ok, frame = cap.read()

        if not ok:
            raise RuntimeError("Cannot read the camera.")

        cv2.imshow(
            "Verify external USB webcam",
            cv2.flip(frame, 1),
        )

        if cv2.waitKey(1) & 255 == ord("q"):
            break

    cv2.destroyAllWindows()

    answer = input(
        "Is this the EXTERNAL USB webcam? (yes/no): "
    ).strip().lower()

    if answer not in ("yes", "y"):
        raise RuntimeError(
            "Run again with another --camera index."
        )


def main():
    parser = argparse.ArgumentParser()

    parser.add_argument(
        "--camera",
        type=int,
        required=True,
    )

    parser.add_argument(
        "--port",
        help="Optional Pico port, for example COM5",
    )

    parser.add_argument(
        "--list-ports",
        action="store_true",
    )

    parser.add_argument(
        "--zero1",
        type=float,
        default=0.0,
        help="Raw C1 at mechanical home, in degrees",
    )

    parser.add_argument(
        "--zero2",
        type=float,
        default=0.0,
        help="Raw C2 at mechanical home, in degrees",
    )

    parser.add_argument(
        "--sign1",
        type=int,
        choices=(-1, 1),
        default=1,
    )

    parser.add_argument(
        "--sign2",
        type=int,
        choices=(-1, 1),
        default=1,
    )

    parser.add_argument(
        "--unmirrored",
        action="store_true",
        help="Use unmirrored measurement coordinates",
    )

    args = parser.parse_args()

    if args.list_ports:
        for port in list_ports.comports():
            print(port.device, port.description)
        return

    if args.camera < 0:
        parser.error("Camera index must be nonnegative.")

    cap = cv2.VideoCapture(args.camera)
    link = None

    if not cap.isOpened():
        cap.release()
        raise RuntimeError(
            "Could not open the camera. Try another index."
        )

    log_dir = (
        Path(__file__).resolve().parent / "system_logs"
    )
    log_dir.mkdir(exist_ok=True)

    log_path = log_dir / (
        f"run_{datetime.now():%Y%m%d_%H%M%S_%f}.csv"
    )

    try:
        verify_camera(cap)

        link = serial.Serial(
            select_port(args.port),
            115200,
            timeout=0,
            write_timeout=0.2,
        )

        time.sleep(0.5)

        link.reset_input_buffer()
        link.write(b"HELLO\n")

        pending = b""
        bridge_started = time.monotonic()
        ready = False

        scan_token = None
        scan_started = 0.0
        votes = []
        scan_frames = 0

        smooth = [None, None]

        state = "CONNECTING"
        stage = "1"
        pico_status = "Waiting for Pico"
        last_send = 0.0

        with log_path.open(
            "w",
            newline="",
            encoding="utf-8",
        ) as log:

            writer = csv.writer(log)

            writer.writerow([
                "time_ms",
                "state",
                "stage",
                "distance_mm",
                "distance_valid",
                "angle1_cd",
                "angle2_cd",
                "angles_valid",
                "target1_cd",
                "target2_cd",
                "motor1_command",
                "motor2_command",
                "reward_command",
                "hold_ms",
            ])

            with mp.solutions.hands.Hands(
                max_num_hands=1,
                min_detection_confidence=0.7,
                min_tracking_confidence=0.6,
            ) as hands:

                while True:
                    ok, frame = cap.read()

                    if not ok:
                        raise RuntimeError(
                            "Camera disconnected or read failed."
                        )

                    now = time.monotonic()

                    if not args.unmirrored:
                        frame = cv2.flip(frame, 1)

                    incoming = link.read(
                        min(link.in_waiting, 8192)
                    )
                    pending += incoming

                    if len(pending) > 32768:
                        raise RuntimeError(
                            "Invalid serial stream: oversized line."
                        )

                    while b"\n" in pending:
                        raw, pending = pending.split(b"\n", 1)

                        line = raw.decode(
                            "ascii",
                            errors="replace",
                        ).strip()

                        parts = line.split(",")

                        if line == "READY,TEAM40":
                            ready = True
                            print(
                                "Pico connected. "
                                "Press the physical START button."
                            )

                        elif (
                            len(parts) == 2
                            and parts[0] == "SCAN"
                        ):
                            scan_token = int(parts[1])
                            scan_started = now
                            votes = []
                            scan_frames = 0
                            pico_status = (
                                "Raise fingers for five seconds"
                            )

                        elif (
                            len(parts) == 3
                            and parts[0] == "STATE"
                        ):
                            state, stage = parts[1:]
                            print(line)
                            pico_status = state

                            if state != "SCANNING":
                                scan_token = None

                        elif (
                            len(parts) == 15
                            and parts[0] == "T"
                        ):
                            writer.writerow(parts[1:])
                            log.flush()

                            state = parts[2]
                            stage = parts[3]

                        elif line:
                            print(line)
                            pico_status = line

                    if (
                        not ready
                        and now - bridge_started > 5
                    ):
                        raise RuntimeError(
                            "No TEAM40 handshake. "
                            "Check the COM port and flash "
                            "robotic_arm.uf2."
                        )

                    hsv = cv2.cvtColor(
                        frame,
                        cv2.COLOR_BGR2HSV,
                    )

                    points = {
                        name: find_marker(hsv, *bounds)
                        for name, bounds in MARKERS.items()
                    }

                    valid = all(
                        point is not None
                        for point in points.values()
                    )

                    values = [0, 0]
                    raw_angles = None

                    if valid:
                        base, joint, end = (
                            points[name]
                            for name in ("base", "joint", "end")
                        )

                        valid = (
                            math.dist(base, joint) >= 12
                            and math.dist(joint, end) >= 12
                        )

                    if valid:
                        raw_angles = compute_angles(
                            base,
                            joint,
                            end,
                        )

                        adjusted = [
                            wrap(
                                args.sign1
                                * wrap(raw_angles[0] - args.zero1)
                            ),
                            wrap(
                                args.sign2
                                * wrap(raw_angles[1] - args.zero2)
                            ),
                        ]

                        for index in range(2):
                            smooth[index] = circular_smooth(
                                smooth[index],
                                adjusted[index],
                            )

                            values[index] = round(
                                smooth[index] * 100
                            )

                        for start, finish in (
                            (base, joint),
                            (joint, end),
                        ):
                            cv2.line(
                                frame,
                                tuple(map(int, start)),
                                tuple(map(int, finish)),
                                (255, 255, 255),
                                2,
                            )

                    else:
                        smooth = [None, None]

                    for name, point in points.items():
                        if point is not None:
                            cv2.circle(
                                frame,
                                tuple(map(int, point)),
                                7,
                                DRAW_COLORS[name],
                                -1,
                            )

                    if scan_token is not None:
                        result = hands.process(
                            cv2.cvtColor(
                                frame,
                                cv2.COLOR_BGR2RGB,
                            )
                        )

                        scan_frames += 1

                        if result.multi_hand_landmarks:
                            hand = result.multi_hand_landmarks[0]

                            votes.append(count_fingers(hand))

                            mp.solutions.drawing_utils.draw_landmarks(
                                frame,
                                hand,
                                mp.solutions.hands.HAND_CONNECTIONS,
                            )

                        elapsed = now - scan_started

                        pico_status = (
                            f"Scan: {max(0, 5 - elapsed):.1f}s"
                        )

                        if elapsed >= 5:
                            if votes:
                                count, support = (
                                    Counter(votes)
                                    .most_common(1)[0]
                                )
                            else:
                                count, support = 0, 0

                            reliable = (
                                len(votes) >= 10
                                and len(votes)
                                    >= scan_frames * 0.5
                                and support
                                    >= len(votes) * 0.6
                            )

                            message = (
                                f"COUNT,{scan_token},"
                                f"{int(reliable)},{count}\n"
                            )

                            link.write(
                                message.encode("ascii")
                            )

                            print(
                                f"Scan result: count={count}, "
                                f"valid={reliable}"
                            )

                            scan_token = None

                    if now - last_send >= 0.1:
                        message = (
                            f"V,{int(valid)},"
                            f"{values[0]},{values[1]}\n"
                        )

                        link.write(message.encode("ascii"))
                        last_send = now

                    if valid:
                        angle_text = (
                            f"C1 {values[0] / 100:.1f} "
                            f"C2 {values[1] / 100:.1f}"
                        )
                    else:
                        angle_text = (
                            "Markers missing: manual motors paused"
                        )

                    overlay = [
                        f"Stage {stage} | {state}",
                        angle_text,
                        pico_status[:70],
                        "START / ENROLL / RESET | q quits",
                    ]

                    for index, text in enumerate(overlay):
                        cv2.putText(
                            frame,
                            text,
                            (10, 25 + 25 * index),
                            cv2.FONT_HERSHEY_SIMPLEX,
                            0.55,
                            (0, 255, 0),
                            2,
                        )

                    cv2.imshow("Team40 robotic arm", frame)

                    key = cv2.waitKey(1) & 255

                    if key == ord("q"):
                        break

                    if (
                        raw_angles is not None
                        and key == ord("p")
                    ):
                        print(
                            "RAW home readings: "
                            f"--zero1 {raw_angles[0]:.2f} "
                            f"--zero2 {raw_angles[1]:.2f}"
                        )

                    elif cv2.getWindowProperty(
                        "Team40 robotic arm",
                        cv2.WND_PROP_VISIBLE,
                    ) < 1:
                        break

        print(f"Saved telemetry: {log_path}")

    finally:
        if link is not None:
            try:
                link.write(b"RESET\n")
                link.flush()
            except serial.SerialException:
                pass

            link.close()

        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()