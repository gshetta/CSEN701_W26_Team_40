import time
from collections import deque

import cv2

from camera_config import open_camera
from arm_angles import (
    MARKERS,
    DRAW_COLORS,
    SMOOTH_N,
    find_marker,
    compute_angles,
)

TARGET_C1 = 20.0
TARGET_C2 = 40.0

# Existing experiment settings.
TOLERANCE = 2.0
HOLD_SECONDS = 3.0


def main():
    cap = open_camera()

    hist1 = deque(maxlen=SMOOTH_N)
    hist2 = deque(maxlen=SMOOTH_N)

    target1 = TARGET_C1
    target2 = TARGET_C2

    # Simulation only; no ultrasonic sensor is read.
    distance_ok = True

    hold_start = None
    reached = False

    print("Distance is SIMULATED.")
    print("t: current angles become target")
    print("d: toggle simulated distance")
    print("r: reset success/timer")
    print("q: quit")

    try:
        while True:
            ok, frame = cap.read()

            if not ok:
                print("Can't read the camera")
                break

            frame = cv2.flip(frame, 1)
            hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)

            points = {}

            for name, (lo, hi) in MARKERS.items():
                point = find_marker(hsv, lo, hi)

                if point is not None:
                    points[name] = point
                    cv2.circle(
                        frame,
                        (int(point[0]), int(point[1])),
                        8, DRAW_COLORS[name], -1,
                    )

            angles_ok = False
            current = None
            info = "Missing markers"

            if len(points) == 3:
                c1, c2 = compute_angles(
                    points["base"],
                    points["joint"],
                    points["end"],
                )

                hist1.append(c1)
                hist2.append(c2)

                s1 = sum(hist1) / len(hist1)
                s2 = sum(hist2) / len(hist2)
                current = (s1, s2)

                angles_ok = (
                    abs(s1 - target1) <= TOLERANCE
                    and abs(s2 - target2) <= TOLERANCE
                )

                info = (
                    f"C1 {s1:.1f} (tgt {target1:.1f})   "
                    f"C2 {s2:.1f} (tgt {target2:.1f})"
                )
            else:
                hist1.clear()
                hist2.clear()

            held = 0.0
            now = time.monotonic()

            if not reached:
                if angles_ok and distance_ok:
                    if hold_start is None:
                        hold_start = now

                    held = now - hold_start

                    if held >= HOLD_SECONDS:
                        reached = True
                        print("TARGET REACHED!")
                else:
                    hold_start = None

            height, width = frame.shape[:2]

            cv2.rectangle(
                frame, (0, 0), (width, 130),
                (0, 0, 0), -1,
            )
            cv2.putText(
                frame, info, (15, 35),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.8,
                (0, 255, 0) if angles_ok else (0, 0, 255),
                2,
            )

            distance_text = "OK" if distance_ok else "INVALID"

            cv2.putText(
                frame,
                f"SIM distance: {distance_text}",
                (15, 70),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.8,
                (0, 255, 0) if distance_ok else (0, 0, 255),
                2,
            )

            if reached:
                cv2.putText(
                    frame, "TARGET REACHED!", (15, 110),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    1.1, (0, 255, 0), 3,
                )
            else:
                cv2.putText(
                    frame,
                    f"HOLD {held:.1f} / {HOLD_SECONDS:.1f} s",
                    (15, 110),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    1.0, (0, 200, 255), 2,
                )

            cv2.putText(
                frame,
                "d=distance  t=set target  r=reset  q=quit",
                (15, height - 15),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.55, (255, 255, 255), 1,
            )
            cv2.imshow("Hold test", frame)

            key = cv2.waitKey(1) & 0xFF

            if key == ord("q"):
                break
            elif key == ord("d"):
                distance_ok = not distance_ok
            elif key == ord("t") and current is not None:
                target1, target2 = current
                reached = False
                hold_start = None
                print(
                    f"Target set: C1={target1:.1f}, "
                    f"C2={target2:.1f}"
                )
            elif key == ord("r"):
                reached = False
                hold_start = None
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()