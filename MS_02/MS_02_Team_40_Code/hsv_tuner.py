import cv2
import numpy as np


def nothing(x):
    pass


cap = cv2.VideoCapture(0)
cv2.namedWindow("Tuner")
for name, init, mx in (("H min", 0, 179), ("H max", 179, 179),
                       ("S min", 100, 255), ("S max", 255, 255),
                       ("V min", 100, 255), ("V max", 255, 255)):
    cv2.createTrackbar(name, "Tuner", init, mx, nothing)

print("Adjust sliders until ONLY your sticker is white in the right image.")
print("Press p to print the values, q to quit.")

while True:
    ok, frame = cap.read()
    if not ok:
        print("Can't read the camera")
        break
    frame = cv2.flip(frame, 1)
    hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)

    vals = [cv2.getTrackbarPos(n, "Tuner") for n in
            ("H min", "S min", "V min", "H max", "S max", "V max")]
    lo = np.array(vals[:3])
    hi = np.array(vals[3:])
    mask = cv2.inRange(hsv, lo, hi)
    mask_bgr = cv2.cvtColor(mask, cv2.COLOR_GRAY2BGR)

    cv2.imshow("Tuner", np.hstack([frame, mask_bgr]))
    key = cv2.waitKey(1) & 0xFF
    if key == ord('p'):
        print("lo =", tuple(int(v) for v in lo), " hi =", tuple(int(v) for v in hi))
    if key == ord('q'):
        break

cap.release()
cv2.destroyAllWindows()