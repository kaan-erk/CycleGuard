#include <Wire.h>
#include <SoftwareSerial.h>

// ---- BLUETOOTH AYARLARI ----
SoftwareSerial btSerial(10, 11); // RX (Pin 10 -> HC06 TX), TX (Pin 11 -> HC06 RX)
bool sagBildirildi = false;
bool solBildirildi = false;
bool kazaBildirildi = false;

// ---- MPU6050 AYARLARI ----
const int MPU_ADRES = 0x68;
int16_t hamX, hamY, hamZ;
const float LSB_PER_G = 16384.0;
float offsetX = 0, offsetY = 0;
const float KAZA_ESIGI = 2.5; // 2.5g ve üzeri darbe kaza sayılır

// ---- PIN TANIMLAMALARI ----
const int PIN_FENER_YESIL    = 2; // Ön Far
const int PIN_SOL_SARI       = 3; // Sol Sinyal
const int PIN_SAG_SARI       = 4; // Sağ Sinyal
const int PIN_FREN_KIRMIZI   = 5; // Arka Fren Lambası
const int PIN_LDR            = A0;

const int LDR_KARANLIK_ESIK = 10; // Gece modu ışık eşiği

// ---- MILIS() ZAMANLAMA DEĞİŞKENLERİ ----
// Flaşör (Sinyal yanıp sönme hızı)
unsigned long eskiZamanSinyal = 0;
const long sinyalPeriyodu = 300; // 300ms yanık, 300ms sönük
bool sinyalDurumu = false;

// Sinyal Aktivasyon (1 saniye yatık kalma)
unsigned long yatmaBaslangicZamani = 0;
int yatmaDurumu = 0; // 0: Merkez, 1: Sağ, 2: Sol

// Sinyal Süresi (Sinyal verildikten sonra 5 saniye yanma)
unsigned long sinyalKapanmaZamani = 0;
bool sagSinyalAktif = false;
bool solSinyalAktif = false;

// Fren Süresi (Fren bittikten sonra +1 saniye yanma)
unsigned long frenKapanmaZamani = 0;
bool frenAktifMidir = false;

void setup() {
  // CRITICAL FIX: Bilgisayardan bağımsız (pille veya IDE kapalıyken) başlatıldığında,
  // güç hattının ve sensörün tamamen stabil hale gelmesi için 2 saniye bekliyoruz.
  delay(2000); 

  Wire.begin();
  Serial.begin(115200); // Bilgisayar logları için (Açık olmasa da kod akmaya devam eder)
  btSerial.begin(9600); // HC-06 Bluetooth hızı

  // Pin modlarını ayarla
  pinMode(PIN_FENER_YESIL, OUTPUT);
  pinMode(PIN_SOL_SARI, OUTPUT);
  pinMode(PIN_SAG_SARI, OUTPUT);
  pinMode(PIN_FREN_KIRMIZI, OUTPUT);

  // MPU6050 Sensörünü Uyandır
  Wire.beginTransmission(MPU_ADRES);
  Wire.write(0x6B);  
  Wire.write(0);     
  Wire.endTransmission(true);
  
  delay(500); // Uyandıktan sonra kısa bir nefes aldırıyoruz

  // ---- OTOMATİK SENSÖR KALİBRASYONU ----
  // İlk açılışta kask düzken 100 adet örnek alıp sabit hatayı hesaplar
  int32_t toplamHamX = 0, toplamHamY = 0;
  for (int i = 0; i < 100; i++) {
    Wire.beginTransmission(MPU_ADRES);
    Wire.write(0x3B);
    Wire.endTransmission(false);
    Wire.requestFrom(MPU_ADRES, 4, true);
    toplamHamX += (Wire.read() << 8 | Wire.read());
    toplamHamY += (Wire.read() << 8 | Wire.read());
    delay(5);
  }
  offsetX = (toplamHamX / 100.0) / LSB_PER_G;
  offsetY = (toplamHamY / 100.0) / LSB_PER_G;
  
  // AÇILIŞ SİNYALİ: Telefona sistemin başarıyla açıldığını bildirir
  btSerial.println("SYS:READY");
}

