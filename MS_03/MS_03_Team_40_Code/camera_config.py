import argparse

import cv2


def open_camera():
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--camera",
        type=int,
        required=True,
        help="Camera index verified using the camera preview.",
    )
    args = parser.parse_args()

    if args.camera < 0:
        parser.error("--camera must be 0 or greater")

    cap = cv2.VideoCapture(args.camera)

    if not cap.isOpened():
        cap.release()
        raise RuntimeError(
            f"Could not open camera {args.camera}. "
            "Check its connection and close other camera apps."
        )

    print(f"Opened camera index {args.camera}.")
    print("Verify that the feed comes from your external USB camera.")
    return cap