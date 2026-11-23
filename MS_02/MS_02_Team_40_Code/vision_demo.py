from pathlib import Path
import subprocess
import sys

PROJECT_DIR = Path(__file__).resolve().parent

TESTS = {
    "1": ("Camera preview", "test_cam.py"),
    "2": ("Live finger counting", "finger_count.py"),
    "3": ("Timed finger scan", "finger_scan.py"),
    "4": ("Color calibration", "hsv_tuner.py"),
    "5": ("Joint-angle experiment", "arm_angles.py"),
    "6": ("Hold experiment — simulated distance", "hold_test.py"),
}


def run_script(filename, camera_index):
    script = PROJECT_DIR / filename

    if not script.is_file():
        print(f"Missing file: {filename}")
        return False

    try:
        result = subprocess.run(
            [
                sys.executable,
                str(script),
                "--camera",
                str(camera_index),
            ],
            cwd=PROJECT_DIR,
            check=False,
        )
    except KeyboardInterrupt:
        print("\nTest interrupted.")
        return False

    if result.returncode != 0:
        print(f"Test exited with code {result.returncode}.")
        return False

    return True


def choose_camera():
    while True:
        value = input(
            "\nCamera index to preview "
            "(0, 1, 2, ...; q to cancel): "
        ).strip().lower()

        if value == "q":
            return None

        try:
            camera_index = int(value)

            if camera_index < 0:
                raise ValueError
        except ValueError:
            print("Enter a whole number of 0 or greater.")
            continue

        print("Opening preview.")
        print("Press q in the preview window to close it.")

        if not run_script("test_cam.py", camera_index):
            continue

        answer = input(
            "Did the preview show your EXTERNAL USB camera? "
            "(yes/no): "
        ).strip().lower()

        if answer in ("yes", "y"):
            return camera_index

        print("Check the external camera connection or try another index.")


def main():
    print("Connect your external USB camera before continuing.")

    camera_index = choose_camera()

    if camera_index is None:
        return

    while True:
        print("\n===== M2 VISION TESTS =====")
        print(f"Verified external camera index: {camera_index}")

        for key, (label, _) in TESTS.items():
            print(f"{key} - {label}")

        print("c - Select and verify another camera")
        print("q - Quit")

        choice = input("Select: ").strip().lower()

        if choice == "q":
            break

        if choice == "c":
            selected = choose_camera()

            if selected is not None:
                camera_index = selected

            continue

        if choice not in TESTS:
            print("Choose one of the listed options.")
            continue

        label, filename = TESTS[choice]

        print(f"\nStarting: {label}")
        print("Press q in the camera window to return to the menu.")

        run_script(filename, camera_index)


if __name__ == "__main__":
    main()