# Akıllı Ev (Arduino sürümü)

Arduino UNO ve HC-05 veya HC-06 ile çalışan akıllı ev: Arduino kodu ve Android uygulaması (React Native).
ESP32 sürümü `main` dalında durur.

- `arduino/akilli_ev_uno/akilli_ev_uno.ino`: Arduino UNO kodu, bağlantılar dosyanın başında
- `App.js`, `src/`: telefon uygulaması (radar ekranı `src/Radar.js`)
- `android/app/src/main/java/com/akilliev/EvBluetooth.kt`: Bluetooth bağlantısı
- `.github/workflows/apk.yml`: bu dala her gönderimde APK derler, Releases bölümüne koyar

## Kullanım

1. `akilli_ev_uno.ino` dosyasını Arduino UNO'ya yükle.
2. Telefonun Bluetooth ayarlarında HC-05 veya HC-06 ile eşleş (şifre 1234 veya 0000).
3. Uygulamada Ayarlar'dan deneme modunu kapat, "Cihazları göster" ile modülü seç, kaydet.

Modül aynı anda tek telefona bağlanır.
