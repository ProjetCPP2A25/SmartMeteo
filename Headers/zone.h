#pragma once
#include <QDateTime>
#include <QList>
#include <QStringList>
#include <functional>
#include <optional>
#include <QString>
#include <QWidget>
#include <QDialog>

class QLineEdit;
class QDoubleSpinBox;
class QSpinBox;
class QComboBox;
class QLabel;
class QChart;
class QChartView;
class QTableWidget;
class QPushButton;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTableView;
class ZoneFilterProxy;

// ------------------------------------------------------------
//  Entite ZONE  (table ZONE de la base Oracle, voir SQL/zones_oracle.sql)
//  ZONE(id_zone, nom, code, vulnerabilite, latitude, longitude, statut)
//
//  Architecture modele-vue : TOUTES les requetes SQL de l'entite sont ici
//  (Sources/zone.cpp). Aucune requete derriere un bouton.
//  Toutes les requetes sont PREPAREES (prepare + bindValue) => pas d'injection SQL.
//
//  nbStations est stocke dans ZONE (colonne NB_STATIONS, comme sur le modele
//  physique). interventionsActives est une donnee "support" non stockee.
// ------------------------------------------------------------
struct Zone {
    int     id = 0;
    QString nom;
    QString code;
    double  vulnerabilite = 0.0;                 // 0..100
    double  latitude  = 36.8065;
    double  longitude = 10.1815;
    QString statut = QStringLiteral("Active");   // Active / Inactive

    int nbStations = 0;            // colonne NB_STATIONS : nombre de stations de la zone
    int interventionsActives = 0;  // support : interventions en cours dans la zone

    // ---------------- CRUD (Oracle) ----------------
    // Chaque methode retourne true si la requete a reussi ; sinon, si "erreur"
    // n'est pas nul, il recoit un message lisible pour l'utilisateur.

    // Create : insere la zone, renseigne this->id.
    bool ajouter(QString *erreur = nullptr);
    // Update : met a jour la ligne ID_ZONE = id.
    bool modifier(QString *erreur = nullptr) const;
    // Delete : supprime la zone.
    static bool supprimer(int id, QString *erreur = nullptr);
    // Read : toutes les zones, triees par id.
    static QList<Zone> afficher(QString *erreur = nullptr);

    // ---------------- Liste en memoire (ex-repository) ----------------
    // La derniere liste lue est gardee en memoire ; elle est relue apres chaque
    // ajout / modification / suppression, puis les pages abonnees sont prevenues.
    static QList<Zone>         all();
    static std::optional<Zone> find(int id);
    static int     add(Zone z);                              // nouvel id, ou -1 si echec
    static bool    update(const Zone &z);
    static bool    remove(int id, QString *erreur = nullptr);
    static bool    reload();                                 // relit la table ZONE
    static QString lastError();
    static void    subscribe(std::function<void()> cb);      // appele apres chaque modification

    // ---------------- Metiers avances (ex-service, cahier 5.2.2) ----------------
    // Metier 1 : score de vulnerabilite (criteres ponderes) -> niveau
    static double  scoreVulnerabilite(double expositionInondation, double densitePopulation, double historiqueIncidents);
    static QString niveau(double vulnerabilite);                 // Faible / Moyen / Élevé
    // Metier 2 : priorite territoriale (exposition + activite operationnelle)
    static double      scorePriorite(const Zone &z);
    static QList<Zone> classementPriorite(QList<Zone> zones);    // tri decroissant
    // Metier 3 : couverture insuffisante (stations presentes vs attendues)
    static int    stationsAttendues(const Zone &z);
    static bool   sousCouverture(const Zone &z);
    static double couvertureReseau(const QList<Zone> &zones);    // en %
    // Metier 4 : coherence geographique
    static bool        coordonneesValides(const Zone &z);
    static QStringList controleGeographique(const Zone &z);      // anomalies (avertissements)
    // Validations du CRUD (cahier 5.2.1) -> liste d'erreurs (vide = OK)
    static QStringList valider(const Zone &z, const QList<Zone> &existantes);
};

