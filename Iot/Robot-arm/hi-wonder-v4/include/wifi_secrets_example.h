#pragma once

// Copy this file to wifi_secrets.h in this same folder, then replace the
// placeholders. src/main.cpp includes wifi_secrets.h, and that real file
// is gitignored. Do not commit SSIDs or passwords.
//
// Names consumed by src/main.cpp:
//   wifi_secrets::ssid
//   wifi_secrets::password
//
// The ESP32 radio joins 2.4 GHz networks.

namespace wifi_secrets {
constexpr char ssid[] = "YOUR_2_4_GHZ_WIFI_NAME";
constexpr char password[] = "YOUR_WIFI_PASSWORD";
}
