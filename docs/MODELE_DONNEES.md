# Smart Weather — Gestion des Zones : modèles de données

Module : **Stations & Zones — Zones** (Adem Nouioui). Base : Oracle 11g XE, utilisateur `meteo`.
Script de création : [`SQL/zones_oracle.sql`](../SQL/zones_oracle.sql).

## 1. Modèle Entité / Association (MCD)

```mermaid
erDiagram
    ZONE ||--o{ ZONE_HISTORIQUE : "possède (1,1) - (0,N)"
    ZONE ||--o{ STATION : "regroupe (1,1) - (0,N)"
    ZONE ||--o{ INTERVENTION : "accueille (1,1) - (0,N)"

    ZONE {
        int    id_zone PK
        string nom
        string code UK
        number vulnerabilite
        number latitude
        number longitude
        string statut
    }
    ZONE_HISTORIQUE {
        int    id_hist PK
        date   date_changement
        string champ
        string ancienne_valeur
        string nouvelle_valeur
    }
    STATION {
        int id_station PK
    }
    INTERVENTION {
        int id_intervention PK
    }
```

`STATION` (Tasnim) et `INTERVENTION` (Bader) sont gérées par les autres membres : seule leur clé étrangère vers `ZONE` est
décrite ici. Cardinalités : une zone possède 0 à N stations / interventions / lignes d'historique ; chacune appartient à
exactement une zone.

## 2. Modèle relationnel (MLD)

```
ZONE            (#id_zone, nom, code, vulnerabilite, latitude, longitude, statut)
ZONE_HISTORIQUE (#id_hist, id_zone*, date_changement, champ, ancienne_valeur, nouvelle_valeur)
STATION         (#id_station, ..., id_zone*)        -- géré par Tasnim
INTERVENTION    (#id_intervention, ..., id_zone*)   -- géré par Bader
```

`#` clé primaire · `*` clé étrangère vers `ZONE(id_zone)`.
Contraintes : `code` unique · `0 ≤ vulnerabilite ≤ 100` · `-90 ≤ latitude ≤ 90` · `-180 ≤ longitude ≤ 180` ·
`statut ∈ {Active, Inactive}` · suppression d'une zone → son historique est supprimé (`ON DELETE CASCADE`) ;
suppression refusée si des stations / interventions la référencent.

## 3. Modèle physique (MPD, Oracle 11g)

| Table | Colonne | Type | Contraintes |
|---|---|---|---|
| **ZONE** | ID_ZONE | NUMBER(10) | PK (`PK_ZONE`), alimentée par `SEQ_ZONE` |
| | NOM | VARCHAR2(100) | NOT NULL |
| | CODE | VARCHAR2(20) | NOT NULL, UNIQUE (`UQ_ZONE_CODE`) |
| | VULNERABILITE | NUMBER(4,1) | NOT NULL, défaut 0, CHECK 0..100 |
| | LATITUDE | NUMBER(9,6) | NOT NULL, défaut 36.8065, CHECK -90..90 |
| | LONGITUDE | NUMBER(9,6) | NOT NULL, défaut 10.1815, CHECK -180..180 |
| | STATUT | VARCHAR2(10) | NOT NULL, défaut 'Active', CHECK IN ('Active','Inactive') |
| **ZONE_HISTORIQUE** | ID_HIST | NUMBER(10) | PK, alimentée par `SEQ_ZONE_HISTORIQUE` |
| | ID_ZONE | NUMBER(10) | NOT NULL, FK → ZONE(ID_ZONE) ON DELETE CASCADE |
| | DATE_CHANGEMENT | DATE | NOT NULL, défaut SYSDATE |
| | CHAMP | VARCHAR2(50) | NOT NULL |
| | ANCIENNE_VALEUR / NOUVELLE_VALEUR | VARCHAR2(200) | — |

Oracle 11g n'a pas de colonnes `IDENTITY` : l'auto-incrémentation = séquence + trigger `BEFORE INSERT`
(`TRG_ZONE_ID`, `TRG_ZONE_HISTORIQUE_ID`).

## 4. Correspondance avec le code (architecture modèle-vue)

| Couche | Fichiers | Rôle |
|---|---|---|
| Modèle | `Headers/zone.h`, `Sources/zone.cpp` | Entité `Zone` : `ajouter()`, `modifier()`, `supprimer(id)`, `afficher()` — requêtes préparées (`prepare` + `bindValue`) |
| Modèle | `Headers/connection.h`, `Sources/connection.cpp` | Connexion Oracle unique (Singleton) |
| Métier | `Sources/zoneservice.cpp` | Les 5 métiers avancés + validations (sans accès BD) |
| Intermédiaire | `Sources/zonerepository.cpp` | Appelle `Zone`, garde la liste en mémoire, émet `changed()` pour rafraîchir l'affichage |
| Vue | `zonespage.*`, `zonedialog.*`, `zonedetailsdialog.*`, `coveragepage.*`, `mapwidget.*` | Interface : aucune requête SQL |

## 5. Module Interventions intégré

