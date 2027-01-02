// Radar ekranı: Arduino'nun gönderdiği açı ve mesafeleri dönen yeşil radar olarak çizer.
import React, { useEffect, useRef, useState } from 'react';
import { Animated, Easing, ScrollView, StyleSheet, Switch, Text, useWindowDimensions, View } from 'react-native';

const MENZIL = 30; // cm, Arduino kodundaki RADAR_MENZIL_CM ile aynı
const PAKET_MS = 180; // Arduino 3 ölçümü bir pakette yollar
const IZ_MS = 4000; // Görülen nokta bu sürede söner
const YESIL = '#35E06B';
const KUYRUK = Array.from({ length: 22 }, (_, i) => i);

export const BOS_RADAR = { aci: 90, yon: 1, noktalar: [], hedef: null, zaman: 0, kapali: false };

// olcumler: [[aci, cm], ...]  cm 0 ise bir şey görmedi. null ise radar kapalı.
export function radarIsle(r, olcumler, simdi) {
  if (!olcumler) return { ...BOS_RADAR, kapali: true, zaman: simdi };
  const aci = olcumler[olcumler.length - 1][0];
  const yeni = olcumler.filter(o => o[1] > 0).map(([a, cm], i) => ({ k: `${simdi}-${i}`, aci: a, cm, t: simdi }));
  const son = yeni[yeni.length - 1];
  return {
    aci,
    yon: aci === r.aci ? r.yon : Math.sign(aci - r.aci),
    noktalar: [...r.noktalar.filter(n => simdi - n.t < IZ_MS), ...yeni],
    hedef: yeni.length >= 2 ? { aci: son.aci, cm: son.cm } : null,
    zaman: simdi,
    kapali: false,
  };
}

// Deneme modu: bir misafir bir süre görünür, sonra gider
export function sanalRadar() {
  let aci = 90;
  let yon = 1;
  let adim = 0;
  return () =>
    [0, 1, 2].map(() => {
      adim++;
      const misafirVar = adim % 220 > 90 && adim % 220 < 150;
      if (misafirVar && Math.abs(aci - 57) <= 3) return [aci, 17 + Math.round(3 * Math.sin(adim / 8))];
      aci += yon * 3;
      if (aci >= 165 || aci <= 15) yon = -yon;
      return [aci, 0];
    });
}

