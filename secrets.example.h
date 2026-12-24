#pragma once

// Wi-Fi credentials — copy this to firmware/include/secrets.h and fill in your values
#define WIFI_SSID     "your-workshop-ssid"
#define WIFI_PASSWORD "your-workshop-password"

// Optional: static IP configuration (leave commented for DHCP)
// #define USE_STATIC_IP
// #define STATIC_IP      IPAddress(192, 168, 1, 200)
// #define STATIC_GATEWAY IPAddress(192, 168, 1, 1)
// #define STATIC_MASK    IPAddress(255, 255, 255, 0)

// Pairing PIN shown on serial setup (4-6 digit number)
#define PAIRING_PIN 1234