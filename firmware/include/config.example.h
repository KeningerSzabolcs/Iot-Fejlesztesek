// Másold le "config.h" néven és töltsd ki. A config.h-t NEM szabad feltölteni a GitHubra (.gitignore tiltja).
#pragma once

#define WIFI_SSID        "change_me"
#define WIFI_PASSWORD    "change_me"

// Node-RED (WebSocket) – a gép neve vagy IP-címe, ahol a Node-RED fut
#define WS_HOST          "192.168.0.10"
#define WS_PORT          1880
#define WS_PATH          "/ws"

// MQTT broker
#define MQTT_HOST        "broker.emqx.io"
#define MQTT_PORT        1883
#define MQTT_TOPIC_DATA  "szakdolgozat/sensor/dht22"
#define MQTT_TOPIC_STATUS "szakdolgozat/status"
#define MQTT_TOPIC_COMMAND "szakdolgozat/command"