// Mini-carte dessinee a la main (pas de tuiles / pas d'internet) :
// chaque zone est un marqueur place selon sa latitude / longitude,
// colore selon son niveau de vulnerabilite. Clic sur un marqueur = selection.
class MapWidget : public QWidget
{
    Q_OBJECT
public:
    explicit MapWidget(QWidget *parent = nullptr);
    void setZones(const QList<Zone> &zones);
    void setSelected(int idZone);

signals:
    void zoneClicked(int idZone);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *e) override;

private:
    QPointF project(const Zone &z) const;

    QList<Zone> m_zones;
    int m_selected = -1;
};

// Formulaire Ajouter / Modifier une zone (avec validations + calculateur de score).
class ZoneDialog : public QDialog
{
    Q_OBJECT
public:
    // zone == nullptr  -> mode "Nouvelle zone"
    ZoneDialog(const QList<Zone> &existantes, const Zone *zone, QWidget *parent = nullptr);
    Zone zone() const { return m_zone; }

protected:
    void accept() override;

private:
    void updateNiveau();
    void calculerScore();

    Zone m_zone;
    QList<Zone> m_existantes;

    QLineEdit *m_nom, *m_code;
    QDoubleSpinBox *m_lat, *m_lon, *m_vuln;
    QComboBox *m_statut;
    QSpinBox  *m_nbStations;
    QSpinBox *m_inond, *m_dens, *m_incid;
    QLabel *m_niveauLabel, *m_error;
};

// Interface "Détails zone" : fiche complete + indicateurs metiers.
class ZoneDetailsDialog : public QDialog
{
    Q_OBJECT
public:
    ZoneDetailsDialog(const Zone &zone, int rangPriorite, int nbZones, QWidget *parent = nullptr);
};

// Interface "Analyse couverture" : couverture reseau, zones sous-couvertes,
// classement de priorite territoriale et statistiques graphiques.
class CoveragePage : public QWidget
{
    Q_OBJECT
public:
    explicit CoveragePage(QWidget *parent = nullptr);

private slots:
    void refresh();

private:
    void rebuildBarChart(const QList<Zone> &zones);
    void rebuildPieChart(const QList<Zone> &zones);

    QLabel *m_kpiCouverture, *m_kpiSous, *m_kpiTop;
    QTableWidget *m_coverageTable, *m_rankTable;
    QChartView *m_barView, *m_pieView;
};

// Module "Stations & Zones" : bandeau titre + onglets + pages.
// Onglets actuels : Zones (Adem)  |  Analyse couverture (Adem).
// Plus tard, Tasnim pourra ajouter ici son onglet "Stations".
class ZonesModule : public QWidget
{
    Q_OBJECT
public:
    explicit ZonesModule(QWidget *parent = nullptr);
};

// Interface principale "Zones" : indicateurs, recherche/filtres, tableau CRUD,
// carte, panneau de detail, export PDF / CSV.
class ZonesPage : public QWidget
{
    Q_OBJECT
public:
    explicit ZonesPage(QWidget *parent = nullptr);

private slots:
    void refresh();
    void applyFilters();
    void updateDetail();
    void onAdd();
    void onEdit();
    void onDelete();
    void onDetails();
    void exportPdf();
    void exportCsv();

private:
    int  currentZoneId() const;
    void selectZoneById(int id);
    QList<QStringList> visibleRows() const;   // lignes affichees (apres filtre/tri)


    QLabel *m_kpiZones, *m_kpiActives, *m_kpiCouverture, *m_kpiMaj;
    QLineEdit *m_search;
    QComboBox *m_statutBox, *m_niveauBox;
    QTableView *m_table;
    QStandardItemModel *m_model;
    ZoneFilterProxy *m_proxy;
    MapWidget *m_map;
    QLabel *m_detailTitle, *m_detailBody;
    QPushButton *m_btnEdit, *m_btnDelete, *m_btnDetails;
};
