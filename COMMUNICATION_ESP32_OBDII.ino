#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEClient.h>

const char* targetMAC = "";  // 🔧 Replace with your ELM327 BLE MAC address
BLEAdvertisedDevice* myDevice = nullptr;
BLEClient* pClient = nullptr;

BLERemoteCharacteristic* pTxChar = nullptr; // notify characteristic (read)
BLERemoteCharacteristic* pRxChar = nullptr; // write characteristic (send)

// Common UUIDs for ELM327 BLE
static BLEUUID serviceUUID("fff0");
static BLEUUID charTxUUID("fff1");  // Notify (ELM327 -> ESP32)
static BLEUUID charRxUUID("fff2");  // Write (ESP32 -> ELM327)

String response = "";

// 📨 Callback when ELM327 sends data
static void notifyCallback(BLERemoteCharacteristic* pChar, uint8_t* data, size_t len, bool isNotify) {
  for (size_t i = 0; i < len; i++) {
    response += (char)data[i];
  }
}

// ✉ Helper to send AT / OBD commands
void sendCommand(String cmd) {
  response = "";
  cmd += "\r";
  pRxChar->writeValue((uint8_t*)cmd.c_str(), cmd.length());
  delay(300);
  Serial.print("👉 Sent: "); Serial.println(cmd);
  Serial.print("⬅ Response: "); Serial.println(response);
}

// 🏁 Initialize and connect to ELM327
void setup() {
  Serial.begin(115200);
  Serial.println("🔍 Scanning for ELM327 BLE device...");

  BLEDevice::init("");
  BLEScan* pBLEScan = BLEDevice::getScan();
  pBLEScan->setActiveScan(true);

  BLEScanResults* results = pBLEScan->start(10);  // pointer version ✅

  for (int i = 0; i < results->getCount(); i++) {
    BLEAdvertisedDevice d = results->getDevice(i);
    String mac = d.getAddress().toString().c_str();
    Serial.printf("Found: %s | RSSI: %d\n", mac.c_str(), d.getRSSI());

    if (mac.equalsIgnoreCase(targetMAC)) {
      myDevice = new BLEAdvertisedDevice(d);
      Serial.printf("✅ Found target ELM327 (%s)\n", mac.c_str());
      break;
    }
  }

  if (!myDevice) {
    Serial.println("❌ ELM327 not found. Check MAC or move closer.");
    return;
  }

  Serial.println("🔗 Connecting...");
  pClient = BLEDevice::createClient();
  if (!pClient->connect(myDevice)) {
    Serial.println("❌ Connection failed.");
    return;
  }
  Serial.println("✅ Connected to ELM327 BLE!");

  // Get service and characteristics
  BLERemoteService* pService = pClient->getService(serviceUUID);
  if (!pService) {
    Serial.println("❌ Service not found!");
    return;
  }

  pTxChar = pService->getCharacteristic(charTxUUID);
  pRxChar = pService->getCharacteristic(charRxUUID);
  if (!pTxChar || !pRxChar) {
    Serial.println("❌ Characteristics not found!");
    return;
  }

  // Enable notifications
  pTxChar->registerForNotify(notifyCallback);
  Serial.println("✅ Notification callback registered.");

  // ✅ Proper memory cleanup for BLE scan
  pBLEScan->clearResults();

  delay(500);

  // ---- Initialize ELM327 ----
  sendCommand("ATZ");   // reset
  delay(1000);
  sendCommand("ATE0");  // echo off
  sendCommand("ATL0");  // linefeeds off
  sendCommand("ATS0");  // spaces off
  sendCommand("ATH0");  // headers off
  sendCommand("ATSP0"); // auto protocol
  Serial.println("✅ ELM327 initialization complete!");
}

void loop() {
  // ----- Read RPM -----
  sendCommand("010C");  // PID 0C = Engine RPM
  delay(300);

  int posRPM = response.indexOf("41 0C");
  if (posRPM != -1 && response.length() >= posRPM + 11) {
    String A_str = response.substring(posRPM + 6, posRPM + 8);
    String B_str = response.substring(posRPM + 9, posRPM + 11);
    int A = strtol(A_str.c_str(), NULL, 16);
    int B = strtol(B_str.c_str(), NULL, 16);
    int rpm = ((A * 256) + B) / 4;
    Serial.printf("🚗 Engine RPM: %d\n", rpm);
  } else {
    Serial.println("⚠ No valid RPM data.");
  }

  delay(500);

 }

  delay(1000);
}