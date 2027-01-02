// Evin durumu: deneme modu (sanal ev) veya Bluetooth ile gerçek Arduino.
import { useCallback, useEffect, useRef, useState } from 'react';
import { evBaglantisi } from './baglanti';
import { bluetooth } from './bluetooth';

export const BOS_DURUM = {
  sicaklik: null,
  nem: null,
  islaklik: null,
  led: false,
  kapi: false,
  fan: false,
  fanOto: true,
  alarm: true,
  caliyor: false,
  kalan: 0,
};

const ALARM_SURE = 30;
const KAPI_SURE = 5;

// ---- Sanal ev: Arduino kodundaki kuralların aynısı ----
export function sanalKomut(d, k) {
  const y = { ...d };
  let cevap = '';
  if (k === 'led ac') y.led = true;
  else if (k === 'led kapat') y.led = false;
  else if (k === 'kapi ac') {
    if (d.caliyor) cevap = 'Alarm çalıyor, kapı kilitli';
    else {
      y.kapi = true;
      y.kapiSn = KAPI_SURE;
    }
  } else if (k === 'kapi kapat') y.kapi = false;
  else if (k === 'fan ac') {
    y.fan = true;
    y.fanOto = false;
  } else if (k === 'fan kapat') {
    y.fan = false;
    y.fanOto = false;
  } else if (k === 'fan oto') y.fanOto = true;
  else if (k === 'alarm kur') y.alarm = true;
  else if (k === 'alarm kapat') {
    y.alarm = false;
    y.caliyor = false;
    y.kalan = 0;
  } else if (k === 'hareket') {
    if (d.alarm && !d.caliyor) {
      y.caliyor = true;
      y.kalan = ALARM_SURE;
      y.kapi = false;
    } else if (!d.alarm) cevap = 'Alarm kapalı, hareket yok sayıldı';
  }
  return [fanKurali(y), cevap];
}

function fanKurali(d) {
  if (!d.fanOto) return d;
  if (d.sicaklik >= 28 || d.nem >= 70) return { ...d, fan: true };
  if (d.sicaklik <= 26 && d.nem <= 65) return { ...d, fan: false };
  return d;
}

export function sanalSaniye(d, rastgele = Math.random) {
  const y = { ...d };
  const hedef = y.fan ? 25 : 29;
  y.sicaklik = +(y.sicaklik + (hedef - y.sicaklik) * 0.02 + (rastgele() - 0.5) * 0.1).toFixed(1);
  y.nem = Math.round(Math.min(75, Math.max(40, y.nem + (rastgele() - 0.5) * 2)));
  if (y.kapi && --y.kapiSn <= 0) y.kapi = false;
  if (y.caliyor && --y.kalan <= 0) {
    y.caliyor = false;
    y.kalan = 0;
  }
  return fanKurali(y);
}

const SANAL_EV = { ...BOS_DURUM, sicaklik: 25.4, nem: 52, islaklik: 0 };

/**
 * baglanti: 'deneme' | 'secilmedi' | 'baglaniyor' | 'bagli' | 'veri-yok' | 'kopuk' |
 *           'izin-yok' | 'bluetooth-kapali' | 'bluetooth-yok'
 */
export function useEv(ayar, mesajGoster) {
  const [durum, setDurum] = useState(BOS_DURUM);
  const [baglanti, setBaglanti] = useState('baglaniyor');
  const gercek = useRef(null);
  const radarDinleyen = useRef(null);
  const sanal = useRef(SANAL_EV);
  const goster = useRef(mesajGoster);
  goster.current = mesajGoster;

  const { deneme, cihazAdres } = ayar;

  useEffect(() => {
    if (deneme) {
      sanal.current = SANAL_EV;
      setDurum(SANAL_EV);
      setBaglanti('deneme');
      const t = setInterval(() => {
        sanal.current = sanalSaniye(sanal.current);
        setDurum(sanal.current);
      }, 1000);
      return () => clearInterval(t);
    }

    setDurum(BOS_DURUM);
    if (!cihazAdres) {
      setBaglanti('secilmedi');
      return;
    }
    const e = evBaglantisi({
      bt: bluetooth,
      adres: cihazAdres,
      durumBildir: setDurum,
      radarBildir: o => radarDinleyen.current?.(o),
      baglantiBildir: b => {
        setBaglanti(b);
        // Bağlantı yokken eski alarm ekranda ve titreşimde kalmasın
        if (b !== 'bagli') setDurum(BOS_DURUM);
      },
      mesajBildir: m => goster.current(m),
    });
    gercek.current = e;
    return () => {
      gercek.current = null;
      e.kapat();
    };
  }, [deneme, cihazAdres]);

  const komut = useCallback(
    k => {
      if (deneme) {
        const [y, cevap] = sanalKomut(sanal.current, k);
        sanal.current = y;
        setDurum(y);
        if (cevap) goster.current(cevap);
      } else gercek.current?.komut(k);
    },
    [deneme],
  );

  const radarDinle = useCallback(f => {
    radarDinleyen.current = f;
    return () => {
      radarDinleyen.current = null;
    };
  }, []);

  return { durum, baglanti, komut, radarDinle, hazir: baglanti === 'deneme' || baglanti === 'bagli' };
}
