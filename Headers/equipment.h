#pragma once
#include <QDate>
#include <QDateTime>
#include <QList>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>
#include <functional>
#include <optional>
#include <QDialog>
#include <QGraphicsView>
#include <QSet>
#include <QWidget>

class QButtonGroup;
class QDateEdit;
class QTextEdit;
class QGraphicsScene;
class QGraphicsRectItem;
class QTimer;
class QWheelEvent;
class QLabel;
class QLineEdit;
class QComboBox;
class QPushButton;
class QStandardItemModel;
class QTableView;
class QChart;
class QChartView;
class QPieSeries;
class QTabWidget;

// Catégories disponibles (ordre stable = ordre d'affichage)
inline const QStringList EQUIPMENT_CATEGORIES = {
    QStringLiteral("Capteurs"),
    QStringLiteral("Véhicules"),
    QStringLiteral("Matériel de terrain"),
    QStringLiteral("Équipements de sécurité")
};

// Statuts possibles
inline const QStringList EQUIPMENT_STATUTS = {
    QStringLiteral("Disponible"),
    QStringLiteral("En maintenance"),
    QStringLiteral("Hors service")
};

// Icônes par catégorie
inline QString categoryIcon(const QString &cat)
{
    if (cat == QLatin1String("Capteurs"))                  return QStringLiteral("📡");
    if (cat == QLatin1String("Véhicules"))                 return QStringLiteral("🚗");
    if (cat == QLatin1String("Matériel de terrain"))       return QStringLiteral("🧰");
    if (cat == QLatin1String("Équipements de sécurité"))   return QStringLiteral("🦺");
    return QStringLiteral("📦");
}

// ---------------------------------------------------------------
//  Entité EQUIPEMENT  (table EQUIPEMENT de la base Oracle)
//  EQUIPEMENT(id_equipement, nom, code, categorie, statut,
//             localisation, derniere_maint, description, id_fournisseur*)
//
//  Architecture modèle-vue : TOUTES les requêtes SQL sont ici
//  (Sources/equipment.cpp). Aucune requête derrière un bouton.
//  Toutes les requêtes sont PRÉPARÉES (prepare + bindValue).
// ---------------------------------------------------------------
struct Equipment {
    int     id   = 0;
    QString nom;
    QString code;                // identifiant court ex: EQ-001
    QString categorie;
    QString statut = QStringLiteral("Disponible"); // Disponible / En maintenance / Hors service
    QString localisation;
    QDate   derniereMaintenance;
    QString description;
    int     idFournisseur = 0;   // clé étrangère -> FOURNISSEUR (obligatoire : 1..1)
    QString fournisseurNom;      // nom du fournisseur (lecture seule, via jointure)

    // ---------------- CRUD (Oracle) ----------------
    // Chaque méthode retourne true si la requête a réussi.
    // En cas d'échec, *erreur reçoit un message lisible.

    // Create : insère l'équipement, renseigne this->id.
    bool ajouter(QString *erreur = nullptr);
    // Update : met à jour la ligne.
    bool modifier(QString *erreur = nullptr) const;
    // Delete : supprime l'équipement.
    static bool supprimer(int id, QString *erreur = nullptr);
    // Read : tous les équipements, triés par id.
    static QList<Equipment> afficher(QString *erreur = nullptr);
    // Fournisseurs sélectionnables dans le formulaire : (id, nom), triés par nom.
    static QList<QPair<int, QString>> fournisseurs(QString *erreur = nullptr);

    // ---------------- Liste en mémoire (ex-repository) ----------------
    // La dernière liste lue est gardée en mémoire ; elle est relue après
    // chaque ajout / modification / suppression, puis les pages abonnées
    // (subscribe) sont prévenues pour se rafraîchir.
    static QList<Equipment>         all();
    static std::optional<Equipment> find(int id);
    static int  add(Equipment eq);                     // nouvel id, ou -1
    static bool update(const Equipment &eq);
    static bool remove(int id, QString *erreur = nullptr);
    static bool reload();                              // relit la table EQUIPEMENT
    static QString lastError();
    static void subscribe(std::function<void()> cb);   // appelé après chaque modification

    // ---------------- Logique métier (ex-service) ----------------
    // Validation CRUD : liste d'erreurs, vide = OK.
    static QStringList valider(const Equipment &eq, const QList<Equipment> &existants);

    struct Stats {
        int    total          = 0;
        int    disponibles    = 0;
        int    enMaintenance  = 0;
        int    horsService    = 0;
        double pctDisponibles = 0.0;   // arrondi à 1 décimale
    };
    static Stats statistiques(const QList<Equipment> &equipments);
    static QMap<QString, int> categoryCounts(const QList<Equipment> &equipments);
    // Alertes : dernière maintenance > 180 jours (hors "Hors service").
    static QList<Equipment> alertesMaintenance(const QList<Equipment> &equipments);
};

