import React, { useCallback, useEffect, useRef, useState } from 'react';
import {
  KeyboardAvoidingView, Platform, Pressable, ScrollView, StatusBar, StyleSheet, Switch, Text, TextInput,
  Vibration, View,
} from 'react-native';
import { SafeAreaProvider, useSafeAreaInsets } from 'react-native-safe-area-context';
import { WebView } from 'react-native-webview';
import EvResmi from './src/EvResmi';
import { ayarHatasi, ayarOku, ayarYaz, sehirBul, yagmurOlasiligi } from './src/ayar';
import { useEv } from './src/ev';
import { R } from './src/tema';

const BAGLANTI = {
  deneme: 'Deneme modu: sanal ev',
  baglaniyor: 'Bağlanıyor…',
  'sunucu-yok': 'Sunucuya bağlı değil, tekrar deneniyor',
  'ev-kapali': 'Sunucuya bağlı, ev çevrimdışı',
  bagli: 'Eve bağlı',
};

export default function App() {
  const [ayar, setAyar] = useState(null);
  useEffect(() => {
    ayarOku().then(setAyar);
  }, []);
  return (
    <SafeAreaProvider>
      <StatusBar barStyle="dark-content" />
      {ayar && <Ana ayar={ayar} setAyar={setAyar} />}
    </SafeAreaProvider>
  );
}

function Ana({ ayar, setAyar }) {
  const bosluk = useSafeAreaInsets();
  const [sekme, setSekme] = useState('ev');
  const [mesaj, setMesaj] = useState('');
  const zaman = useRef();
  const goster = useCallback(m => {
    setMesaj(m);
    clearTimeout(zaman.current);
    zaman.current = setTimeout(() => setMesaj(''), 3500);
  }, []);
  const ev = useEv(ayar, goster);
  const { durum } = ev;

  useEffect(() => {
    if (!durum.caliyor) return;
    Vibration.vibrate([0, 500, 500], true);
    return () => Vibration.cancel();
  }, [durum.caliyor]);

  const [yagmur, setYagmur] = useState(null);
  useEffect(() => {
    let iptal = false;
    const al = () =>
      yagmurOlasiligi(ayar.enlem, ayar.boylam)
        .then(y => !iptal && setYagmur(y))
        .catch(() => !iptal && setYagmur(null));
    al();
    const t = setInterval(al, 30 * 60 * 1000);
    return () => {
      iptal = true;
      clearInterval(t);
    };
  }, [ayar.enlem, ayar.boylam]);

  const ustRenk = durum.caliyor ? R.alarm : sekme === 'ev' ? R.gok : R.zemin;
  return (
    <View style={[s.kok, { paddingTop: bosluk.top, backgroundColor: ustRenk }]}>
      {durum.caliyor && (
        <View style={s.alarmSerit} accessibilityLiveRegion="assertive">
          <Text style={s.alarmYazi}>Alarm! Kapı {durum.kalan} sn kilitli</Text>
          <Pressable
            style={s.alarmDugme} accessibilityRole="button" disabled={!ev.hazir}
            onPress={() => ev.komut('alarm kapat')}>
            <Text style={s.alarmDugmeYazi}>Alarmı kapat</Text>
          </Pressable>
        </View>
      )}
      <View style={s.icerik}>
        {sekme === 'ev' && <EvEkrani ev={ev} ayar={ayar} yagmur={yagmur} />}
        {sekme === 'kamera' && <Kamera adres={ayar.kamera} ayarlaraGit={() => setSekme('ayar')} />}
        {sekme === 'ayar' && (
          <Ayarlar
            ayar={ayar}
            kaydet={async a => {
              await ayarYaz(a);
              setAyar(a);
              goster('Kaydedildi');
              setSekme('ev');
            }}
          />
        )}
      </View>
      {!!mesaj && (
        <View style={[s.mesaj, { bottom: 72 + bosluk.bottom }]} pointerEvents="none">
          <Text style={s.mesajYazi} accessibilityLiveRegion="polite">{mesaj}</Text>
        </View>
      )}
      <View style={[s.sekmeler, { paddingBottom: bosluk.bottom }]}>
        {[['ev', 'Ev'], ['kamera', 'Kamera'], ['ayar', 'Ayarlar']].map(([k, ad]) => (
          <Pressable
            key={k} style={[s.sekme, sekme === k && s.sekmeSecili]} onPress={() => setSekme(k)}
            accessibilityRole="tab" accessibilityState={{ selected: sekme === k }}>
            <Text style={[s.sekmeYazi, sekme === k && s.sekmeYaziSecili]}>{ad}</Text>
          </Pressable>
        ))}
      </View>
    </View>
  );
}

