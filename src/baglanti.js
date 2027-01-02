// HC-05 / HC-06 bağlantısı: kendiliğinden bağlanır, koparsa yeniden dener, komutu onay gelene kadar tekrarlar.

export const ONAY_SURESI = 700;
export const DENEME_SAYISI = 4;
const YENIDEN_BAGLAN = 3000;
const SESSIZLIK = 7000;

// "D,254,52,0,1,0,0,1,1,0,0" -> durum. Bozuk satırda null döner.
export function satirCoz(satir) {
  const p = satir.split(',');
  if (p.length !== 11 || p[0] !== 'D') return null;
  const [sic, nem, ...kalan] = p.slice(1);
  if (![sic, nem].every(x => /^(x|-?\d{1,4})$/.test(x)) || !kalan.every(x => /^\d{1,3}$/.test(x))) return null;
  const [islaklik, led, kapi, fan, fanOto, alarm, caliyor, sn] = kalan.map(Number);
  if ([led, kapi, fan, fanOto, alarm, caliyor].some(x => x > 1) || islaklik > 100) return null;
  return {
    sicaklik: sic === 'x' ? null : sic / 10,
    nem: nem === 'x' ? null : +nem,
    islaklik,
    led: !!led,
    kapi: !!kapi,
    fan: !!fan,
    fanOto: !!fanOto,
    alarm: !!alarm,
    caliyor: !!caliyor,
    kalan: sn,
  };
}

// "R,96,0,99,20,102,21" -> [[96, 0], [99, 20], [102, 21]]. Bozuk satırda null döner.
export function radarCoz(satir) {
  if (!/^R(,\d{1,3},\d{1,3}){3}$/.test(satir)) return null;
  const p = satir.split(',').slice(1).map(Number);
  const l = [[p[0], p[1]], [p[2], p[3]], [p[4], p[5]]];
  return l.every(([a, cm]) => a <= 180 && cm <= 100) ? l : null;
}

const SEBEP = { IZIN: 'izin-yok', KAPALI: 'bluetooth-kapali', YOK: 'bluetooth-yok' };

/**
 * bt: { baglan(adres), yaz(metin), kapat(), dinle(satir, koptu) -> birak() }
 * durumBildir(durum), radarBildir(olcumler veya kapalıysa null), baglantiBildir(ad), mesajBildir(yazi)
 */
export function evBaglantisi({ bt, adres, durumBildir, radarBildir, baglantiBildir, mesajBildir }) {
  let bitti = false;
  let bagli = false;
  let yenidenZaman, sessizZaman, onayZaman;
  let sira = [];
  let bekleyen = null;

  const sessizlikKur = () => {
    clearTimeout(sessizZaman);
    sessizZaman = setTimeout(() => baglantiBildir('veri-yok'), SESSIZLIK);
  };

  const yenidenDene = () => {
    clearTimeout(yenidenZaman);
    yenidenZaman = setTimeout(baglan, YENIDEN_BAGLAN);
  };

  const koptu = ad => {
    bagli = false;
    clearTimeout(sessizZaman);
    clearTimeout(onayZaman);
    sira = [];
    bekleyen = null;
    if (bitti) return;
    baglantiBildir(ad);
    yenidenDene();
  };

  async function baglan() {
    try {
      await bt.baglan(adres);
      if (bitti) return;
      bagli = true;
      sessizlikKur();
    } catch (e) {
      if (!bitti) koptu(SEBEP[e.code] || 'kopuk');
    }
  }

  const siradaki = () => {
    clearTimeout(onayZaman);
    bekleyen = sira.length ? { komut: sira.shift(), kalan: DENEME_SAYISI } : null;
    if (bekleyen) yolla();
  };

  const yolla = () => {
    if (bekleyen.kalan-- <= 0) {
      if (bekleyen.komut !== 'radar yayin') mesajBildir('Komut Arduino’ya ulaşmadı, tekrar dene');
      return siradaki();
    }
    // Baştaki satır sonu, yarım kalmış bozuk satırı temizler
    bt.yaz(`\n${bekleyen.komut}\n`).catch(() => {});
    onayZaman = setTimeout(yolla, ONAY_SURESI);
  };

  const birak = bt.dinle(
    satir => {
      if (bitti || !bagli) return;
      if (satir[0] === 'T') {
        if (bekleyen && satir === `T,${bekleyen.komut}`) siradaki();
        return;
      }
      if (satir === 'H,kilitli') {
        if (bekleyen?.komut === 'kapi ac') {
          mesajBildir('Alarm çalıyor, kapı kilitli');
          siradaki();
        }
        return;
      }
      if (satir[0] === 'R') {
        const o = radarCoz(satir);
        if (o || satir === 'R,kapali') radarBildir?.(o);
        return;
      }
      const d = satirCoz(satir);
      if (!d) return;
      sessizlikKur();
      baglantiBildir('bagli');
      durumBildir(d);
    },
    () => bagli && koptu('kopuk'),
  );

  baglantiBildir('baglaniyor');
  baglan();

  return {
    komut(k) {
      if (!bagli) return;
      sira.push(k);
      if (!bekleyen) siradaki();
    },
    kapat() {
      bitti = true;
      bagli = false;
      [yenidenZaman, sessizZaman, onayZaman].forEach(clearTimeout);
      birak();
      bt.kapat();
    },
  };
}
