import argparse
import cv2


def open_camera():
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--camera",
        type=int,
        default=0,
        help="Camera index; default is 0.",
    )
    args = parser.parse_args()

    cap = cv2.VideoCapture(args.camera)

    if not cap.isOpened():
        cap.release()
        raise RuntimeError(
            f"Could not open camera {args.camera}. "
            "Close other camera apps or try another index."
        )

    print(f"Opened camera index {args.camera}.")
    print("Check the feed to verify which physical camera is selected.")
    return cap