function EvEkrani({ ev, ayar, yagmur }) {
  const { durum: d, komut, hazir, baglanti, hata } = ev;
  const y = (v, ek) => (v == null ? '–' : ek(v));
  return (
    <ScrollView contentContainerStyle={s.kaydir} style={{ backgroundColor: R.zemin }}>
      <View style={[s.sahne, d.caliyor && { backgroundColor: R.alarm }]}>
        <Text style={[s.baslik, d.caliyor && s.beyaz]}>Akıllı Ev</Text>
        <Text style={[s.baglanti, d.caliyor && s.beyaz]}>{hata || BAGLANTI[baglanti]}</Text>
        <EvResmi durum={d} />
      </View>

      <View style={s.olcumler}>
        <Olcum ad="Sıcaklık" deger={y(d.sicaklik, v => `${v.toFixed(1)}°`)} />
        <Olcum ad="Nem" deger={y(d.nem, v => `%${v}`)} />
        <Olcum ad="Pil" deger={y(d.pil, v => `%${v}`)} />
      </View>
      <View style={s.yagmur}>
        <Text style={s.yagmurYazi}>
          {d.islaklik == null ? 'Yağmur sensörü: –' : d.islaklik > 20 ? `Yağmur yağıyor (ıslaklık %${d.islaklik})` : 'Yağmur sensörü kuru'}
        </Text>
        <Text style={s.yagmurYazi}>
          {ayar.sehir}, 12 saatte yağmur olasılığı: {yagmur == null ? 'alınamadı' : `%${yagmur}`}
        </Text>
      </View>

      <Satir ad="Işık" alt={d.led ? 'Açık' : 'Kapalı'}>
        <Anahtar deger={d.led} kapali={!hazir} ad="Işık" degis={v => komut(v ? 'led ac' : 'led kapat')} />
      </Satir>
      <Satir ad="Kapı" alt={d.caliyor ? 'Alarm bitene kadar kilitli' : d.kapi ? 'Açık, kendi kapanacak' : 'Kapalı'}>
        <Dugme
          yazi={d.kapi ? 'Kapat' : 'Aç'} ad={d.kapi ? 'Kapıyı kapat' : 'Kapıyı aç'}
          kapali={!hazir || d.caliyor} onPress={() => komut(d.kapi ? 'kapi kapat' : 'kapi ac')}
        />
      </Satir>
      <Satir ad="Fan" alt={`${d.fan ? 'Çalışıyor' : 'Duruyor'}${d.fanOto ? ', sıcaklık ve neme göre' : ''}`}>
        <View style={s.uclu}>
          {[['fan oto', 'Oto', d.fanOto], ['fan ac', 'Aç', !d.fanOto && d.fan], ['fan kapat', 'Kapat', !d.fanOto && !d.fan]].map(
            ([k, ad, secili]) => (
              <Pressable
                key={k} disabled={!hazir} onPress={() => komut(k)} accessibilityRole="button"
                accessibilityLabel={`Fan ${ad}`} accessibilityState={{ selected: secili, disabled: !hazir }}
                style={[s.ucluDugme, secili && s.ucluSecili, !hazir && s.sonuk]}>
                <Text style={[s.ucluYazi, secili && s.beyaz]}>{ad}</Text>
              </Pressable>
            ),
          )}
        </View>
      </Satir>
      <Satir ad="Hareket alarmı" alt={d.alarm ? 'Kurulu' : 'Kapalı'}>
        <Anahtar deger={d.alarm} kapali={!hazir} ad="Hareket alarmı" degis={v => komut(v ? 'alarm kur' : 'alarm kapat')} />
      </Satir>

      {baglanti === 'deneme' && (
        <View style={s.deneme}>
          <Text style={s.denemeYazi}>
            Bu değerler gerçek değil. ESP32 hazır olunca Ayarlar’dan deneme modunu kapat.
          </Text>
          <Dugme yazi="Hareket algıla" onPress={() => komut('hareket')} kapali={d.caliyor} />
        </View>
      )}
    </ScrollView>
  );
}

