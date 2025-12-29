#include <Wire.h>
#include <DHT.h>

// ==================================================
//               CONFIGURATION & PINS
// ==================================================

// --- Sensors ---
#define DHT_PIN           4       // DHT22 Data Pin
#define DHT_TYPE          DHT22

#define PIN_SOIL          35      // Analog Soil Moisture
#define PIN_LDR           32      // Analog Light Sensor
#define PIN_RAIN          34      // Analog Rain Sensor

#define PIN_TRIG          26      // Ultrasonic Trigger
#define PIN_ECHO          27      // Ultrasonic Echo

// --- Actuators ---
#define PIN_LIGHT_BULB    25      // Relay/MOSFET for Light
#define PIN_PUMP_IRRIG    33      // Irrigation Pump
#define PIN_PUMP_TANK     14      // Tank Filling Pump

// --- Thresholds (Calibrate these to your specific sensors) ---
const int THRESH_LDR_DARK     = 2500; // Value above/below which light turns on
const int THRESH_SOIL_DRY     = 2000; // Threshold for dry soil
const float THRESH_TEMP_HOT   = 30.0; // Celsius
const int THRESH_RAIN_WET     = 500;  // Threshold to detect rain

const int DIST_TANK_FULL      = 20;   // CM (Stop filling)
const int DIST_TANK_LOW       = 40;   // CM (Start filling)

// --- Timing Configuration ---
const unsigned long SAMPLING_INTERVAL = 1000; // Run loop every 1000ms (1 second)

// ==================================================
//               GLOBAL OBJECTS & VARS
// ==================================================

DHT dht(DHT_PIN, DHT_TYPE);
unsigned long previousMillis = 0; // Stores last time loop ran

// Tank Motor State Tracker (for Hysteresis)
bool tankMotorState = false; 

// ==================================================
//               FUNCTION PROTOTYPES
// ==================================================
void readSensorsAndAct();
float getDistanceCM();
void controlSystem(float temp, float soil, float light, float rain, float distance);

// ==================================================
//                      SETUP
// ==================================================
void setup() {
    Serial.begin(9600);
    
    // Initialize Sensors
    dht.begin();
    pinMode(PIN_TRIG, OUTPUT);
    pinMode(PIN_ECHO, INPUT);
    pinMode(PIN_SOIL, INPUT);
    pinMode(PIN_LDR, INPUT);
    pinMode(PIN_RAIN, INPUT);

    // Initialize Actuators (Start OFF for safety)
    pinMode(PIN_LIGHT_BULB, OUTPUT);
    pinMode(PIN_PUMP_IRRIG, OUTPUT);
    pinMode(PIN_PUMP_TANK, OUTPUT);
    
    digitalWrite(PIN_LIGHT_BULB, LOW);
    digitalWrite(PIN_PUMP_IRRIG, LOW);
    digitalWrite(PIN_PUMP_TANK, LOW);

    Serial.println("--- System Started (Optimized) ---");
}

// ==================================================
//                      LOOP
// ==================================================
void loop() {
    // Current time in milliseconds
    unsigned long currentMillis = millis();

    // NON-BLOCKING TIMER: Only run logic if interval has passed
    if (currentMillis - previousMillis >= SAMPLING_INTERVAL) {
        // Save the last time we ran
        previousMillis = currentMillis;

        // Run the main logic
        readSensorsAndAct();
    }
}

// ==================================================
//                  MAIN LOGIC
// ==================================================
void readSensorsAndAct() {
    float tempC    = dht.readTemperature();
    float soilVal  = analogRead(PIN_SOIL);
    float lightVal = analogRead(PIN_LDR);
    float rainVal  = analogRead(PIN_RAIN);
    float distCM   = getDistanceCM();

    // Check for DHT error
    if (isnan(tempC)) {
        Serial.println(F("Error: DHT Read Failed"));
        tempC = 0.0; // Default safety value
    }

    controlSystem(tempC, soilVal, lightVal, rainVal, distCM);

    Serial.printf("T:%.1f | Soil:%.0f | Light:%.0f | Rain:%.0f | Dist:%.1f\n", 
                  tempC, soilVal, lightVal, rainVal, distCM);
}

void controlSystem(float temp, float soil, float light, float rain, float distance) {
    


    if (light > THRESH_LDR_DARK) {  
        digitalWrite(PIN_LIGHT_BULB, HIGH); 
    } else {
        digitalWrite(PIN_LIGHT_BULB, LOW);
    }

    
    if (distance > DIST_TANK_LOW) {
        tankMotorState = true;  // Tank is empty, pump ON
    } else if (distance < DIST_TANK_FULL && distance > 0) {
        tankMotorState = false; // Tank is full, pump OFF
    }
    // Apply state to motor
    digitalWrite(PIN_PUMP_TANK, tankMotorState ? HIGH : LOW);


    
    bool needsWater = (soil < THRESH_SOIL_DRY) || (temp > THRESH_TEMP_HOT);
    bool isRaining  = (rain < THRESH_RAIN_WET); // Assuming Low Analog = Wet

    // Note: Added !isRaining logic. Usually, we don't irrigate if it's raining.
    // Logic: Irrigate if (Needs Water) AND (Not Raining) AND (Tank has Water logic)
    
    // Safety: Don't run irrigation if tank is purely empty (Distance very high)
    bool tankHasWater = (distance < 100); // Example safety limit

    if (needsWater && !isRaining && tankHasWater) {
        digitalWrite(PIN_PUMP_IRRIG, HIGH);
    } else {
        digitalWrite(PIN_PUMP_IRRIG, LOW);
    }
}


float getDistanceCM() {
    // Clear trigger
    digitalWrite(PIN_TRIG, LOW);
    delayMicroseconds(2);
    // Send 10us pulse
    digitalWrite(PIN_TRIG, HIGH);
    delayMicroseconds(10);
    digitalWrite(PIN_TRIG, LOW);


    long duration = pulseIn(PIN_ECHO, HIGH, 30000); 

    if (duration == 0) return -1; // Error or out of range
    return (duration * 0.0343) / 2;
}