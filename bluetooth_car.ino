#include <DHT.h>
#include <Wire.h>
#include <Adafruit_BMP085.h>

#define DHTPIN 2
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

Adafruit_BMP085 bmp;

// -------- GAS SENSORS --------
#define MQ135_PIN A0
#define MQ2_PIN A1

int baselineADC = 0;

// -------- LED --------
#define LED_BLUE   12
#define LED_YELLOW 11
#define LED_WHITE  10

// -------- MOTOR --------
int ENA = 8, IN1 = 4, IN2 = 5, IN3 = 6, IN4 = 7, ENB = 9;

// -------- BLUETOOTH --------
char cmd = 'S';
int speedVal = 150;
int autoSpeed = 150;

// -------- TIMERS --------
unsigned long lastCmdTime = 0;
unsigned long lastSensorTime = 0;
unsigned long lastBlinkTime = 0;

bool whiteLedState = false;
bool isMoving = false;

const unsigned long FAILSAFE_TIME = 700;
const unsigned long SENSOR_INTERVAL = 300;
const unsigned long BLINK_INTERVAL = 400;

// -------- VARIABLES --------
float temp, hum, pressure;
int mq135_raw, mq2_raw, gasIndex;
String gasType;

void setup() {
  Serial.begin(9600);
  Serial1.begin(9600);

  dht.begin();
  bmp.begin();

  pinMode(MQ135_PIN, INPUT);
  pinMode(MQ2_PIN, INPUT);

  pinMode(LED_BLUE, OUTPUT);
  pinMode(LED_YELLOW, OUTPUT);
  pinMode(LED_WHITE, OUTPUT);

  pinMode(ENA, OUTPUT); pinMode(ENB, OUTPUT);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);

  stopCar();

  // MQ135 Calibration
  delay(2000);
  long sum = 0;
  for(int i=0;i<50;i++){
    sum += analogRead(MQ135_PIN);
    delay(20);
  }
  baselineADC = sum/50;
}

void loop() {

  // -------- BLUETOOTH CONTROL (ANTI-FLOOD FIX) --------
  if (Serial1.available()) {
    cmd = Serial1.read();

    // CLEAR BUFFER (VERY IMPORTANT)
    while (Serial1.available()) Serial1.read();

    lastCmdTime = millis();

    if (cmd == 'F') forward();
    else if (cmd == 'B') backward();
    else if (cmd == 'L') left();
    else if (cmd == 'R') right();
    else if (cmd == 'S') stopCar();

    else if (cmd == '0') speedVal = 0;
    else if (cmd == '1') speedVal = 80;
    else if (cmd == '2') speedVal = 150;
    else if (cmd == '3') speedVal = 200;
    else if (cmd == '4') speedVal = 255;
  }

  // -------- FAILSAFE --------
  if (isMoving && millis() - lastCmdTime > FAILSAFE_TIME) {
    stopCar();
  }

  // -------- SENSOR UPDATE --------
  if (millis() - lastSensorTime >= SENSOR_INTERVAL) {
    lastSensorTime = millis();

    temp = dht.readTemperature();
    hum = dht.readHumidity();
    pressure = bmp.readPressure()/100.0;

    mq135_raw = analogRead(MQ135_PIN);
    mq2_raw = analogRead(MQ2_PIN);

    // MQ135 processing
    int gasDiff = mq135_raw - baselineADC;
    if (gasDiff < 0) gasDiff = 0;

    if (gasDiff > 50) gasDiff = 50;
    float scaled = gasDiff * 8;
    if (scaled > 400) scaled = 400;

    gasIndex = (int)scaled;

    // GAS DETECTION
    gasType = "";
    if(mq2_raw > 400) gasType += "Smoke ";
    else if(mq2_raw > 250) gasType += "Gas ";

    if(gasIndex > 300) gasType += "Pollution ";

    if(gasType=="") gasType = "Normal";

    // LED + SPEED
    if (gasIndex < 150) {
      setLED(HIGH, LOW, LOW);
      autoSpeed = speedVal;
    }
    else if (gasIndex < 300) {
      setLED(LOW, HIGH, LOW);
      autoSpeed = speedVal;
    }
    else {
      autoSpeed = speedVal / 2;

      if (millis() - lastBlinkTime >= BLINK_INTERVAL) {
        lastBlinkTime = millis();
        whiteLedState = !whiteLedState;
      }
      setLED(LOW, LOW, whiteLedState);
    }
  }

  // -------- ALWAYS SEND DATA (KEY FIX) --------
  Serial1.print("T:"); Serial1.print(temp);
  Serial1.print(" H:"); Serial1.print(hum);
  Serial1.print(" P:"); Serial1.print(pressure);
  Serial1.print(" MQ2:"); Serial1.print(mq2_raw);
  Serial1.print(" MQ135:"); Serial1.print(mq135_raw);
  Serial1.print(" AQI:"); Serial1.print(gasIndex);
  Serial1.print(" "); Serial1.println(gasType);

  // -------- MOTOR SPEED --------
  applyMotorSpeed();

  delay(80); // STABILITY FIX
}

// -------- LED --------
void setLED(bool b, bool y, bool w){
  digitalWrite(LED_BLUE,b);
  digitalWrite(LED_YELLOW,y);
  digitalWrite(LED_WHITE,w);
}

// -------- MOTOR --------
void forward(){ digitalWrite(IN1,HIGH); digitalWrite(IN2,LOW); digitalWrite(IN3,HIGH); digitalWrite(IN4,LOW); isMoving=true; }
void backward(){ digitalWrite(IN1,LOW); digitalWrite(IN2,HIGH); digitalWrite(IN3,LOW); digitalWrite(IN4,HIGH); isMoving=true; }
void left(){ digitalWrite(IN1,LOW); digitalWrite(IN2,HIGH); digitalWrite(IN3,HIGH); digitalWrite(IN4,LOW); isMoving=true; }
void right(){ digitalWrite(IN1,HIGH); digitalWrite(IN2,LOW); digitalWrite(IN3,LOW); digitalWrite(IN4,HIGH); isMoving=true; }
void stopCar(){ digitalWrite(IN1,LOW); digitalWrite(IN2,LOW); digitalWrite(IN3,LOW); digitalWrite(IN4,LOW); analogWrite(ENA,0); analogWrite(ENB,0); isMoving=false; }

void applyMotorSpeed(){
  if(isMoving){
    analogWrite(ENA,autoSpeed);
    analogWrite(ENB,autoSpeed);
  }
}