const Olcum = ({ ad, deger }) => (
  <View style={s.olcum} accessible accessibilityLabel={`${ad} ${deger}`}>
    <Text style={s.olcumDeger}>{deger}</Text>
    <Text style={s.olcumAd}>{ad}</Text>
  </View>
);

const Satir = ({ ad, alt, children }) => (
  <View style={s.satir}>
    <View style={s.satirSol}>
      <Text style={s.satirAd}>{ad}</Text>
      <Text style={s.satirAlt}>{alt}</Text>
    </View>
    {children}
  </View>
);

const Anahtar = ({ deger, degis, kapali, ad }) => (
  <Switch
    value={deger} onValueChange={degis} disabled={kapali} accessibilityLabel={ad} style={s.anahtar}
    trackColor={{ true: R.mavi, false: '#B4C2C9' }} thumbColor="#FFFFFF"
  />
);

const Dugme = ({ yazi, ad, onPress, kapali }) => (
  <Pressable
    onPress={onPress} disabled={kapali} accessibilityRole="button" accessibilityLabel={ad || yazi}
    accessibilityState={{ disabled: !!kapali }}
    style={({ pressed }) => [s.dugme, pressed && { opacity: 0.75 }, kapali && s.sonuk]}>
    <Text style={s.dugmeYazi}>{yazi}</Text>
  </Pressable>
);

