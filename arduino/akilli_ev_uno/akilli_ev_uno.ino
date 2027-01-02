/*
  AKILLI EV KONTROL SISTEMI - ARDUINO UNO (HC-05 veya HC-06 Bluetooth ile)

  Gerekli kutuphaneler (Tools > Manage Libraries):
    - DHT sensor library (Adafruit) + Adafruit Unified Sensor
    - LiquidCrystal I2C (Frank de Brabander)
    - Servo (yoksa kur)

  Baglantilar:
    PIR OUT                -> D2
    LED (330 ohm)          -> D3   (led ac / led kapat ile)
    DHT11 DATA             -> D4   (4 bacakli DHT11'de DATA ile 5V arasina 10k)
    Fan (servo karti)      -> D5   (turuncu D5, kirmizi 5V, kahverengi GND)
    Servo sinyal (turuncu) -> D6
    HC-SR04 Trig / Echo    -> D7 / D8
    Buzzer +               -> D9
    HC-05/06 TXD             -> D10
    HC-05/06 RXD             -> D11  (gerilim bolucu ile: D11 - 330 - RXD - 330 - 330 - GND)
    Ek LED (330 ohm)       -> D13  (istege bagli)
    Yagmur sensoru S       -> A0
    LCD SDA / SCL          -> A4 / A5
    Radar servosu (turuncu)-> A1
    Radar HC-SR04 Trig/Echo-> A2 / A3
    Radar LED (330 ohm)    -> D12

  Servo ve motor surucu AYRI 5V kaynaktan beslenir. Butun GND'ler birlesik olmali.

  Komutlar telefondan gelir. Seri Monitorden de yazilabilir (9600, New Line):
    led ac      led kapat
    kapi ac     kapi kapat
    fan ac      fan kapat     fan oto
    alarm kur   alarm kapat
    buzzer ac   buzzer kapat
    radar ac    radar kapat   radar izle (acilari yazar, tekrar yazinca durur)
    durum
*/

#include <Wire.h>
#include <SoftwareSerial.h>
#include <Servo.h>
#include <DHT.h>
#include <LiquidCrystal_I2C.h>

// ---------- Pinler ----------
const byte PIN_PIR = 2;
const byte PIN_LED_SALON = 3;
const byte PIN_DHT = 4;
const byte PIN_FAN = 5;
const byte PIN_SERVO = 6;
const byte PIN_TRIG = 7;
const byte PIN_ECHO = 8;
const byte PIN_BUZZER = 9;
const byte PIN_BT_RX = 10;                     // HC-05 TXD buraya
const byte PIN_BT_TX = 11;                     // HC-05 RXD buraya (gerilim bolucu ile)
const byte PIN_RADAR_LED = 12;
const byte PIN_LED_GIRIS = 13;
const byte PIN_YAGMUR = A0;
const byte PIN_RADAR_SERVO = A1;
const byte PIN_RADAR_TRIG = A2;
const byte PIN_RADAR_ECHO = A3;

// ---------- Ayarlar (buradan degistirebilirsin) ----------
const bool LED_SADECE_ALARM = false;           // true: LED yalniz alarmda yanar, false: led ac/kapat ile
const byte KAPI_KAPALI_ACI = 0;
const byte KAPI_ACIK_ACI = 90;
const int KAPI_MESAFE_CM = 25;                 // Bundan yakinsa kapi acilir
const unsigned long KAPI_ACIK_MS = 5000;       // Son algilamadan sonra acik kalma suresi
const unsigned long SERVO_DONUS_MS = 700;      // Bu surede doner, sonra titremesin diye birakilir
const int ALARM_SURE_SN = 30;                  // Geri sayim suresi
const unsigned long PIR_ISINMA_MS = 60000;     // PIR acilista 1 dakika isinir
const bool FAN_SERVO_KARTI = true;             // Role, transistor veya motor surucu takarsan false yap
const byte FAN_YON = 180;                      // Fan donmezse veya ters donerse 0 yap
const float FAN_AC_SICAKLIK = 28.0;
const float FAN_KAPAT_SICAKLIK = 26.0;
const float FAN_AC_NEM = 70.0;
const float FAN_KAPAT_NEM = 65.0;
const int YAGMUR_ISLAK = 600;                  // Sensor tam islakken okunan A0 degeri

