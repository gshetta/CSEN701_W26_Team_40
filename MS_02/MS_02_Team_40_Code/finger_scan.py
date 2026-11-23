import time
from collections import Counter

import cv2
import mediapipe as mp

from camera_config import open_camera
from finger_count import count_fingers

mp_hands = mp.solutions.hands
mp_draw = mp.solutions.drawing_utils

SCAN_SECONDS = 5
MIN_VOTES = 10


def scan_fingers(cap, hands, seconds=SCAN_SECONDS):
    """Return (count, quit_requested). None means no valid scan."""
    votes = []
    start = time.monotonic()

    while True:
        elapsed = time.monotonic() - start

        if elapsed >= seconds:
            break

        ok, frame = cap.read()

        if not ok:
            print("Can't read the camera")
            return None, True

        frame = cv2.flip(frame, 1)
        rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        result = hands.process(rgb)

        if result.multi_hand_landmarks:
            hand = result.multi_hand_landmarks[0]

            mp_draw.draw_landmarks(
                frame,
                hand,
                mp_hands.HAND_CONNECTIONS,
            )
            votes.append(count_fingers(hand))

        remaining = max(0.0, seconds - elapsed)

        cv2.putText(
            frame,
            f"SCANNING... {remaining:.1f}s",
            (20, 50),
            cv2.FONT_HERSHEY_SIMPLEX,
            1.0,
            (0, 200, 255),
            2,
        )
        cv2.putText(
            frame,
            "q = quit",
            (20, 90),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.7,
            (255, 255, 255),
            2,
        )

        cv2.imshow("Finger scan", frame)

        if cv2.waitKey(1) & 0xFF == ord("q"):
            return None, True

    if len(votes) < MIN_VOTES:
        return None, False

    count = Counter(votes).most_common(1)[0][0]
    return count, False


def main():
    cap = open_camera()
    last_result = "SPACE = scan, q = quit"

    try:
        with mp_hands.Hands(
            max_num_hands=1,
            min_detection_confidence=0.7,
            min_tracking_confidence=0.6,
        ) as hands:
            while True:
                ok, frame = cap.read()

                if not ok:
                    print("Can't read the camera")
                    break

                frame = cv2.flip(frame, 1)

                cv2.putText(
                    frame,
                    last_result,
                    (20, 50),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.8,
                    (0, 255, 0),
                    2,
                )

                cv2.imshow("Finger scan", frame)

                key = cv2.waitKey(1) & 0xFF

                if key == ord("q"):
                    break

                if key == ord(" "):
                    count, quit_requested = scan_fingers(cap, hands)

                    if quit_requested:
                        break

                    if count is None:
                        last_result = "Scan failed; SPACE = retry"
                    else:
                        last_result = (
                            f"DETECTED: {count} fingers; SPACE = rescan"
                        )

                    print(last_result)
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()