import cv2
import numpy as np

from camera_config import open_camera


def nothing(value):
    pass


def main():
    cap = open_camera()
    cv2.namedWindow("Tuner")

    sliders = (
        ("H min", 0, 179),
        ("H max", 179, 179),
        ("S min", 100, 255),
        ("S max", 255, 255),
        ("V min", 100, 255),
        ("V max", 255, 255),
    )

    for name, initial, maximum in sliders:
        cv2.createTrackbar(
            name, "Tuner", initial, maximum, nothing
        )

    print("Adjust until the marker is white on the right.")
    print("Press p to print settings; q to quit.")

    try:
        while True:
            ok, frame = cap.read()

            if not ok:
                print("Can't read the camera")
                break

            frame = cv2.flip(frame, 1)
            hsv = cv2.cvtColor(frame, cv2.COLOR_BGR2HSV)

            names = (
                "H min", "S min", "V min",
                "H max", "S max", "V max",
            )
            values = [
                cv2.getTrackbarPos(name, "Tuner")
                for name in names
            ]

            lo = np.array(values[:3], dtype=np.uint8)
            hi = np.array(values[3:], dtype=np.uint8)

            mask = cv2.inRange(hsv, lo, hi)
            mask_bgr = cv2.cvtColor(mask, cv2.COLOR_GRAY2BGR)

            cv2.imshow(
                "Tuner",
                np.hstack([frame, mask_bgr]),
            )

            key = cv2.waitKey(1) & 0xFF

            if key == ord("p"):
                print(
                    "lo =", tuple(int(v) for v in lo),
                    " hi =", tuple(int(v) for v in hi),
                )

            if key == ord("q"):
                break
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()