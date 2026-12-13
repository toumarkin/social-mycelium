// Social Mycelium sensor (x6). Board: XIAO_ESP32C6 (or C3), core "esp32 by Espressif" 3.x
// Tools > Partition Scheme > Huge APP. Give every sensor its own MY_ID (0..5) before uploading.
// The sensor advertises the name MYC-<id> and, in the same Bluetooth packet,
// who it hears and how loud. The Mac (mac_hub.py) listens to these packets.

#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertising.h>

#define MY_ID 0   // 0..5, unique for every sensor

BLEScan* scan;
BLEAdvertising* adv;
String name;
uint8_t heard[6];   // -RSSI of each neighbour during the last second, 255 = not heard

void advertise() {
  // manufacturer data: FF FF 'M' <sensor letter> <6 values>
  String m;
  m += (char)0xFF; m += (char)0xFF; m += 'M'; m += (char)('A' + MY_ID);
  for (int j = 0; j < 6; j++) m += (char)heard[j];
  BLEAdvertisementData d;
  d.setFlags(0x06);
  d.setName(name);
  d.setManufacturerData(m);
  adv->stop();
  adv->setAdvertisementData(d);
  adv->start();
}

void setup() {
  Serial.begin(115200);
  name = "MYC-" + String(MY_ID);
  BLEDevice::init(name);
  adv = BLEDevice::getAdvertising();
  adv->setMinInterval(0x20);   // ~20-30 ms: the hub hears each sensor many times per second
  adv->setMaxInterval(0x30);
  memset(heard, 255, sizeof(heard));
  advertise();

  scan = BLEDevice::getScan();
  scan->setActiveScan(false);
  scan->setInterval(100);
  scan->setWindow(30);        // listen 30% of the time, leave the radio free to advertise
}

void loop() {
  memset(heard, 255, sizeof(heard));
  BLEScanResults* res = scan->start(1, false);   // listen for 1 second
  for (int k = 0; k < res->getCount(); k++) {
    BLEAdvertisedDevice d = res->getDevice(k);
    String n = d.getName();
    if (!n.startsWith("MYC-")) continue;
    int id = n.substring(4).toInt();
    if (id < 0 || id > 5 || id == MY_ID) continue;
    int r = -d.getRSSI();                    // 30..100
    if (r < 1) r = 1;
    if (r > 254) r = 254;
    if (r < heard[id]) heard[id] = r;        // keep the strongest signal
  }
  scan->clearResults();
  advertise();

  for (int j = 0; j < 6; j++)               // for checking in the Serial Monitor
    if (heard[j] != 255) Serial.printf("%d,%d,%d\n", MY_ID, j, -(int)heard[j]);
}