Script : `SQL/intervention_oracle.sql`, exécuté sur le même schéma et la même connexion que Zones et Équipements. Il crée uniquement les objets manquants de `AGENT` et `INTERVENTION`, sans supprimer les données ni les historiques existants. Une table existante privée des colonnes requises entraîne un arrêt pour migration manuelle ; les types, contraintes et séquences existants doivent également être vérifiés.

### Relations et MLD

- Une zone possède 0 à N interventions ; chaque intervention appartient à exactement une zone.
- Un agent peut être affecté à 0 à N interventions ; chaque intervention a 0 ou 1 agent.
- Un équipement peut être utilisé par 0 à N interventions ; chaque intervention a 0 ou 1 équipement.
- Un agent a 0 ou 1 zone ; une zone peut regrouper 0 à N agents.
- Supprimer une zone référencée par une intervention est refusé. Supprimer un agent ou équipement met sa référence dans l'intervention à `NULL`.

```text
AGENT (#id_agent, nom, prenom, role, statut, id_zone*, quart_travail, email, telephone)
INTERVENTION (#id_intervention, type, priorite, statut, date_debut, date_fin,
              description, responsable, compte_rendu, id_zone*, id_agent*, id_equipement*)
```

`id_zone` est obligatoire dans `INTERVENTION` ; `id_agent` et `id_equipement` sont facultatifs. Le modèle utilise une référence directe à un équipement, pas une table de liaison `INTERVENTION_EQUIPEMENT`. Aucun historique interventions n'est créé par ce script.

### MPD Oracle 11g

| Table | Colonnes | Type / contraintes |
|---|---|---|
| AGENT | ID_AGENT | NUMBER(10), PK, SEQ_AGENT / TRG_AGENT_ID |
| | NOM, PRENOM | VARCHAR2(100), NOT NULL |
| | ROLE | VARCHAR2(50), NOT NULL |
| | STATUT | VARCHAR2(20), défaut Disponible ; En service, Disponible, En conge ou Formation |
| | ID_ZONE | NUMBER(10), FK facultative vers ZONE, ON DELETE SET NULL |
| | QUART_TRAVAIL | VARCHAR2(30), NOT NULL, défaut Matin |
| | EMAIL, TELEPHONE | VARCHAR2(100), VARCHAR2(30), facultatifs |
| INTERVENTION | ID_INTERVENTION | NUMBER(10), PK, SEQ_INTERVENTION / TRG_INTERVENTION_ID |
| | TYPE | VARCHAR2(50), NOT NULL ; Inondation, Chaleur, Vent fort, Maintenance station, Inspection ou Autre |
| | PRIORITE | VARCHAR2(10), NOT NULL ; Faible, Moyenne, Haute ou Critique |
| | STATUT | VARCHAR2(20), NOT NULL ; Planifiee, En cours, Terminee ou Annulee |
| | DATE_DEBUT, DATE_FIN | DATE ; début obligatoire, fin facultative et supérieure ou égale au début |
| | DESCRIPTION, RESPONSABLE | VARCHAR2(500), VARCHAR2(100), facultatifs |
| | COMPTE_RENDU | VARCHAR2(2000) ; au moins 20 caractères après TRIM si statut Terminee |
| | ID_ZONE | NUMBER(10), NOT NULL, FK vers ZONE |
| | ID_AGENT | NUMBER(10), FK facultative vers AGENT, ON DELETE SET NULL |
| | ID_EQUIPEMENT | NUMBER(10), FK facultative vers EQUIPEMENT, ON DELETE SET NULL |

Les nouvelles séquences démarrent après l'identifiant maximal existant ; les séquences présentes ne sont pas réinitialisées. Le service réserve explicitement `SEQ_INTERVENTION.NEXTVAL` lors de l'ajout ; les triggers complètent uniquement un identifiant absent.

### Correspondance avec le code

| Fichiers | Rôle |
|---|---|
| `intervention.h` | Données de l'intervention et libellés de statut affichés |
| `interventionservice.*` | Requêtes Oracle préparées, validation, transitions, durée, conflits, statistiques et alertes |
| `interventiondialog.*` | Saisie et enregistrement unique ; conserve le formulaire en cas d'échec |
| `interventionwidget.*`, `statschartwidget.*` | Liste, filtres, exports CSV/PDF et statistiques |
| `arduinobridge.*`, `arduinodialog.*` | Lecture MESURE/ALERTE, affichage et création d'interventions Chaleur |
| `interventiontheme.h` | Style local sans modification du thème global |

Les statuts UI `Planifiée`, `Terminée`, `Annulée` sont convertis en codes Oracle sans accents. Une intervention nouvelle est Planifiée ; passer En cours exige un responsable ou un agent ; clôturer exige un compte-rendu. Les agents affectables viennent de la table Oracle `AGENT`, indépendamment de la page Personnel actuellement en mémoire.

Une alerte canicule active pour la même zone n'est pas dupliquée ; une température plus élevée peut augmenter sa priorité. Le script ne fournit pas de données de démonstration : utiliser des zones, agents et équipements réels du schéma partagé.
