// Android tarafındaki EvBluetooth modülü (android/app/src/main/java/com/akilliev/EvBluetooth.kt)
import { DeviceEventEmitter, NativeModules, PermissionsAndroid, Platform } from 'react-native';

const { EvBluetooth } = NativeModules;

export const bluetooth = {
  baglan: adres => EvBluetooth.baglan(adres),
  yaz: metin => EvBluetooth.yaz(metin),
  kapat: () => EvBluetooth.kapat(),
  ayarlariAc: () => EvBluetooth.ayarlariAc(),
  eslesenler: () => EvBluetooth.eslesenler(),
  dinle(satir, koptu) {
    const a = DeviceEventEmitter.addListener('EvBluetoothSatir', satir);
    const b = DeviceEventEmitter.addListener('EvBluetoothKoptu', koptu);
    return () => {
      a.remove();
      b.remove();
    };
  },
};

// Android 12 ve sonrası "Yakındaki cihazlar" iznini sorar
export async function izinIste() {
  if (Platform.Version < 31) return true;
  const s = await PermissionsAndroid.request('android.permission.BLUETOOTH_CONNECT');
  return s === PermissionsAndroid.RESULTS.GRANTED;
}
