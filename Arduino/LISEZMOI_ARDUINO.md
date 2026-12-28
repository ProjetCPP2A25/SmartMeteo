# Scénario Arduino « Input » — Alerte canicule (Arduino → Qt → base Oracle)

1. **Arduino** lit la température (DHT11/DHT22) et envoie une ligne par USB (Serial, 9600 bauds).
2. **Qt** (`ArduinoBridge`, classe `QSerialPort`) lit et analyse la trame, affiche la température en direct.
3. Si la trame est `ALERTE;ZONE=3;TEMP=42.5` → `InterventionService::creerDepuisAlerte()` fait un
   **INSERT dans INTERVENTION** : type « Chaleur », statut « Planifiée », priorité automatique
   (≥ 40 °C Moyenne, ≥ 44 °C Haute, ≥ 47 °C Critique), agent disponible de la zone affecté, durée estimée.
4. L'intervention apparaît dans la **Liste des interventions** (bouton « Capteur Arduino »).
   Anti-doublon : si une alerte canicule est déjà ouverte pour la zone, aucune nouvelle ligne n'est créée.

`ZONE` = **ID_ZONE** de la table ZONE (démo : 1 Tunis Centre, 2 Ariana, 3 Ben Arous, 4 Manouba, 5 Bizerte, 6 Nabeul).

## Mise en route
- Arduino IDE : ouvrir `SmartWeather_Canicule/SmartWeather_Canicule.ino`, installer « DHT sensor library » +
  « Adafruit Unified Sensor », régler `ZONE_ID` et `SEUIL_ALERTE`, téléverser.
- **Fermer le Moniteur série** de l'IDE (il occupe le port), puis dans Qt : *Capteur Arduino* → choisir le port (COMx) → *Connecter*.
- Sans carte : bouton *Simuler une alerte* (mêmes traitements, même INSERT).
- Qt : le `.pro` contient `QT += serialport` ; relancer *qmake* puis *Rebuild All*.

## Maquette recyclable (ODD)
Boîtier en carton/plastique de récupération, fils et capteur de récupération, LED récupérée.
