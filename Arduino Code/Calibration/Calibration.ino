#include <ESP32Servo.h>

Servo mg995;
int servoPin = 13; 
int stopPWM = 90;    // Stationary point
int speedPWM = 0;    // Full speed (adjust to 180 for opposite direction)
int testTime = 315;  // Default fallback

void setup() {
  Serial.begin(115200);
  mg995.setPeriodHertz(50);
  mg995.attach(servoPin, 500, 2400);
  mg995.write(stopPWM);
  Serial.println("Enter 'g' followed by milliseconds (e.g., g500) and press Enter:");
}

void loop() {
  if (Serial.available() > 0) {
    char c = Serial.read();
    
    if (c == 'g') {
      // Serial.parseInt() looks for the next valid integer in the buffer
      int inputTime = Serial.parseInt(); 
      
      if (inputTime > 0) {
        testTime = inputTime;
      }

      Serial.print("Rotating for "); 
      Serial.print(testTime); 
      Serial.println(" ms...");

       for(int i = 0; i < 6; i++) {
          mg995.write(speedPWM);      // Start moving
          delay(testTime);            // Wait for movement 315ms was optimal
          
          // THE BRAKE: 180 is the opposite of 0
          mg995.write(180);           
          delay(40);                  // Tiny reverse burst (adjust 15-40ms)
          
          mg995.write(stopPWM);       // Final stop
          delay(1000);                // Wait 1s so you can see if it aligned
}
      
      Serial.println("Stopped. Enter next command (e.g., g600):");
    }
  }
}