// ============================================================
//  StoragePlanWidget : plan du dépôt (vue "jumeau numérique").
//
//  - Chaque ÉTAGÈRE = une valeur distincte de EQUIPEMENT.LOCALISATION
//    (aucune table ni colonne en plus dans la base).
//  - Chaque équipement = une tuile (icône de sa catégorie) dont la
//    bordure a la couleur de son statut.
//  - On glisse une tuile sur une autre étagère : le widget émet
//    equipmentMoved(id, nouvelleLocalisation) ; la page met à jour
//    Oracle via le repository (Equipment::modifier).
//  - Aucune requête SQL ici : c'est une vue pure.
// ============================================================
class StoragePlanWidget : public QGraphicsView
{
    Q_OBJECT
public:
    explicit StoragePlanWidget(QWidget *parent = nullptr);

    void setEquipments(const QList<Equipment> &list);
    bool addRack(const QString &nom);              // étagère vide (jusqu'au 1er dépôt)
    bool rackExists(const QString &nom) const;
    void setSelected(int idEquipment);

    // Appelés par les tuiles (usage interne)
    void tileDragging(const QPointF &scenePos);
    void tileDropped(int idEquipment, const QPointF &scenePos);
    void tileClicked(int idEquipment);

signals:
    void equipmentMoved(int idEquipment, const QString &nouvelleLocalisation);
    void equipmentSelected(int idEquipment);

protected:
    void resizeEvent(QResizeEvent *e) override;
    void wheelEvent(QWheelEvent *e) override;

private:
    struct Rack { QString nom; QRectF rect; QGraphicsRectItem *item = nullptr; };

    void rebuild();
    int  colonnes() const;
    int  rackIndexAt(const QPointF &scenePos) const;
    void highlightRack(int index);

    QGraphicsScene *m_scene;
    QList<Equipment> m_equipments;
    QStringList      m_extraRacks;     // étagères créées mais encore vides
    QList<Rack>      m_racks;
    QSet<int>        m_enRetard;       // ids dont la maintenance dépasse 180 jours
    QList<QGraphicsItem *> m_alertBadges;
    QTimer          *m_pulse;
    int              m_selected = -1;
    int              m_colonnes = 0;
    bool             m_pulseOn = false;
};

// ---------------------------------------------------------------
//  Formulaire Ajouter / Modifier un équipement
// ---------------------------------------------------------------
class EquipmentDialog : public QDialog
{
    Q_OBJECT
public:
    explicit EquipmentDialog(const Equipment &eq     = Equipment{},
                              QWidget         *parent = nullptr);

    Equipment result() const { return m_eq; }

private:
    void accept() override;

    Equipment m_eq;

    QLineEdit *m_nom;
    QLineEdit *m_code;
    QComboBox *m_categorie;
    QComboBox *m_statut;
    QComboBox *m_fournisseur;
    QLineEdit *m_localisation;
    QDateEdit *m_date;
    QTextEdit *m_description;
    QLabel    *m_errorLabel;
};

// ---------------------------------------------------------------
//  EquipmentPage : interface principale de gestion des équipements
//    - KPI row (Total / Disponibles / En maintenance / Hors service)
//    - Panneau catégories (gauche)
//    - Tableau CRUD avec recherche + filtre statut (centre)
//    - Graphique état du parc donut (droite)
// ---------------------------------------------------------------
class EquipmentPage : public QWidget
{
    Q_OBJECT
public:
    explicit EquipmentPage(QWidget *parent = nullptr);

private slots:
    void refresh();
    void applyFilters();
    void updateDetail();
    void onAdd();
    void onEdit();
    void onDelete();
    void onPlanMove(int id, const QString &nouvelleLocalisation);
    void onPlanSelect(int id);
    void onPlanAddRack();

private:
    int  currentId() const;   // id de la ligne sélectionnée (-1 si aucune)
    void selectById(int id);


    // KPIs
    QLabel *m_kpiTotal, *m_kpiDispo, *m_kpiMaint, *m_kpiHs;

    // Catégories
    QButtonGroup *m_catGroup;

    // Filtres / recherche
    QLineEdit *m_search;
    QComboBox *m_statutFilter;

    // Tableau
    QTableView         *m_table;
    QStandardItemModel *m_model;

    // Actions
    QPushButton *m_btnEdit, *m_btnDelete;

    // Panneau détail
    QLabel *m_detailTitle, *m_detailBody;

    // Plan du dépôt (glisser-déposer)
    StoragePlanWidget *m_plan{nullptr};
    QLabel            *m_planInfo{nullptr};

    // Graphique
    QPieSeries  *m_pieSeries{nullptr};
    QChartView  *m_chartView{nullptr};
    QLabel                *m_chartCenter; // label superposé au centre du donut
    QLabel                *m_legendDispo, *m_legendMaint, *m_legendHs;
};