export default function Radar({ ev }) {
  const { durum, baglanti, hazir, komut, radarDinle } = ev;
  const deneme = baglanti === 'deneme';
  const [r, setR] = useState(BOS_RADAR);
  const [acik, setAcik] = useState(true);
  const [simdi, setSimdi] = useState(() => Date.now());
  const donus = useRef(new Animated.Value(90)).current;

  useEffect(() => {
    const t = setInterval(() => setSimdi(Date.now()), 500);
    return () => clearInterval(t);
  }, []);

  useEffect(() => {
    if (!hazir) {
      setR(BOS_RADAR);
      return;
    }
    const isle = o => setR(e => radarIsle(e, o, Date.now()));
    if (deneme) {
      if (!acik) {
        isle(null);
        return;
      }
      if (durum.caliyor) return; // Alarmda radar bekler
      const sonraki = sanalRadar();
      const t = setInterval(() => isle(sonraki()), PAKET_MS);
      return () => clearInterval(t);
    }
    // Arduino yalnızca bu ekran açıkken radar verisi yollar
    const birak = radarDinle(o => {
      setAcik(!!o);
      isle(o);
    });
    komut('radar yayin');
    const t = setInterval(() => komut('radar yayin'), 15000);
    return () => {
      clearInterval(t);
      birak();
    };
  }, [hazir, deneme, acik && deneme, deneme && durum.caliyor, komut, radarDinle]); // eslint-disable-line react-hooks/exhaustive-deps

  useEffect(() => {
    Animated.timing(donus, { toValue: r.aci, duration: PAKET_MS, easing: Easing.linear, useNativeDriver: true }).start();
  }, [r.aci, donus]);

  const { width } = useWindowDimensions();
  const cap = Math.min(width - 32, 560);
  const yari = cap / 2;
  const veriVar = simdi - r.zaman < 3000;
  const tariyor = veriVar && !r.kapali && !durum.caliyor;

  let yazi = 'Alan temiz';
  let alt = 'Taramaya devam ediyor';
  if (!hazir) [yazi, alt] = ['Eve bağlı değil', 'Ayarlar’dan Bluetooth modülünü seç'];
  else if (durum.caliyor) [yazi, alt] = ['Alarm çalıyor', 'Radar alarm bitince devam eder'];
  else if (r.kapali) [yazi, alt] = ['Radar kapalı', 'Aşağıdan açabilirsin'];
  else if (!veriVar) [yazi, alt] = ['Radar verisi bekleniyor', 'Gelmezse Arduino’ya yeni kodu yükle'];
  else if (r.hedef) [yazi, alt] = [`Hedef: ${r.hedef.cm} cm`, `${yonAdi(r.hedef.aci)}, açı ${r.hedef.aci}°`];

  return (
    <ScrollView style={s.kok} contentContainerStyle={s.icerik}>
      <Text style={s.baslik}>Radar</Text>
      <View
        style={[s.ekran, { width: cap, height: yari + 2 }]} accessible accessibilityRole="image"
        accessibilityLabel={`Radar. ${yazi}`}>
        {[1, 2 / 3, 1 / 3].map(o => (
          <View
            key={o}
            style={[s.halka, { width: cap * o, height: cap * o, borderRadius: yari * o, left: yari * (1 - o), top: yari * (1 - o) }]}
          />
        ))}
        {[30, 60, 90, 120, 150].map(a => (
          <View key={a} style={[s.kare, { width: cap, height: cap, transform: [{ rotate: `${90 - a}deg` }] }]}>
            <View style={[s.isin, { height: yari, left: yari - 0.5 }]} />
          </View>
        ))}
        {tariyor && (
          <Animated.View
            style={[
              s.kare,
              { width: cap, height: cap },
              { transform: [{ rotate: donus.interpolate({ inputRange: [0, 180], outputRange: ['90deg', '-90deg'] }) }] },
            ]}>
            {KUYRUK.map(i => (
              <View key={i} style={[s.kare, { width: cap, height: cap, transform: [{ rotate: `${r.yon * i * 1.5}deg` }] }]}>
                <View
                  style={[s.cizgi, { height: yari, left: yari - (i ? 4 : 1.5), width: i ? 8 : 3, opacity: i ? 0.2 * (1 - i / KUYRUK.length) : 1 }]}
                />
              </View>
            ))}
          </Animated.View>
        )}
        {r.noktalar.map(n => {
          const rad = (n.aci * Math.PI) / 180;
          const u = (Math.min(n.cm, MENZIL) / MENZIL) * yari;
          return (
            <View
              key={n.k}
              style={[s.nokta, { left: yari + u * Math.cos(rad) - 7, top: yari - u * Math.sin(rad) - 7, opacity: Math.max(0, 1 - (simdi - n.t) / IZ_MS) }]}
            />
          );
        })}
        {[1, 2, 3].map(i => (
          <Text key={i} style={[s.mesafe, { left: yari + (yari * i) / 3 - 24 }]}>{i * 10}</Text>
        ))}
      </View>
      <View style={[s.yonler, { width: cap }]}>
        <Text style={s.yon}>Sol</Text>
        <Text style={s.yon}>Halkalar santimetre</Text>
        <Text style={s.yon}>Sağ</Text>
      </View>
      <View style={s.bilgi}>
        <Text style={[s.yazi, r.hedef && tariyor && s.hedef]} accessibilityLiveRegion="polite">{yazi}</Text>
        <Text style={s.alt}>{alt}</Text>
      </View>
      <View style={s.satir}>
        <Text style={s.satirYazi}>Radar taraması</Text>
        <Switch
          value={acik} disabled={!hazir} accessibilityLabel="Radar taraması"
          trackColor={{ true: '#1E8F45', false: '#4A5A50' }} thumbColor="#FFFFFF"
          onValueChange={v => {
            setAcik(v);
            if (!deneme) komut(v ? 'radar ac' : 'radar kapat');
          }}
        />
      </View>
      {deneme && <Text style={s.alt}>Deneme modu: bu görüntü gerçek değil.</Text>}
    </ScrollView>
  );
}

const yonAdi = a => (a < 70 ? 'Sağda' : a > 110 ? 'Solda' : 'Önde');

const s = StyleSheet.create({
  kok: { flex: 1, backgroundColor: '#07130B' },
  icerik: { alignItems: 'center', paddingVertical: 20, paddingHorizontal: 16, gap: 12 },
  baslik: { alignSelf: 'flex-start', fontSize: 28, fontWeight: '700', color: '#FFFFFF' },
  ekran: { overflow: 'hidden', borderBottomWidth: 2, borderBottomColor: YESIL },
  halka: { position: 'absolute', borderWidth: 1.5, borderColor: '#1F7A3C', backgroundColor: 'rgba(20,90,40,0.18)' },
  kare: { position: 'absolute', left: 0, top: 0 },
  isin: { position: 'absolute', top: 0, width: 1, backgroundColor: '#1F7A3C' },
  cizgi: { position: 'absolute', top: 0, backgroundColor: YESIL },
  nokta: { position: 'absolute', width: 14, height: 14, borderRadius: 7, backgroundColor: '#FF4B4B' },
  mesafe: { position: 'absolute', bottom: 3, width: 20, textAlign: 'right', fontSize: 12, color: '#9CE8B3' },
  yonler: { flexDirection: 'row', justifyContent: 'space-between' },
  yon: { fontSize: 14, color: '#9CE8B3' },
  bilgi: { alignSelf: 'stretch', marginTop: 8 },
  yazi: { fontSize: 26, fontWeight: '700', color: YESIL },
  hedef: { color: '#FF7A7A' },
  alt: { alignSelf: 'stretch', fontSize: 15, color: '#B9CFC0', marginTop: 2 },
  satir: {
    alignSelf: 'stretch', flexDirection: 'row', alignItems: 'center', justifyContent: 'space-between', minHeight: 60,
    borderTopWidth: 1, borderTopColor: '#1C3A26', marginTop: 8,
  },
  satirYazi: { fontSize: 18, fontWeight: '600', color: '#FFFFFF' },
});
