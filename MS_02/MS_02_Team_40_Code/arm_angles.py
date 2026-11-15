import math
from collections import deque

import cv2
import numpy as np

# Paste YOUR values from hsv_tuner.py here (lo, hi) as (H, S, V)
MARKERS = {
    "base":  ((35, 100, 100), (85, 255, 255)),    # green  <- replace
    "joint": ((100, 120, 80), (130, 255, 255)),   # blue   <- replace
    "end":   ((20, 120, 120), (35, 255, 255)),    # yellow <- replace
}
DRAW_COLORS = {"base": (0, 255, 0), "joint": (255, 0, 0), "end": (0, 255, 255)}

MIN_AREA = 150   # ignore tiny blobs (noise)
SMOOTH_N = 5     # average the last N readings


def find_marker(hsv, lo, hi):
    """Return the (x, y) center of the biggest blob in the color range, or None."""
    mask = cv2.inRange(hsv, np.array(lo), np.array(hi))
    mask = cv2.erode(mask, None, iterations=2)
    mask = cv2.dilate(mask, None, iterations=2)
    contours, _ = cv2.findContours(mask, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    if not contours:
        return None
    c = max(contours, key=cv2.contourArea)
    if cv2.contourArea(c) < MIN_AREA:
        return None
    m = cv2.moments(c)
    return (m["m10"] / m["m00"], m["m01"] / m["m00"])


def vec_angle(p, q):
    """Angle of the vector p->q in degrees. 0 = pointing right, counter-clockwise
    is positive. (Image y points down, so we flip it.)"""
    return math.degrees(math.atan2(-(q[1] - p[1]), q[0] - p[0]))


def compute_angles(base, joint, end):
    """C1 = link 1 angle relative to the horizontal reference (the base).
       C2 = link 2 angle relative to link 1."""
    a1 = vec_angle(base, joint)
    a2 = vec_angle(joint, end)
    c1 = a1
    c2 = (a2 - a1 + 180) % 360 - 180   # wrap into -180..180
    return c1, c2


def main():
    cap = cv2.VideoCapture(0)
    hist1 = deque(maxlen=SMOOTH_N)
    hist2 = deque(maxlen=SMOOTH_N)

    while True:
        ok, frame = cap.read()
        if not ok:
            print("Can't read the camera")
            break
        frame = cv2.flip(frame, 1)
        hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)

        pts = {}
        for name, (lo, hi) in MARKERS.items():
            p = find_marker(hsv, lo, hi)
            if p is not None:
                pts[name] = p
                cv2.circle(frame, (int(p[0]), int(p[1])), 8, DRAW_COLORS[name], -1)
                cv2.putText(frame, name, (int(p[0]) + 10, int(p[1]) - 10),
                            cv2.FONT_HERSHEY_SIMPLEX, 0.6, DRAW_COLORS[name], 2)

        if len(pts) == 3:
            b, j, e = pts["base"], pts["joint"], pts["end"]
            cv2.line(frame, (int(b[0]), int(b[1])), (int(j[0]), int(j[1])), (255, 255, 255), 2)
            cv2.line(frame, (int(j[0]), int(j[1])), (int(e[0]), int(e[1])), (255, 255, 255), 2)

            c1, c2 = compute_angles(b, j, e)
            hist1.append(c1)
            hist2.append(c2)
            s1 = sum(hist1) / len(hist1)
            s2 = sum(hist2) / len(hist2)
            text = "C1: {:.1f}  C2: {:.1f}".format(s1, s2)
            color = (0, 255, 0)
        else:
            hist1.clear()
            hist2.clear()
            missing = [n for n in MARKERS if n not in pts]
            text = "Missing: " + ", ".join(missing)
            color = (0, 0, 255)

        cv2.rectangle(frame, (0, 0), (frame.shape[1], 60), (0, 0, 0), -1)
        cv2.putText(frame, text, (20, 42), cv2.FONT_HERSHEY_SIMPLEX, 1.1, color, 3)
        cv2.imshow("Arm angles", frame)
        if cv2.waitKey(1) & 0xFF == ord('q'):
            break

    cap.release()
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()