import math
from collections import deque

import cv2
import numpy as np

from camera_config import open_camera

# Your current laptop-camera calibration.
MARKERS = {
    "base": ((35, 38, 50), (85, 255, 255)),       # Green
    "joint": ((100, 71, 50), (130, 255, 255)),   # Blue
    "end": ((0, 101, 50), (10, 255, 255)),       # Red
}

# OpenCV drawing colors use BGR order.
DRAW_COLORS = {
    "base": (0, 255, 0),
    "joint": (255, 0, 0),
    "end": (0, 0, 255),
}

MIN_AREA = 150
SMOOTH_N = 5


def find_marker(hsv, lo, hi):
    """Return the largest matching blob's centre, or None."""
    mask = cv2.inRange(
        hsv,
        np.array(lo, dtype=np.uint8),
        np.array(hi, dtype=np.uint8),
    )

    mask = cv2.erode(mask, None, iterations=2)
    mask = cv2.dilate(mask, None, iterations=2)

    contours, _ = cv2.findContours(
        mask,
        cv2.RETR_EXTERNAL,
        cv2.CHAIN_APPROX_SIMPLE,
    )

    if not contours:
        return None

    contour = max(contours, key=cv2.contourArea)

    if cv2.contourArea(contour) < MIN_AREA:
        return None

    moments = cv2.moments(contour)

    if moments["m00"] == 0:
        return None

    return (
        moments["m10"] / moments["m00"],
        moments["m01"] / moments["m00"],
    )


def vec_angle(p, q):
    """Image-plane angle: right = 0 degrees, up = +90."""
    return math.degrees(
        math.atan2(-(q[1] - p[1]), q[0] - p[0])
    )


def compute_angles(base, joint, end):
    """C1: first link vs horizontal. C2: second vs first."""
    a1 = vec_angle(base, joint)
    a2 = vec_angle(joint, end)

    c1 = a1
    c2 = (a2 - a1 + 180) % 360 - 180

    return c1, c2


def main():
    cap = open_camera()
    hist1 = deque(maxlen=SMOOTH_N)
    hist2 = deque(maxlen=SMOOTH_N)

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
                    x, y = int(point[0]), int(point[1])

                    cv2.circle(
                        frame, (x, y), 8,
                        DRAW_COLORS[name], -1,
                    )
                    cv2.putText(
                        frame, name, (x + 10, y - 10),
                        cv2.FONT_HERSHEY_SIMPLEX,
                        0.6, DRAW_COLORS[name], 2,
                    )

            if len(points) == 3:
                base = points["base"]
                joint = points["joint"]
                end = points["end"]

                for start, finish in ((base, joint), (joint, end)):
                    cv2.line(
                        frame,
                        (int(start[0]), int(start[1])),
                        (int(finish[0]), int(finish[1])),
                        (255, 255, 255), 2,
                    )

                c1, c2 = compute_angles(base, joint, end)
                hist1.append(c1)
                hist2.append(c2)

                s1 = sum(hist1) / len(hist1)
                s2 = sum(hist2) / len(hist2)

                text = f"C1: {s1:.1f}  C2: {s2:.1f}"
                color = (0, 255, 0)
            else:
                hist1.clear()
                hist2.clear()

                missing = [
                    name for name in MARKERS
                    if name not in points
                ]
                text = "Missing: " + ", ".join(missing)
                color = (0, 0, 255)

            cv2.rectangle(
                frame, (0, 0),
                (frame.shape[1], 60),
                (0, 0, 0), -1,
            )
            cv2.putText(
                frame, text, (20, 42),
                cv2.FONT_HERSHEY_SIMPLEX,
                1.1, color, 3,
            )
            cv2.imshow("Arm angles", frame)

            if cv2.waitKey(1) & 0xFF == ord("q"):
                break
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()