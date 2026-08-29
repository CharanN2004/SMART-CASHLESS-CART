// =====================================================
// EM18 RFID SMART SHOPPING CART
// Arduino Mega 2560
//
// FLOW:
//
// RFID SCAN
//     |
//     v
// Arduino identifies product
//     |
//     v
// Send YOLO:PRODUCT to Python
//     |
//     v
// Python opens webcam
//     |
//     v
// YOLO verifies product
//     |
//     +---- M ----> Arduino adds item
//     |
//     +---- X ----> Arduino rejects item
//
// CHECKOUT
//     |
//     v
// Expected cart weight vs LOAD CELL weight
//     |
//     v
// Bill generated only if weight matches
//     |
//     v
// GSM sends bill SMS
//
// =====================================================


// =====================================================
// LIBRARIES
// =====================================================

#include <HX711.h>
#include <LiquidCrystal.h>


// =====================================================
// PINS
// =====================================================

// EM18 RFID
// Connected to Serial1
// Mega RX1 = 19
// Mega TX1 = 18

#define DET_PIN       2

// Buttons
#define REMOVE_BTN    3
#define CHECKOUT_BTN  4

// Buzzer
#define BUZZER_PIN    5


// =====================================================
// HX711
// =====================================================

#define DT   6
#define SCK  7

HX711 scale;


// =====================================================
// LCD
//
// RS = 13
// EN = 12
// D4 = 11
// D5 = 10
// D6 = 9
// D7 = 8
// =====================================================

LiquidCrystal lcd(13, 12, 11, 10, 9, 8);


// =====================================================
// GSM
//
// Arduino Mega Serial2
//
// RX2 = 17
// TX2 = 16
//
// IMPORTANT:
// Mega hardware serial numbering:
// Serial2 RX = pin 17
// Serial2 TX = pin 16
// =====================================================
//
// Wiring:
//
// GSM TX -> Mega RX2 (17)
// GSM RX -> Mega TX2 (16)
// GSM GND -> Mega GND
//
// =====================================================

// Customer phone number
String CUSTOMER_PHONE = "+917675903223";


// =====================================================
// LOAD CELL CALIBRATION
// =====================================================

float known_weight = 500.0;
float raw_with_weight = 23930.0;

float calibration_factor;


// =====================================================
// LIVE WEIGHT
// =====================================================

float liveWeight = 0;

unsigned long lastWeightDisplay = 0;

const unsigned long WEIGHT_DISPLAY_INTERVAL = 300;


// =====================================================
// PRODUCT HISTORY
// =====================================================

#define MAX_HISTORY 100

String history[MAX_HISTORY];

int historyIndex = 0;


// =====================================================
// RFID
// =====================================================

String tagID = "";

unsigned long lastCardTime = 0;

const unsigned long CARD_COOLDOWN = 2000;


// =====================================================
// YOLO WAITING
// =====================================================

bool waitingForYOLO = false;

String pendingProduct = "";


// =====================================================
// PRODUCT QUANTITIES
// =====================================================

int bananaQty = 0;
int milkQty   = 0;
int tomatoQty = 0;
int candleQty = 0;


// =====================================================
// PRODUCT WEIGHTS
// =====================================================

const int BANANA_WEIGHT = 20;
const int MILK_WEIGHT   = 30;
const int TOMATO_WEIGHT = 50;
const int CANDLE_WEIGHT = 10;


// =====================================================
// PRODUCT PRICES
// =====================================================

const int BANANA_PRICE = 50;
const int MILK_PRICE   = 40;
const int TOMATO_PRICE = 70;
const int CANDLE_PRICE = 20;


// =====================================================
// TOTALS
// =====================================================

int totalWeight = 0;
int totalPrice  = 0;



// =====================================================
// PAYTM / UPI PAYMENT
// =====================================================

// Replace with your actual UPI ID (Paytm, bank-linked, etc.)
String MERCHANT_UPI_ID   = "yourshop@paytm";
String MERCHANT_NAME     = "SmartCart"; 

// =====================================================
// BUZZER
// =====================================================

void shortBeep()
{
    digitalWrite(BUZZER_PIN, HIGH);
    delay(100);
    digitalWrite(BUZZER_PIN, LOW);
}


// =====================================================

