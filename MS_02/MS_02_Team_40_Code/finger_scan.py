import time
from collections import Counter

import cv2
import mediapipe as mp

from finger_count import count_fingers  # reuses your existing function

mp_hands = mp.solutions.hands
mp_draw = mp.solutions.drawing_utils

SCAN_SECONDS = 5
MIN_VOTES = 10  # need at least this many detections, else the scan fails


def scan_fingers(cap, hands, seconds=SCAN_SECONDS):
    """Watch the camera for `seconds`, return the most common finger count
    (or None if no hand was seen long enough)."""
    votes = []
    start = time.time()

    while True:
        elapsed = time.time() - start
        if elapsed >= seconds:
            break

        ok, frame = cap.read()
        if not ok:
            return None
        frame = cv2.flip(frame, 1)
        result = hands.process(cv2.cvtColor(frame, cv2.COLOR_BGR2RGB))

        if result.multi_hand_landmarks:
            hand = result.multi_hand_landmarks[0]
            mp_draw.draw_landmarks(frame, hand, mp_hands.HAND_CONNECTIONS)
            votes.append(count_fingers(hand))

        remaining = seconds - elapsed
        cv2.putText(frame, "SCANNING... {:.1f}s".format(remaining), (20, 50),
                    cv2.FONT_HERSHEY_SIMPLEX, 1.2, (0, 200, 255), 3)
        cv2.imshow("Finger scan", frame)
        cv2.waitKey(1)

    if len(votes) < MIN_VOTES:
        return None
    return Counter(votes).most_common(1)[0][0]


def main():
    cap = cv2.VideoCapture(0)
    last_result = "Press SPACE to scan, q to quit"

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
            cv2.putText(frame, last_result, (20, 50),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.9, (0, 255, 0), 2)
            cv2.imshow("Finger scan", frame)

            key = cv2.waitKey(1) & 0xFF
            if key == ord('q'):
                break
            if key == ord(' '):
                count = scan_fingers(cap, hands)
                if count is None:
                    last_result = "No hand detected, try again (SPACE)"
                else:
                    last_result = "DETECTED: {} FINGERS (SPACE to rescan)".format(count)
                print(last_result)

    cap.release()
    cv2.destroyAllWindows()


if __name__ == "__main__":
    main()