const bool RADAR_VAR = true;                   // Radar takili degilse false yap
const byte RADAR_ACI_MIN = 15;
const byte RADAR_ACI_MAX = 165;
const byte RADAR_ADIM = 3;                     // Her adimda kac derece doner
const unsigned long RADAR_ADIM_MS = 60;
const int RADAR_MENZIL_CM = 30;                // Bundan yakindaki seye kilitlenir

// ---------- Nesneler ----------
SoftwareSerial bluetooth(PIN_BT_RX, PIN_BT_TX);
Servo kapiServo;
Servo fanServo;                                // Sokulmus servonun karti fan motorunu surer
Servo radarServo;
DHT dht(PIN_DHT, DHT11);
LiquidCrystal_I2C* lcd = NULL;                 // Adresi acilista bulunur

// ---------- Durum ----------
bool ledAcik = false;
bool kapiAcik = false;
bool fanAcik = false;
bool fanOtomatik = true;
bool alarmKurulu = true;
bool alarmCaliyor = false;
bool oncekiHareket = false;
float sicaklik = NAN;
float nem = NAN;
byte yagmurYuzde = 0;
byte yakinSayaci = 0;
byte ekranSayfa = 0;
bool radarAcik = RADAR_VAR;
bool radarIzle = false;
bool radarHedef = false;
byte radarAci = 90;
byte radarSayac = 0;                           // Ust uste kac olcum gordu
byte radarBos = 0;                             // Ust uste kac olcum goremedi
int8_t radarYon = 1;
int radarCm = -1;
unsigned long sonRadar = 0;
unsigned long radarYayinZamani = 0;            // Uygulamada radar ekrani acikken yenilenir
bool radarYayin = false;
unsigned long kapiAcilmaZamani = 0;
unsigned long servoZamani = 0;
unsigned long alarmBaslangic = 0;
unsigned long sonMesafe = 0;
unsigned long sonDht = 0;
unsigned long sonYagmur = 0;
unsigned long sonEkran = 0;
unsigned long sonSayfa = 0;
unsigned long sonDurumKontrol = 0;
unsigned long sonDurumGonderim = 0;
char sonDurum[44] = "";
char seriSatir[24];
char btSatir[24];
byte seriUzunluk = 0;
byte btUzunluk = 0;

// ---------- LCD ----------
bool i2cVarMi(byte adres) {
  Wire.beginTransmission(adres);
  return Wire.endTransmission() == 0;
}

void lcdBaslat() {
  Wire.begin();
  Wire.setWireTimeout(3000, true);             // LCD takili degilse kod donmasin
  byte adres = i2cVarMi(0x27) ? 0x27 : (i2cVarMi(0x3F) ? 0x3F : 0);
  if (adres == 0) {
    Serial.println(F("LCD bulunamadi, ekransiz devam"));
    return;
  }
  lcd = new LiquidCrystal_I2C(adres, 16, 2);
  lcd->init();
  lcd->backlight();
}

void lcdSatir(byte satir, const char* yazi) {
  if (lcd == NULL) return;
  char s[17];
  snprintf(s, sizeof(s), "%-16s", yazi);       // Bosluklar eski harfleri siler
  lcd->setCursor(0, satir);
  lcd->print(s);
}

// ---------- LED ----------
void ledAyarla(bool ac) {
  ledAcik = ac;
  digitalWrite(PIN_LED_SALON, ac);
  digitalWrite(PIN_LED_GIRIS, ac);
}

// ---------- Fan ----------
void fanAyarla(bool ac) {
  fanAcik = ac;
  if (!FAN_SERVO_KARTI) {
    digitalWrite(PIN_FAN, ac);
  } else if (ac) {
    fanServo.write(FAN_YON);
    if (!fanServo.attached()) fanServo.attach(PIN_FAN);
  } else {
    fanServo.detach();                         // Sinyal kesilince motor durur
    digitalWrite(PIN_FAN, LOW);
  }
}