void doubleBeep()
{
    for (int i = 0; i < 2; i++)
    {
        digitalWrite(BUZZER_PIN, HIGH);
        delay(100);

        digitalWrite(BUZZER_PIN, LOW);
        delay(100);
    }
}


// =====================================================

void longBeep()
{
    digitalWrite(BUZZER_PIN, HIGH);
    delay(1000);
    digitalWrite(BUZZER_PIN, LOW);
}


// =====================================================
// LCD HOME SCREEN
// =====================================================

void showLiveWeightLCD()
{
    lcd.setCursor(0, 0);

    lcd.print("Weight:        ");

    lcd.setCursor(0, 1);

    if (liveWeight < 0)
    {
        liveWeight = 0;
    }

    lcd.print(liveWeight, 1);
    lcd.print(" g       ");
}


// =====================================================
// LCD MESSAGE
// =====================================================

void lcdMessage(String line1, String line2)
{
    lcd.clear();

    lcd.setCursor(0, 0);
    lcd.print(line1);

    lcd.setCursor(0, 1);
    lcd.print(line2);
}


// =====================================================
// READ LOAD CELL
// =====================================================

void updateLiveWeight()
{
    if (!scale.is_ready())
    {
        return;
    }

    long raw_value = scale.get_value(5);

    liveWeight = raw_value / calibration_factor;

    if (liveWeight < 0)
    {
        liveWeight = 0;
    }

    // Remove tiny noise
    if (liveWeight < 2)
    {
        liveWeight = 0;
    }
}


// =====================================================
// SAVE HISTORY
// =====================================================

void addToHistory(String product)
{
    if (historyIndex < MAX_HISTORY)
    {
        history[historyIndex] = product;
        historyIndex++;
    }
}


// =====================================================
// SHOW CART TOTAL SERIAL
// =====================================================

void showCartTotal()
{
    Serial.println();

    Serial.println("========== CART TOTAL ==========");

    Serial.print("Banana Qty : ");
    Serial.println(bananaQty);

    Serial.print("Milk Qty   : ");
    Serial.println(milkQty);

    Serial.print("Tomato Qty : ");
    Serial.println(tomatoQty);

    Serial.print("Candle Qty : ");
    Serial.println(candleQty);

    Serial.println("--------------------------------");

    Serial.print("EXPECTED TOTAL WEIGHT : ");
    Serial.print(totalWeight);
    Serial.println(" g");

    Serial.print("LIVE LOAD CELL WEIGHT : ");
    Serial.print(liveWeight, 1);
    Serial.println(" g");

    Serial.print("TOTAL PRICE : Rs.");
    Serial.println(totalPrice);

    Serial.println("================================");
}


// =====================================================
// ADD VERIFIED PRODUCT
// =====================================================

void addVerifiedProduct(String product)
{
    if (product == "BANANA")
    {
        bananaQty++;

        totalWeight += BANANA_WEIGHT;
        totalPrice += BANANA_PRICE;

        addToHistory("BANANA");

        Serial.println();
        Serial.println("================================");
        Serial.println("YOLO VERIFICATION : MATCH");
        Serial.println("PRODUCT : BANANA");
        Serial.println("ITEM ADDED SUCCESSFULLY");
        Serial.println("================================");

        Serial.print("QUANTITY : ");
        Serial.println(bananaQty);

        Serial.print("ADDED WEIGHT : ");
        Serial.print(BANANA_WEIGHT);
        Serial.println(" g");

        Serial.print("ADDED PRICE : Rs.");
        Serial.println(BANANA_PRICE);
    }


    else if (product == "MILK")
    {
        milkQty++;

        totalWeight += MILK_WEIGHT;
        totalPrice += MILK_PRICE;

        addToHistory("MILK");

        Serial.println();
        Serial.println("================================");
        Serial.println("YOLO VERIFICATION : MATCH");
        Serial.println("PRODUCT : MILK");
        Serial.println("ITEM ADDED SUCCESSFULLY");
        Serial.println("================================");

        Serial.print("QUANTITY : ");
        Serial.println(milkQty);

        Serial.print("ADDED WEIGHT : ");
        Serial.print(MILK_WEIGHT);
        Serial.println(" g");

        Serial.print("ADDED PRICE : Rs.");
        Serial.println(MILK_PRICE);
    }


    else if (product == "TOMATO")
    {
        tomatoQty++;

        totalWeight += TOMATO_WEIGHT;
        totalPrice += TOMATO_PRICE;

        addToHistory("TOMATO");

        Serial.println();
        Serial.println("================================");
        Serial.println("YOLO VERIFICATION : MATCH");
        Serial.println("PRODUCT : TOMATO");
        Serial.println("ITEM ADDED SUCCESSFULLY");
        Serial.println("================================");

        Serial.print("QUANTITY : ");
        Serial.println(tomatoQty);

        Serial.print("ADDED WEIGHT : ");
        Serial.print(TOMATO_WEIGHT);
        Serial.println(" g");

        Serial.print("ADDED PRICE : Rs.");
        Serial.println(TOMATO_PRICE);
    }


    else if (product == "CANDLE")
    {
        candleQty++;

        totalWeight += CANDLE_WEIGHT;
        totalPrice += CANDLE_PRICE;

        addToHistory("CANDLE");

        Serial.println();
        Serial.println("================================");
        Serial.println("YOLO VERIFICATION : MATCH");
        Serial.println("PRODUCT : CANDLE");
        Serial.println("ITEM ADDED SUCCESSFULLY");
        Serial.println("================================");

        Serial.print("QUANTITY : ");
        Serial.println(candleQty);

        Serial.print("ADDED WEIGHT : ");
        Serial.print(CANDLE_WEIGHT);
        Serial.println(" g");

        Serial.print("ADDED PRICE : Rs.");
        Serial.println(CANDLE_PRICE);
    }


    // SUCCESS BEEP
    shortBeep();


    // LCD
    lcdMessage("ITEM VERIFIED", product);

    delay(1000);

    showLiveWeightLCD();


    // SERIAL CART TOTAL
    showCartTotal();
}


