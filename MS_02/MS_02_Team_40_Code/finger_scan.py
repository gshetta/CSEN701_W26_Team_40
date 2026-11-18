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
    """Return the most common detected count, or None."""
    votes = []
    start = time.monotonic()

    while True:
        elapsed = time.monotonic() - start

        if elapsed >= seconds:
            break

        ok, frame = cap.read()

        if not ok:
            return None

        frame = cv2.flip(frame, 1)
        rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
        result = hands.process(rgb)

        if result.multi_hand_landmarks:
            hand = result.multi_hand_landmarks[0]
            mp_draw.draw_landmarks(
                frame, hand, mp_hands.HAND_CONNECTIONS
            )
            votes.append(count_fingers(hand))

        remaining = max(0.0, seconds - elapsed)

        cv2.putText(
            frame, f"SCANNING... {remaining:.1f}s", (20, 50),
            cv2.FONT_HERSHEY_SIMPLEX,
            1.2, (0, 200, 255), 3,
        )
        cv2.imshow("Finger scan", frame)
        cv2.waitKey(1)

    if len(votes) < MIN_VOTES:
        return None

    return Counter(votes).most_common(1)[0][0]


def main():
    cap = open_camera()
    last_result = "Press SPACE to scan, q to quit"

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
                    frame, last_result, (20, 50),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    0.9, (0, 255, 0), 2,
                )
                cv2.imshow("Finger scan", frame)

                key = cv2.waitKey(1) & 0xFF

                if key == ord("q"):
                    break

                if key == ord(" "):
                    count = scan_fingers(cap, hands)

                    if count is None:
                        last_result = "Scan failed; try again (SPACE)"
                    else:
                        last_result = (
                            f"DETECTED: {count} FINGERS "
                            "(SPACE to rescan)"
                        )

                    print(last_result)
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()