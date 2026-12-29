/*
  Smart Weather — Scénario Arduino « Input » : Arduino -> Qt -> base Oracle
  Alerte canicule : mesure de la température (DHT11 ou DHT22) et envoi par USB (Serial).

  Trames (une par ligne, 9600 bauds) :
      MESURE;ZONE=3;TEMP=31.5      toutes les 3 s
      ALERTE;ZONE=3;TEMP=42.5      si TEMP >= SEUIL_ALERTE (toutes les 10 s)

  Montage (maquette en carton / matériaux recyclés) :
      DHT  : broche DATA -> D2, VCC -> 5V, GND -> GND (DHT11 en module 3 broches : pas de résistance à ajouter)
      LED rouge (optionnel) : D13 (LED intégrée) ou D7 + résistance 220 ohms

  Bibliothèque à installer (Croquis > Inclure une bibliothèque > Gérer les bibliothèques) :
      « DHT sensor library » (Adafruit) + « Adafruit Unified Sensor »
*/
#include <DHT.h>

// ---------- Paramètres à adapter ----------
const int  ZONE_ID       = 3;        // = ID_ZONE de la zone surveillée dans la base (ex. 3 = Ben Arous)
const float SEUIL_ALERTE = 40.0;     // °C : au-dessus, on envoie ALERTE
const int  DHT_PIN       = 2;
#define    DHT_TYPE DHT11            // DHT11 ou DHT22
const int  LED_PIN       = 13;

const unsigned long PERIODE_MESURE_MS = 3000;    // lecture + trame MESURE
const unsigned long PERIODE_ALERTE_MS = 10000;   // répétition de l'ALERTE tant que le seuil est dépassé
// ------------------------------------------

DHT dht(DHT_PIN, DHT_TYPE);
unsigned long dernierMesure = 0;
unsigned long derniereAlerte = 0;

void setup() {
  Serial.begin(9600);
  pinMode(LED_PIN, OUTPUT);
  dht.begin();
}

void envoyer(const char *type, float t) {
  Serial.print(type);
  Serial.print(";ZONE=");
  Serial.print(ZONE_ID);
  Serial.print(";TEMP=");
  Serial.println(t, 1);                 // println => « \n » : Qt lit ligne par ligne
}

void loop() {
  unsigned long maintenant = millis();
  if (maintenant - dernierMesure < PERIODE_MESURE_MS) return;
  dernierMesure = maintenant;

  float t = dht.readTemperature();      // °C
  if (isnan(t)) {           // capteur mal branché : on n'envoie rien
    return;
  }

  bool alerte = (t >= SEUIL_ALERTE);
  digitalWrite(LED_PIN, alerte ? HIGH : LOW);    // alarme locale

  envoyer("MESURE", t);
  if (alerte && (derniereAlerte == 0 || maintenant - derniereAlerte >= PERIODE_ALERTE_MS)) {
    derniereAlerte = maintenant;
    envoyer("ALERTE", t);
  }
  if (!alerte) derniereAlerte = 0;
}
