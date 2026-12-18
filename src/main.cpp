#include "main.h"

void setup()
{
  Serial.begin(SERIAL_BAUD);
  Serial.write("starting");

  Wifi.Connect();
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *request) {
    request->send(200, "text/plain", "Hi! I'm a coffee machine.");
  });

  ElegantOTA.begin(&server);
  server.begin();

  Mqtt.SetHeartbeat(STATE_TOPIC, HEARTBEAT_INTERVAL_MS);
  Mqtt.Connect(MQTT_CLIENTID, MQTT_USER, MQTT_PASS);
  MqttClient.setCallback(callback);
  Interface.Subscribe();

  Pid = new PidController(&State);
  Serial.write("started");
}

void loop()
{
  Wifi.Loop();
  Mqtt.Loop();
  Interface.Loop();
  Pid->Loop();
  ElegantOTA.loop();
}

void callback(char *topic, byte *payload, unsigned int length)
{
  Interface.Callback(topic, payload, length);
}