void loop() {
  unsigned long simdikiZaman = millis(); 

  // ========================================================
  // 1. LDR GECE MODU (ÖN FAR) KONTROLÜ
  // ========================================================
  int isikSeviyesi = analogRead(PIN_LDR);
  if (isikSeviyesi < LDR_KARANLIK_ESIK) {
    digitalWrite(PIN_FENER_YESIL, HIGH); // Karanlıksa yeşil farı yak
  } else {
    digitalWrite(PIN_FENER_YESIL, LOW);  // Aydınlıksa söndür
  }

  // ========================================================
  // 2. MPU6050 SENSÖR VERİLERİNİ OKUMA VE G-KUVVETİNE ÇEVİRME
  // ========================================================
  Wire.beginTransmission(MPU_ADRES);
  Wire.write(0x3B); 
  Wire.endTransmission(false);
  Wire.requestFrom(MPU_ADRES, 6, true); 
  
  hamX = Wire.read() << 8 | Wire.read(); 
  hamY = Wire.read() << 8 | Wire.read(); 
  hamZ = Wire.read() << 8 | Wire.read(); 

  float gX = (hamX / LSB_PER_G) - offsetX;
  float gY = (hamY / LSB_PER_G) - offsetY;
  float gZ = (hamZ / LSB_PER_G);
  float roll = atan2(gY, gZ) * 180.0 / PI; // Kaskın sağa/sola yatma derecesi

  // ========================================================
  // 3. NON-BLOCKING FLAŞÖR (BLINK) ZAMANLAYICI
  // ========================================================
  if (simdikiZaman - eskiZamanSinyal >= sinyalPeriyodu) {
    eskiZamanSinyal = simdikiZaman;
    sinyalDurumu = !sinyalDurumu; // 300ms'de bir true/false arasında değişir
  }

  // ========================================================
  // 4. KAZA ALGILAMA (SOS BİLDİRİMİ)
  // ========================================================
  if (abs(gX) > KAZA_ESIGI || abs(gY) > KAZA_ESIGI) {
    if (!kazaBildirildi) {
      btSerial.println("ALERT:CRASH"); // Telefona kaza kodunu fırlat
      kazaBildirildi = true;
    }
  } else {
    kazaBildirildi = false; 
  }

  // ========================================================
  // 5. AKILLI SİNYAL SİSTEMİ (1 Saniye Yatınca -> 5 Saniye Yan)
  // ========================================================
  if (roll > 20.0) { // SAĞA YATMA TESPİTİ
    if (yatmaDurumu != 1) { 
      yatmaDurumu = 1; 
      yatmaBaslangicZamani = simdikiZaman;
    } else if (simdikiZaman - yatmaBaslangicZamani >= 1000) { // 1 saniye doldu mu?
      sagSinyalAktif = true;
      solSinyalAktif = false; 
      sinyalKapanmaZamani = simdikiZaman + 5000; // Sinyal bitişini 5 saniye sonraya kur
      
      if (!sagBildirildi) {
        btSerial.println("SIGNAL:RIGHT"); // Telefona bildir
        sagBildirildi = true;
        solBildirildi = false;
      }
    }
  } 
  else if (roll < -20.0) { // SOLA YATMA TESPİTİ
    if (yatmaDurumu != 2) {
      yatmaDurumu = 2; 
      yatmaBaslangicZamani = simdikiZaman;
    } else if (simdikiZaman - yatmaBaslangicZamani >= 1000) { // 1 saniye doldu mu?
      solSinyalAktif = true;
      sagSinyalAktif = false; 
      sinyalKapanmaZamani = simdikiZaman + 5000;
      
      if (!solBildirildi) {
        btSerial.println("SIGNAL:LEFT"); // Telefona bildir
        solBildirildi = true;
        sagBildirildi = false;
      }
    }
  } 
  else { 
    yatmaDurumu = 0; // Kask düzeldiyse 1 saniyelik onay kronometresini sıfırla
  }

  // Sinyal LED'lerini Flaşör Durumuna Göre Sür/Kapat
  if (sagSinyalAktif || solSinyalAktif) {
    if (simdikiZaman >= sinyalKapanmaZamani) { // 5 saniye bitti mi?
      sagSinyalAktif = false;
      solSinyalAktif = false;
      sagBildirildi = false; 
      solBildirildi = false;
      digitalWrite(PIN_SAG_SARI, LOW);
      digitalWrite(PIN_SOL_SARI, LOW);
    } else {
      if (sagSinyalAktif) {
        digitalWrite(PIN_SAG_SARI, sinyalDurumu);
        digitalWrite(PIN_SOL_SARI, LOW);
      } else if (solSinyalAktif) {
        digitalWrite(PIN_SOL_SARI, sinyalDurumu);
        digitalWrite(PIN_SAG_SARI, LOW);
      }
    }
  } else {
    digitalWrite(PIN_SAG_SARI, LOW);
    digitalWrite(PIN_SOL_SARI, LOW);
  }

  // ========================================================
  // 6. AKILLI FREN SİSTEMİ (Yavaşlama Süresi + 1 Saniye Ekstra)
  // ========================================================
  if (gX < -0.4) { // Eksi ivme (Yavaşlama) tetiklendi
    frenAktifMidir = true;
    frenKapanmaZamani = simdikiZaman + 1000; // Kapanma hedefini hep 1 saniye ileri kaydır
  }

  if (frenAktifMidir) {
    digitalWrite(PIN_FREN_KIRMIZI, HIGH);
    // Yavaşlama bittiyse VE fazladan eklediğimiz 1 saniyelik süre dolduysa söndür
    if (gX >= -0.4 && simdikiZaman >= frenKapanmaZamani) {
      frenAktifMidir = false;
      digitalWrite(PIN_FREN_KIRMIZI, LOW);
    }
  }

  delay(20); // Döngü işlemciyi şişirmesin, 20ms'de bir aksiyonları tara
}