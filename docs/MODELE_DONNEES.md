# Smart Weather — Modèles de données

Base : **Oracle 11g XE**, utilisateur `meteo`. Scripts de création : dossier [`SQL/`](../SQL/)
(point d'entrée : [`install_all.sql`](../SQL/install_all.sql)).

## 1. Modèle Entité / Association (MCD)

```mermaid
erDiagram
    ZONE ||--o{ INTERVENTION : "accueille (1,1) - (0,N)"
    INTERVENTION |o--o{ AGENT : "mobilise (0,1) - (0,N)"
    INTERVENTION ||--o{ INTERVENTION_EQUIPEMENT : "mobilise"
    EQUIPEMENT ||--o{ INTERVENTION_EQUIPEMENT : "est engagé dans"
    FOURNISSEUR ||--o{ EQUIPEMENT : "fournit (1,1) - (1,N)"

    ZONE {
        int    id_zone PK
        string nom
        string code UK
        number vulnerabilite
        number latitude
        number longitude
        string statut
        int    nb_stations
    }
    EQUIPEMENT {
        int    id_equipement PK
        string nom
        string code UK
        string categorie
        string statut
        string localisation
        date   derniere_maint
        int    id_fournisseur FK
    }
    AGENT {
        int    id_agent PK
        string nom
        string prenom
        string role
        string statut
        int    id_intervention FK
        string quart_travail
    }
    INTERVENTION {
        int    id_intervention PK
        string type
        string priorite
        string statut
        date   date_debut
        date   date_fin
        int    id_zone FK
    }
    FOURNISSEUR {
        int    id_fournisseur PK
        string nom
        string contact
        string telephone
        string email
        string adresse
    }
```

La base contient **6 tables** : les 5 entités du modèle physique (ZONE, EQUIPEMENT, FOURNISSEUR, AGENT, INTERVENTION)
et la table d'association `INTERVENTION_EQUIPEMENT` (association *Utilise* 1..N / 0..N). La table `STATION` n'existe pas encore : elle référencera `ZONE(id_zone)`
(la couverture réseau vaut 0 % en attendant).

## 2. Modèle relationnel (MLD)

```
ZONE                    (#id_zone, nom, code, vulnerabilite, latitude, longitude, statut, nb_stations)
EQUIPEMENT              (#id_equipement, nom, code, categorie, statut, localisation, derniere_maint, description,
                         id_fournisseur*)
AGENT                   (#id_agent, nom, prenom, role, statut, id_intervention*, quart_travail, email, telephone)
INTERVENTION            (#id_intervention, type, priorite, statut, date_debut, date_fin, description,
                         responsable, compte_rendu, id_zone*)
INTERVENTION_EQUIPEMENT (#id_intervention*, #id_equipement*)
FOURNISSEUR             (#id_fournisseur, nom, contact, telephone, email, adresse)
```

`#` clé primaire · `*` clé étrangère.

### Comportement des clés étrangères
| Clé étrangère | Suppression du parent |
|---|---|
| `EQUIPEMENT.id_fournisseur` → FOURNISSEUR | **refusée** (ORA-02292 : un fournisseur qui fournit encore des équipements ne se supprime pas) |
| `INTERVENTION.id_zone` → ZONE | **refusée** (ORA-02292, l'application propose de désactiver la zone) |
| `INTERVENTION_EQUIPEMENT.id_equipement` → EQUIPEMENT | **refusée** (on garde la traçabilité des interventions passées) |
| `INTERVENTION_EQUIPEMENT.id_intervention` → INTERVENTION | **cascade** : l'équipement est libéré |
| `AGENT.id_intervention` → INTERVENTION | **mise à NULL** (agent « sans intervention ») |

Toutes les clés étrangères sont indexées (Oracle ne le fait pas automatiquement) par un index dédié
(`IDX_AGENT_INTERV`, `IDX_INTERV_ZONE`, `IDX_IE_EQUIPEMENT`).

## 3. Modèle physique (MPD) — contraintes principales

| Table | Contraintes |
|---|---|
| **ZONE** | `vulnerabilite` 0..100 (défaut 0) · `latitude` -90..90 · `longitude` -180..180 · `statut` ∈ {Active, Inactive} · `code` unique (contrainte `UQ_ZONE_CODE`) |
| **EQUIPEMENT** | `categorie` ∈ {Capteurs, Véhicules, Matériel de terrain, Équipements de sécurité} · `statut` ∈ {Disponible, En maintenance, Hors service} · `localisation` obligatoire · `id_fournisseur` obligatoire (FK) · `code` facultatif mais unique (insensible à la casse, `UQ_EQUIPEMENT_CODE`) |
| **AGENT** | `role` ∈ {Technicien Météo, Météorologue, Superviseur, Agent de terrain} · `statut` ∈ {En service, Disponible, En congé, Formation} · `quart_travail` ∈ {Matin (06h-14h), Après-midi (14h-22h), Nuit (22h-06h)} |
| **INTERVENTION** | `type` ∈ {Inondation, Chaleur, Vent fort, Maintenance station, Inspection, Autre} · `priorite` ∈ {Faible, Moyenne, Haute, Critique} · `statut` ∈ {Planifiée, En cours, Terminée, Annulée} · `date_fin ≥ date_debut` · une intervention *Terminée* exige un `compte_rendu` d'au moins 20 caractères · `id_zone` obligatoire |
| **FOURNISSEUR** | `nom` obligatoire (commence par une lettre) · `email` contient @ · `telephone` 8 à 15 chiffres |

Ces listes de valeurs sont celles du code C++ (`equipment.h`, `fournisseur.h`, `intervention.h`, `emploipage.*`) :
en ajouter une dans le code impose de modifier la contrainte `CHECK` correspondante (sinon Oracle répond ORA-02290).

Oracle 11g n'a pas de colonnes `IDENTITY` : l'auto-incrémentation = séquence (`SEQ_<TABLE>`) + trigger
`BEFORE INSERT` (`TRG_*_ID`). L'application lit elle-même `SEQ_<TABLE>.NEXTVAL` pour connaître l'identifiant de la ligne
insérée ; le trigger sert aux insertions manuelles dans SQL Developer.

## 4. Correspondance avec le code (architecture modèle-vue)

| Couche | Fichiers | Rôle |
|---|---|---|
| Modèle | `Headers/zone.h`, `equipment.h`, `fournisseur.h` + `Sources/zone.cpp`, `equipment.cpp`, `fournisseur.cpp` | Entité : `ajouter()`, `modifier()`, `supprimer(id)`, `afficher()` — requêtes préparées (`prepare` + `bindValue`) |
| Modèle | `Headers/connection.h`, `Sources/connection.cpp` | Connexion Oracle unique (Singleton) |
| Métier | dans la même classe d'entité (`Zone`, `Equipment`, `Fournisseur`, `Intervention`) | Règles métier + validations + liste en mémoire (une seule classe par entité) |
| Vue | classes d'écran, dans le même fichier que l'entité (`zone.*`, `equipment.*`, `fournisseur.*`, `intervention.*`) ; `emploipage.*` | Interface : aucune requête SQL |

## Métier Personnel : affectation intelligente et charge horaire

Onglet « Affectation intelligente » de la page Personnel (`Sources/emploipage.cpp`, lit Oracle) :

- **Affectation** : choisir une intervention Planifiée / En cours, « Analyser » liste les agents
  *Disponible* sans intervention (ou dont l'intervention est Terminée/Annulée), classés par adéquation
  du rôle (Superviseur → Inspection/Autre, Agent de terrain → le reste). « Affecter » fait, dans une
  transaction, `UPDATE AGENT SET ID_INTERVENTION = ...` après verrouillage (`FOR UPDATE`).
  Règle du modèle : un agent a **au plus une** intervention (0..1).
- **Statistiques — charge horaire** : heures par agent sur la semaine / le mois (via
  `AGENT.ID_INTERVENTION`), export PDF, envoi par e-mail (SMTP, `Headers/mailconfig.h`).
- `mailconfig.h` ne contient que des valeurs factices : ne jamais commiter un vrai mot de passe.
- Nécessite le module Qt `network` (déjà dans le `.pro`).
