#pragma once
#include <QDate>
#include <QDateTime>
#include <QMap>
#include <QPair>
#include <QStringList>
#include <QString>
#include <QVector>
#include <optional>
#include <QWidget>
#include <QDialog>
#include <QSet>

class QCheckBox;
class QComboBox;
class QDateEdit;
class QLabel;
class QLineEdit;
class QStandardItemModel;
class QTableView;

struct InterventionFilter {
    QString texte;
    QString statut;
    QString priorite;
    QString type;
    int idZone = 0;
    bool periode = false;
    QDate du, au;
};

struct PriorityResult {
    QString ancienne, nouvelle;
    int score = 0;
    bool changee = false;
    QString explication;
};

struct DurationEstimate {
    double heures = -1;
    int echantillon = 0;
    QString base;
};

struct HistoryEntry {
    QDateTime date;
    QString action;
    QString detail;
};

struct ZoneItem {
    int id = 0;
    QString nom;
    bool active = true;
};

struct EmploiItem {
    int id = 0;
    QString label;
};

using Counts = QVector<QPair<QString, int>>;

namespace Priorite {
    const QString Faible = "Faible";
    const QString Moyenne = "Moyenne";
    const QString Haute = "Haute";
    const QString Critique = "Critique";
}

namespace Statut {
    const QString Planifiee = "Planifiée";
    const QString EnCours = "En cours";
    const QString Terminee = "Terminée";
    const QString Annulee = "Annulée";
}

struct IdLabel {
    int id;
    QString label;
};



struct Intervention {
    int id = 0;
    QString type;
    QString priorite;
    QString statut;
    QDateTime debut;
    QDateTime fin;
    QString description;
    QString responsable;
    QString compteRendu;
    int idZone = 0;
    QString zoneNom;
    int idEmploi = 0;

    bool operator==(const Intervention &other) const {
        return id == other.id;
    }

    // ================= CRUD + métiers avancés (ex-InterventionService) =================
    // Tout est dans cette classe : listes de référence, validation, CRUD,
    // priorité automatique, prérequis, estimation de durée, clôture, statistiques.
    static const QStringList &types();
    static const QStringList &priorites();
    static const QStringList &statuts();
    static QStringList transitionsFrom(const QString &statut);

    // CRUD
    static QStringList validate(const Intervention &i, const Intervention *ancien = nullptr);
    static bool add(Intervention &i, QString *err = nullptr);
    static bool update(const Intervention &i, const QString &justification, QString *err = nullptr);
    static bool remove(int id, QString *err = nullptr);
    static bool cancel(int id, QString *err = nullptr);
    static std::optional<Intervention> get(int id);
    static bool load(int id, Intervention &i);
    static QVector<Intervention> list(const InterventionFilter &f = {}, QString *err = nullptr);

    // Advanced logic
    static PriorityResult recalculerPriorite(int id, bool appliquer = true);
    static QVector<Intervention> interventionsEnRetard(bool onlyLate = false);
    static QStringList prerequis(const Intervention &i);
    static bool verifierPrerequis(int id, QString *err = nullptr);
    static DurationEstimate estimerDuree(const QString &type, int idZone);
    static QStringList controleCloture(const Intervention &i);
    static bool cloturer(int id, const QString &compteRendu, const QDateTime &fin, QString *err = nullptr);

    // Stats & References
    static Counts repartition(const QString &dimension, const InterventionFilter &f = {});
    static QVector<HistoryEntry> historique(int id);
    static QVector<ZoneItem> zones(bool activeOnly = false);
    static QVector<EmploiItem> emplois();
    static QString nomDeZone(int idZone);

    // UI KPIs
    static int total();
    static int enCours();
    static QVector<Intervention> enRetard();
    static int critiques();
    static Counts parStatut();
    static Counts parPriorite();
    static Counts parZone();
    static QVector<IdLabel> equipements();
    static bool affecterEquipement(int idIntervention, int idEquipement, QString *err = nullptr);

private:
    static void log(int id, const QString &action, const QString &detail);
    static void libererEquipements(int idIntervention);
};

// Histogramme horizontal simple (aucune dépendance à Qt Charts).
class BarChartWidget : public QWidget {
    Q_OBJECT
public:
    explicit BarChartWidget(QWidget *parent = nullptr);
    void setData(const Counts &data, const QString &title);
    QSize sizeHint() const override { return {600, 300}; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    Counts m_data;
    QString m_title;
};

QT_BEGIN_NAMESPACE
namespace Ui { class InterventionDialog; }
QT_END_NAMESPACE

// Formulaire d'ajout / modification d'une intervention (interventiondialog.ui).
class InterventionDialog : public QDialog
{
    Q_OBJECT
public:
    explicit InterventionDialog(int idIntervention = 0, QWidget *parent = nullptr);
    ~InterventionDialog() override;

    Intervention result() const { return m_result; }

private slots:
    void onSave();

private:
    Ui::InterventionDialog *ui;
    int m_id;
    Intervention m_result;
};

// Espace « Gestion des interventions » (Bader Eddine) :
// titre, indicateurs, filtres, tableau, actions, messages, historique + onglet statistiques.
class InterventionWidget : public QWidget {
    Q_OBJECT
public:
    explicit InterventionWidget(QWidget *parent = nullptr);

public slots:
    void refresh();

private slots:
    void onAdd();
    void onEdit();
    void onDelete();
    void onCancel();
    void onClose();
    void onRecalcPriority();
    void onPrerequisites();
    void onEstimate();
    void onLate();
    void onHistory();
    void exportCsv();
    void exportPdf();
    void refreshStats();

private:
    void buildUi();
    InterventionFilter currentFilter() const;
    int selectedId();
    void populateTable(const QSet<int> &lateIds);
    void updateKpis(const QVector<Intervention> &late);
    void notify(const QString &text);

    // liste
    QLineEdit *m_search = nullptr;
    QComboBox *m_fStatut = nullptr, *m_fPriorite = nullptr, *m_fType = nullptr, *m_fZone = nullptr;
    QCheckBox *m_fPeriode = nullptr;
    QDateEdit *m_fDu = nullptr, *m_fAu = nullptr;
    QTableView *m_table = nullptr;
    QStandardItemModel *m_model = nullptr;
    QLabel *m_msg = nullptr;
    QLabel *m_kTotal = nullptr, *m_kEnCours = nullptr, *m_kRetard = nullptr, *m_kCritiques = nullptr;

    // statistiques
    QComboBox *m_sDim = nullptr;
    QCheckBox *m_sPeriode = nullptr;
    QDateEdit *m_sDu = nullptr, *m_sAu = nullptr;
    BarChartWidget *m_chart = nullptr;
    QLabel *m_sTotal = nullptr;

    QVector<Intervention> m_shown;   // lignes affichées = lignes exportées
};
