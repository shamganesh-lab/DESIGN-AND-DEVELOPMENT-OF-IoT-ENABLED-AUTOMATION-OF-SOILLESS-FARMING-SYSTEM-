#include "Stepper.h"
#include <DHT.h>

// Stepper motor setup
const int stepsPerRevolution = 200;
Stepper myStepper1 = Stepper(stepsPerRevolution, A0, A1, A2, A3);
Stepper myStepper2 = Stepper(stepsPerRevolution, 4, 5, 6, 7);

// DHT sensor setup
#define DHTPIN A6
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// WiFi and ThingSpeak via ESP8266
#define ESP_BAUD 115200
#define WIFI_SSID "Hema"
#define WIFI_PASS "123456789"
#define API_KEY "J58OQDLDU4NSNBFC"
#define espSerial Serial3   // Mega: TX3 = 14, RX3 = 15

// GSM setup
char mob_no[] = "9094529855";
char at_flag, echo_flag, net_flag;

int i;
long qq;
int temp_val = 0, humy_val = 0, tds_val = 0, gas_val = 0, soil_val = 0, ph_val = 0;

void gsm_init(void);
void gsm_msg(char mode2);
void delay_m(long k);
void connectWiFi();
void sendDataToThingSpeak(float temp, float hum, float tds, float ph, float soil, float gas);
void sendCommand(const char* cmd, unsigned long timeout);

void setup() {
  Serial.begin(9600);        
  Serial1.begin(9600);       
  espSerial.begin(ESP_BAUD); 

  myStepper1.setSpeed(100);
  myStepper2.setSpeed(100);
  dht.begin();

  gsm_init();
  gsm_msg(4);  

  Serial.println("Connecting to WiFi...");
  connectWiFi();
}

void loop() {
  // Rotate stepper clockwise
  i = 430;
  while (i--) {
    myStepper1.step(1);
    myStepper2.step(1);
  }
  delay_m(20000);

  // Rotate stepper counter-clockwise
  i = 430;
  while (i--) {
    myStepper1.step(-1);
    myStepper2.step(-1);
  }

  // Read sensor values
  float t = dht.readTemperature();
  float h = dht.readHumidity();
  temp_val = int(t * 10);
  humy_val = int(h);
  tds_val = analogRead(A5);
  gas_val = analogRead(A8);
  soil_val = analogRead(A7);
  ph_val = analogRead(A9);

  gsm_msg(1);  

  // Send to ThingSpeak (added gas_val here)
  sendDataToThingSpeak(t, h, tds_val, ph_val / 10.0, soil_val, gas_val);

  delay(16000);  
}

// ------------------- GSM Functions -------------------
void gsm_init(void) {
  at_flag = 1;
  while (at_flag) {
    Serial1.println("AT");
    while (Serial1.available() > 0) {
      if (Serial1.find("OK")) at_flag = 0;
    }
    delay(1000);
  }

  echo_flag = 1;
  while (echo_flag) {
    Serial1.println("ATE0");
    while (Serial1.available() > 0) {
      if (Serial1.find("OK")) echo_flag = 0;
    }
    delay(1000);
  }

  net_flag = 1;
  while (net_flag) {
    Serial1.println("AT+CPIN?");
    while (Serial1.available() > 0) {
      if (Serial1.find("+CPIN: READY")) net_flag = 0;
    }
    delay(1000);
  }

  delay(500);
}

void gsm_msg(char mode2) {
  Serial1.print("AT+CMGF=1\r\n");
  delay(500);
  Serial1.print("AT+CMGS=\"");
  Serial1.print(mob_no);
  Serial1.println("\"");
  delay(500);

  if (mode2 == 1) {
    float tempC = temp_val / 10.0;
    String tempStatus = (tempC < 18) ? "Low" : (tempC > 30) ? "High" : "OK";
    String humyStatus = (humy_val < 40) ? "Low" : (humy_val > 70) ? "High" : "OK";
    String tdsStatus = (tds_val < 300) ? "Low" : (tds_val > 700) ? "High" : "OK";
    String gasStatus = (gas_val > 100) ? "High" : "OK";
    String soilStatus = (soil_val < 40) ? "Dry" : (soil_val > 70) ? "Wet" : "OK";
    String phStatus = (ph_val < 60) ? "Acidic" : (ph_val > 70) ? "Alkaline" : "OK";

    Serial1.print("Temp: "); Serial1.print(tempC); Serial1.print("C ("); Serial1.print(tempStatus); Serial1.println(")");
    Serial1.print("Humidity: "); Serial1.print(humy_val); Serial1.print("% ("); Serial1.print(humyStatus); Serial1.println(")");
    Serial1.print("TDS: "); Serial1.print(tds_val); Serial1.print("ppm ("); Serial1.print(tdsStatus); Serial1.println(")");
    Serial1.print("Gas: "); Serial1.print(gas_val); Serial1.print(" ("); Serial1.print(gasStatus); Serial1.println(")");
    Serial1.print("Soil: "); Serial1.print(soil_val); Serial1.print("% ("); Serial1.print(soilStatus); Serial1.println(")");
    Serial1.print("pH: "); Serial1.print(ph_val / 10.0); Serial1.print(" ("); Serial1.print(phStatus); Serial1.println(")");
  } 
  else if (mode2 == 4) {
    Serial1.println("Welcome!");
  }

  delay(500);
  Serial1.write(26); 
  delay(2000);
}

void delay_m(long k) {
  qq = k;
  while (qq--) delay(1);
}

// ------------------- ESP8266 + ThingSpeak Functions -------------------

void connectWiFi() {
  sendCommand("AT", 2000);
  sendCommand("AT+CWMODE=1", 2000);
  String cmd = "AT+CWJAP=\"" + String(WIFI_SSID) + "\",\"" + String(WIFI_PASS) + "\"";
  sendCommand(cmd.c_str(), 6000);
}

void sendDataToThingSpeak(float temp, float hum, float tds, float ph, float soil, float gas) {
  String cmd = "AT+CIPSTART=\"TCP\",\"api.thingspeak.com\",80";
  sendCommand(cmd.c_str(), 3000);

  String httpRequest = "GET /update?api_key=" + String(API_KEY) +
                       "&field1=" + String(gas) +
                       "&field2=" + String(hum) +
                       "&field3=" + String(tds) +
                       "&field4=" + String(ph) +
                       "&field5=" + String(soil) +
                       "&field6=" + String(temp) + "\r\n";

  String sendCmd = "AT+CIPSEND=" + String(httpRequest.length() + 2);
  sendCommand(sendCmd.c_str(), 2000);

  espSerial.print(httpRequest);
  delay(2000);
  espSerial.println("AT+CIPCLOSE");
}

void sendCommand(const char* cmd, unsigned long timeout) {
  espSerial.println(cmd);
  unsigned long t = millis();
  while (millis() - t < timeout) {
    while (espSerial.available()) {
      char c = espSerial.read();
      Serial.write(c);
    }
  }
}