void fanOtomatikKontrol() {
  if (!fanOtomatik || isnan(sicaklik) || isnan(nem)) return;
  if (sicaklik >= FAN_AC_SICAKLIK || nem >= FAN_AC_NEM) {
    if (!fanAcik) fanAyarla(true);
  } else if (sicaklik <= FAN_KAPAT_SICAKLIK && nem <= FAN_KAPAT_NEM) {
    if (fanAcik) fanAyarla(false);
  }
}

// ---------- Kapi ----------
void servoDondur(byte aci) {
  kapiServo.write(aci);
  if (!kapiServo.attached()) kapiServo.attach(PIN_SERVO, 500, 2400);
  servoZamani = millis();
}

void kapiKapat() {
  if (kapiAcik) servoDondur(KAPI_KAPALI_ACI);
  kapiAcik = false;
}

// Alarm calarken kapi hicbir yoldan acilmaz
bool kapiAc() {
  if (alarmCaliyor) return false;
  if (!kapiAcik) servoDondur(KAPI_ACIK_ACI);
  kapiAcik = true;
  kapiAcilmaZamani = millis();
  return true;
}

int mesafeOku(byte trig, byte echo, unsigned int bekle) {
  digitalWrite(trig, LOW);
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);
  unsigned long sure = pulseIn(echo, HIGH, bekle);
  if (sure == 0) return -1;                    // Yanki yok
  return sure / 58;
}

void kapiKontrol() {
  if (millis() - sonMesafe >= 100) {
    sonMesafe = millis();
    int cm = mesafeOku(PIN_TRIG, PIN_ECHO, 12000);     // Yaklasik 2 metreye kadar
    if (cm >= 0 && cm < KAPI_MESAFE_CM) {
      if (yakinSayaci < 2) yakinSayaci++;
    } else yakinSayaci = 0;
    if (yakinSayaci >= 2) kapiAc();            // Tek hatali olcumde acilmaz
  }
  if (kapiAcik && millis() - kapiAcilmaZamani >= KAPI_ACIK_MS) kapiKapat();
  if (kapiServo.attached() && millis() - servoZamani >= SERVO_DONUS_MS) kapiServo.detach();
}

// ---------- Radar ----------
// DHT okumasi ve Bluetooth gonderimi servoyu titretir, o sirada sinyal kesilir
void radarDurdur() {
  if (!radarServo.attached()) return;
  while (digitalRead(PIN_RADAR_SERVO) == HIGH) {}   // Darbe yarida kesilmesin
  radarServo.detach();
}

void radarBaslat() {
  if (!radarAcik) return;
  radarServo.write(radarAci);
  if (!radarServo.attached()) radarServo.attach(PIN_RADAR_SERVO, 500, 2400);
}

void radarAyarla(bool ac) {
  radarAcik = ac;
  radarHedef = false;
  radarSayac = radarBos = 0;
  radarAci = 90;
  digitalWrite(PIN_RADAR_LED, LOW);
  if (ac) radarBaslat();
  else radarDurdur();
}

// Uygulamaya 3 olcumu bir satirda yollar: R,aci,cm,aci,cm,aci,cm
void radarYayinla(int cm) {
  static char satir[28];
  static byte adet = 0;
  if (!radarYayin) { adet = 0; return; }
  if (adet == 0) strcpy(satir, "R");
  byte u = strlen(satir);
  snprintf(satir + u, sizeof(satir) - u, ",%d,%d", radarAci, cm);
  if (++adet < 3) return;
  adet = 0;
  if (kapiServo.attached()) return;
  radarDurdur();
  bluetooth.println(satir);
  radarBaslat();
}

