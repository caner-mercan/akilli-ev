/*
  AKILLI EV KONTROL SISTEMI - ARDUINO UNO (HC-05 Bluetooth ile)

  Gerekli kutuphaneler (Tools > Manage Libraries):
    - DHT sensor library (Adafruit) + Adafruit Unified Sensor
    - LiquidCrystal I2C (Frank de Brabander)
    - Servo (yoksa kur)

  Baglantilar:
    PIR OUT                -> D2
    Salon LED (330 ohm)    -> D3
    DHT11 DATA             -> D4   (4 bacakli DHT11'de DATA ile 5V arasina 10k)
    Fan (motor surucu)     -> D5   (L9110S: IA=D5, IB=GND / L298N: IN1=D5, IN2=GND)
    Servo sinyal (turuncu) -> D6
    HC-SR04 Trig / Echo    -> D7 / D8
    Buzzer +               -> D9
    HC-05 TXD              -> D10
    HC-05 RXD              -> D11  (gerilim bolucu ile: D11 - 330 - RXD - 330 - 330 - GND)
    Hol LED (330 ohm)      -> D12
    Giris LED (330 ohm)    -> D13
    Yagmur sensoru S       -> A0
    LCD SDA / SCL          -> A4 / A5

  Servo ve motor surucu AYRI 5V kaynaktan beslenir. Butun GND'ler birlesik olmali.

  Komutlar telefondan gelir. Seri Monitorden de yazilabilir (9600, New Line):
    led ac      led kapat
    kapi ac     kapi kapat
    fan ac      fan kapat     fan oto
    alarm kur   alarm kapat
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
const byte PIN_LED_HOL = 12;
const byte PIN_LED_GIRIS = 13;
const byte PIN_YAGMUR = A0;

// ---------- Ayarlar (buradan degistirebilirsin) ----------
const byte KAPI_KAPALI_ACI = 0;
const byte KAPI_ACIK_ACI = 90;
const int KAPI_MESAFE_CM = 25;                 // Bundan yakinsa kapi acilir
const unsigned long KAPI_ACIK_MS = 5000;       // Son algilamadan sonra acik kalma suresi
const unsigned long SERVO_DONUS_MS = 700;      // Bu surede doner, sonra titremesin diye birakilir
const int ALARM_SURE_SN = 30;                  // Geri sayim suresi
const unsigned long PIR_ISINMA_MS = 60000;     // PIR acilista 1 dakika isinir
const float FAN_AC_SICAKLIK = 28.0;
const float FAN_KAPAT_SICAKLIK = 26.0;
const float FAN_AC_NEM = 70.0;
const float FAN_KAPAT_NEM = 65.0;
const int YAGMUR_ISLAK = 600;                  // Sensor tam islakken okunan A0 degeri

// ---------- Nesneler ----------
SoftwareSerial bluetooth(PIN_BT_RX, PIN_BT_TX);
Servo kapiServo;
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
  digitalWrite(PIN_LED_HOL, ac);
  digitalWrite(PIN_LED_GIRIS, ac);
}

// ---------- Fan ----------
void fanAyarla(bool ac) {
  fanAcik = ac;
  digitalWrite(PIN_FAN, ac);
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

int mesafeOku() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long sure = pulseIn(PIN_ECHO, HIGH, 12000);   // Yaklasik 2 metreye kadar
  if (sure == 0) return -1;                    // Yanki yok
  return sure / 58;
}

void kapiKontrol() {
  if (millis() - sonMesafe >= 100) {
    sonMesafe = millis();
    int cm = mesafeOku();
    if (cm >= 0 && cm < KAPI_MESAFE_CM) {
      if (yakinSayaci < 2) yakinSayaci++;
    } else yakinSayaci = 0;
    if (yakinSayaci >= 2) kapiAc();            // Tek hatali olcumde acilmaz
  }
  if (kapiAcik && millis() - kapiAcilmaZamani >= KAPI_ACIK_MS) kapiKapat();
  if (kapiServo.attached() && millis() - servoZamani >= SERVO_DONUS_MS) kapiServo.detach();
}

// ---------- Alarm ----------
int alarmKalanSn() {
  unsigned long gecen = (millis() - alarmBaslangic) / 1000;
  return gecen >= (unsigned long)ALARM_SURE_SN ? 0 : ALARM_SURE_SN - (int)gecen;
}

void alarmBaslat() {
  alarmCaliyor = true;
  alarmBaslangic = millis();
  kapiKapat();
  Serial.println(F("ALARM: hareket algilandi, kapi kilitlendi"));
}

void alarmBitir() {
  alarmCaliyor = false;
  noTone(PIN_BUZZER);
  digitalWrite(PIN_BUZZER, LOW);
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
      static bool oncekiSes = false;
      bool ses = ((millis() - alarmBaslangic) / 250) % 2 == 0;
      if (ses != oncekiSes) {
        if (ses) tone(PIN_BUZZER, 2000);       // Aktif ve pasif buzzer ile calisir
        else noTone(PIN_BUZZER);
      }
      oncekiSes = ses;
    }
  }
}

// ---------- Sensorler ----------
void sensorleriOku() {
  // Servo donerken okunmaz: DHT okumasi servoyu titretir
  if (millis() - sonDht >= 2500 && !kapiServo.attached()) {
    sonDht = millis();
    sicaklik = dht.readTemperature();
    nem = dht.readHumidity();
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
  bluetooth.println(j);
}

// ---------- Komutlar ----------
// Telefona once cevap yazilir, sonra is yapilir. Cevap gelmezse telefon komutu tekrarlar.
void tamam(const char* k, bool telefondan) {
  if (telefondan) {
    bluetooth.print(F("T,"));
    bluetooth.println(k);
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
  if (!strcmp(k, "led ac")) { tamam(k, telefondan); ledAyarla(true); }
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
  bluetooth.begin(9600);                       // HC-05'in fabrika hizi

  pinMode(PIN_LED_SALON, OUTPUT);
  pinMode(PIN_LED_HOL, OUTPUT);
  pinMode(PIN_LED_GIRIS, OUTPUT);
  pinMode(PIN_FAN, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  ledAyarla(false);
  fanAyarla(false);
  servoDondur(KAPI_KAPALI_ACI);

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
  fanOtomatikKontrol();
  ekranGuncelle();
  durumGonder();
}
