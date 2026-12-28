// Canlı ev çizimi: LED penceresi, kapı, fan ve alarm gerçek duruma göre değişir.
import React, { useEffect, useRef } from 'react';
import { Animated, Easing, StyleSheet, View } from 'react-native';

export default function EvResmi({ durum }) {
  const aci = useRef(new Animated.Value(0)).current;
  useEffect(() => {
    if (!durum.fan) return;
    aci.setValue(0);
    const a = Animated.loop(
      Animated.timing(aci, { toValue: 1, duration: 900, easing: Easing.linear, useNativeDriver: true }),
    );
    a.start();
    return () => a.stop();
  }, [durum.fan, aci]);
  const don = aci.interpolate({ inputRange: [0, 1], outputRange: ['0deg', '360deg'] });

  return (
    <View
      style={s.sahne}
      accessible
      accessibilityRole="image"
      accessibilityLabel={`Ev: ışık ${durum.led ? 'açık' : 'kapalı'}, kapı ${
        durum.kapi ? 'açık' : 'kapalı'
      }, fan ${durum.fan ? 'çalışıyor' : 'duruyor'}`}>
      <View style={s.panel}>
        {[0, 1, 2].map(i => (
          <View key={i} style={s.hucre} />
        ))}
      </View>
      <View style={s.cati} />
      <View style={s.govde}>
        <View style={[s.pencere, durum.led && s.isik]}>
          <View style={s.dikey} />
          <View style={s.yatay} />
        </View>
        <View style={s.kapiBosluk}>
          <View style={[s.kapi, durum.kapi && s.kapiAcik]}>
            <View style={[s.kol, durum.caliyor && s.kilit]} />
          </View>
        </View>
        <View style={s.fan}>
          <Animated.View style={[s.kanatlar, { transform: [{ rotate: don }] }]}>
            <View style={s.kanat} />
            <View style={[s.kanat, s.kanat2]} />
          </Animated.View>
          <View style={s.gobek} />
        </View>
      </View>
      <View style={s.zemin} />
    </View>
  );
}

const s = StyleSheet.create({
  sahne: { alignItems: 'center', height: 196, justifyContent: 'flex-end' },
  panel: {
    position: 'absolute', top: 24, left: '50%', marginLeft: 22, width: 66, height: 26, zIndex: 2,
    backgroundColor: '#1B2F6B', transform: [{ rotate: '29deg' }], flexDirection: 'row', padding: 2, gap: 2,
  },
  hucre: { flex: 1, backgroundColor: '#3E5FC0' },
  cati: {
    width: 0, height: 0, borderLeftWidth: 128, borderRightWidth: 128, borderBottomWidth: 70,
    borderLeftColor: 'transparent', borderRightColor: 'transparent', borderBottomColor: '#C8452F',
  },
  govde: {
    width: 216, height: 104, backgroundColor: '#FFFFFF', flexDirection: 'row', alignItems: 'flex-end',
    justifyContent: 'space-between', paddingHorizontal: 18,
  },
  pencere: { width: 48, height: 46, backgroundColor: '#27414F', marginBottom: 38 },
  isik: { backgroundColor: '#FFC928' },
  dikey: { position: 'absolute', left: 22, top: 0, bottom: 0, width: 4, backgroundColor: '#FFFFFF' },
  yatay: { position: 'absolute', top: 21, left: 0, right: 0, height: 4, backgroundColor: '#FFFFFF' },
  kapiBosluk: { width: 44, height: 76, backgroundColor: '#12242D' },
  kapi: { width: 44, height: 76, backgroundColor: '#C8452F', justifyContent: 'center', alignItems: 'flex-end' },
  kapiAcik: { width: 12, backgroundColor: '#96301F' },
  kol: { width: 6, height: 6, borderRadius: 3, backgroundColor: '#FFFFFF', marginRight: 4 },
  kilit: { width: 14, height: 14, borderRadius: 2, backgroundColor: '#FFC928' },
  fan: {
    width: 48, height: 48, borderRadius: 24, borderWidth: 4, borderColor: '#27414F', marginBottom: 37,
    alignItems: 'center', justifyContent: 'center',
  },
  kanatlar: { position: 'absolute', width: 36, height: 36, alignItems: 'center', justifyContent: 'center' },
  kanat: { position: 'absolute', width: 34, height: 8, borderRadius: 4, backgroundColor: '#6B8593' },
  kanat2: { transform: [{ rotate: '90deg' }] },
  gobek: { width: 10, height: 10, borderRadius: 5, backgroundColor: '#27414F' },
  zemin: { height: 10, alignSelf: 'stretch', backgroundColor: '#2F6B4F' },
});
