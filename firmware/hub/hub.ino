// Хаб Social Mycelium для Arduino UNO R4 WiFi.
// Нужна библиотека ArduinoBLE (Library Manager → ArduinoBLE).
// Слушает датчики MYC-0…MYC-5 по Bluetooth и печатает в USB строки "кто,кого,RSSI", например 0,3,-58

#include <ArduinoBLE.h>

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 3000) {}
  if (!BLE.begin()) {
    Serial.println("BLE не запустился: обновите прошивку модуля через Tools → Firmware Updater");
    while (1) {}
  }
  BLE.scan(true);   // true = получать каждое объявление, а не только первое
  Serial.println("HUB READY");
}

void loop() {
  BLEDevice p = BLE.available();
  if (!p) return;
  if (!p.hasLocalName() || !p.localName().startsWith("MYC-")) return;
  if (!p.hasManufacturerData()) return;

  uint8_t d[24];
  int len = p.manufacturerDataLength();
  if (len < 8 || len > (int)sizeof(d)) return;
  p.manufacturerData(d, len);

  // ищем метку 'M', за ней буква датчика и 6 значений
  for (int i = 0; i + 7 < len; i++) {
    if (d[i] != 'M') continue;
    int a = d[i + 1] - 'A';
    if (a < 0 || a > 5) return;
    for (int j = 0; j < 6; j++) {
      uint8_t v = d[i + 2 + j];
      if (j == a || v == 255) continue;
      Serial.print(a); Serial.print(',');
      Serial.print(j); Serial.print(',');
      Serial.println(-(int)v);
    }
    return;
  }
}