void radarKontrol() {
  if (radarYayin && millis() - radarYayinZamani > 40000) radarYayin = false;
  if (radarYayin && !radarAcik && !kapiServo.attached() && millis() - sonRadar >= 1000) {
    sonRadar = millis();
    bluetooth.println(F("R,kapali"));
  }
  if (!radarAcik || alarmCaliyor) return;      // Alarmda oldugu yerde durur
  if (millis() - sonRadar < RADAR_ADIM_MS) return;
  if (millis() - sonMesafe < 30) return;       // Kapi sensorunun sesiyle karismasin
  sonRadar = millis();

  radarCm = mesafeOku(PIN_RADAR_TRIG, PIN_RADAR_ECHO, 6000);
  bool gordu = radarCm > 2 && radarCm <= RADAR_MENZIL_CM;
  if (radarIzle) {
    Serial.print(F("R,"));
    Serial.print(radarAci);
    Serial.print(',');
    Serial.println(gordu ? radarCm : 0);
  }
  radarYayinla(gordu ? radarCm : 0);
  if (gordu) {
    radarBos = 0;
    if (radarSayac < 2) radarSayac++;
    if (radarSayac == 2 && !radarHedef) {
      radarHedef = true;
      digitalWrite(PIN_RADAR_LED, HIGH);
      Serial.print(F("RADAR: hedef "));
      Serial.print(radarCm);
      Serial.print(F(" cm, aci "));
      Serial.println(radarAci);
    }
    return;                                    // Hedefin karsisinda bekle
  }
  radarSayac = 0;
  if (radarHedef) {
    if (++radarBos < 8) return;                // Hedef gercekten gitti mi
    radarHedef = false;
    radarBos = 0;
    digitalWrite(PIN_RADAR_LED, LOW);
    Serial.println(F("RADAR: temiz, taramaya devam"));
  }
  int yeni = radarAci + radarYon * RADAR_ADIM;
  if (yeni >= RADAR_ACI_MAX || yeni <= RADAR_ACI_MIN) radarYon = -radarYon;
  radarAci = constrain(yeni, RADAR_ACI_MIN, RADAR_ACI_MAX);
  radarServo.write(radarAci);
}

// ---------- Buzzer ----------
bool sesAcik = false;

void sesAyarla(bool ac) {
  if (ac == sesAcik) return;
  sesAcik = ac;
  if (ac) {
    tone(PIN_BUZZER, 2000);                    // Aktif ve pasif buzzer ile calisir
  } else {
    noTone(PIN_BUZZER);
    digitalWrite(PIN_BUZZER, LOW);
  }
}

// ---------- Alarm ----------
int alarmKalanSn() {
  unsigned long gecen = (millis() - alarmBaslangic) / 1000;
  return gecen >= (unsigned long)ALARM_SURE_SN ? 0 : ALARM_SURE_SN - (int)gecen;
}

void alarmBaslat() {
  alarmCaliyor = true;
  alarmBaslangic = millis();
  if (LED_SADECE_ALARM) ledAyarla(true);
  kapiKapat();
  Serial.println(F("ALARM: hareket algilandi, kapi kilitlendi"));
}

void alarmBitir() {
  alarmCaliyor = false;
  if (LED_SADECE_ALARM) ledAyarla(false);
  sesAyarla(false);
  Serial.println(F("Alarm bitti, kapi normale dondu"));
}

void alarmKontrol() {
  bool hareket = digitalRead(PIN_PIR) == HIGH;
  bool yeniHareket = hareket && !oncekiHareket && millis() >= PIR_ISINMA_MS;
  oncekiHareket = hareket;

  if (alarmKurulu && !alarmCaliyor && yeniHareket) alarmBaslat();

  if (alarmCaliyor) {
    if (alarmKalanSn() == 0) {
      alarmBitir();
    } else {
      sesAyarla(((millis() - alarmBaslangic) / 250) % 2 == 0);
    }
  }
}

// ---------- Sensorler ----------
void sensorleriOku() {
  // Servo donerken okunmaz: DHT okumasi servoyu titretir
  if (millis() - sonDht >= 2500 && !kapiServo.attached()) {
    sonDht = millis();
    radarDurdur();
    sicaklik = dht.readTemperature();
    nem = dht.readHumidity();
    radarBaslat();
  }
  if (millis() - sonYagmur >= 500) {
    sonYagmur = millis();
    // Bu su sensorunde kuru = dusuk deger, islak = yuksek deger
    yagmurYuzde = constrain(map(analogRead(PIN_YAGMUR), 0, YAGMUR_ISLAK, 0, 100), 0, 100);
  }
}