// =====================================================
// PROCESS PYTHON / YOLO RESPONSE
// =====================================================

void processYOLOResponse()
{
    while (Serial.available())
    {
        char response = Serial.read();


        // =============================================
        // MATCH
        // =============================================

        if (response == 'M')
        {
            if (waitingForYOLO)
            {
                Serial.println();
                Serial.println("PYTHON RESPONSE : MATCH");

                addVerifiedProduct(pendingProduct);

                waitingForYOLO = false;

                pendingProduct = "";
            }
        }


        // =============================================
        // MISMATCH
        // =============================================

        else if (response == 'X')
        {
            if (waitingForYOLO)
            {
                Serial.println();
                Serial.println("================================");

                Serial.println("YOLO VERIFICATION : MISMATCH");

                Serial.print("EXPECTED : ");
                Serial.println(pendingProduct);

                Serial.println("ITEM NOT ADDED");

                Serial.println("================================");


                lcdMessage("ITEM MISMATCH", "NOT ADDED");


                doubleBeep();

                delay(1000);

                showLiveWeightLCD();


                waitingForYOLO = false;

                pendingProduct = "";
            }
        }
    }
}


// =====================================================
// REMOVE LAST ITEM
// =====================================================

void removeLastItem()
{
    if (historyIndex <= 0)
    {
        Serial.println("NO ITEM TO REMOVE");

        lcdMessage("NO ITEM", "TO REMOVE");

        delay(1000);

        showLiveWeightLCD();

        return;
    }


    historyIndex--;

    String lastItem = history[historyIndex];


    if (lastItem == "BANANA" && bananaQty > 0)
    {
        bananaQty--;

        totalWeight -= BANANA_WEIGHT;

        totalPrice -= BANANA_PRICE;
    }


    else if (lastItem == "MILK" && milkQty > 0)
    {
        milkQty--;

        totalWeight -= MILK_WEIGHT;

        totalPrice -= MILK_PRICE;
    }


    else if (lastItem == "TOMATO" && tomatoQty > 0)
    {
        tomatoQty--;

        totalWeight -= TOMATO_WEIGHT;

        totalPrice -= TOMATO_PRICE;
    }


    else if (lastItem == "CANDLE" && candleQty > 0)
    {
        candleQty--;

        totalWeight -= CANDLE_WEIGHT;

        totalPrice -= CANDLE_PRICE;
    }


    Serial.println();

    Serial.println("ITEM REMOVED");

    Serial.print("REMOVED : ");
    Serial.println(lastItem);


    lcdMessage("ITEM REMOVED", lastItem);


    doubleBeep();

    delay(1000);


    showLiveWeightLCD();

    showCartTotal();
}


