import time
from collections import deque

import cv2

from arm_angles import MARKERS, DRAW_COLORS, SMOOTH_N, find_marker, compute_angles

TARGET_C1 = 20.0
TARGET_C2 = 40.0
TOLERANCE = 2.0      # degrees, from the PDF
HOLD_SECONDS = 3.0   # from the PDF


def main():
    cap = cv2.VideoCapture(0)
    hist1 = deque(maxlen=SMOOTH_N)
    hist2 = deque(maxlen=SMOOTH_N)
    target1, target2 = TARGET_C1, TARGET_C2
    distance_ok = True      # stands in for the ultrasonic sensor
    hold_start = None
    reached = False
    current = None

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

        angles_ok = False
        current = None
        info = "Missing markers"
        if len(pts) == 3:
            c1, c2 = compute_angles(pts["base"], pts["joint"], pts["end"])
            hist1.append(c1)
            hist2.append(c2)
            s1 = sum(hist1) / len(hist1)
            s2 = sum(hist2) / len(hist2)
            current = (s1, s2)
            angles_ok = abs(s1 - target1) <= TOLERANCE and abs(s2 - target2) <= TOLERANCE
            info = "C1 {:.1f} (tgt {:.1f})   C2 {:.1f} (tgt {:.1f})".format(s1, target1, s2, target2)
        else:
            hist1.clear()
            hist2.clear()

        held = 0.0
        now = time.time()
        if not reached:
            if angles_ok and distance_ok:
                if hold_start is None:
                    hold_start = now
                held = now - hold_start
                if held >= HOLD_SECONDS:
                    reached = True
                    print("TARGET REACHED!")
            else:
                hold_start = None   # any failure resets the 3 s timer

        h, w = frame.shape[:2]
        cv2.rectangle(frame, (0, 0), (w, 130), (0, 0, 0), -1)
        cv2.putText(frame, info, (15, 35), cv2.FONT_HERSHEY_SIMPLEX, 0.8,
                    (0, 255, 0) if angles_ok else (0, 0, 255), 2)
        cv2.putText(frame, "Distance: {}".format("OK" if distance_ok else "TOO FAR"),
                    (15, 70), cv2.FONT_HERSHEY_SIMPLEX, 0.8,
                    (0, 255, 0) if distance_ok else (0, 0, 255), 2)
        if reached:
            cv2.putText(frame, "TARGET REACHED!", (15, 110),
                        cv2.FONT_HERSHEY_SIMPLEX, 1.1, (0, 255, 0), 3)
        else:
            cv2.putText(frame, "HOLD {:.1f} / {:.1f} s".format(held, HOLD_SECONDS),
                        (15, 110), cv2.FONT_HERSHEY_SIMPLEX, 1.0, (0, 200, 255), 2)
        cv2.putText(frame, "d = toggle distance   t = set target to current   r = reset   q = quit",
                    (15, h - 15), cv2.FONT_HERSHEY_SIMPLEX, 0.55, (255, 255, 255), 1)
        cv2.imshow("Hold test", frame)

        key = cv2.waitKey(1) & 0xFF
        if key == ord('q'):
            break
        elif key == ord('d'):
            distance_ok = not distance_ok
        elif key == ord('t') and current is not None:
            target1, target2 = current
        elif key == ord('r'):
            reached = False
            hold_start = None

    cap.release()
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()