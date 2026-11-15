import cv2

cap = cv2.VideoCapture(0)  # 0 = built-in webcam
while True:
    ok, frame = cap.read()
    if not ok:
        print("Can't read the camera")
        break
    cv2.imshow("Camera test", frame)
    if cv2.waitKey(1) & 0xFF == ord('q'):
        break
cap.release()
cv2.destroyAllWindows()