function Kamera({ adres, ayarlaraGit }) {
  if (!adres)
    return (
      <View style={s.bos}>
        <Text style={s.sayfaBaslik}>Kamera henüz bağlı değil</Text>
        <Text style={s.aciklama}>
          ESP32-CAM kurulunca canlı görüntü adresini Ayarlar’a yaz, görüntü burada açılır.
        </Text>
        <View style={{ marginHorizontal: 20 }}><Dugme yazi="Ayarlara git" onPress={ayarlaraGit} /></View>
      </View>
    );
  const guvenli = adres.replace(/[&"<>]/g, c => `&#${c.charCodeAt(0)};`);
  return (
    <WebView
      style={{ backgroundColor: '#000' }} originWhitelist={['https://*']} javaScriptEnabled={false}
      source={{
        html: `<meta name="viewport" content="width=device-width"><body style="margin:0;background:#000;color:#fff;font:16px sans-serif;height:100vh;display:grid;place-items:center"><img src="${guvenli}" alt="Görüntü alınamadı" style="width:100%">`,
      }}
    />
  );
}

function Ayarlar({ ayar, kaydet }) {
  const [a, setA] = useState(ayar);
  const [hata, setHata] = useState('');
  const [bekle, setBekle] = useState(false);
  const alan = (k, ad, ek) => (
    <View style={s.alan}>
      <Text style={s.alanAd}>{ad}</Text>
      <TextInput
        style={s.girdi} value={a[k]} onChangeText={t => setA({ ...a, [k]: t })} accessibilityLabel={ad}
        autoCapitalize="none" autoCorrect={false} placeholderTextColor={R.soluk} {...ek}
      />
    </View>
  );
  const bas = async () => {
    const y = { ...a };
    for (const k of ['sunucu', 'port', 'kullanici', 'evKodu', 'kamera', 'sehir']) y[k] = y[k].trim();
    y.sunucu = y.sunucu.replace(/^\w+:\/\//, '').replace(/[:/].*$/, '');
    const h = ayarHatasi(y);
    if (h) return setHata(h);
    setHata('');
    if (y.sehir && y.sehir !== ayar.sehir) {
      setBekle(true);
      try {
        const b = await sehirBul(y.sehir);
        if (!b) {
          setBekle(false);
          return setHata('Şehir bulunamadı');
        }
        Object.assign(y, b);
      } catch (e) {
        setBekle(false);
        return setHata('Şehir aranamadı, internetini kontrol et');
      }
    } else if (!y.sehir) y.sehir = ayar.sehir;
    kaydet(y);
  };
  return (
    <KeyboardAvoidingView style={{ flex: 1, backgroundColor: R.zemin }} behavior={Platform.OS === 'ios' ? 'padding' : 'height'}>
      <ScrollView contentContainerStyle={s.form} keyboardShouldPersistTaps="handled">
        <Text style={s.sayfaBaslik}>Ayarlar</Text>
        <Satir ad="Deneme modu" alt="ESP32 olmadan sanal evi kullan">
          <Anahtar deger={a.deneme} ad="Deneme modu" degis={v => setA({ ...a, deneme: v })} />
        </Satir>
        {!a.deneme && (
          <>
            <Text style={s.aciklama}>Bu bilgiler ESP32 kodundakilerle aynı olmalı.</Text>
            {alan('sunucu', 'MQTT sunucusu', { inputMode: 'url' })}
            {alan('port', 'Port (WebSocket)', { inputMode: 'numeric' })}
            {alan('evKodu', 'Ev kodu')}
            {alan('kullanici', 'Kullanıcı adı', { placeholder: 'Test sunucusunda boş kalır' })}
            {alan('sifre', 'Şifre', { secureTextEntry: true })}
            {/hivemq\.com$/i.test(a.sunucu.trim()) && (
              <Text style={s.uyari}>
                Bu sunucu herkese açık, yalnız test içindir. Ev kodunu bilen herkes evi kontrol edebilir. Gerçek
                kullanımda şifreli HiveMQ Cloud hesabı kullan.
              </Text>
            )}
          </>
        )}
        {alan('sehir', 'Şehir (yağmur olasılığı için)', { autoCapitalize: 'words' })}
        {alan('kamera', 'Kamera adresi', { placeholder: 'https://…', inputMode: 'url' })}
        {!!hata && <Text style={s.hata} accessibilityLiveRegion="polite">{hata}</Text>}
        <View style={{ marginHorizontal: 20 }}><Dugme yazi={bekle ? 'Bekle…' : 'Kaydet'} onPress={bas} kapali={bekle} /></View>
      </ScrollView>
    </KeyboardAvoidingView>
  );
}

const s = StyleSheet.create({
  kok: { flex: 1 },
  icerik: { flex: 1 },
  beyaz: { color: '#FFFFFF' },
  sonuk: { opacity: 0.4 },
  kaydir: { paddingBottom: 24 },
  sahne: { backgroundColor: R.gok, paddingTop: 12 },
  baslik: { fontSize: 32, fontWeight: '700', color: R.yazi, paddingHorizontal: 20 },
  baglanti: { fontSize: 15, color: R.yazi, paddingHorizontal: 20, marginBottom: 8 },
  olcumler: { flexDirection: 'row', paddingHorizontal: 20, paddingTop: 18 },
  olcum: { flex: 1 },
  olcumDeger: { fontSize: 30, fontWeight: '700', color: R.yazi, fontVariant: ['tabular-nums'] },
  olcumAd: { fontSize: 15, color: R.soluk },
  yagmur: { paddingHorizontal: 20, paddingVertical: 14, gap: 2 },
  yagmurYazi: { fontSize: 15, color: R.yazi, lineHeight: 21 },
  satir: {
    flexDirection: 'row', alignItems: 'center', gap: 12, marginHorizontal: 20, paddingVertical: 12, minHeight: 68,
    borderTopWidth: 1, borderTopColor: R.cizgi,
  },
  satirSol: { flex: 1 },
  satirAd: { fontSize: 18, fontWeight: '600', color: R.yazi },
  satirAlt: { fontSize: 14, color: R.soluk, marginTop: 2 },
  anahtar: {},
  dugme: {
    backgroundColor: R.mavi, minHeight: 46, minWidth: 92, paddingHorizontal: 20, borderRadius: 8,
    alignItems: 'center', justifyContent: 'center',
  },
  dugmeYazi: { color: '#FFFFFF', fontSize: 16, fontWeight: '600' },
  uclu: { flexDirection: 'row', borderRadius: 8, overflow: 'hidden', backgroundColor: R.acikMavi },
  ucluDugme: { minHeight: 46, paddingHorizontal: 13, justifyContent: 'center' },
  ucluSecili: { backgroundColor: R.mavi },
  ucluYazi: { fontSize: 15, fontWeight: '600', color: R.mavi },
  deneme: { marginHorizontal: 20, marginTop: 8, padding: 16, backgroundColor: '#FFF1C2', borderRadius: 8, gap: 12, alignItems: 'flex-start' },
  denemeYazi: { fontSize: 15, lineHeight: 21, color: R.yazi },
  alarmSerit: { flexDirection: 'row', alignItems: 'center', gap: 12, paddingHorizontal: 20, paddingVertical: 10 },
  alarmYazi: { flex: 1, color: '#FFFFFF', fontSize: 18, fontWeight: '700' },
  alarmDugme: { backgroundColor: '#FFFFFF', minHeight: 44, paddingHorizontal: 14, borderRadius: 8, justifyContent: 'center' },
  alarmDugmeYazi: { color: R.alarm, fontSize: 15, fontWeight: '700' },
  mesaj: { position: 'absolute', left: 20, right: 20, backgroundColor: R.yazi, borderRadius: 8, padding: 14 },
  mesajYazi: { color: '#FFFFFF', fontSize: 15 },
  sekmeler: { flexDirection: 'row', backgroundColor: R.zemin, borderTopWidth: 1, borderTopColor: R.cizgi },
  sekme: { flex: 1, minHeight: 56, alignItems: 'center', justifyContent: 'center', borderTopWidth: 3, borderTopColor: 'transparent' },
  sekmeSecili: { borderTopColor: R.mavi },
  sekmeYazi: { fontSize: 16, color: R.soluk },
  sekmeYaziSecili: { color: R.mavi, fontWeight: '700' },
  bos: { flex: 1, backgroundColor: R.zemin, justifyContent: 'center', alignItems: 'flex-start', gap: 14 },
  sayfaBaslik: { fontSize: 28, fontWeight: '700', color: R.yazi, marginHorizontal: 20 },
  aciklama: { fontSize: 15, lineHeight: 22, color: R.soluk, marginHorizontal: 20 },
  form: { paddingVertical: 20, gap: 14, paddingBottom: 40 },
  alan: { marginHorizontal: 20, gap: 6 },
  alanAd: { fontSize: 15, fontWeight: '600', color: R.yazi },
  girdi: { borderWidth: 1, borderColor: '#7E929C', borderRadius: 8, minHeight: 48, paddingHorizontal: 12, fontSize: 16, color: R.yazi },
  uyari: { marginHorizontal: 20, padding: 14, backgroundColor: '#FFF1C2', borderRadius: 8, fontSize: 15, lineHeight: 21, color: R.yazi },
  hata: { marginHorizontal: 20, color: R.alarm, fontSize: 15, fontWeight: '600' },
});
