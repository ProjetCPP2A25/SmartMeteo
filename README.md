# Smart Weather — Application intégrée (Qt 6 / C++17 / Oracle)

Projet Qt 6 (Widgets + Charts + SQL + SerialPort), compilé avec qmake : `SmartWeather.pro`.

## Lancer
1. Base de données : voir la section suivante (une seule fois).
2. Qt Creator -> File -> Open File or Project -> choisir `SmartWeather.pro`
3. Kit : Qt 6.7.3 MinGW 64-bit -> Configure Project
4. Ctrl+R

Il faut avoir installé **Qt Charts**, **Qt SQL** (pilote QODBC) et **Qt SerialPort**. Après mise à jour du projet, relancer qmake puis reconstruire.

Sous Linux, depuis un dossier de compilation séparé :
```bash
mkdir -p build
cd build
qmake6 ../SmartWeather.pro
make -j2
./SmartWeather
```

## Base de données (Oracle 11g XE)
1. Créer une source ODBC **64 bits** nommée `smartweatherDSN` (identifiants dans `Sources/connection.cpp` : `meteo` / `meteo5`).
2. Utiliser le schéma **METEO** existant, ou demander sa création à l'administrateur Oracle avec les droits de création de tables, séquences, index et triggers.
3. Sur une **base neuve seulement**, installer `SQL/zones_oracle.sql`, puis `SQL/equipement_oracle.sql`. Ces scripts peuvent supprimer et recréer leurs objets : ne pas les relancer sur la base partagée contenant des données.
4. Pour intégrer les interventions à une base existante, exécuter uniquement `SQL/intervention_oracle.sql` avec **METEO** (SQL Developer, F5). `ZONE` et `EQUIPEMENT` doivent déjà exister.
5. Lancer l'application : `main.cpp` ouvre la connexion (Singleton `Connection`) avant la fenêtre principale.

| Script | Tables | Dépend de |
|---|---|---|
| `zones_oracle.sql` | ZONE, ZONE_HISTORIQUE | — |
| `equipement_oracle.sql` | EQUIPEMENT, EQUIPEMENT_HISTORIQUE | — |
| `intervention_oracle.sql` | AGENT, INTERVENTION | ZONE, EQUIPEMENT |

- Le script interventions est **additif** : création des objets manquants, aucune suppression ni insertion de données de démonstration. Il conserve les tables et historiques des autres modules.
- Si `AGENT` ou `INTERVENTION` existe sans les colonnes attendues, le script s'arrête et demande une migration manuelle ; il ne remplace pas la table. Vérifier aussi les types, contraintes et séquences existants avant utilisation.
- Oracle valide les instructions DDL immédiatement : sauvegarder le schéma avant toute installation ; une erreur ultérieure ne restaure pas les objets déjà créés.
- Ne pas exécuter l'installateur de la version autonome sur la base partagée : il réinitialise les tables métier.
- Ouvrir les scripts en **UTF-8**. Les statuts interventions affichés avec accents sont convertis en codes Oracle `Planifiee`, `En cours`, `Terminee`, `Annulee` par le service.
- Modèles (MCD / MLD / MPD) : `docs/MODELE_DONNEES.md`.

### État de la persistance
| Module | Page | Données |
|---|---|---|
| Zones | Stations & Zones | **Oracle** (`zone.cpp`) |
| Équipements | Équipements | **Oracle** (`equipment.cpp`) |
| Fournisseurs | Fournisseurs | **Oracle** (`fournisseur.cpp`) |
| Interventions | Interventions | **Oracle** (`interventionservice.cpp`) |
| Personnel | Gestion d'emploi | en mémoire (`emploipage.cpp`) |

Les agents affectables aux interventions sont lus dans la table Oracle `AGENT`. La page Gestion d'emploi reste indépendante et en mémoire : ses agents ne sont pas automatiquement synchronisés vers Oracle.

La couverture réseau (nombre de stations par zone) vaudra 0 % tant que la table STATION n'existe pas.

