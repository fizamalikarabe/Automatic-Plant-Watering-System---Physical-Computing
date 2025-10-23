#include <Arduino.h>
#include <WiFi.h>
#include <DHT.h>

#define DHT_PIN 2  
#define RELAY_PIN 7  
#define MOISTURE_PIN A0

const char* ssid = "your_SSID";
const char* password = "your_PASSWORD";

DHT dht(DHT_PIN, DHT11);
WiFiServer server(80);


bool isAutoMode = true; 


bool readAndPrintSensors();
bool connectToWiFi();

bool readAndPrintSensors() {
  static unsigned long lastValidRead = 0;
  static float lastValidHumidity = 0;
  static float lastValidTemp = 0;
  
  for (int i = 0; i < 3; i++) {
    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature();
    
    if (!isnan(humidity) && !isnan(temperature)) {
      lastValidHumidity = humidity;
      lastValidTemp = temperature;
      lastValidRead = millis();
      
      int moisture = analogRead(MOISTURE_PIN);
      bool pumpState = false;
      
     
      if (isAutoMode) {
        pumpState = (moisture < 100);
        digitalWrite(RELAY_PIN, pumpState ? LOW : HIGH);
      }
      
      Serial.print("Humidity: ");
      Serial.print(humidity);
      Serial.print("%, Temperature: ");
      Serial.print(temperature);
      Serial.print("°C, Moisture: ");
      Serial.print(moisture);
      Serial.print(", Pump: ");
      Serial.println(pumpState ? "ON" : "OFF");
      
      return true;
    }
    delay(100);
  }

  if (millis() - lastValidRead < 60000) {
    Serial.print("(Cached) Humidity: ");
    Serial.print(lastValidHumidity);
    Serial.print("%, Temperature: ");
    Serial.println(lastValidTemp);
    return true;
  }
  
  Serial.println("Sensor read failed!");
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(2000);
  
  
  dht.begin();
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(MOISTURE_PIN, INPUT);


  if (!connectToWiFi()) {
    Serial.println("Failed to connect to WiFi!");
    while (true); 
  }

  server.begin();
  Serial.println("HTTP server started");
}

bool connectToWiFi() {
  Serial.print("Connecting to WiFi");
  
 
  WiFi.begin(ssid, password);
  
  unsigned long startTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startTime < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED && WiFi.localIP() != IPAddress(0,0,0,0)) {
    Serial.println("\nConnected via DHCP!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }


  Serial.println("\nTrying static IP...");
  

  IPAddress staticIP(192, 168, 1, 100);  
  IPAddress gateway(192, 168, 1, 1);    
  IPAddress subnet(255, 255, 255, 0);
  
  WiFi.config(staticIP, gateway, subnet);
  WiFi.begin(ssid, password);
  
  Serial.print("Trying static IP ");
  Serial.print(staticIP);
  Serial.println("...");
  
  startTime = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startTime < 10000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected with static IP!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }
  
  Serial.println("\nAll connection attempts failed!");
  return false;
}

void loop() {
  if (!readAndPrintSensors()) {
    digitalWrite(DHT_PIN, LOW);
    pinMode(DHT_PIN, INPUT_PULLUP);
    delay(200);
    dht.begin();
  }
  delay(2000);
  
  WiFiClient client = server.available();
  if (client) {
    Serial.println("New client connected!");
    
  
    readAndPrintSensors(); 
    
    
    float humidity = dht.readHumidity();
    float temperature = dht.readTemperature();
    int moisture = analogRead(MOISTURE_PIN);
    bool pumpState = (moisture < 300);
    
    

    if (client.available()) {
      String request = client.readStringUntil('\r');
      if (request.indexOf("MODE=MANUAL") >= 0) {
        isAutoMode = false;
        Serial.println("Manual Mode Activated");
      } else if (request.indexOf("MODE=AUTO") >= 0) {
        isAutoMode = true;
        Serial.println("Automatic Mode Activated");
      } else if (request.indexOf("PUMP=ON") >= 0 && !isAutoMode) {
        digitalWrite(RELAY_PIN, LOW); 
      } else if (request.indexOf("PUMP=OFF") >= 0 && !isAutoMode) {
        digitalWrite(RELAY_PIN, HIGH); 
      }
    }
    
    
    client.println("HTTP/1.1 200 OK");
    client.println("Content-type:text/html");
    client.println();
    client.println(R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>Plant Care</title>
  <style>
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', Roboto, Helvetica, Arial, sans-serif;
      background-color: #f2f2f7;
      color: #111;
      padding: 20px;
      text-align: center;
      margin: 0;
    }
    h1 {
      font-size: 24px;
      margin-bottom: 12px;
    }
    p {
      font-size: 18px;
      margin: 8px 0;
    }
    .status {
      font-size: 20px;
      font-weight: bold;
      margin: 10px 0;
    }
    button {
      background-color: #007aff;
      color: white;
      border: none;
      border-radius: 12px;
      padding: 14px 24px;
      font-size: 16px;
      margin: 10px;
      cursor: pointer;
      box-shadow: 0 2px 6px rgba(0,0,0,0.15);
    }
    button:hover {
      background-color: #0056cc;
    }
    a {
      text-decoration: none;
    }
    .mode-label {
      margin-top: 20px;
      font-size: 18px;
      color: #555;
    }
  </style>
</head>
<body>
)rawliteral");
client.println("<div class='mode-label'>");
    client.print("Mode: "); client.print(isAutoMode ? "Automatic" : "Manual");
    client.println("</div>");
    client.println("<h1>Plant Monitor</h1>");
    client.print("<p>Humidity: "); client.print(humidity); client.println("%</p>");
    client.print("<p>Temperature: "); client.print(temperature); client.println("°C</p>");
    client.print("<p>Moisture: "); client.print(moisture); client.println("</p>");
    client.print("<p>Pump: "); client.print(pumpState ? "ON" : "OFF"); client.println("</p>");
    
    
    client.println("<h2>Control Mode</h2>");
    if (isAutoMode) {
      client.println("<p>Automatic Mode</p>");
      client.println("<a href=\"/setMode?MODE=MANUAL\"><button>Switch to Manual</button></a>");
    } else {
      client.println("<p>Manual Mode</p>");
      client.println("<a href=\"/setMode?MODE=AUTO\"><button>Switch to Automatic</button></a>");
      client.println("<a href=\"/setPump?PUMP=ON\"><button>Turn Pump ON</button></a>");
      client.println("<a href=\"/setPump?PUMP=OFF\"><button>Turn Pump OFF</button></a>");
      
      client.println();

    }

    delay(10);
    client.stop();
    Serial.println("Client disconnected");
  }
}
