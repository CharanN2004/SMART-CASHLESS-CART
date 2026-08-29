import time
import cv2
import serial
from ultralytics import YOLO

# ============================================================
# MODEL
# ============================================================

MODEL_PATH = r"runs\product_detection\weights\best.pt"

model = YOLO(MODEL_PATH)

print("\n========== TRAINED CLASSES ==========")

for class_id, class_name in model.names.items():
    print(f"{class_id} -> {class_name}")

print("=====================================\n")


# ============================================================
# CLASS CONFIDENCE
# ============================================================

CLASS_THRESHOLDS = {
    0: 0.90,   # Banana
    1: 0.55,   # Candle
    2: 0.90,   # Milk
    3: 0.90    # Tomato
}


# ============================================================
# SERIAL
# ============================================================

arduino = serial.Serial(
    "COM3",
    9600,
    timeout=1
)

time.sleep(2)

arduino.reset_input_buffer()

print("====================================")
print("SMART CART PYTHON SYSTEM READY")
print("Waiting for RFID...")
print("====================================")


# ============================================================
# VALID PRODUCTS
# ============================================================

VALID_PRODUCTS = [
    "BANANA",
    "MILK",
    "TOMATO",
    "CANDLE"
]


# ============================================================
# CAMERA VERIFICATION
# ============================================================

def verify_product(expected_product):

    print()
    print("====================================")
    print("CAMERA VERIFICATION")
    print("EXPECTED:", expected_product)
    print("====================================")

    cap = cv2.VideoCapture(0, cv2.CAP_DSHOW)

    if not cap.isOpened():

        print("ERROR: CAMERA COULD NOT BE OPENED")

        return False

    cap.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
    cap.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)

    start_time = time.time()

    matched = False

    while time.time() - start_time < 5:

        ret, frame = cap.read()

        if not ret or frame is None:

            print("ERROR: CAMERA FRAME NOT RECEIVED")

            break

        # ====================================================
        # YOLO PREDICTION
        # ====================================================

        results = model(
            frame,
            conf=0.20,
            verbose=False
        )

        valid_detections = []

        for result in results:

            if result.boxes is None:
                continue

            for box in result.boxes:

                confidence = float(box.conf[0])

                class_id = int(box.cls[0])

                class_name = model.names[class_id].lower()

                required_confidence = CLASS_THRESHOLDS.get(
                    class_id,
                    0.70
                )

                if confidence < required_confidence:
                    continue

                valid_detections.append(
                    (
                        class_id,
                        class_name,
                        confidence,
                        box
                    )
                )

        # ====================================================
        # DISPLAY
        # ====================================================

        cv2.putText(
            frame,
            "EXPECTED: " + expected_product,
            (20, 35),
            cv2.FONT_HERSHEY_SIMPLEX,
            0.8,
            (0, 255, 255),
            2
        )

        # ====================================================
        # NO VALID DETECTION
        # ====================================================

        if len(valid_detections) == 0:

            cv2.putText(
                frame,
                "SEARCHING...",
                (20, 70),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.8,
                (0, 0, 255),
                2
            )

        # ====================================================
        # DETECTIONS
        # ====================================================

        for class_id, class_name, confidence, box in valid_detections:

            x1, y1, x2, y2 = map(
                int,
                box.xyxy[0]
            )

            # =================================================
            # MATCH
            # =================================================

            if class_name.upper() == expected_product:

                box_color = (0, 255, 0)

                matched = True

                text = (
                    "MATCH: "
                    + class_name.upper()
                    + f" {confidence:.2f}"
                )

            # =================================================
            # WRONG PRODUCT
            # =================================================

            else:

                box_color = (255, 0, 0)

                text = (
                    "WRONG: "
                    + class_name.upper()
                    + f" {confidence:.2f}"
                )

            cv2.rectangle(
                frame,
                (x1, y1),
                (x2, y2),
                box_color,
                2
            )

            cv2.putText(
                frame,
                text,
                (x1, max(y1 - 10, 25)),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.7,
                box_color,
                2
            )

        # ====================================================
        # MATCH MESSAGE
        # ====================================================

        if matched:

            cv2.putText(
                frame,
                "PRODUCT MATCHED!",
                (20, 110),
                cv2.FONT_HERSHEY_SIMPLEX,
                0.9,
                (0, 255, 0),
                3
            )

        # ====================================================
        # SHOW CAMERA
        # ====================================================

        cv2.imshow(
            "Smart Cart Verification",
            frame
        )

        key = cv2.waitKey(1) & 0xFF

        if key == ord("q"):

            matched = False

            break

        # Stop immediately after match
        if matched:

            time.sleep(0.5)

            break

    cap.release()

    cv2.destroyAllWindows()

    return matched


# ============================================================
# MAIN LOOP
# ============================================================

while True:

    if arduino.in_waiting > 0:

        raw_data = arduino.readline().decode(
            errors="ignore"
        ).strip()

        if raw_data:

            print(
                "Arduino:",
                raw_data
            )

        # ====================================================
        # IMPORTANT:
        # ONLY PROCESS YOLO COMMAND
        # ====================================================

        if raw_data.startswith("YOLO:"):

            expected_product = raw_data[5:].strip().upper()

            print()
            print("************************************")
            print("RFID PRODUCT:", expected_product)
            print("************************************")

            if expected_product not in VALID_PRODUCTS:

                print(
                    "UNKNOWN PRODUCT COMMAND"
                )

                continue

            # =================================================
            # OPEN CAMERA
            # =================================================

            matched = verify_product(
                expected_product
            )

            # =================================================
            # SEND RESULT TO ARDUINO
            # =================================================

            if matched:

                print()
                print(
                    "✅ YOLO MATCH:",
                    expected_product
                )

                print(
                    "Sending M to Arduino..."
                )

                arduino.write(b"M")

            else:

                print()
                print(
                    "❌ YOLO MISMATCH:",
                    expected_product
                )

                print(
                    "Sending X to Arduino..."
                )

                arduino.write(b"X")

            print()
            print(
                "Waiting for next RFID scan..."
            )
            print()
