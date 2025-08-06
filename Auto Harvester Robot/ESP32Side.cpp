// ESP32 UART Test Code
// Connect ESP32 TX (Pin 16) to Arduino Mega RX0 (Pin 0)
// Connect ESP32 RX (Pin 17) to Arduino Mega TX0 (Pin 1)
// Connect GND between both boards

void setup() {
  // Initialize Serial for debugging (USB)
  Serial.begin(115200);
  // Initialize UART2 for communication with Arduino Mega
  Serial2.begin(9600, SERIAL_8N1, 16, 17);
  delay(1000);
  Serial.println("ESP32 UART Test Started");
}

void loop() {
  // Send message to Arduino Mega
  Serial2.println("Hello from ESP32!");
  Serial.println("Sent: Hello from ESP32!");

  // Wait for response from Arduino Mega
  if (Serial2.available()) {
    String response = Serial2.readStringUntil('\n');
    Serial.print("Received from Mega: ");
    Serial.println(response);
  }

  delay(2000); // Wait 2 seconds before sending again
}