// =====================================================
// GSM INITIALIZATION
// =====================================================

void initializeGSM()
{
    Serial.println();

    Serial.println("================================");
    Serial.println("INITIALIZING GSM...");
    Serial.println("================================");


    // Start GSM
    Serial2.begin(9600);

    delay(2000);


    // Test GSM
    Serial2.println("AT");

    delay(1000);


    // Disable command echo
    Serial2.println("ATE0");

    delay(1000);


    // SMS text mode
    Serial2.println("AT+CMGF=1");

    delay(1000);


    Serial.println("GSM INITIALIZED");

    Serial.println("================================");
}


// =====================================================
// SEND BILL SMS
// =====================================================

void sendBillSMS()
{
    Serial.println();

    Serial.println("================================");
    Serial.println("SENDING BILL SMS...");
    Serial.println("================================");


    // SMS text mode
    Serial2.println("AT+CMGF=1");

    delay(500);


    // Set recipient number
    Serial2.print("AT+CMGS=\"");

    Serial2.print(CUSTOMER_PHONE);

    Serial2.println("\"");

    delay(1500);


    // =================================================
    // SMS CONTENT
    // =================================================

    Serial2.println("SMART SHOPPING CART");

    Serial2.println("--------------------");


    Serial2.print("Banana: ");
    Serial2.println(bananaQty);


    Serial2.print("Milk: ");
    Serial2.println(milkQty);


    Serial2.print("Tomato: ");
    Serial2.println(tomatoQty);


    Serial2.print("Candle: ");
    Serial2.println(candleQty);


    Serial2.println("--------------------");


    Serial2.print("Expected Weight: ");
    Serial2.print(totalWeight);
    Serial2.println(" g");


    Serial2.print("Actual Weight: ");
    Serial2.print(liveWeight, 1);
    Serial2.println(" g");


    Serial2.print("Bill Amount: Rs.");
    Serial2.println(totalPrice);


    Serial2.println("--------------------");


    // =================================================
    // PAYTM / UPI PAYMENT LINK
    // =================================================

    String upiLink =
        "upi://pay?pa=" + MERCHANT_UPI_ID +
        "&pn=" + MERCHANT_NAME +
        "&am=" + String(totalPrice) +
        "&cu=INR" +
        "&tn=SmartCartBill";

    Serial2.println("Pay now:");
    Serial2.println(upiLink);


    Serial2.println("--------------------");


    Serial2.println("WEIGHT VERIFIED");

    Serial2.println("BILL GENERATED");

    Serial2.println("Thank You!");


    // =================================================
    // CTRL + Z
    // =================================================

    Serial2.write(26);


    // Wait for GSM to send SMS
    delay(5000);


    Serial.println("BILL SMS SENT WITH PAYMENT LINK");

    Serial.println("================================");
}


// =====================================================
// CHECKOUT
// =====================================================

