/*
  AKILLI EV KONTROL SISTEMI - ESP32 (internet baglantili)

  Gerekli kutuphaneler:
    - ESP32Servo
    - DHT sensor library (Adafruit) + Adafruit Unified Sensor
    - LiquidCrystal I2C
    - PubSubClient (Nick O'Leary)

  Baglantilar:
    LED (220 ohm ile)     -> 26
    PIR OUT               -> 27
    Buzzer SIG            -> 25
    DHT22 DATA            -> 4
    HC-SR04 Trig          -> 19
    HC-SR04 Echo          -> 18  (1k / 2k gerilim bolucu ile)
    Servo sinyal          -> 13
    TB6612 PWMA/AIN1/AIN2 -> 23 / 32 / 33
    LCD SDA / SCL         -> 21 / 22
    Yagmur sensoru AO     -> 35
    Pil seviyesi          -> 34  (2 adet 100k gerilim bolucu ile)

  Komutlar telefondan MQTT ile gelir. Seri Monitorden de yazilabilir (115200):
    led ac      led kapat
    kapi ac     kapi kapat
    fan ac      fan kapat     fan oto
    alarm kur   alarm kapat
    durum
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <DHT.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

// ---------- INTERNET: bu bolumu doldur ----------
// DIKKAT: Cirkit projen herkese acik. Gercek Wi-Fi ve HiveMQ sifreni oraya yazma.
const char* WIFI_AD = "";                      // Bos birakirsan internetsiz calisir
const char* WIFI_SIFRE = "";
const char* EV_KODU = "";                      // Uygulamadaki Ayarlar > Ev kodu ile ayni
const char* MQTT_SUNUCU = "broker.hivemq.com"; // Test sunucusu. Sonra HiveMQ Cloud adresin
const char* MQTT_KULLANICI = "";
const char* MQTT_SIFRE = "";
const int MQTT_PORT = 8883;                    // Sifreli baglanti portu

// Sunucunun kimligini dogrulayan sertifika (ISRG Root X1, 2035'e kadar gecerli)
const char SERTIFIKA[] = R"CERT(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)CERT";

// ---------- Pinler ----------
const int PIN_LED = 26;
const int PIN_PIR = 27;
const int PIN_BUZZER = 25;
const int PIN_DHT = 4;
const int PIN_TRIG = 19;
const int PIN_ECHO = 18;
const int PIN_SERVO = 13;
const int PIN_FAN_PWM = 23;
const int PIN_FAN_IN1 = 32;
const int PIN_FAN_IN2 = 33;
const int PIN_SDA = 21;
const int PIN_SCL = 22;
const int PIN_YAGMUR = 35;
const int PIN_PIL = 34;

// ---------- Ayarlar (buradan degistirebilirsin) ----------
const int LCD_ADRES = 0x27;                    // Ekran bos kalirsa 0x3F dene
const int KAPI_KAPALI_ACI = 0;
const int KAPI_ACIK_ACI = 90;
const int KAPI_MESAFE_CM = 15;                 // Bundan yakinsa kapi acilir
const unsigned long KAPI_ACIK_MS = 5000;       // Kapi bu sure sonra kapanir
const int ALARM_SURE_SN = 30;                  // Geri sayim suresi
const unsigned long PIR_ISINMA_MS = 5000;      // Gercek PIR icin 60000 yap
const float FAN_AC_SICAKLIK = 28.0;
const float FAN_KAPAT_SICAKLIK = 26.0;
const float FAN_AC_NEM = 70.0;
const float FAN_KAPAT_NEM = 65.0;

// ---------- Nesneler ----------
LiquidCrystal_I2C lcd(LCD_ADRES, 16, 2);
Servo kapiServo;
DHT dht(PIN_DHT, DHT22);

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
int yagmurYuzde = 0;
int pilYuzde = 0;
int yakinSayaci = 0;
int ekranSayfa = 0;
unsigned long kapiAcilmaZamani = 0;
unsigned long alarmBaslangic = 0;
unsigned long sonMesafe = 0;
unsigned long sonDht = 0;
unsigned long sonAnalog = 0;
unsigned long sonEkran = 0;
unsigned long sonSayfa = 0;
String seriSatir = "";
String sonDurumJson = "";
unsigned long sonDurumKontrol = 0;
unsigned long sonDurumGonderim = 0;

// Internet isleri ayri gorevde calisir: baglanti kopsa bile alarm ve kapi durmaz
struct Komut { char yazi[40]; };
struct Mesaj { char yazi[256]; };
QueueHandle_t komutKuyrugu;
QueueHandle_t durumKuyrugu;
QueueHandle_t cevapKuyrugu;

// ---------- LCD ----------
void lcdSatir(int satir, String yazi) {
  while (yazi.length() < 16) yazi += ' ';      // Eski harfleri siler
  lcd.setCursor(0, satir);
  lcd.print(yazi.substring(0, 16));
}

// ---------- LED ----------
void ledAyarla(bool ac) {
  ledAcik = ac;
  digitalWrite(PIN_LED, ac ? HIGH : LOW);
}

// ---------- Fan ----------
void fanAyarla(bool ac) {
  fanAcik = ac;
  digitalWrite(PIN_FAN_IN1, ac ? HIGH : LOW);
  digitalWrite(PIN_FAN_IN2, LOW);
  digitalWrite(PIN_FAN_PWM, ac ? HIGH : LOW);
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
void kapiKapat() {
  kapiAcik = false;
  kapiServo.write(KAPI_KAPALI_ACI);
}

// Alarm calarken kapi hicbir yoldan acilmaz
bool kapiAc() {
  if (alarmCaliyor) return false;
  if (!kapiAcik) kapiServo.write(KAPI_ACIK_ACI);
  kapiAcik = true;
  kapiAcilmaZamani = millis();
  return true;
}

long mesafeOku() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long sure = pulseIn(PIN_ECHO, HIGH, 25000);
  if (sure == 0) return -1;                    // Yanki yok
  return sure / 58;
}

void kapiKontrol() {
  if (millis() - sonMesafe >= 100) {
    sonMesafe = millis();
    long cm = mesafeOku();
    if (cm >= 0 && cm < KAPI_MESAFE_CM) yakinSayaci++;
    else yakinSayaci = 0;
    if (yakinSayaci >= 2) kapiAc();            // Tek hatali olcumde acilmaz
  }
  if (kapiAcik && millis() - kapiAcilmaZamani >= KAPI_ACIK_MS) kapiKapat();
}

// ---------- Alarm ----------
void alarmBaslat() {
  alarmCaliyor = true;
  alarmBaslangic = millis();
  kapiKapat();
  Serial.println("ALARM: hareket algilandi, kapi kilitlendi");
}

void alarmBitir() {
  alarmCaliyor = false;
  digitalWrite(PIN_BUZZER, LOW);
  Serial.println("Alarm bitti, kapi normale dondu");
}

int alarmKalanSn() {
  unsigned long gecen = (millis() - alarmBaslangic) / 1000;
  return gecen >= (unsigned long)ALARM_SURE_SN ? 0 : ALARM_SURE_SN - (int)gecen;
}

void alarmKontrol() {
  bool hareket = millis() >= PIR_ISINMA_MS && digitalRead(PIN_PIR) == HIGH;
  bool yeniHareket = hareket && !oncekiHareket;
  oncekiHareket = hareket;

  if (alarmKurulu && !alarmCaliyor && yeniHareket) alarmBaslat();

  if (alarmCaliyor) {
    if (alarmKalanSn() == 0) {
      alarmBitir();
    } else {
      bool ses = ((millis() - alarmBaslangic) / 250) % 2 == 0;
      digitalWrite(PIN_BUZZER, ses ? HIGH : LOW);
    }
  }
}

// ---------- Sensorler ----------
void sensorleriOku() {
  if (millis() - sonDht >= 2000) {
    sonDht = millis();
    sicaklik = dht.readTemperature();
    nem = dht.readHumidity();
  }
  if (millis() - sonAnalog >= 500) {
    sonAnalog = millis();
    // Kuru = yuksek deger, islak = dusuk deger
    yagmurYuzde = constrain(map(analogRead(PIN_YAGMUR), 4095, 1000, 0, 100), 0, 100);
    // Bolucu gerilimi yariya indirir: 3300 mV bos, 4200 mV dolu
    long pilMv = analogReadMilliVolts(PIN_PIL) * 2L;
    pilYuzde = constrain(map(pilMv, 3300, 4200, 0, 100), 0, 100);
  }
}

// ---------- Ekran ----------
void ekranGuncelle() {
  if (millis() - sonEkran < 250) return;
  sonEkran = millis();

  if (alarmCaliyor) {
    lcdSatir(0, "!! ALARM !!");
    lcdSatir(1, "Kilitli: " + String(alarmKalanSn()) + " sn");
    return;
  }
  if (millis() - sonSayfa >= 3000) {
    sonSayfa = millis();
    ekranSayfa = (ekranSayfa + 1) % 3;
  }
  if (ekranSayfa == 0) {
    if (isnan(sicaklik) || isnan(nem)) {
      lcdSatir(0, "DHT22 okunamadi");
      lcdSatir(1, "Kabloyu kontrol");
    } else {
      lcdSatir(0, "Sicaklik: " + String(sicaklik, 1) + "C");
      lcdSatir(1, "Nem: %" + String(nem, 0));
    }
  } else if (ekranSayfa == 1) {
    lcdSatir(0, "Islaklik: %" + String(yagmurYuzde));
    lcdSatir(1, "Pil: %" + String(pilYuzde));
  } else {
    lcdSatir(0, kapiAcik ? "Kapi: acik" : "Kapi: kapali");
    lcdSatir(1, alarmKurulu ? "Alarm: kurulu" : "Alarm: kapali");
  }
}

// ---------- Uygulamaya durum gonderme ----------
void cevapGonder(const char* yazi) {
  Mesaj m;
  snprintf(m.yazi, sizeof(m.yazi), "%s", yazi);
  xQueueSend(cevapKuyrugu, &m, 0);
}

const char* evetHayir(bool b) { return b ? "true" : "false"; }

String durumJson() {
  char s[16] = "null";
  char n[16] = "null";
  if (!isnan(sicaklik)) snprintf(s, sizeof(s), "%.1f", sicaklik);
  if (!isnan(nem)) snprintf(n, sizeof(n), "%.0f", nem);
  char j[256];
  snprintf(j, sizeof(j),
    "{\"sicaklik\":%s,\"nem\":%s,\"islaklik\":%d,\"pil\":%d,\"led\":%s,\"kapi\":%s,"
    "\"fan\":%s,\"fanOto\":%s,\"alarm\":%s,\"caliyor\":%s,\"kalan\":%d}",
    s, n, yagmurYuzde, pilYuzde, evetHayir(ledAcik), evetHayir(kapiAcik),
    evetHayir(fanAcik), evetHayir(fanOtomatik), evetHayir(alarmKurulu),
    evetHayir(alarmCaliyor), alarmCaliyor ? alarmKalanSn() : 0);
  return String(j);
}

// Degisiklik varsa hemen, yoksa 10 saniyede bir gonderir
void durumGonder() {
  if (millis() - sonDurumKontrol < 200) return;
  sonDurumKontrol = millis();
  String j = durumJson();
  if (j == sonDurumJson && millis() - sonDurumGonderim < 10000) return;
  sonDurumJson = j;
  sonDurumGonderim = millis();
  Mesaj m;
  snprintf(m.yazi, sizeof(m.yazi), "%s", j.c_str());
  xQueueOverwrite(durumKuyrugu, &m);
}

// ---------- Komutlar ----------
void durumYaz() {
  Serial.println("--- DURUM ---");
  Serial.println("Sicaklik: " + String(sicaklik, 1) + " C");
  Serial.println("Nem: %" + String(nem, 0));
  Serial.println("Islaklik: %" + String(yagmurYuzde));
  Serial.println("Pil: %" + String(pilYuzde));
  Serial.println(String("LED: ") + (ledAcik ? "acik" : "kapali"));
  Serial.println(String("Kapi: ") + (kapiAcik ? "acik" : "kapali"));
  Serial.println(String("Fan: ") + (fanAcik ? "acik" : "kapali") + (fanOtomatik ? " (oto)" : " (elle)"));
  Serial.println(String("Alarm: ") + (alarmCaliyor ? "CALIYOR" : (alarmKurulu ? "kurulu" : "kapali")));
}

// Hem Seri Monitorden hem uygulamadan gelen komutlar buraya girer
void komutIsle(String k) {
  k.trim();
  k.toLowerCase();
  if (k.length() == 0) return;

  if (k == "led ac") ledAyarla(true);
  else if (k == "led kapat") ledAyarla(false);
  else if (k == "kapi ac") {
    if (!kapiAc()) {
      Serial.println("REDDEDILDI: alarm caliyor, kapi kilitli");
      cevapGonder("Alarm çalıyor, kapı kilitli");
      return;
    }
  }
  else if (k == "kapi kapat") kapiKapat();
  else if (k == "fan ac") { fanOtomatik = false; fanAyarla(true); }
  else if (k == "fan kapat") { fanOtomatik = false; fanAyarla(false); }
  else if (k == "fan oto") fanOtomatik = true;
  else if (k == "alarm kur") alarmKurulu = true;
  else if (k == "alarm kapat") {
    alarmKurulu = false;
    if (alarmCaliyor) alarmBitir();
  }
  else if (k == "durum") { durumYaz(); return; }
  else { Serial.println("Bilinmeyen komut: " + k); return; }

  Serial.println("Tamam: " + k);
}

void seriOku() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      komutIsle(seriSatir);
      seriSatir = "";
    } else if (seriSatir.length() < 40) {
      seriSatir += c;
    }
  }
}

void uygulamaKomutlari() {
  Komut k;
  while (xQueueReceive(komutKuyrugu, &k, 0) == pdTRUE) komutIsle(String(k.yazi));
}

// ---------- Internet gorevi (cekirdek 0) ----------
WiFiClientSecure guvenliBaglanti;
PubSubClient mqtt(guvenliBaglanti);
char konuKomut[80];
char konuDurum[80];
char konuBaglanti[80];
char konuCevap[80];

void mqttMesaj(char* konu, uint8_t* veri, unsigned int uzunluk) {
  Komut k;
  if (uzunluk >= sizeof(k.yazi)) return;
  memcpy(k.yazi, veri, uzunluk);
  k.yazi[uzunluk] = 0;
  xQueueSend(komutKuyrugu, &k, 0);
}

void internetGorevi(void*) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_AD, WIFI_SIFRE);
  guvenliBaglanti.setCACert(SERTIFIKA);
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
  mqtt.setBufferSize(512);
  mqtt.setCallback(mqttMesaj);
  String istemciAdi = String(EV_KODU) + "-esp32";
  Mesaj son;
  bool sonVar = false;

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }
    if (!mqtt.connected()) {
      bool kimlikli = strlen(MQTT_KULLANICI) > 0;
      // Baglanti koparsa sunucu uygulamaya otomatik "0" (ev cevrimdisi) der
      bool oldu = mqtt.connect(istemciAdi.c_str(),
        kimlikli ? MQTT_KULLANICI : NULL, kimlikli ? MQTT_SIFRE : NULL,
        konuBaglanti, 1, true, "0");
      if (!oldu) {
        Serial.println("MQTT baglanamadi, kod: " + String(mqtt.state()));
        vTaskDelay(pdMS_TO_TICKS(5000));
        continue;
      }
      Serial.println("MQTT baglandi");
      mqtt.subscribe(konuKomut);
      mqtt.publish(konuBaglanti, "1", true);
      if (sonVar) mqtt.publish(konuDurum, son.yazi, true);
    }
    mqtt.loop();
    if (xQueueReceive(durumKuyrugu, &son, 0) == pdTRUE) {
      sonVar = true;
      mqtt.publish(konuDurum, son.yazi, true);
    }
    Mesaj c;
    while (xQueueReceive(cevapKuyrugu, &c, 0) == pdTRUE) mqtt.publish(konuCevap, c.yazi);
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

// ---------- Kurulum ----------
void setup() {
  Serial.begin(115200);
  komutKuyrugu = xQueueCreate(8, sizeof(Komut));
  durumKuyrugu = xQueueCreate(1, sizeof(Mesaj));
  cevapKuyrugu = xQueueCreate(4, sizeof(Mesaj));

  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_PIR, INPUT);
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);
  pinMode(PIN_FAN_PWM, OUTPUT);
  pinMode(PIN_FAN_IN1, OUTPUT);
  pinMode(PIN_FAN_IN2, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  ledAyarla(false);
  fanAyarla(false);

  kapiServo.setPeriodHertz(50);
  kapiServo.attach(PIN_SERVO, 500, 2400);
  kapiKapat();

  dht.begin();
  Wire.begin(PIN_SDA, PIN_SCL);
  lcd.init();
  lcd.backlight();
  lcdSatir(0, "Akilli Ev");
  lcdSatir(1, "Basliyor...");

  Serial.println("Akilli ev hazir. Komut yaz, ornek: led ac");

  if (strlen(WIFI_AD) > 0 && strlen(EV_KODU) > 0) {
    snprintf(konuKomut, sizeof(konuKomut), "akilliev/%s/komut", EV_KODU);
    snprintf(konuDurum, sizeof(konuDurum), "akilliev/%s/durum", EV_KODU);
    snprintf(konuBaglanti, sizeof(konuBaglanti), "akilliev/%s/baglanti", EV_KODU);
    snprintf(konuCevap, sizeof(konuCevap), "akilliev/%s/cevap", EV_KODU);
    xTaskCreatePinnedToCore(internetGorevi, "internet", 10240, NULL, 1, NULL, 0);
  } else {
    Serial.println("Wi-Fi adi veya ev kodu bos: internetsiz calisiyor");
  }
}

// ---------- Ana dongu ----------
void loop() {
  seriOku();
  uygulamaKomutlari();
  sensorleriOku();
  alarmKontrol();
  kapiKontrol();
  fanOtomatikKontrol();
  ekranGuncelle();
  durumGonder();
  delay(5);
}
