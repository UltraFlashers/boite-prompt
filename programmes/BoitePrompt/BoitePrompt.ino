// Lecture d'un code lumineux dans une video, avec un VEML7700
// Carte : D1 Mini ESP32
// Bibliotheque a installer : ESP32Servo (seulement si AVEC_SERVO vaut 1)
//
// VEML7700 : VIN -> 3V3, GND -> GND, SDA -> GPIO21, SCL -> GPIO22
// Servo    : rouge -> 5V, marron -> GND, orange -> GPIO16
//            + condensateur 470 uF entre 5V et GND, pres du servo
//
// Dans le moniteur serie : o = ouvrir le loquet, f = le fermer
//
// Message : blanc 600 ms, noir 600 ms, puis 12 bits Manchester
//           (8 bits de code + 4 bits de controle), 200 ms par demi-bit.
//           bit 1 = blanc puis noir ; bit 0 = noir puis blanc.

#include <Arduino.h>
#include <Wire.h>

#define AVEC_SERVO 1                  // 0 = test avec la LED seule
#if AVEC_SERVO
#include <ESP32Servo.h>
#endif

// ---------- Reglages ----------
const int     PIN_SDA = 21;
const int     PIN_SCL = 22;
const int     PIN_LED = 2;            // LED bleue de la carte
const uint8_t CODE_ATTENDU = 0x4C;    // code contenu dans la video de test
const float   CONTRASTE_MIN = 20;     // ecart blanc/noir minimal, en points bruts
const int     PIN_SERVO = 16;
const int     ANGLE_FERME = 90;       // a regler sur ta boite
const int     ANGLE_OUVERT = 25;      // si le servo part du mauvais cote : 155
const uint32_t DUREE_OUVERT = 3000;   // ms : le temps que le visage tombe

// ---------- Format du message ----------
const uint32_t DEMI_BIT = 200;        // ms
const uint32_t SYNC_NOIR = 600;       // ms
const uint32_t SYNC_BLANC_MIN = 500;  // plus long que tout blanc normal (400 ms)
const int      NB_BITS = 12;

// ---------- VEML7700 ----------
const uint8_t VEML_ADR = 0x10;

bool vemlEcrire(uint8_t reg, uint16_t v) {
  Wire.beginTransmission(VEML_ADR);
  Wire.write(reg);
  Wire.write((uint8_t)(v & 0xFF));
  Wire.write((uint8_t)(v >> 8));
  return Wire.endTransmission() == 0;
}

bool vemlLire(uint8_t reg, uint16_t &v) {
  Wire.beginTransmission(VEML_ADR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom((int)VEML_ADR, 2) != 2) return false;
  uint8_t bas = Wire.read();
  uint8_t haut = Wire.read();
  v = ((uint16_t)haut << 8) | bas;
  return true;
}

bool vemlDemarrer() {
  bool ok = vemlEcrire(0x00, 0x0301);   // arret pendant le reglage
  ok &= vemlEcrire(0x03, 0x0000);       // economie d'energie desactivee
  ok &= vemlEcrire(0x00, 0x0300);       // gain 1, integration 25 ms, marche
  delay(60);
  return ok;
}

// ---------- Decodeur ----------
const int NB_HISTO = 256;               // environ 2,5 s a 10 ms
uint16_t histo[NB_HISTO];
int      histoPos = 0, histoNb = 0;
float    niveauNoir = 0, niveauBlanc = 0;

bool     etatBlanc = false;
uint32_t debutBlanc = 0;
bool     enReception = false;
uint32_t ancre = 0;                     // instant du passage blanc -> noir du depart
float    somme[NB_BITS * 2];
uint16_t nombre[NB_BITS * 2];

uint8_t controle(uint8_t code) {        // CRC-4, polynome x^4 + x + 1
  uint8_t c = 0xF;
  for (int i = 7; i >= 0; i--) {
    bool b = ((code >> i) & 1) ^ ((c >> 3) & 1);
    c = (c << 1) & 0xF;
    if (b) c ^= 0x3;
  }
  return c;
}

// Renvoie true et remplit "code" si le message est complet et valide
bool terminerMessage(uint8_t &code) {
  enReception = false;
  float contraste = niveauBlanc - niveauNoir;
  uint16_t mot = 0;
  for (int b = 0; b < NB_BITS; b++) {
    if (!nombre[2 * b] || !nombre[2 * b + 1]) return false;
    float d = somme[2 * b] / nombre[2 * b] - somme[2 * b + 1] / nombre[2 * b + 1];
    if (fabsf(d) < 0.3f * contraste) {
      Serial.printf("Message rejete : bit %d illisible\n", b + 1);
      return false;
    }
    mot = (mot << 1) | (d > 0 ? 1 : 0);
  }
  code = mot >> 4;
  if ((mot & 0xF) != controle(code)) {
    Serial.println("Message rejete : controle faux");
    return false;
  }
  return true;
}