// ---------- Ekran ----------
void ekranGuncelle() {
  if (lcd == NULL || millis() - sonEkran < 250) return;
  sonEkran = millis();
  char s[17];

  if (alarmCaliyor) {
    lcdSatir(0, "!! ALARM !!");
    snprintf(s, sizeof(s), "Kilitli: %d sn", alarmKalanSn());
    lcdSatir(1, s);
    return;
  }
  if (radarHedef) {
    lcdSatir(0, "RADAR: HEDEF VAR");
    snprintf(s, sizeof(s), "%d cm  Aci: %d", radarCm > 0 ? radarCm : 0, radarAci);
    lcdSatir(1, s);
    return;
  }
  if (millis() - sonSayfa >= 3000) {
    sonSayfa = millis();
    ekranSayfa = (ekranSayfa + 1) % 3;
  }
  if (ekranSayfa == 0) {
    if (isnan(sicaklik) || isnan(nem)) {
      lcdSatir(0, "DHT11 okunamadi");
      lcdSatir(1, "Kabloyu kontrol");
    } else {
      char d[7];
      dtostrf(sicaklik, 1, 1, d);
      snprintf(s, sizeof(s), "Sicaklik: %sC", d);
      lcdSatir(0, s);
      snprintf(s, sizeof(s), "Nem: %%%d", (int)nem);
      lcdSatir(1, s);
    }
  } else if (ekranSayfa == 1) {
    lcdSatir(0, yagmurYuzde > 20 ? "Yagmur yagiyor" : "Hava kuru");
    snprintf(s, sizeof(s), "Islaklik: %%%d", yagmurYuzde);
    lcdSatir(1, s);
  } else {
    lcdSatir(0, kapiAcik ? "Kapi: acik" : "Kapi: kapali");
    lcdSatir(1, alarmKurulu ? "Alarm: kurulu" : "Alarm: kapali");
  }
}

// ---------- Uygulamaya durum gonderme ----------
// Satir: D,sicaklik x10,nem,islaklik,led,kapi,fan,fanOto,alarm,caliyor,kalan
// Okunamayan olcum "x" olur.
void durumSatiri(char* j, byte boy) {
  char s[7] = "x";
  char n[5] = "x";
  if (!isnan(sicaklik)) snprintf(s, sizeof(s), "%d", (int)lround(sicaklik * 10));
  if (!isnan(nem)) snprintf(n, sizeof(n), "%d", (int)lround(nem));
  snprintf(j, boy, "D,%s,%s,%d,%d,%d,%d,%d,%d,%d,%d",
    s, n, yagmurYuzde, ledAcik, kapiAcik, fanAcik, fanOtomatik, alarmKurulu, alarmCaliyor,
    alarmCaliyor ? alarmKalanSn() : 0);
}

// Degisiklik varsa hemen, yoksa 2 saniyede bir gonderir
void durumGonder() {
  if (kapiServo.attached()) return;            // Bluetooth gonderimi servoyu titretir, bitmesini bekle
  if (millis() - sonDurumKontrol < 200) return;
  sonDurumKontrol = millis();
  char j[44];
  durumSatiri(j, sizeof(j));
  if (strcmp(j, sonDurum) == 0 && millis() - sonDurumGonderim < 2000) return;
  strcpy(sonDurum, j);
  sonDurumGonderim = millis();
  radarDurdur();
  bluetooth.println(j);
  radarBaslat();
}

// ---------- Komutlar ----------
// Telefona once cevap yazilir, sonra is yapilir. Cevap gelmezse telefon komutu tekrarlar.
void tamam(const char* k, bool telefondan) {
  if (telefondan) {
    radarDurdur();
    bluetooth.print(F("T,"));
    bluetooth.println(k);
    radarBaslat();
  }
  Serial.print(F("Tamam: "));
  Serial.println(k);
}

