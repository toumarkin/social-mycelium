// Arduino UNO R4 WiFi + ArduinoBLE. USB 115200. Compatible with Dew-Signal.
// P,id = presence. id,peer,rssi = pair. CHECK = two-second radio counters.
#include <ArduinoBLE.h>

unsigned long lastReport = 0, lastSent[6] = {};
bool reported[6] = {};
unsigned long packets = 0, names = 0, payloads = 0, conflicts = 0;

void setup() {
  Serial.begin(115200);
  while (!Serial && millis() < 2500) {}
  Serial.println("CHECK START");
  // Радиомодуль иногда просыпается позже основного чипа: пробуем снова, а не останавливаемся навсегда.
  int tries = 0;
  while (!BLE.begin()) {
    ++tries;
    Serial.print("CHECK BLE ERROR try="); Serial.println(tries);
    if (tries == 3) Serial.println("CHECK HINT: Tools > Firmware Updater > UNO R4 WiFi > Install (serial monitor closed)");
    BLE.end();
    delay(2000);
  }
  BLE.scan(true);
  Serial.println("HUB READY");
  lastReport = millis();
}

void loop() {
  BLEDevice p = BLE.available();
  unsigned long now = millis();
  if (now - lastReport >= 2000) {
    Serial.print("CHECK BLE="); Serial.print(packets);
    Serial.print(" MYC="); Serial.print(names);
    Serial.print(" DATA="); Serial.print(payloads);
    Serial.print(" CONFLICT="); Serial.println(conflicts);
    packets = names = payloads = conflicts = 0;
    lastReport = now;
  }
  if (!p) return;
  ++packets;
  int named = -1, marked = -1, start = -1;
  if (p.hasLocalName()) {
    String n = p.localName();
    if (n.length()==5 && n.startsWith("MYC-") && n[4]>='0' && n[4]<='5') {
      named = n[4]-'0';
      ++names;
    }
  }
  // Ищем метку 'M' + буква A..F в данных производителя любой длины.
  uint8_t d[32] = {};
  int len = 0;
  if (p.hasManufacturerData()) {
    len = p.manufacturerDataLength();
    if (len > (int)sizeof(d)) len = sizeof(d);
    if (len > 0) p.manufacturerData(d, len);
    for (int i = 0; i + 2 < len; i++) {   // хватает метки и буквы, значений может быть меньше 6
      if (d[i]=='M' && d[i+1]>='A' && d[i+1]<='F') { start=i; marked=d[i+1]-'A'; ++payloads; break; }
    }
  }
  // Раз в 3 секунды на каждый датчик печатаем, что реально пришло (страница такие строки игнорирует).
  static unsigned long lastRaw[6] = {};
  if (named>=0 && now-lastRaw[named]>=3000) {
    lastRaw[named]=now;
    Serial.print("RAW "); Serial.print(named);
    Serial.print(p.hasManufacturerData() ? " mfr len=" : " NO MFR DATA len="); Serial.print(len);
    for (int i=0;i<len;i++){ Serial.print(' '); if(d[i]<16) Serial.print('0'); Serial.print(d[i],HEX); }
    Serial.println();
  }
  if (named>=0 && marked>=0 && named!=marked) { ++conflicts; return; }
  int id = named>=0 ? named : marked;
  if (id<0) return;
  if (!reported[id] || now-lastSent[id]>=500) {
    Serial.print("P,"); Serial.println(id);
    reported[id]=true;
    lastSent[id]=now;
  }
  if (marked<0) return;
  for (int j=0;j<6 && start+2+j<len;j++) {
    int v=d[start+2+j];  // −RSSI, 255 = не слышно
    if (j==id || v<1 || v>127) continue;
    Serial.print(id); Serial.print(',');
    Serial.print(j); Serial.print(',');
    Serial.println(-v);
  }
}
