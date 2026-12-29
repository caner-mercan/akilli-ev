import AsyncStorage from '@react-native-async-storage/async-storage';

const ANAHTAR = 'akilli-ev-ayar';

export const varsayilan = () => ({
  deneme: true,
  cihazAd: '',
  cihazAdres: '',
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
