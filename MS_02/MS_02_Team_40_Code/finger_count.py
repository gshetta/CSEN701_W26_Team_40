import math

import cv2
import mediapipe as mp

from camera_config import open_camera

mp_hands = mp.solutions.hands
mp_draw = mp.solutions.drawing_utils


def dist(a, b):
    return math.hypot(a.x - b.x, a.y - b.y)


def count_fingers(hand):
    """Estimate extended fingers using landmark distances."""
    lm = hand.landmark
    wrist = lm[0]
    count = 0

    for tip, pip in ((8, 6), (12, 10), (16, 14), (20, 18)):
        if dist(lm[tip], wrist) > dist(lm[pip], wrist):
            count += 1

    if dist(lm[4], lm[17]) > dist(lm[3], lm[17]):
        count += 1

    return count


def main():
    cap = open_camera()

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
                rgb = cv2.cvtColor(frame, cv2.COLOR_BGR2RGB)
                result = hands.process(rgb)

                text = "No hand"

                if result.multi_hand_landmarks:
                    hand = result.multi_hand_landmarks[0]
                    mp_draw.draw_landmarks(
                        frame, hand, mp_hands.HAND_CONNECTIONS
                    )
                    text = f"Fingers: {count_fingers(hand)}"

                cv2.putText(
                    frame, text, (20, 50),
                    cv2.FONT_HERSHEY_SIMPLEX,
                    1.2, (0, 255, 0), 3,
                )
                cv2.imshow("Finger counter", frame)

                if cv2.waitKey(1) & 0xFF == ord("q"):
                    break
    finally:
        cap.release()
        cv2.destroyAllWindows()


if __name__ == "__main__":
    main()