import cv2
from camera_config import open_camera


def main():
    cap = open_camera()

    try:
        while True:
            ok, frame = cap.read()

            if not ok:
                print("Can't read the camera")
                break

            cv2.imshow("Camera test", frame)

            if cv2.waitKey(1) & 0xFF == ord("q"):
                break
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()