## Module Interventions
- Ajout, modification, annulation, suppression et clôture avec compte-rendu d'au moins 20 caractères.
- Zone active obligatoire, agent et équipement facultatifs ; transitions de statut contrôlées et saisie conservée en cas d'échec.
- Recherche, filtres, tri, export CSV/PDF et statistiques par statut, priorité, type, zone, mois ou agent.
- Estimation de durée et détection des conflits d'affectation.
- Bouton **Capteur Arduino** : mesures en direct et simulation d'alertes. Une trame `ALERTE;ZONE=3;TEMP=42.5` crée une intervention Chaleur ; une alerte déjà ouverte dans la même zone évite le doublon et peut voir sa priorité augmenter.
- Priorité selon la température : Faible sous 40 °C, Moyenne dès 40 °C, Haute dès 44 °C, Critique dès 47 °C.
- Firmware et montage : `Arduino/LISEZMOI_ARDUINO.md`. La simulation nécessite aussi une connexion Oracle ouverte et une zone existante.

La branche `badr` conserve la version autonome ; `main` contient l'application complète. La connexion et le thème global des autres modules restent inchangés ; `interventiontheme.h` applique le style uniquement au module et à ses dialogues.

### Vérification de l'intégration
Compilation complète réussie avec Qt 6.11.2 sous Linux. L'application a été lancée et manipulée : navigation Accueil, Personnel, Zones, Couverture, Équipements, liste/statistiques Interventions, formulaire et dialogue Arduino. Les avertissements en absence de zone et de connexion Oracle ont été vérifiés, ainsi que le maintien du formulaire après un échec d'enregistrement.

Le serveur Oracle et une carte Arduino physique n'étaient pas disponibles : le script SQL, les écritures CRUD, les exports avec données et l'insertion d'alertes réelles restent à valider dans l'environnement connecté. Vérifier création/modification/clôture, filtres et exports, puis deux alertes successives dans la même zone et une hausse de température, sans réinitialiser les données partagées.

## Structure
| Dossier | Contenu |
|---|---|
| `Sources/`, `Headers/` | code C++ (un `.cpp` par classe ; `theme.h`, `uihelpers.h`, `dbhelpers.h` sont des en-têtes seuls) |
| `Forms/` | fichiers Qt Designer (`mainwindow.ui`, `interventiondialog.ui`) |
| `resources/` | logo (`resources.qrc`) |
| `SQL/` | scripts Oracle |
| `docs/` | modèles de données |

### Architecture modèle-vue
Les entités Zones et Équipements portent leurs requêtes SQL. Les repositories appellent ces entités, gardent la liste en mémoire et émettent `changed()` pour rafraîchir les pages ; leurs services portent les règles métier.

Pour les interventions, `InterventionService` regroupe les règles métier et l'accès Oracle via la connexion partagée : les écritures et filtres utilisent des requêtes préparées avec paramètres liés. `InterventionDialog` effectue l'enregistrement une seule fois ; `InterventionWidget` rafraîchit ensuite la liste. `ArduinoBridge` analyse les trames série et `ArduinoDialog` transmet les alertes au service.

| Fichier | Rôle |
|---|---|
| main.cpp | connexion Oracle + thème + fenêtre principale |
| mainwindow.* | barre latérale, bandeau météo, navigation entre les pages |
| theme.h / uihelpers.h | couleurs + feuille de style QSS, petits widgets réutilisables |
| accueilpage.* | page d'accueil |
| zonesmodule.*, zonespage.*, zonedialog.*, zonedetailsdialog.*, coveragepage.*, mapwidget.* | module Stations & Zones |
| equipmentpage.*, equipmentdialog.* | module Équipements |
| smartsupply.*, fournisseurrepository.* | module Fournisseurs (page `SmartSupply`) |
| interventionwidget.*, interventiondialog.*, interventionservice.*, statschartwidget.*, interventiontheme.h | module Interventions |
| arduinobridge.*, arduinodialog.*, Arduino/ | liaison série, alertes canicule et firmware |
| emploipage.* | module Personnel / planning |
