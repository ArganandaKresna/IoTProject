#include <Servo.h>
#include <Stepper.h>

#define ENA 3
#define ENB 13
#define IN1 5
#define IN2 7
#define IN3 9
#define IN4 11

#define STEPPER_IN1 25
#define STEPPER_IN2 27
#define STEPPER_IN3 29
#define STEPPER_IN4 31

#define S1 A14
#define S2 A12
#define S3 A10
#define S4 A8
#define S5 A6

#define SERVO_PIN 15

const int stepsPerRevolution = 2048;

float Kp = 5.0;
float Kd = 0.5;

int error = 0;
int lastError = 0;
int motorSpeed;

int baseSpeed = 100;
int maxSpeed = 200;

Servo myServo;
int servoAngle = 90;
Stepper myStepper(stepsPerRevolution, STEPPER_IN1, STEPPER_IN3, STEPPER_IN2, STEPPER_IN4);
String receivedMessage = "";

int currentMode = 0;

void setMotorSpeeds(int rightSpeed, int leftSpeed);
void stopMotors();
void runStepperCW();
void runStepperCCW();
void lineFollowLogic();
void runMissionSequence();
void checkSerialCommands();
void runMundur(int duration);
void runMaju(int duration);

void setup() {
  pinMode(ENA, OUTPUT);
  pinMode(ENB, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);

  pinMode(S1, INPUT);
  pinMode(S2, INPUT);
  pinMode(S3, INPUT);
  pinMode(S4, INPUT);
  pinMode(S5, INPUT);

  myServo.attach(SERVO_PIN);
  myServo.write(servoAngle);

  myStepper.setSpeed(10);

  Serial.begin(9600);
  Serial2.begin(9600);

  Serial.println("Arduino Mega Diinisialisasi (Mode Standar)");
}

void loop() {
  checkSerialCommands();

  if (currentMode == 2) {
    runMundur(10);
  } else {
    stopMotors();
  }
}

void checkSerialCommands() {
  if (Serial2.available()) {
    char incomingChar = (char)Serial2.read();
    if (incomingChar == '\n') {
      receivedMessage.trim();
      Serial.print("Message received: ");
      Serial.println(receivedMessage);
      
      if (receivedMessage == "stop") {
        Serial.println("Stop activated: Motors stopped.");
        currentMode = 0;
      } else if (receivedMessage == "krg") {
        servoAngle = constrain(servoAngle + 60, 0, 180);
        myServo.write(servoAngle);
        Serial.println("-> Servo Angle Increased");
      } else if (receivedMessage == "jpt") {
        servoAngle = constrain(servoAngle - 60, 0, 180);
        myServo.write(servoAngle);
        Serial.println("-> Servo Angle Decreased");
      } else if (receivedMessage == "turun") {
        Serial.println("-> Stepper motor moving DOWN (CW)");
        runStepperCW();
      } else if (receivedMessage == "naik") {
        Serial.println("-> Stepper motor moving up (CCW)");
        runStepperCCW();
      } else if (receivedMessage == "mndr") {
        Serial.println("Mode 2 activated: Bergerak Mundur");
        currentMode = 2;
      } else if (receivedMessage == "misi") {
        runMissionSequence();
      }
      
      receivedMessage = "";
    } else {
      receivedMessage += incomingChar;
    }
  }
}

void runMissionSequence() {
  Serial.println("===== MISI GABUNGAN DIMULAI =====");
  stopMotors();
  delay(500);

  Serial.println("BAGIAN 1: Mengikuti Garis Awal...");
  while (true) {
    lineFollowLogic();
    
    int s1_val = digitalRead(S1);
    int s5_val = digitalRead(S5);
    
    if ((s1_val == 0) && (s5_val == 0)) {
      Serial.println("Garis persimpangan terdeteksi oleh S1 dan S5. Menghentikan motor.");
      stopMotors();
      break;
    }
    delay(5); 
  }
  
  delay(100);

  Serial.println("TAHAP 1: Menjalankan NAIK + JPT...");
  runStepperCCW();
  delay(200);

  Serial.println("TAHAP 2: Menjalankan 'mndr' selama 1.5 detik dan maju 1 detik");
  runMundur(1500);
  delay(1000);
  runMaju(1000);

  Serial.println("TAHAP 3: Menjalankan TURUN...");
  runStepperCW();
  delay(200);

  Serial.println("TAHAP 4: Menjalankan perintah KRG...");
  servoAngle = constrain(servoAngle + 60, 0, 180);
  myServo.write(servoAngle);

  Serial.println("===== MISI SELESAI =====");
  Serial2.println("MISISELESAI");  // <==== Tambahan baris ini untuk kirim ke ESP32
  currentMode = 0;
}

