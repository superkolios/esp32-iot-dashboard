/*********
  Rui Santos & Sara Santos - Random Nerd Tutorials
  Complete instructions at https://RandomNerdTutorials.com/esp32-web-server-gauges/
  Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files.
  The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.
*********/
#include <Arduino.h>
#include <WiFi.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include "LittleFS.h"
#include <Arduino_JSON.h>
#include <DHT.h>
#include "secrets.h"

#define DHT22_PIN 21
#define LED_PIN 4

const char *ssid = WIFI_SSID;
const char *password = WIFI_PASSWORD;

// Create AsyncWebServer object on port 80
AsyncWebServer server(80);

// Create an Event Source on /events
AsyncEventSource events("/events");

// Json Variable to Hold Sensor Readings
JSONVar readings;
JSONVar LEDJson;

// Timer variables
unsigned long lastTime = 0;
unsigned long timerDelay = 500;


bool ledState = false;

// Create a sensor object
DHT dht22(DHT22_PIN, DHT22);

String toggleLED() {
  ledState = !ledState;
  if (ledState) {
    digitalWrite(LED_PIN, HIGH);
  } else {
    digitalWrite(LED_PIN, LOW);
  }
  LEDJson["ledState"] = ledState;
  String jsonString = JSON.stringify(LEDJson);
  return jsonString;
}

// Get Sensor Readings and return JSON object
String getSensorReadings() {
  readings["temperature"] = String(dht22.readTemperature());
  readings["humidity"] = String(dht22.readHumidity());
  readings["ledState"] = ledState;
  String jsonString = JSON.stringify(readings);
  return jsonString;
}

// Initialize LittleFS
void initLittleFS() {
  if (!LittleFS.begin()) {
    Serial.println("An error has occurred while mounting LittleFS");
  }
  Serial.println("LittleFS mounted successfully");
}

// Initialize WiFi
void initWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi ..");
  while (WiFi.status() != WL_CONNECTED) {
    Serial.print('.');
    delay(1000);
  }
  Serial.println(WiFi.localIP());
}

void setup() {
  // Serial port for debugging purposes
  Serial.begin(115200);
  dht22.begin();
  initWiFi();
  initLittleFS();
  pinMode(LED_PIN, OUTPUT);

  // Web Server Root URL
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(LittleFS, "/index.html", "text/html");
  });

  server.serveStatic("/", LittleFS, "/");

  // Request for the latest sensor readings
  server.on("/readings", HTTP_GET, [](AsyncWebServerRequest *request) {
    String json = getSensorReadings();
    request->send(200, "application/json", json);
    json = String();
  });

  events.onConnect([](AsyncEventSourceClient *client) {
    if (client->lastId()) {
      Serial.printf("Client reconnected! Last message ID that it got is: %u\n", client->lastId());
    }
    // send event with message "hello!", id current millis
    // and set reconnect delay to 1 second
    client->send("hello!", NULL, millis(), 10000);
  });
  server.addHandler(&events);


  // Handle toggle_led requests
  server.on("/toggle_led", HTTP_GET, [](AsyncWebServerRequest *request) {
    String json = toggleLED();
    request->send(200, "application/json", json);
    events.send(getSensorReadings().c_str(), "new_readings", millis());
  });

  // Start server
  server.begin();
}

void loop() {
  if ((millis() - lastTime) > timerDelay) {
    // Send Events to the client with the Sensor Readings Every 0.5 seconds
    events.send(getSensorReadings().c_str(), "new_readings", millis());
    lastTime = millis();
  }
}