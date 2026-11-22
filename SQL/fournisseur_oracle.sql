-- ============================================================
--  Smart Weather - Module "Gestion des Fournisseurs"
--  Oracle 11g XE - à exécuter avec l'utilisateur METEO
--  (SQL Developer : ouvrir ce fichier, puis "Exécuter le script" = F5)
--
--  Tables      : FOURNISSEUR
--  Prérequis   : aucun
--  Re-exécutable : OUI - supprime puis recrée ses objets.
--  Encodage    : fichier en UTF-8.
--
--  Le code C++ (Sources/fournisseur.cpp) utilise EXACTEMENT ces noms de
--  tables et de colonnes (modèle physique donné par l'enseignante).
-- ============================================================
SET DEFINE OFF

-- ---------- Nettoyage (aucune erreur si les objets n'existent pas) ----------
BEGIN
    FOR t IN (SELECT table_name FROM user_tables
              WHERE table_name IN ('FOURNISSEUR')) LOOP
        EXECUTE IMMEDIATE 'DROP TABLE ' || t.table_name || ' CASCADE CONSTRAINTS PURGE';
    END LOOP;
    FOR s IN (SELECT sequence_name FROM user_sequences
              WHERE sequence_name IN ('SEQ_FOURNISSEUR')) LOOP
        EXECUTE IMMEDIATE 'DROP SEQUENCE ' || s.sequence_name;
    END LOOP;
END;
/

-- ---------- Séquences (auto-incrément sous Oracle 11g) ----------
CREATE SEQUENCE SEQ_FOURNISSEUR            START WITH 1 INCREMENT BY 1 NOCACHE;

-- ---------- Table FOURNISSEUR ----------
CREATE TABLE FOURNISSEUR (
    ID_FOURNISSEUR   NUMBER(10)    NOT NULL,
    NOM              VARCHAR2(100) NOT NULL,
    CONTACT          VARCHAR2(100),
    TELEPHONE        VARCHAR2(30),
    EMAIL            VARCHAR2(100),
    ADRESSE          VARCHAR2(200),
    CONSTRAINT PK_FOURNISSEUR PRIMARY KEY (ID_FOURNISSEUR)
);

-- ---------- Triggers : clé primaire automatique si non fournie ----------
CREATE OR REPLACE TRIGGER TRG_FOURNISSEUR_ID
BEFORE INSERT ON FOURNISSEUR
FOR EACH ROW
WHEN (NEW.ID_FOURNISSEUR IS NULL)
BEGIN
    :NEW.ID_FOURNISSEUR := SEQ_FOURNISSEUR.NEXTVAL;
END;
/

-- ---------- Données de démonstration ----------
INSERT INTO FOURNISSEUR (NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE)
VALUES ('Meteo Sensors TN', 'Sami Ben Ali', '71000001', 'sami@meteosensors.tn', UNISTR('Rue de la Libert\00e9'));
INSERT INTO FOURNISSEUR (NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE)
VALUES ('SolarTunis', 'Rim Trabelsi', '71000002', 'rim@solartunis.tn', 'Avenue Habib Bourguiba');
INSERT INTO FOURNISSEUR (NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE)
VALUES (UNISTR('R\00e9seau Plus'), 'Karim Mansour', '71000003', 'karim@reseauplus.tn', 'Zone industrielle');
INSERT INTO FOURNISSEUR (NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE)
VALUES ('InfoPlus', 'Nour Jaziri', '71000004', 'nour@infoplus.tn', 'Centre urbain nord');
INSERT INTO FOURNISSEUR (NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE)
VALUES ('AutoPro Tunisie', 'Hatem Gharbi', '71000005', 'hatem@autopro.tn', 'Route de Sousse');
INSERT INTO FOURNISSEUR (NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE)
VALUES (UNISTR('S\00e9curit\00e9 Pro'), 'Leila Ferchichi', '71000006', 'leila@securitepro.tn', UNISTR('Avenue de la R\00e9publique'));

COMMIT;
