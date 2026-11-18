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


def main():
    camera_index = 0

    while True:
        print("\n===== M2 VISION TESTS =====")
        print(f"Selected camera index: {camera_index}")

        for key, (label, _) in TESTS.items():
            print(f"{key} - {label}")

        print("c - Change camera index")
        print("q - Quit")

        choice = input("Select: ").strip().lower()

        if choice == "q":
            break

        if choice == "c":
            value = input("Camera index: ").strip()

            try:
                new_index = int(value)

                if new_index < 0:
                    raise ValueError

                camera_index = new_index
            except ValueError:
                print("Enter a whole number of 0 or greater.")

            continue

        if choice not in TESTS:
            print("Choose one of the listed options.")
            continue

        label, filename = TESTS[choice]
        script = PROJECT_DIR / filename

        if not script.is_file():
            print(f"Missing file: {filename}")
            continue

        print(f"\nStarting: {label}")
        print("Close the test with q to return to this menu.")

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

            if result.returncode != 0:
                print(
                    f"Test exited with code {result.returncode}. "
                    "Check the messages above."
                )
        except KeyboardInterrupt:
            print("\nTest interrupted.")


if __name__ == "__main__":
    main()