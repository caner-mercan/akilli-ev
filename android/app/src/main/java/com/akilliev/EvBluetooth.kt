package com.akilliev

import android.Manifest
import android.annotation.SuppressLint
import android.bluetooth.BluetoothAdapter
import android.bluetooth.BluetoothManager
import android.bluetooth.BluetoothSocket
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.os.Build
import android.provider.Settings
import com.facebook.react.BaseReactPackage
import com.facebook.react.bridge.Arguments
import com.facebook.react.bridge.NativeModule
import com.facebook.react.bridge.Promise
import com.facebook.react.bridge.ReactApplicationContext
import com.facebook.react.bridge.ReactContextBaseJavaModule
import com.facebook.react.bridge.ReactMethod
import com.facebook.react.module.model.ReactModuleInfo
import com.facebook.react.module.model.ReactModuleInfoProvider
import com.facebook.react.uimanager.ViewManager
import java.io.IOException
import java.util.UUID
import java.util.concurrent.Executors

/** HC-05 veya HC-06 ile Bluetooth seri bağlantısı. Satır satır okur, JavaScript'e olay olarak yollar. */
@SuppressLint("MissingPermission") // İzin her işlemden önce izinVar() ile bakılır
class EvBluetooth(private val baglam: ReactApplicationContext) : ReactContextBaseJavaModule(baglam) {

  private val yazici = Executors.newSingleThreadExecutor()
  @Volatile private var soket: BluetoothSocket? = null
  @Volatile private var sonDeneme: Any? = null

  override fun getName(): String = AD

  private fun adaptor(): BluetoothAdapter? =
      (baglam.getSystemService(Context.BLUETOOTH_SERVICE) as? BluetoothManager)?.adapter

  private fun izinVar(): Boolean =
      Build.VERSION.SDK_INT < Build.VERSION_CODES.S ||
          baglam.checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) ==
              PackageManager.PERMISSION_GRANTED

  /** Hazır değilse sebebini bildirir ve null döner. */
  private fun hazirAdaptor(sonuc: Promise): BluetoothAdapter? {
    val a = adaptor()
    when {
      a == null -> sonuc.reject("YOK", "Bu telefonda Bluetooth yok")
      !izinVar() -> sonuc.reject("IZIN", "Bluetooth izni verilmedi")
      !a.isEnabled -> sonuc.reject("KAPALI", "Bluetooth kapalı")
      else -> return a
    }
    return null
  }

  @ReactMethod
  fun eslesenler(sonuc: Promise) {
    val a = hazirAdaptor(sonuc) ?: return
    try {
      val liste = Arguments.createArray()
      for (c in a.bondedDevices.orEmpty()) {
        val m = Arguments.createMap()
        m.putString("ad", c.name ?: c.address)
        m.putString("adres", c.address)
        liste.pushMap(m)
      }
      sonuc.resolve(liste)
    } catch (e: Exception) {
      sonuc.reject("HATA", e.message)
    }
  }

  @ReactMethod
  fun baglan(adres: String, sonuc: Promise) {
    val a = hazirAdaptor(sonuc) ?: return
    val deneme = Any()
    sonDeneme = deneme
    val eski = soket
    soket = null
    kapatSoket(eski)
    Thread {
          var hata: String? = null
          // Önce güvenli bağlantı, olmazsa eşleşme anahtarı istemeyen bağlantı (bazı HC-06'lar)
          for (guvenli in listOf(true, false)) {
            if (sonDeneme !== deneme) break
            var s: BluetoothSocket? = null
            try {
              val cihaz = a.getRemoteDevice(adres)
              s =
                  if (guvenli) cihaz.createRfcommSocketToServiceRecord(SERI_PORT)
                  else cihaz.createInsecureRfcommSocketToServiceRecord(SERI_PORT)
              soket = s
              s.connect()
              if (sonDeneme !== deneme) {
                kapatSoket(s)
                break
              }
              sonuc.resolve(null)
              satirlariOku(s)
              return@Thread
            } catch (e: Exception) {
              hata = e.message
              kapatSoket(s)
              if (soket === s) soket = null
            }
          }
          sonuc.reject("BAGLANTI", hata ?: "İptal edildi")
        }
        .start()
  }

  private fun satirlariOku(s: BluetoothSocket) {
    val satir = StringBuilder()
    try {
      val giris = s.inputStream
      val tampon = ByteArray(256)
      while (true) {
        val n = giris.read(tampon)
        if (n < 0) break
        for (i in 0 until n) {
          val c = (tampon[i].toInt() and 0xFF).toChar()
          if (c == '\n') {
            if (soket === s) baglam.emitDeviceEvent("EvBluetoothSatir", satir.toString().trim())
            satir.setLength(0)
          } else if (satir.length < 200) satir.append(c)
        }
      }
    } catch (e: IOException) {
      // Bağlantı koptu veya kapatıldı
    }
    kapatSoket(s)
    if (soket === s) {
      soket = null
      baglam.emitDeviceEvent("EvBluetoothKoptu", null)
    }
  }

  @ReactMethod
  fun yaz(metin: String, sonuc: Promise) {
    val s = soket
    if (s == null) {
      sonuc.reject("BAGLANTI", "Bağlı değil")
      return
    }
    yazici.execute {
      try {
        s.outputStream.write(metin.toByteArray(Charsets.US_ASCII))
        s.outputStream.flush()
        sonuc.resolve(null)
      } catch (e: Exception) {
        sonuc.reject("BAGLANTI", e.message)
      }
    }
  }

  @ReactMethod
  fun kapat() {
    sonDeneme = null
    val s = soket
    soket = null
    kapatSoket(s)
  }

  @ReactMethod
  fun ayarlariAc() {
    try {
      baglam.startActivity(
          Intent(Settings.ACTION_BLUETOOTH_SETTINGS).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK))
    } catch (e: Exception) {
      // Ayar ekranı olmayan telefon: kullanıcı elle açar
    }
  }

  override fun invalidate() {
    kapat()
    yazici.shutdown()
    super.invalidate()
  }

  private fun kapatSoket(s: BluetoothSocket?) {
    try {
      s?.close()
    } catch (e: IOException) {
      // Zaten kapalı
    }
  }

  companion object {
    const val AD = "EvBluetooth"
    private val SERI_PORT: UUID = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB")
  }
}

class EvBluetoothPaketi : BaseReactPackage() {
  override fun getModule(name: String, reactContext: ReactApplicationContext): NativeModule? =
      if (name == EvBluetooth.AD) EvBluetooth(reactContext) else null

  override fun getReactModuleInfoProvider() = ReactModuleInfoProvider {
    mapOf(
        EvBluetooth.AD to
            ReactModuleInfo(EvBluetooth.AD, EvBluetooth::class.java.name, false, false, false, false))
  }

  override fun createViewManagers(
      reactContext: ReactApplicationContext
  ): List<ViewManager<in Nothing, in Nothing>> = emptyList()
}
