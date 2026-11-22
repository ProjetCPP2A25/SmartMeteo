-- ============================================================
--  Smart Weather - Module "Gestion du Personnel" (page Emploi)
--  Oracle 11g XE - à exécuter avec l'utilisateur METEO
--  (SQL Developer : ouvrir ce fichier, puis "Exécuter le script" = F5)
--
--  Tables      : AGENT
--  Prérequis   : intervention_oracle.sql
--                (clé étrangère AGENT.ID_INTERVENTION -> INTERVENTION)
--  Re-exécutable : OUI - supprime puis recrée ses objets.
--  Encodage    : fichier en UTF-8.
--
--  Les rôles, statuts et quarts de travail sont ceux de la page Emploi
--  (Headers/emploipage.h, Sources/emploipage.cpp).
-- ============================================================
SET DEFINE OFF

-- ---------- Nettoyage (aucune erreur si les objets n'existent pas) ----------
BEGIN
    FOR t IN (SELECT table_name FROM user_tables
              WHERE table_name IN ('AGENT')) LOOP
        EXECUTE IMMEDIATE 'DROP TABLE ' || t.table_name || ' CASCADE CONSTRAINTS PURGE';
    END LOOP;
    FOR s IN (SELECT sequence_name FROM user_sequences
              WHERE sequence_name IN ('SEQ_AGENT')) LOOP
        EXECUTE IMMEDIATE 'DROP SEQUENCE ' || s.sequence_name;
    END LOOP;
END;
/

-- ---------- Séquences (auto-incrément sous Oracle 11g) ----------
CREATE SEQUENCE SEQ_AGENT            START WITH 1 INCREMENT BY 1 NOCACHE;

-- ---------- Table AGENT ----------
CREATE TABLE AGENT (
    ID_AGENT        NUMBER(10)    NOT NULL,
    NOM             VARCHAR2(100) NOT NULL,
    PRENOM          VARCHAR2(100) NOT NULL,
    ROLE            VARCHAR2(50)  NOT NULL,
    STATUT          VARCHAR2(20)  DEFAULT 'Disponible' NOT NULL,
    ID_INTERVENTION NUMBER(10),
    QUART_TRAVAIL   VARCHAR2(30)  DEFAULT 'Matin (06h-14h)' NOT NULL,
    EMAIL           VARCHAR2(100),
    TELEPHONE       VARCHAR2(30),
    CONSTRAINT PK_AGENT        PRIMARY KEY (ID_AGENT),
    CONSTRAINT CK_AGENT_ROLE   CHECK (ROLE IN (UNISTR('Technicien M\00e9t\00e9o'), UNISTR('M\00e9t\00e9orologue'), 'Superviseur', 'Agent de terrain')),
    CONSTRAINT CK_AGENT_STATUT CHECK (STATUT IN ('En service', 'Disponible', UNISTR('En cong\00e9'), 'Formation')),
    CONSTRAINT CK_AGENT_QUART  CHECK (QUART_TRAVAIL IN ('Matin (06h-14h)', UNISTR('Apr\00e8s-midi (14h-22h)'), 'Nuit (22h-06h)')),
    -- Une intervention mobilise plusieurs agents ; supprimer l'intervention libère simplement ses agents.
    CONSTRAINT FK_AGENT_INTERV FOREIGN KEY (ID_INTERVENTION) REFERENCES INTERVENTION (ID_INTERVENTION) ON DELETE SET NULL
);

-- Oracle n'indexe pas les clés étrangères : sans cet index, chaque suppression
-- d'intervention parcourt toute la table AGENT.
CREATE INDEX IDX_AGENT_INTERV ON AGENT (ID_INTERVENTION);

-- ---------- Triggers : clé primaire automatique si non fournie ----------
CREATE OR REPLACE TRIGGER TRG_AGENT_ID
BEFORE INSERT ON AGENT
FOR EACH ROW
WHEN (NEW.ID_AGENT IS NULL)
BEGIN
    :NEW.ID_AGENT := SEQ_AGENT.NEXTVAL;
END;
/

-- ---------- Données de démonstration (mêmes agents que la page Emploi) ----------
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Ben Salah', 'Ahmed',   UNISTR('Technicien M\00e9t\00e9o'), 'En service', 'Matin (06h-14h)');
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Trabelsi',  'Sana',    UNISTR('M\00e9t\00e9orologue'),     'Disponible', UNISTR('Apr\00e8s-midi (14h-22h)'));
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Jlassi',    'Karim',   'Agent de terrain', 'En service', 'Matin (06h-14h)');
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Gharbi',    'Meriam',  'Superviseur',      'Disponible', 'Matin (06h-14h)');
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Kouki',     'Yasmine', UNISTR('M\00e9t\00e9orologue'),     'En service', UNISTR('Apr\00e8s-midi (14h-22h)'));
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Nouioui',   'Adem',    UNISTR('Technicien M\00e9t\00e9o'), UNISTR('En cong\00e9'),   'Nuit (22h-06h)');
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Ghandour',  'Aweb',    'Agent de terrain', 'En service', 'Matin (06h-14h)');
INSERT INTO AGENT (NOM, PRENOM, ROLE, STATUT, QUART_TRAVAIL)
VALUES ('Eddine',    'Bader',   'Superviseur',      'Formation',  UNISTR('Apr\00e8s-midi (14h-22h)'));

-- Agents affectés à une intervention (retrouvée par sa description, jamais par un id codé en dur)
UPDATE AGENT SET ID_INTERVENTION = (SELECT MIN(ID_INTERVENTION) FROM INTERVENTION WHERE DESCRIPTION LIKE 'Pompage%')
WHERE NOM = 'Ben Salah' AND PRENOM = 'Ahmed';
UPDATE AGENT SET ID_INTERVENTION = (SELECT MIN(ID_INTERVENTION) FROM INTERVENTION WHERE DESCRIPTION LIKE UNISTR('S\00e9curisation de la station%'))
WHERE NOM = 'Gharbi' AND PRENOM = 'Meriam';
UPDATE AGENT SET ID_INTERVENTION = (SELECT MIN(ID_INTERVENTION) FROM INTERVENTION WHERE DESCRIPTION LIKE UNISTR('V\00e9rification annuelle%'))
WHERE NOM = 'Jlassi' AND PRENOM = 'Karim';
UPDATE AGENT SET ID_INTERVENTION = (SELECT MIN(ID_INTERVENTION) FROM INTERVENTION WHERE DESCRIPTION LIKE 'Suivi des capteurs%')
WHERE NOM = 'Kouki' AND PRENOM = 'Yasmine';
UPDATE AGENT SET ID_INTERVENTION = (SELECT MIN(ID_INTERVENTION) FROM INTERVENTION WHERE DESCRIPTION LIKE 'Inspection du nouveau%')
WHERE NOM = 'Ghandour' AND PRENOM = 'Aweb';
UPDATE AGENT SET ID_INTERVENTION = (SELECT MIN(ID_INTERVENTION) FROM INTERVENTION WHERE DESCRIPTION LIKE 'Pompage%')
WHERE NOM = 'Nouioui' AND PRENOM = 'Adem';

COMMIT;