void runMaju(int duration) {
  // Tahap 1: Maju pelan lurus (500ms)
  Serial.println("-> Maju pelan...");
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, HIGH);
  analogWrite(ENA, 100);  // motor kanan pelan

  digitalWrite(IN3, HIGH);
  digitalWrite(IN4, LOW);
  analogWrite(ENB, 100);  // motor kiri pelan

  delay(500);  // maju pelan selama 0.5 detik

  // Tahap 2: Maju kanan cepat (sisa durasi - 500ms)
  int sisaDurasi = duration - 500;
  if (sisaDurasi > 0) {
    Serial.println("-> Maju kanan kencang...");
    digitalWrite(IN1, HIGH);
    digitalWrite(IN2, LOW);
    analogWrite(ENA, 120);   // motor kanan pelan

    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    analogWrite(ENB, 200);  // motor kiri lebih cepat

    delay(sisaDurasi);  // maju belok kanan
  }

  stopMotors();
}

void runMundur(int duration) {
  // Tahap 1: Mundur pelan lurus (500ms)
  Serial.println("-> Mundur pelan...");
  digitalWrite(IN1, LOW); 
  digitalWrite(IN2, HIGH);
  analogWrite(ENA, 100);  // motor kanan pelan

  digitalWrite(IN3, LOW);
  digitalWrite(IN4, HIGH);
  analogWrite(ENB, 100);  // motor kiri pelan

  delay(500);  // mundur pelan selama 0.5 detik

  // Tahap 2: Mundur kiri cepat (sisa durasi - 500ms)
  int sisaDurasi = duration - 500;
  if (sisaDurasi > 0) {
    Serial.println("-> Mundur kiri kencang...");
    digitalWrite(IN1, HIGH); 
    digitalWrite(IN2, LOW);
    analogWrite(ENA, 200);   // motor kanan kencang mundur

    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    analogWrite(ENB, 120);  // motor kiri lebih pelan

    delay(sisaDurasi);  // mundur belok kiri
  }

  stopMotors();
}


void runStepperCW() {
  unsigned long startTime = millis();
  while (millis() - startTime < 4000) {
    myStepper.step(1);
  }
  digitalWrite(STEPPER_IN1, LOW); digitalWrite(STEPPER_IN2, LOW);
  digitalWrite(STEPPER_IN3, LOW); digitalWrite(STEPPER_IN4, LOW);
}

void runStepperCCW() {
  unsigned long startTime = millis();
  bool jptActionDone = false;

  while (millis() - startTime < 5500) {
    myStepper.step(-1);
    
    if (!jptActionDone) {
      servoAngle = constrain(servoAngle - 60, 0, 180);
      myServo.write(servoAngle);
      jptActionDone = true;
    }
  }
  
  digitalWrite(STEPPER_IN1, LOW); digitalWrite(STEPPER_IN2, LOW);
  digitalWrite(STEPPER_IN3, LOW); digitalWrite(STEPPER_IN4, LOW);
}

void lineFollowLogic() {
  int s1_val = digitalRead(S1);
  int s2_val = digitalRead(S2);
  int s3_val = digitalRead(S3);
  int s4_val = digitalRead(S4);
  int s5_val = digitalRead(S5);

  int active_guide_sensors = s1_val + s2_val + s3_val + s4_val + s5_val;

  if (active_guide_sensors > 0) {
    // ✅ Hitung error dengan bobot posisi sensor
    error = (s1_val * -4) + (s2_val * -2) + (s3_val * 0) + (s4_val * 2) + (s5_val * 4);

    motorSpeed = Kp * error + Kd * (error - lastError);
    lastError = error;

    int rightMotorSpeed = baseSpeed + motorSpeed;
    int leftMotorSpeed = baseSpeed - motorSpeed;

    rightMotorSpeed = constrain(rightMotorSpeed, -maxSpeed, maxSpeed);
    leftMotorSpeed = constrain(leftMotorSpeed, -maxSpeed, maxSpeed);

    setMotorSpeeds(rightMotorSpeed, leftMotorSpeed);

  } else {
    // ❌ Semua sensor tidak melihat garis → robot keluar
    if (lastError > 0) {
      Serial.println("Koreksi mundur kanan");
      setMotorSpeeds(-120, -200);  // Koreksi ke kiri
    } else {
      Serial.println("Koreksi mundur kiri");
      setMotorSpeeds(-200, -120);  // Koreksi ke kanan
    }
  }
}

void setMotorSpeeds(int rightSpeed, int leftSpeed) {
  if (rightSpeed >= 0) {
    digitalWrite(IN1, LOW); 
    digitalWrite(IN2, HIGH); 
    analogWrite(ENA, rightSpeed);
  } else {
    digitalWrite(IN1, HIGH); 
    digitalWrite(IN2, LOW);
    analogWrite(ENA, -rightSpeed);
  }

  if (leftSpeed >= 0) {
    digitalWrite(IN3, HIGH);
    digitalWrite(IN4, LOW);
    analogWrite(ENB, leftSpeed);
  } else {
    digitalWrite(IN3, LOW);
    digitalWrite(IN4, HIGH);
    analogWrite(ENB, -leftSpeed);
  }
}

void stopMotors() {
  analogWrite(ENA, 0);
  analogWrite(ENB, 0);
  digitalWrite(IN1, LOW);
  digitalWrite(IN2, LOW);
  digitalWrite(IN3, LOW);
  digitalWrite(IN4, LOW);
}