void checkout()
{
    // Update latest load-cell reading
    updateLiveWeight();


    Serial.println();

    Serial.println("================================");
    Serial.println("      CHECKOUT VERIFICATION");
    Serial.println("================================");


    Serial.print("EXPECTED CART WEIGHT : ");

    Serial.print(totalWeight);

    Serial.println(" g");


    Serial.print("LOAD CELL WEIGHT     : ");

    Serial.print(liveWeight, 1);

    Serial.println(" g");


    Serial.println("--------------------------------");


    // =================================================
    // LCD CHECKOUT SCREEN
    // =================================================

    lcd.clear();


    lcd.setCursor(0, 0);

    lcd.print("Expected:");

    lcd.print(totalWeight);

    lcd.print("g");


    lcd.setCursor(0, 1);

    lcd.print("Actual:");

    lcd.print(liveWeight, 1);

    lcd.print("g");


    delay(1500);


    // =================================================
    // WEIGHT TOLERANCE
    // =================================================

    float tolerance = 15.0;


    // =================================================
    // WEIGHT MATCH
    // =================================================

    if (fabs(liveWeight - totalWeight) <= tolerance)
    {
        Serial.println("WEIGHT MATCH SUCCESSFUL");


        Serial.println();

        Serial.println("================================");

        Serial.println("          FINAL BILL");

        Serial.println("================================");


        Serial.print("Banana Qty : ");

        Serial.println(bananaQty);


        Serial.print("Milk Qty   : ");

        Serial.println(milkQty);


        Serial.print("Tomato Qty : ");

        Serial.println(tomatoQty);


        Serial.print("Candle Qty : ");

        Serial.println(candleQty);


        Serial.println("--------------------------------");


        Serial.print("TOTAL WEIGHT : ");

        Serial.print(liveWeight, 1);

        Serial.println(" g");


        Serial.print("TOTAL AMOUNT : Rs.");

        Serial.println(totalPrice);


        Serial.println("================================");

        Serial.println("THANK YOU");

        Serial.println("================================");


        // =================================================
        // LCD
        // =================================================

        lcdMessage("WEIGHT MATCH", "BILL OK");


        // SUCCESS BEEP
        longBeep();


        delay(1000);


        // =================================================
        // SEND BILL SMS
        // =================================================

        sendBillSMS();


        delay(1500);


        // =================================================
        // SHOW FINAL BILL ON LCD
        // =================================================

        lcd.clear();


        lcd.setCursor(0, 0);

        lcd.print("Total Rs.");

        lcd.print(totalPrice);


        lcd.setCursor(0, 1);

        lcd.print("Weight ");

        lcd.print(liveWeight, 1);

        lcd.print("g");
    }


    // =================================================
    // WEIGHT MISMATCH
    // =================================================

    else
    {
        Serial.println("WEIGHT MISMATCH DETECTED!");

        Serial.println("BILL NOT GENERATED");


        Serial.print("Difference : ");

        Serial.print(
            fabs(liveWeight - totalWeight),
            1
        );

        Serial.println(" g");


        lcdMessage("WEIGHT ERROR", "BILL BLOCKED");


        doubleBeep();

        delay(200);


        doubleBeep();


        delay(1500);


        showLiveWeightLCD();
    }
}


// =====================================================
// SETUP
// =====================================================

void setup()
{
    // =================================================
    // USB SERIAL
    // Python communication
    // =================================================

    Serial.begin(9600);


    // =================================================
    // EM18 RFID
    // =================================================

    Serial1.begin(9600);


    // =================================================
    // GSM
    // Serial2
    // =================================================

    initializeGSM();


    // =================================================
    // PINS
    // =================================================

    pinMode(DET_PIN, INPUT);

    pinMode(REMOVE_BTN, INPUT_PULLUP);

    pinMode(CHECKOUT_BTN, INPUT_PULLUP);


    pinMode(BUZZER_PIN, OUTPUT);

    digitalWrite(BUZZER_PIN, LOW);


    // =================================================
    // LCD
    // =================================================

    lcd.begin(16, 2);


    lcd.clear();


    lcd.setCursor(0, 0);

    lcd.print("SMART CART");


    lcd.setCursor(0, 1);

    lcd.print("Starting...");


    delay(1000);


    // =================================================
    // LOAD CELL
    // =================================================

    scale.begin(DT, SCK);


    delay(1000);


    lcd.clear();


    lcd.setCursor(0, 0);

    lcd.print("Remove weight");


    lcd.setCursor(0, 1);

    lcd.print("Taring...");


    delay(2000);


    scale.tare();


    // =================================================
    // CALIBRATION
    // =================================================

    calibration_factor =
        raw_with_weight / known_weight;


    // =================================================
    // SERIAL INFORMATION
    // =================================================

    Serial.println("======================================");

    Serial.println("       SMART SHOPPING CART");

    Serial.println("         EM18 RFID READY");

    Serial.println("======================================");


    Serial.println();


    Serial.println("Products:");


    Serial.println("BANANA  -> 20g -> Rs.50");

    Serial.println("MILK    -> 30g -> Rs.40");

    Serial.println("TOMATO  -> 50g -> Rs.70");

    Serial.println("CANDLE  -> 10g -> Rs.20");


    Serial.println();


    Serial.print("Calibration Factor : ");

    Serial.println(
        calibration_factor,
        4
    );


    Serial.println();


    Serial.println("GSM SMS ENABLED");

    Serial.print("SMS NUMBER : ");

    Serial.println(CUSTOMER_PHONE);


    Serial.println();


    Serial.println("Scan RFID card...");

    Serial.println("======================================");


    // =================================================
    // LCD READY
    // =================================================

    lcdMessage("SMART CART", "READY");


    delay(1500);


    showLiveWeightLCD();
}