void komutIsle(char* k, bool telefondan) {
  for (char* c = k; *c; c++) *c = tolower(*c);
  if (*k == 0) return;

  if (!strcmp(k, "kapi ac") && alarmCaliyor) {
    if (telefondan) bluetooth.println(F("H,kilitli"));
    Serial.println(F("REDDEDILDI: alarm caliyor, kapi kilitli"));
    return;
  }
  if (LED_SADECE_ALARM && !strncmp(k, "led ", 4)) {
    tamam(k, telefondan);
    Serial.println(F("LED su an sadece alarmda yaniyor"));
  }
  else if (!strcmp(k, "led ac")) { tamam(k, telefondan); ledAyarla(true); }
  else if (!strcmp(k, "led kapat")) { tamam(k, telefondan); ledAyarla(false); }
  else if (!strcmp(k, "kapi ac")) { tamam(k, telefondan); kapiAc(); }
  else if (!strcmp(k, "kapi kapat")) { tamam(k, telefondan); kapiKapat(); }
  else if (!strcmp(k, "fan ac")) { tamam(k, telefondan); fanOtomatik = false; fanAyarla(true); }
  else if (!strcmp(k, "fan kapat")) { tamam(k, telefondan); fanOtomatik = false; fanAyarla(false); }
  else if (!strcmp(k, "fan oto")) { tamam(k, telefondan); fanOtomatik = true; }
  else if (!strcmp(k, "alarm kur")) { tamam(k, telefondan); alarmKurulu = true; }
  else if (!strcmp(k, "alarm kapat")) {
    tamam(k, telefondan);
    alarmKurulu = false;
    if (alarmCaliyor) alarmBitir();
  }
  else if (!strcmp(k, "buzzer ac")) { tamam(k, telefondan); sesAyarla(true); }
  else if (!strcmp(k, "buzzer kapat")) {
    tamam(k, telefondan);
    if (alarmCaliyor) Serial.println(F("Alarm caliyor, susturmak icin: alarm kapat"));
    else sesAyarla(false);
  }
  else if (!strcmp(k, "radar ac")) { tamam(k, telefondan); radarAyarla(true); }
  else if (!strcmp(k, "radar kapat")) { tamam(k, telefondan); radarAyarla(false); }
  else if (!strcmp(k, "radar yayin")) {        // Uygulama radar ekrani acikken yollar
    if (telefondan) { radarDurdur(); bluetooth.println(F("T,radar yayin")); radarBaslat(); radarYayin = true; radarYayinZamani = millis(); }
  }
  else if (!strcmp(k, "radar izle")) { tamam(k, telefondan); radarIzle = !radarIzle; }
  else if (!strcmp(k, "durum")) {
    char j[44];
    durumSatiri(j, sizeof(j));
    Serial.println(F("D,sicaklik x10,nem,islaklik,led,kapi,fan,fanOto,alarm,caliyor,kalan"));
    Serial.println(j);
  }
  else if (!telefondan) {                      // Bluetooth'ta bozuk gelen satir yok sayilir
    Serial.print(F("Bilinmeyen komut: "));
    Serial.println(k);
  }
}

void satirOku(Stream& kaynak, char* satir, byte& uzunluk, bool telefondan) {
  while (kaynak.available()) {
    char c = kaynak.read();
    if (c == '\n' || c == '\r') {
      satir[uzunluk] = 0;
      uzunluk = 0;
      komutIsle(satir, telefondan);
    } else if (uzunluk < 23) {
      satir[uzunluk++] = c;
    }
  }
}

// ---------- Kurulum ----------
void setup() {
  Serial.begin(9600);
  bluetooth.begin(9600);                       // HC-05 ve HC-06'nin fabrika hizi

  pinMode(PIN_LED_SALON, OUTPUT);
  pinMode(PIN_RADAR_LED, OUTPUT);
  pinMode(PIN_RADAR_TRIG, OUTPUT);
  pinMode(PIN_RADAR_ECHO, INPUT);
  pinMode(PIN_LED_GIRIS, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  ledAyarla(false);
  fanAyarla(false);
  servoDondur(KAPI_KAPALI_ACI);

  radarAyarla(RADAR_VAR);

  dht.begin();
  lcdBaslat();
  lcdSatir(0, "Akilli Ev");
  lcdSatir(1, "Basliyor...");

  Serial.println(F("Akilli ev hazir. Komut yaz, ornek: led ac"));
}

// ---------- Ana dongu ----------
void loop() {
  satirOku(Serial, seriSatir, seriUzunluk, false);
  satirOku(bluetooth, btSatir, btUzunluk, true);
  sensorleriOku();
  alarmKontrol();
  kapiKontrol();
  radarKontrol();
  fanOtomatikKontrol();
  ekranGuncelle();
  durumGonder();
}
