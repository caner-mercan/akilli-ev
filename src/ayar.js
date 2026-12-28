import AsyncStorage from '@react-native-async-storage/async-storage';

const ANAHTAR = 'akilli-ev-ayar';

function rastgeleKod() {
  const h = 'abcdefghjkmnpqrstuvwxyz23456789';
  let s = 'ev-';
  for (let i = 0; i < 10; i++) s += h[Math.floor(Math.random() * h.length)];
  return s;
}

export const varsayilan = () => ({
  deneme: true,
  sunucu: 'broker.hivemq.com',
  port: '8884',
  kullanici: '',
  sifre: '',
  evKodu: rastgeleKod(),
  kamera: '',
  sehir: 'Bartın',
  enlem: 41.63,
  boylam: 32.34,
});

export async function ayarOku() {
  try {
    const s = await AsyncStorage.getItem(ANAHTAR);
    if (s) return { ...varsayilan(), ...JSON.parse(s) };
  } catch (e) {}
  const v = varsayilan();
  await ayarYaz(v);
  return v;
}

export async function ayarYaz(a) {
  try {
    await AsyncStorage.setItem(ANAHTAR, JSON.stringify(a));
  } catch (e) {}
}

// Kaydetmeden önce kontrol. Sorun yoksa '' döner.
export function ayarHatasi(a) {
  if (a.kamera && !/^https:\/\/\S+$/i.test(a.kamera)) return 'Kamera adresi https:// ile başlamalı';
  if (a.deneme) return '';
  if (!/^[a-z0-9.-]+\.[a-z]+$/i.test(a.sunucu) && a.sunucu !== 'localhost')
    return 'Sunucu adresi yalnız ad olmalı, örnek: abc.s1.eu.hivemq.cloud';
  if (!/^\d+$/.test(a.port) || +a.port < 1 || +a.port > 65535) return 'Port bir sayı olmalı (8884)';
  if (!/^[A-Za-z0-9_-]{4,40}$/.test(a.evKodu))
    return 'Ev kodu 4-40 karakter olmalı: İngilizce harf, rakam, - ve _';
  return '';
}

export async function sehirBul(ad) {
  const r = await fetch(
    `https://geocoding-api.open-meteo.com/v1/search?count=1&language=tr&name=${encodeURIComponent(ad)}`,
  );
  const j = await r.json();
  const s = j.results?.[0];
  return s ? { sehir: s.name, enlem: s.latitude, boylam: s.longitude } : null;
}

// Önümüzdeki 12 saatteki en yüksek yağmur olasılığı (%)
export async function yagmurOlasiligi(enlem, boylam) {
  const r = await fetch(
    `https://api.open-meteo.com/v1/forecast?latitude=${enlem}&longitude=${boylam}&hourly=precipitation_probability&forecast_hours=12&timezone=auto`,
  );
  const j = await r.json();
  const l = (j.hourly?.precipitation_probability || []).filter(x => x != null);
  return l.length ? Math.max(...l) : null;
}