// =====================================================
// LOOP
// =====================================================

void loop()
{
    // =================================================
    // CONTINUOUS LOAD CELL READING
    // =================================================

    if (
        millis() - lastWeightDisplay
        >= WEIGHT_DISPLAY_INTERVAL
    )
    {
        lastWeightDisplay = millis();


        updateLiveWeight();


        // =================================================
        // SHOW LIVE WEIGHT ON LCD
        // =================================================

        if (!waitingForYOLO)
        {
            showLiveWeightLCD();
        }


        // =================================================
        // IMPORTANT
        //
        // DO NOT PRINT LIVE WEIGHT TO SERIAL.
        //
        // Python uses Serial USB.
        // Printing continuous weight here would appear
        // on Python side.
        // =================================================
    }


    // =================================================
    // PYTHON / YOLO RESPONSE
    // =================================================

    processYOLOResponse();


    // =================================================
    // REMOVE BUTTON
    // =================================================

    if (digitalRead(REMOVE_BTN) == LOW)
    {
        if (!waitingForYOLO)
        {
            removeLastItem();
        }
        else
        {
            Serial.println("WAITING FOR YOLO...");
        }


        delay(500);
    }


    // =================================================
    // CHECKOUT BUTTON
    // =================================================

    if (digitalRead(CHECKOUT_BTN) == LOW)
    {
        if (!waitingForYOLO)
        {
            checkout();
        }
        else
        {
            Serial.println(
                "WAITING FOR YOLO VERIFICATION..."
            );


            lcdMessage(
                "WAITING YOLO",
                "PLEASE WAIT"
            );


            delay(1000);


            showLiveWeightLCD();
        }


        delay(1000);
    }


    // =================================================
    // RFID
    // =================================================

    if (
        !waitingForYOLO &&
        Serial1.available()
    )
    {
        tagID = "";


        delay(50);


        while (Serial1.available())
        {
            char c = Serial1.read();


            if (
                c != '\r' &&
                c != '\n'
            )
            {
                tagID += c;
            }
        }


        tagID.trim();

        tagID.toUpperCase();


        // =================================================
        // RFID RECEIVED
        // =================================================

        if (tagID.length() > 0)
        {
            Serial.println();


            Serial.print("FULL RFID ID : ");

            Serial.println(tagID);


            pendingProduct = "";


            // =================================================
            // BANANA
            // =================================================

            if (
                tagID.endsWith("E58221")
            )
            {
                pendingProduct = "BANANA";
            }


            // =================================================
            // MILK
            // =================================================

            else if (
                tagID.endsWith("3A940AF")
            )
            {
                pendingProduct = "MILK";
            }


            // =================================================
            // TOMATO
            // =================================================

            else if (
                tagID.endsWith("3325B")
            )
            {
                pendingProduct = "TOMATO";
            }


            // =================================================
            // CANDLE
            // =================================================

            else if (
                tagID.endsWith("36EA9A3")
            )
            {
                pendingProduct = "CANDLE";
            }


            // =================================================
            // UNKNOWN RFID
            // =================================================

            else
            {
                Serial.println(
                    "PRODUCT : UNKNOWN TAG"
                );


                Serial.println(
                    "Nothing sent to camera."
                );


                lcdMessage(
                    "UNKNOWN RFID",
                    "NOT SENT"
                );


                delay(1000);


                showLiveWeightLCD();


                pendingProduct = "";
            }


            // =================================================
            // SEND PRODUCT TO PYTHON
            // =================================================

            if (pendingProduct != "")
            {
                Serial.println();


                Serial.println(
                    "RFID PRODUCT DETECTED"
                );


                Serial.print(
                    "EXPECTED PRODUCT : "
                );


                Serial.println(
                    pendingProduct
                );


                Serial.println(
                    "WAITING FOR CAMERA VERIFICATION..."
                );


                // IMPORTANT:
                // Python searches for this exact command.

                Serial.print("YOLO:");

                Serial.println(
                    pendingProduct
                );


                // =================================================
                // LCD
                // =================================================

                lcd.clear();


                lcd.setCursor(0, 0);

                lcd.print("SCAN: ");

                lcd.print(
                    pendingProduct
                );


                lcd.setCursor(0, 1);

                lcd.print(
                    "CAMERA CHECK..."
                );


                waitingForYOLO = true;
            }
        }
    }
}