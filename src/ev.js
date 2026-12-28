// Evin durumu: deneme modu (sanal ev) veya MQTT ile gerçek ESP32.
import { useCallback, useEffect, useRef, useState } from 'react';
import mqtt from 'mqtt';

export const BOS_DURUM = {
  sicaklik: null,
  nem: null,
  islaklik: null,
  pil: null,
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

// ---- Sanal ev: ESP32 kodundaki kuralların aynısı ----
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

const SANAL_EV = { ...BOS_DURUM, sicaklik: 25.4, nem: 52, islaklik: 0, pil: 86 };

/**
 * baglanti: 'deneme' | 'baglaniyor' | 'sunucu-yok' | 'ev-kapali' | 'bagli'
 */
export function useEv(ayar, mesajGoster) {
  const [durum, setDurum] = useState(BOS_DURUM);
  const [baglanti, setBaglanti] = useState('baglaniyor');
  const [hata, setHata] = useState('');
  const istemci = useRef(null);
  const sanal = useRef(SANAL_EV);
  const goster = useRef(mesajGoster);
  goster.current = mesajGoster;

  const { deneme, sunucu, port, kullanici, sifre, evKodu } = ayar;

  useEffect(() => {
    setHata('');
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
    setBaglanti('baglaniyor');
    const kok = `akilliev/${evKodu}`;
    const c = mqtt.connect({
      protocol: 'wss',
      hostname: sunucu,
      host: sunucu,
      port: Number(port),
      path: '/mqtt',
      username: kullanici || undefined,
      password: sifre || undefined,
      clientId: `app-${Math.random().toString(16).slice(2, 10)}`,
      clean: true,
      keepalive: 30,
      connectTimeout: 10000,
      reconnectPeriod: 3000,
      timerVariant: 'native',
      ...(ayar.testProtokol ? { protocol: ayar.testProtokol } : {}),
    });
    istemci.current = c;
    let evAcik = false;
    c.on('connect', () => {
      setHata('');
      setBaglanti(evAcik ? 'bagli' : 'ev-kapali');
      c.subscribe([`${kok}/durum`, `${kok}/baglanti`, `${kok}/cevap`]);
    });
    c.on('message', (konu, veri) => {
      const yazi = veri.toString();
      if (konu.endsWith('/baglanti')) {
        evAcik = yazi === '1';
        setBaglanti(evAcik ? 'bagli' : 'ev-kapali');
      } else if (konu.endsWith('/durum')) {
        try {
          setDurum({ ...BOS_DURUM, ...JSON.parse(yazi) });
        } catch (e) {
          // Bozuk mesaj: son bilinen durum ekranda kalır
        }
      } else if (konu.endsWith('/cevap')) goster.current(yazi);
    });
    c.on('error', e => {
      setHata(
        /not authorized|bad user/i.test(e.message)
          ? 'Kullanıcı adı veya şifre yanlış'
          : 'Sunucuya ulaşılamadı',
      );
      setBaglanti('sunucu-yok');
    });
    c.on('close', () => {
      evAcik = false;
      setBaglanti('sunucu-yok');
    });
    return () => {
      istemci.current = null;
      c.removeAllListeners();
      c.on('error', () => {});
      c.end(true);
    };
  }, [deneme, sunucu, port, kullanici, sifre, evKodu, ayar.testProtokol]);

  const komut = useCallback(
    k => {
      if (deneme) {
        const [y, cevap] = sanalKomut(sanal.current, k);
        sanal.current = y;
        setDurum(y);
        if (cevap) goster.current(cevap);
      } else if (istemci.current?.connected) {
        istemci.current.publish(`akilliev/${evKodu}/komut`, k);
      }
    },
    [deneme, evKodu],
  );

  return { durum, baglanti, hata, komut, hazir: baglanti === 'deneme' || baglanti === 'bagli' };
}
