#pragma once
#include <QString>
#include <QDateTime>
#include <QVector>
#include <QWidget>
#include <QDialog>
#include <QList>

class QTableWidget;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QPlainTextEdit;
class QSslSocket;
class QStandardItemModel;
class QTableView;
class QButtonGroup;
class QChart;
class QChartView;
class QPieSeries;
class QTabWidget;

struct ChargePeriod {
    QDateTime debut, fin;
    QString label;
    double capaciteHeures = 40.0;   // heures de travail disponibles sur la période
};

struct ChargeRow {
    int id = 0;
    QString nom, role, zone, quart, email;
    int nbInterventions = 0;
    double heures = 0.0;
    double capacite = 40.0;
    double pourcentage() const { return capacite > 0 ? heures * 100.0 / capacite : 0.0; }
};

struct ChargeSlot { int id = 0; QDateTime debut, fin; double heures = 0.0; QString type, statut; };

// Calculs + accès Oracle (requêtes préparées) + génération du PDF.
class ChargeHoraire
{
public:
    enum Mode { SemaineCourante = 0, MoisCourant = 1 };
    static constexpr double HEURES_PAR_SEMAINE = 40.0;

    static ChargePeriod periode(Mode mode);
    static QVector<ChargeRow> charger(const ChargePeriod &p, QString *error = nullptr);
    static QVector<ChargeSlot> interventions(int idAgent, const ChargePeriod &p);
    static bool genererPdf(const ChargeRow &r, const ChargePeriod &p, const QString &path);
};

// Section "Statistiques de charge horaire" à placer dans l'onglet Affectation intelligente.
class ChargeHorairePage : public QWidget
{
    Q_OBJECT
public:
    explicit ChargeHorairePage(QWidget *parent = nullptr);

public slots:
    void actualiser();

private slots:
    void ouvrirExplore(int row, const QString &mail);
    void onSelection();

private:

    QComboBox *m_period;
    QTableWidget *m_table;
    QLineEdit *m_mail{nullptr};
    QPushButton *m_btnExplore{nullptr};
    QLabel *m_cAgents{nullptr}, *m_cHeures{nullptr}, *m_cMoyenne{nullptr}, *m_cSurcharge{nullptr}, *m_info{nullptr};
    QVector<ChargeRow> m_rows;
    ChargePeriod m_p;
};

// Fenêtre "Explore" : génère le PDF de l'agent et l'envoie par e-mail (SMTP).
class ExploreDialog : public QDialog
{
    Q_OBJECT
public:
    ExploreDialog(const ChargeRow &row, const ChargePeriod &period, QWidget *parent = nullptr);

private slots:
    void envoyer();
    void ouvrirPdf();

private:
    ChargeRow m_row;
    ChargePeriod m_period;
    QString m_pdfPath;
    QLineEdit *m_to, *m_subject;
    QPlainTextEdit *m_body;
    QLabel *m_status;
};

// Client SMTP minimal (SSL implicite, AUTH LOGIN, pièce jointe). Bloquant : à appeler avec un curseur d'attente.
class SmtpClient
{
public:
    SmtpClient(const QString &host, quint16 port, const QString &user, const QString &password);

    bool send(const QString &fromName, const QString &to, const QString &subject,
              const QString &body, const QString &attachmentPath, QString *error);

private:
    bool readReply(QSslSocket &s, int &code, QString &text);
    bool command(QSslSocket &s, const QByteArray &cmd, int expected, QString *error);

    QString m_host, m_user, m_password;
    quint16 m_port;
};

struct AgentEmploi {
    int id;
    QString nom;
    QString prenom;
    QString role;
    QString statut;        // "En service", "Disponible", "En congé", "Formation"
    QString zoneAffectee;
    QString quartTravail;  // "Matin (06h-14h)", "Après-midi (14h-22h)", "Nuit (22h-06h)"
};

class EmploiPage : public QWidget
{
    Q_OBJECT
public:
    explicit EmploiPage(QWidget *parent = nullptr);

private slots:
    void refresh();
    void applyFilters();
    void onAddAgent();
    void onEditAgent();
    void onDeleteAgent();
    void chargerInterventionsAffectation();
    void analyserDisponibilites();
    void affecterAgentSelectionne();

private:
    void initSampleData();
    int currentId() const;
    QWidget *creerOngletAffectation();

    QList<AgentEmploi> m_agents;
    int m_nextId = 1;

    // KPIs
    QLabel *m_kpiTotal{nullptr};
    QLabel *m_kpiService{nullptr};
    QLabel *m_kpiDispo{nullptr};
    QLabel *m_kpiConge{nullptr};

    // Sidebar role filter
    QButtonGroup *m_roleGroup{nullptr};

    // Search & Statut Filter
    QLineEdit *m_search{nullptr};
    QComboBox *m_statutFilter{nullptr};

    // Table
    QTableView *m_table{nullptr};
    QStandardItemModel *m_model{nullptr};

    // Action buttons
    QPushButton *m_btnEdit{nullptr};
    QPushButton *m_btnDelete{nullptr};

    // Donut Chart
    QPieSeries *m_pieSeries{nullptr};
    QChartView *m_chartView{nullptr};
    QLabel *m_chartCenter{nullptr};

    // Details panel
    QLabel *m_detailTitle{nullptr};
    QLabel *m_detailBody{nullptr};

    // Métier avancé : recommandation et affectation intelligente
    QComboBox *m_interventionCombo{nullptr};
    QTableView *m_agentsRecommandesTable{nullptr};
    QStandardItemModel *m_agentsRecommandesModel{nullptr};
    QLabel *m_affectationInfo{nullptr};
    QPushButton *m_btnAnalyser{nullptr};
    QPushButton *m_btnAffecter{nullptr};

    // Statistiques de charge horaire + envoi PDF par e-mail (Explore)
    ChargeHorairePage *m_chargePage{nullptr};
};