// A appeler a chaque mesure
bool decoder(uint32_t t, uint16_t v, uint8_t &code) {
  histo[histoPos] = v;
  histoPos = (histoPos + 1) % NB_HISTO;
  if (histoNb < NB_HISTO) histoNb++;
  uint16_t mini = 65535, maxi = 0;
  for (int i = 0; i < histoNb; i++) {
    if (histo[i] < mini) mini = histo[i];
    if (histo[i] > maxi) maxi = histo[i];
  }
  niveauNoir = mini;
  niveauBlanc = maxi;
  float contraste = niveauBlanc - niveauNoir;
  if (contraste < CONTRASTE_MIN) {
    enReception = false;
    etatBlanc = false;
    return false;
  }

  bool fini = false;
  if (enReception) {
    uint32_t dt = t - ancre;
    if (dt >= SYNC_NOIR) {
      dt -= SYNC_NOIR;
      uint32_t i = dt / DEMI_BIT, phase = dt % DEMI_BIT;
      if (i >= (uint32_t)NB_BITS * 2) {
        fini = terminerMessage(code);
      } else if (phase >= 60 && phase <= 170) {   // milieu du demi-bit
        somme[i] += v;
        nombre[i]++;
      }
    }
  }

  float r = (v - niveauNoir) / contraste;
  if (!etatBlanc && r > 0.65f) {
    etatBlanc = true;
    debutBlanc = t;
  } else if (etatBlanc && r < 0.35f) {
    etatBlanc = false;
    if (t - debutBlanc >= SYNC_BLANC_MIN) {       // signal de depart
      enReception = true;
      ancre = t;
      for (int i = 0; i < NB_BITS * 2; i++) { somme[i] = 0; nombre[i] = 0; }
      Serial.println("Depart detecte...");
    }
  }
  return fini;
}

// ---------- Loquet ----------
// Le servo tire la languette puis revient seul. Pour refermer, on pousse
// le visage : la languette se clipse, meme servo en position fermee.
#if AVEC_SERVO
Servo servo;
#endif
bool     ouvert = false;
uint32_t ouvertDepuis = 0;

void bougerServo(int angle) {
#if AVEC_SERVO
  servo.write(angle);
#endif
}

void ouvrir(uint32_t t) {               // un nouveau code relance le delai
  if (!ouvert) Serial.println("Loquet ouvert");
  ouvert = true;
  ouvertDepuis = t;
  bougerServo(ANGLE_OUVERT);
  digitalWrite(PIN_LED, HIGH);
}

void fermer() {
  if (ouvert) Serial.println("Loquet ferme");
  ouvert = false;
  bougerServo(ANGLE_FERME);
  digitalWrite(PIN_LED, LOW);
}

void gererLoquet(uint32_t t) {
  if (!ouvert) return;
  if (t - ouvertDepuis >= DUREE_OUVERT) fermer();
}

// ---------- Programme ----------
uint32_t prochaineMesure = 0, prochainAffichage = 0;

void setup() {
  Serial.begin(115200);
  pinMode(PIN_LED, OUTPUT);
#if AVEC_SERVO
  servo.setPeriodHertz(50);
  servo.attach(PIN_SERVO, 500, 2400);
#endif
  fermer();
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  while (!vemlDemarrer()) {
    Serial.println("VEML7700 introuvable : verifie le cablage (SDA 21, SCL 22)");
    delay(1000);
  }
  Serial.println("VEML7700 pret, pose-le sur le carre");
}

void loop() {
  uint32_t t = millis();
  gererLoquet(t);

  if (Serial.available()) {
    char c = Serial.read();
    if (c == 'o') ouvrir(t);
    if (c == 'f') fermer();
  }

  if ((int32_t)(t - prochaineMesure) < 0) return;
  prochaineMesure = t + 10;

  uint16_t v;
  if (!vemlLire(0x04, v)) return;

  uint8_t code;
  if (decoder(t, v, code)) {
    if (code == CODE_ATTENDU) {
      Serial.printf("CODE RECU : 0x%02X\n", code);
      ouvrir(t);
    } else {
      Serial.printf("Code recu : 0x%02X, mais ce n'est pas le bon\n", code);
    }
  }

  if ((int32_t)(t - prochainAffichage) >= 0) {
    prochainAffichage = t + 1000;
    Serial.printf("mesure %u   noir %.0f   blanc %.0f%s\n", v, niveauNoir, niveauBlanc,
                  niveauBlanc - niveauNoir < CONTRASTE_MIN ? "   (pas de clignotement)" : "");
  }
}
