#include "equipment.h"
#include "inputfilters.h"
#include <algorithm>
#include <cmath>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include "theme.h"
#include "uihelpers.h"
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QTextEdit>
#include <QBrush>
#include <QFont>
#include <QGraphicsItem>
#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsSimpleTextItem>
#include <QPen>
#include <QTimer>
#include <QWheelEvent>
#include <QButtonGroup>
#include <QComboBox>
#include <QDate>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QVBoxLayout>
#include <QTabWidget>
#include <QChart>
#include <QChartView>
#include <QPieSeries>
#include <QPieSlice>

// ============================================================
//  equipment
// ============================================================
namespace {

// ------------------------------------------------------------
//  Messages d'erreur lisibles (codes Oracle courants)
// ------------------------------------------------------------
QString messageErreur(const QSqlError &e)
{
    const QString txt = e.text();
    auto has = [&](const char *ora, const char *nativeCode) {
        return txt.contains(QLatin1String(ora)) || e.nativeErrorCode() == QLatin1String(nativeCode);
    };
    if (has("ORA-00001", "1"))
        return QStringLiteral("Ce code d'équipement existe déjà : le code doit être unique.");
    if (has("ORA-02292", "2292"))
        return QStringLiteral("Des données dépendent de cet équipement et empêchent sa suppression.");
    if (has("ORA-02291", "2291"))
        return QStringLiteral("Le fournisseur choisi n'existe plus : choisissez un fournisseur valide.");
    if (has("ORA-02290", "2290"))
        return QStringLiteral("Une valeur ne respecte pas les contraintes de la base de données.");
    if (!QSqlDatabase::database().isOpen())
        return QStringLiteral("La base de données n'est pas connectée.");
    return txt.isEmpty() ? QStringLiteral("Erreur inconnue de la base de données.") : txt;
}

bool fail(QString *erreur, const QSqlError &e)
{
    if (erreur) *erreur = messageErreur(e);
    return false;
}

// Exécute une requête déjà préparée/liée ; en cas d'échec, remplit "erreur".
bool run(QSqlQuery &q, QString *erreur)
{
    if (q.exec()) return true;
    return fail(erreur, q.lastError());
}

Equipment lireEquipment(const QSqlQuery &q)
{
    Equipment e;
    e.id             = q.value(0).toInt();
    e.nom            = q.value(1).toString();
    e.code           = q.value(2).toString();
    e.categorie      = q.value(3).toString();
    e.statut         = q.value(4).toString();
    e.localisation   = q.value(5).toString();
    // Oracle stocke DATE sans heure → toDate()
    const QVariant vDate = q.value(6);
    e.derniereMaintenance = vDate.isNull() ? QDate() : vDate.toDate();
    e.description    = q.value(7).toString();
    e.idFournisseur  = q.value(8).toInt();
    e.fournisseurNom = q.value(9).toString();
    return e;
}

} // namespace

// ============================================================
//  CREATE
// ============================================================
bool Equipment::ajouter(QString *erreur)
{
    // 1) Nouvelle clé primaire (séquence Oracle)
    QSqlQuery seq;
    seq.prepare(QStringLiteral("SELECT SEQ_EQUIPEMENT.NEXTVAL FROM DUAL"));
    if (!run(seq, erreur)) return false;
    if (!seq.next()) return fail(erreur, seq.lastError());
    const int nouvelId = seq.value(0).toInt();

    // 2) Insertion (requête préparée)
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "INSERT INTO EQUIPEMENT "
        "(ID_EQUIPEMENT, NOM, CODE, CATEGORIE, STATUT, LOCALISATION, DERNIERE_MAINT, DESCRIPTION, ID_FOURNISSEUR) "
        "VALUES (:id, :nom, :code, :cat, :statut, :loc, :maint, :desc, :fourn)"));
    q.bindValue(QStringLiteral(":id"),     nouvelId);
    q.bindValue(QStringLiteral(":nom"),    nom);
    q.bindValue(QStringLiteral(":code"),   code.trimmed().isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : code);
    q.bindValue(QStringLiteral(":cat"),    categorie);
    q.bindValue(QStringLiteral(":statut"), statut);
    q.bindValue(QStringLiteral(":loc"),    localisation);
    q.bindValue(QStringLiteral(":maint"),  derniereMaintenance.isValid()
                                             ? QVariant(derniereMaintenance)
                                             : QVariant(QMetaType(QMetaType::QDate)));
    q.bindValue(QStringLiteral(":desc"),   description);
    q.bindValue(QStringLiteral(":fourn"),  idFournisseur);
    if (!run(q, erreur)) return false;

    id = nouvelId;
    return true;
}

// ============================================================
//  READ
// ============================================================
QList<Equipment> Equipment::afficher(QString *erreur)
{
    QList<Equipment> out;
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "SELECT E.ID_EQUIPEMENT, E.NOM, E.CODE, E.CATEGORIE, E.STATUT, E.LOCALISATION, E.DERNIERE_MAINT, "
        "E.DESCRIPTION, E.ID_FOURNISSEUR, F.NOM "
        "FROM EQUIPEMENT E JOIN FOURNISSEUR F ON F.ID_FOURNISSEUR = E.ID_FOURNISSEUR ORDER BY E.ID_EQUIPEMENT"));
    if (!run(q, erreur)) return out;
    while (q.next()) out << lireEquipment(q);
    return out;
}

// ============================================================
//  Fournisseurs sélectionnables (liste déroulante du formulaire)
// ============================================================
QList<QPair<int, QString>> Equipment::fournisseurs(QString *erreur)
{
    QList<QPair<int, QString>> out;
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT ID_FOURNISSEUR, NOM FROM FOURNISSEUR ORDER BY NOM"));
    if (!run(q, erreur)) return out;
    while (q.next()) out << qMakePair(q.value(0).toInt(), q.value(1).toString());
    return out;
}

// ============================================================
//  UPDATE
// ============================================================
bool Equipment::modifier(QString *erreur) const
{
    // Mise à jour (requête préparée)
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "UPDATE EQUIPEMENT SET NOM = :nom, CODE = :code, CATEGORIE = :cat, "
        "STATUT = :statut, LOCALISATION = :loc, DERNIERE_MAINT = :maint, "
        "DESCRIPTION = :desc, ID_FOURNISSEUR = :fourn WHERE ID_EQUIPEMENT = :id"));
    q.bindValue(QStringLiteral(":nom"),    nom);
    q.bindValue(QStringLiteral(":code"),   code.trimmed().isEmpty() ? QVariant(QMetaType(QMetaType::QString)) : code);
    q.bindValue(QStringLiteral(":cat"),    categorie);
    q.bindValue(QStringLiteral(":statut"), statut);
    q.bindValue(QStringLiteral(":loc"),    localisation);
    q.bindValue(QStringLiteral(":maint"),  derniereMaintenance.isValid()
                                             ? QVariant(derniereMaintenance)
                                             : QVariant(QMetaType(QMetaType::QDate)));
    q.bindValue(QStringLiteral(":desc"),   description);
    q.bindValue(QStringLiteral(":fourn"),  idFournisseur);
    q.bindValue(QStringLiteral(":id"),     id);
    if (!run(q, erreur)) return false;

    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = QStringLiteral("Équipement introuvable.");
        return false;
    }
    return true;
}

// ============================================================
//  DELETE
// ============================================================
bool Equipment::supprimer(int id, QString *erreur)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("DELETE FROM EQUIPEMENT WHERE ID_EQUIPEMENT = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    if (!run(q, erreur)) return false;
    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = QStringLiteral("Équipement introuvable.");
        return false;
    }
    return true;
}

// ============================================================
//  LISTE EN MÉMOIRE (ex-EquipmentRepository)
// ============================================================
namespace {
QList<Equipment>             s_liste;
QString                      s_derniereErreur;
QList<std::function<void()>> s_abonnes;
void notifier() { for (const auto &cb : s_abonnes) cb(); }
}

QList<Equipment> Equipment::all()      { return s_liste; }
QString          Equipment::lastError(){ return s_derniereErreur; }
void Equipment::subscribe(std::function<void()> cb) { s_abonnes.append(std::move(cb)); }

bool Equipment::reload()
{
    QString err;
    const QList<Equipment> lue = afficher(&err);
    if (!err.isEmpty()) { s_derniereErreur = err; return false; }
    s_liste = lue;
    s_derniereErreur.clear();
    return true;
}

std::optional<Equipment> Equipment::find(int id)
{
    for (const Equipment &e : s_liste)
        if (e.id == id) return e;
    return std::nullopt;
}

int Equipment::add(Equipment eq)
{
    if (!eq.ajouter(&s_derniereErreur)) return -1;
    reload();
    notifier();
    return eq.id;
}

bool Equipment::update(const Equipment &eq)
{
    if (!eq.modifier(&s_derniereErreur)) return false;
    reload();
    notifier();
    return true;
}

bool Equipment::remove(int id, QString *erreur)
{
    if (!supprimer(id, &s_derniereErreur)) {
        if (erreur) *erreur = s_derniereErreur;
        return false;
    }
    reload();
    notifier();
    return true;
}

// ============================================================
//  LOGIQUE MÉTIER (ex-EquipmentService) : aucune dépendance à l'UI
// ============================================================
// --- Validation ---
QStringList Equipment::valider(const Equipment &eq, const QList<Equipment> &existants)
{
    QStringList errors;

    if (eq.nom.trimmed().isEmpty())
        errors << QStringLiteral("Le nom de l'équipement est obligatoire.");
    else if (!InputFilters::nomValide(eq.nom))
        errors << QStringLiteral("Le nom ") + InputFilters::NOM_MESSAGE;

    if (eq.idFournisseur <= 0)
        errors << QStringLiteral("Le fournisseur est obligatoire.");

    if (eq.categorie.trimmed().isEmpty())
        errors << QStringLiteral("La catégorie est obligatoire.");
    else if (!EQUIPMENT_CATEGORIES.contains(eq.categorie))
        errors << QStringLiteral("Catégorie inconnue.");

    if (!EQUIPMENT_STATUTS.contains(eq.statut))
        errors << QStringLiteral("Le statut doit être Disponible, En maintenance ou Hors service.");

    if (eq.localisation.trimmed().isEmpty())
        errors << QStringLiteral("La localisation est obligatoire.");

    // Code unique (case-insensitive) si renseigné
    if (!eq.code.trimmed().isEmpty()) {
        for (const Equipment &e : existants) {
            if (e.id != eq.id && e.code.compare(eq.code, Qt::CaseInsensitive) == 0) {
                errors << QStringLiteral("Ce code existe déjà (%1).").arg(e.nom);
                break;
            }
        }
    }

    return errors;
}

// --- Statistiques ---
Equipment::Stats Equipment::statistiques(const QList<Equipment> &equipments)
{
    Stats s;
    s.total = equipments.size();
    for (const Equipment &e : equipments) {
        if      (e.statut == QLatin1String("Disponible"))     ++s.disponibles;
        else if (e.statut == QLatin1String("En maintenance")) ++s.enMaintenance;
        else if (e.statut == QLatin1String("Hors service"))   ++s.horsService;
    }
    s.pctDisponibles = (s.total > 0)
        ? std::round(1000.0 * s.disponibles / s.total) / 10.0
        : 0.0;
    return s;
}

// --- Comptage par catégorie ---
QMap<QString, int> Equipment::categoryCounts(const QList<Equipment> &equipments)
{
    QMap<QString, int> counts;
    for (const QString &cat : EQUIPMENT_CATEGORIES)
        counts[cat] = 0;
    for (const Equipment &e : equipments)
        if (counts.contains(e.categorie))
            counts[e.categorie]++;
    return counts;
}

// --- Alertes : dernière maintenance > 180 jours ---
QList<Equipment> Equipment::alertesMaintenance(const QList<Equipment> &equipments)
{
    QList<Equipment> alerts;
    const QDate today = QDate::currentDate();
    for (const Equipment &e : equipments)
        if (e.statut != QLatin1String("Hors service") &&
            e.derniereMaintenance.isValid() &&
            e.derniereMaintenance.daysTo(today) > 180)
            alerts << e;
    return alerts;
}

// ============================================================
//  equipmentpage
// ============================================================
// ================================================================
//  Delegate : affiche le statut comme un badge coloré arrondi
// ================================================================
class StatutDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *p, const QStyleOptionViewItem &opt,
               const QModelIndex &idx) const override
    {
        const QString statut = idx.data().toString();

        QColor bg, fg;
        if (statut == QLatin1String("Disponible")) {
            bg = QColor(0x3F, 0xC9, 0x8F, 50);
            fg = QColor(0x3F, 0xC9, 0x8F);
        } else if (statut == QLatin1String("En maintenance")) {
            bg = QColor(0xE4, 0x97, 0x40, 50);
            fg = QColor(0xE4, 0x97, 0x40);
        } else {
            bg = QColor(0xE0, 0x5A, 0x5B, 50);
            fg = QColor(0xE0, 0x5A, 0x5B);
        }

        p->save();
        p->setRenderHint(QPainter::Antialiasing);

        // Draw selection background if selected
        if (opt.state & QStyle::State_Selected)
            p->fillRect(opt.rect, QColor(0x12, 0x58, 0x6a, 120));

        // Badge pill
        QRect r = opt.rect.adjusted(8, 6, -8, -6);
        p->setBrush(bg);
        p->setPen(QPen(fg, 1));
        p->drawRoundedRect(r, 9, 9);

        // Text
        p->setPen(fg);
        QFont f = opt.font;
        f.setWeight(QFont::DemiBold);
        p->setFont(f);
        p->drawText(r, Qt::AlignCenter, statut);
        p->restore();
    }
};

// ================================================================
//  Column indices
// ================================================================
static constexpr int COL_CODE  = 0;
static constexpr int COL_NOM   = 1;
static constexpr int COL_CAT   = 2;
static constexpr int COL_STAT  = 3;
static constexpr int COL_LOC   = 4;
static constexpr int COL_DATE  = 5;
static constexpr int COL_COUNT = 6;

// ================================================================
//  EquipmentPage
// ================================================================
EquipmentPage::EquipmentPage(QWidget *parent)
    : QWidget(parent)
{
    // ── Root layout ─────────────────────────────────────────────
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // ── Page title ───────────────────────────────────────────────
    auto *titleRow = new QHBoxLayout;
    auto *pageTitle = new QLabel(QStringLiteral("🧰  Équipements"));
    pageTitle->setObjectName("title");
    auto *pageSub = new QLabel(QStringLiteral("Gestion du matériel et des ressources"));
    pageSub->setObjectName("muted");
    titleRow->addWidget(pageTitle);
    titleRow->addWidget(pageSub, 1);
    root->addLayout(titleRow);

    // ── Tab Widget ─────────────────────────────────────────────
    auto *tabs = new QTabWidget;
    tabs->setDocumentMode(true);

    // ============================================================
    //  TAB 1: GESTION
    // ============================================================
    auto *gestionTab = new QWidget;
    auto *gestionLayout = new QHBoxLayout(gestionTab);
    gestionLayout->setContentsMargins(0, 0, 0, 0);
    gestionLayout->setSpacing(12);

    // LEFT: Category panel
    auto *catPanel = new QFrame;
    catPanel->setObjectName("catPanel");
    catPanel->setFixedWidth(210);
    auto *catV = new QVBoxLayout(catPanel);
    catV->setContentsMargins(12, 14, 12, 14);
    catV->setSpacing(6);

    auto *catTitle = new QLabel(QStringLiteral("Catégories"));
    catTitle->setObjectName("cardTitle");
    catV->addWidget(catTitle);

    auto *catSearch = new QLineEdit;
    catSearch->setPlaceholderText("🔍  Rechercher…");
    catV->addWidget(catSearch);
    catV->addSpacing(4);

    m_catGroup = new QButtonGroup(this);
    m_catGroup->setExclusive(true);

    auto *btnAll = new QPushButton(QStringLiteral("🗂   Toutes les catégories"));
    btnAll->setObjectName("catBtn");
    btnAll->setCheckable(true);
    btnAll->setChecked(true);
    m_catGroup->addButton(btnAll, -1);
    catV->addWidget(btnAll);

    for (int i = 0; i < EQUIPMENT_CATEGORIES.size(); ++i) {
        const QString &cat = EQUIPMENT_CATEGORIES[i];
        auto *btn = new QPushButton(categoryIcon(cat) + QStringLiteral("   ") + cat);
        btn->setObjectName("catBtn");
        btn->setCheckable(true);
        m_catGroup->addButton(btn, i);
        catV->addWidget(btn);
    }
    catV->addStretch(1);

    connect(catSearch, &QLineEdit::textChanged, this, [this, catSearch]() {
        applyFilters();
    });
    connect(m_catGroup, &QButtonGroup::idClicked, this, [this](int) { applyFilters(); });

    gestionLayout->addWidget(catPanel);

    // CENTER: Table + Actions
    auto *centerCard = new QFrame;
    centerCard->setObjectName("card");
    auto *centerV = new QVBoxLayout(centerCard);
    centerV->setContentsMargins(14, 12, 14, 12);
    centerV->setSpacing(10);

    auto *filterRow = new QHBoxLayout;
    filterRow->setSpacing(8);
    m_search = new QLineEdit;
    m_search->setPlaceholderText("🔍  Rechercher par nom, code, localisation, fournisseur…");
    filterRow->addWidget(m_search, 1);

    m_statutFilter = new QComboBox;
    m_statutFilter->addItem(QStringLiteral("Tous les statuts"), QString());
    for (const QString &s : EQUIPMENT_STATUTS)
        m_statutFilter->addItem(s, s);
    m_statutFilter->setFixedWidth(180);
    filterRow->addWidget(m_statutFilter);
    centerV->addLayout(filterRow);

    m_model = new QStandardItemModel(0, COL_COUNT, this);
    m_model->setHorizontalHeaderLabels({"Code", "Nom", "Catégorie", "Statut", "Localisation", "Dernière maintenance"});

    m_table = new QTableView;
    m_table->setModel(m_model);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(COL_NOM,  QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(COL_CAT,  QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_STAT, QHeaderView::Fixed);
    m_table->horizontalHeader()->resizeSection(COL_STAT, 150);
    m_table->horizontalHeader()->setSectionResizeMode(COL_CODE, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_LOC,  QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_DATE, QHeaderView::ResizeToContents);
    m_table->setItemDelegateForColumn(COL_STAT, new StatutDelegate(this));
    m_table->setMinimumHeight(300);
    centerV->addWidget(m_table, 1);

    auto *actRow = new QHBoxLayout;
    actRow->setSpacing(8);
    auto *btnAdd = new QPushButton(QStringLiteral("➕  Nouvel équipement"));
    btnAdd->setObjectName("primary");
    actRow->addWidget(btnAdd);
    actRow->addStretch(1);

    m_btnEdit = new QPushButton(QStringLiteral("✏  Modifier"));
    m_btnEdit->setEnabled(false);
    actRow->addWidget(m_btnEdit);

    m_btnDelete = new QPushButton(QStringLiteral("🗑  Supprimer"));
    m_btnDelete->setObjectName("danger");
    m_btnDelete->setEnabled(false);
    actRow->addWidget(m_btnDelete);
    centerV->addLayout(actRow);

    gestionLayout->addWidget(centerCard, 1);

    // RIGHT: Detail panel
    QVBoxLayout *detailLayout = nullptr;
    auto *detailCard = makeCard(detailLayout);
    detailCard->setFixedWidth(240);
    auto *detailHdr = new QLabel(QStringLiteral("Détail"));
    detailHdr->setObjectName("cardTitle");
    detailLayout->addWidget(detailHdr);
    detailLayout->addWidget(makeSeparator());

    m_detailTitle = new QLabel(QStringLiteral("—"));
    m_detailTitle->setWordWrap(true);
    m_detailTitle->setStyleSheet("font-weight: 600; color: #e6f1f5;");
    detailLayout->addWidget(m_detailTitle);

    m_detailBody = new QLabel;
    m_detailBody->setWordWrap(true);
    m_detailBody->setObjectName("muted");
    m_detailBody->setAlignment(Qt::AlignTop);
    detailLayout->addWidget(m_detailBody, 1);

    gestionLayout->addWidget(detailCard);

    tabs->addTab(gestionTab, QStringLiteral("Gestion"));

    // ============================================================
    //  TAB 2: STATISTIQUES
    // ============================================================
    auto *statsTab = new QWidget;
    auto *statsLayout = new QVBoxLayout(statsTab);
    statsLayout->setContentsMargins(20, 20, 20, 20);
    statsLayout->setSpacing(20);
    statsLayout->setAlignment(Qt::AlignCenter);

    // KPI Row
    auto *kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(12);
    kpiRow->addWidget(makeKpiCard("📦", "Total équipements", m_kpiTotal));
    kpiRow->addWidget(makeKpiCard("✅", "Disponibles",       m_kpiDispo));
    kpiRow->addWidget(makeKpiCard("🔧", "En maintenance",    m_kpiMaint));
    kpiRow->addWidget(makeKpiCard("❌", "Hors service",      m_kpiHs));

    auto *kpiContainer = new QWidget;
    auto *kpiL = new QHBoxLayout(kpiContainer);
    kpiL->setContentsMargins(0,0,0,0);
    kpiL->addLayout(kpiRow);
    statsLayout->addWidget(kpiContainer, 0, Qt::AlignHCenter);

    // Chart Card
    auto *chartCard = new QFrame;
    chartCard->setObjectName("card");
    chartCard->setFixedWidth(300);
    auto *chartCardV = new QVBoxLayout(chartCard);
    chartCardV->setContentsMargins(14, 12, 14, 12);
    chartCardV->setSpacing(8);

    auto *chartTitle = new QLabel(QStringLiteral("État du parc"));
    chartTitle->setObjectName("cardTitle");
    chartTitle->setAlignment(Qt::AlignCenter);
    chartCardV->addWidget(chartTitle);

    m_pieSeries = new QPieSeries;
    m_pieSeries->setHoleSize(0.52);
    m_pieSeries->setPieSize(0.82);

    auto *chart = new QChart;
    chart->addSeries(m_pieSeries);
    chart->setBackgroundBrush(Qt::transparent);
    chart->setPlotAreaBackgroundBrush(Qt::transparent);
    chart->setBackgroundRoundness(0);
    chart->setMargins({0, 0, 0, 0});
    chart->legend()->hide();

    m_chartView = new QChartView(chart);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    m_chartView->setBackgroundBrush(Qt::transparent);
    m_chartView->setStyleSheet("background: transparent; border: none;");
    m_chartView->setFixedHeight(220);

    m_chartCenter = new QLabel(m_chartView);
    m_chartCenter->setAlignment(Qt::AlignCenter);
    m_chartCenter->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_chartCenter->setStyleSheet("background: transparent;");
    m_chartCenter->setGeometry(0, 0, 300, 220);

    chartCardV->addWidget(m_chartView);

    auto mkLegRow = [&](QLabel *&lbl, const QColor &dot, const QString &txt) {
        auto *row = new QHBoxLayout;
        auto *dotLbl = new QLabel;
        dotLbl->setFixedSize(12, 12);
        dotLbl->setStyleSheet(QString("background: %1; border-radius: 6px;").arg(dot.name()));
        lbl = new QLabel(txt);
        lbl->setObjectName("muted");
        row->addWidget(dotLbl);
        row->addWidget(lbl, 1);
        chartCardV->addLayout(row);
    };

    mkLegRow(m_legendDispo, QColor(0x3F, 0xC9, 0x8F), "Disponibles");
    mkLegRow(m_legendMaint, QColor(0xE4, 0x97, 0x40), "En maintenance");
    mkLegRow(m_legendHs,   QColor(0xE0, 0x5A, 0x5B), "Hors service");

    statsLayout->addWidget(chartCard, 0, Qt::AlignHCenter);
    statsLayout->addStretch(1);

    tabs->addTab(statsTab, QStringLiteral("Statistiques"));

    // ============================================================
    //  TAB 3: PLAN DU DÉPÔT (glisser-déposer)
    //  Une étagère = une valeur de LOCALISATION. Déposer une tuile sur une
    //  autre étagère met à jour la colonne LOCALISATION dans Oracle.
    // ============================================================
    auto *planTab = new QWidget;
    auto *planLayout = new QHBoxLayout(planTab);
    planLayout->setContentsMargins(20, 20, 20, 20);
    planLayout->setSpacing(16);

    QVBoxLayout *planCardV = nullptr;
    auto *planCard = makeCard(planCardV);
    auto *planTop = new QHBoxLayout;
    auto *planTitle = new QLabel(QStringLiteral("🗺  Plan du dépôt"));
    planTitle->setObjectName("cardTitle");
    auto *planHint = new QLabel(QStringLiteral("Glissez un équipement sur une autre étagère pour le déplacer (Ctrl + molette : zoom)"));
    planHint->setObjectName("muted");
    auto *btnRack = new QPushButton(QStringLiteral("➕  Nouvelle étagère"));
    btnRack->setObjectName("primary");
    planTop->addWidget(planTitle);
    planTop->addWidget(planHint, 1);
    planTop->addWidget(btnRack);
    planCardV->addLayout(planTop);
    planCardV->addWidget(makeSeparator());
    m_plan = new StoragePlanWidget;
    planCardV->addWidget(m_plan, 1);
    planLayout->addWidget(planCard, 1);

    QVBoxLayout *planInfoV = nullptr;
    auto *planInfoCard = makeCard(planInfoV);
    planInfoCard->setFixedWidth(270);
    auto *planInfoTitle = new QLabel(QStringLiteral("Détail"));
    planInfoTitle->setObjectName("cardTitle");
    m_planInfo = new QLabel(QStringLiteral("Cliquez sur un équipement du plan."));
    m_planInfo->setWordWrap(true);
    m_planInfo->setTextFormat(Qt::RichText);
    m_planInfo->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    planInfoV->addWidget(planInfoTitle);
    planInfoV->addWidget(makeSeparator());
    planInfoV->addWidget(m_planInfo, 1);
    auto *legende = new QLabel(QStringLiteral(
        "<span style='color:#3FC98F'>■</span> Disponible &nbsp; "
        "<span style='color:#E49740'>■</span> En maintenance<br>"
        "<span style='color:#E05A5B'>■</span> Hors service &nbsp; "
        "<span style='color:#E49740'>⚠</span> Maintenance en retard"));
    legende->setObjectName("muted");
    legende->setWordWrap(true);
    planInfoV->addWidget(legende);
    planLayout->addWidget(planInfoCard);

    tabs->addTab(planTab, QStringLiteral("Plan du dépôt"));

    root->addWidget(tabs, 1);

    // ── Connections ─────────────────────────────────────────────
    Equipment::subscribe([this]{ refresh(); });
    connect(m_search,       &QLineEdit::textChanged, this, &EquipmentPage::applyFilters);
    connect(m_statutFilter, &QComboBox::currentIndexChanged, this, &EquipmentPage::applyFilters);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this, &EquipmentPage::updateDetail);
    connect(btnAdd,    &QPushButton::clicked, this, &EquipmentPage::onAdd);
    connect(m_btnEdit, &QPushButton::clicked, this, &EquipmentPage::onEdit);
    connect(m_btnDelete,&QPushButton::clicked, this, &EquipmentPage::onDelete);
    connect(m_plan, &StoragePlanWidget::equipmentMoved,    this, &EquipmentPage::onPlanMove);
    connect(m_plan, &StoragePlanWidget::equipmentSelected, this, &EquipmentPage::onPlanSelect);
    connect(btnRack, &QPushButton::clicked, this, &EquipmentPage::onPlanAddRack);
    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &) { onEdit(); });

    refresh();
}

void EquipmentPage::refresh()
{
    const auto stats = Equipment::statistiques(Equipment::all());
    m_plan->setEquipments(Equipment::all());

    m_kpiTotal->setText(QString::number(stats.total));
    m_kpiDispo->setText(QString::number(stats.disponibles));
    m_kpiMaint->setText(QString::number(stats.enMaintenance));
    m_kpiHs->setText(QString::number(stats.horsService));

    m_pieSeries->clear();
    auto addSlice = [&](int val, const QColor &col) {
        if (val <= 0) return;
        auto *sl = m_pieSeries->append(QString::number(val), val);
        sl->setColor(col);
        sl->setBorderColor(Qt::transparent);
    };
    addSlice(stats.disponibles,   QColor(0x3F, 0xC9, 0x8F));
    addSlice(stats.enMaintenance, QColor(0xE4, 0x97, 0x40));
    addSlice(stats.horsService,   QColor(0xE0, 0x5A, 0x5B));

    m_chartCenter->setText(
        QString("<div style='text-align:center;'>"
                "<span style='font-size:24px; font-weight:800; color:#3fc98f;'>%1%</span><br>"
                "<span style='font-size:11px; font-weight:600; color:#8fb3c2;'>Disponibles</span>"
                "</div>").arg(static_cast<int>(stats.pctDisponibles)));
    m_chartCenter->setTextFormat(Qt::RichText);

    m_legendDispo->setText(QString("Disponibles    <b style='color:#e6f1f5'>%1</b>").arg(stats.disponibles));
    m_legendMaint->setText(QString("En maintenance <b style='color:#e6f1f5'>%1</b>").arg(stats.enMaintenance));
    m_legendHs->setText(   QString("Hors service   <b style='color:#e6f1f5'>%1</b>").arg(stats.horsService));
    m_legendDispo->setTextFormat(Qt::RichText);
    m_legendMaint->setTextFormat(Qt::RichText);
    m_legendHs->setTextFormat(Qt::RichText);

    const auto counts = Equipment::categoryCounts(Equipment::all());
    const auto buttons = m_catGroup->buttons();
    for (auto *btn : buttons) {
        const int bid = m_catGroup->id(btn);
        if (bid < 0) continue;
        const QString &cat = EQUIPMENT_CATEGORIES[bid];
        btn->setText(categoryIcon(cat) + QStringLiteral("   ") + cat
                     + QStringLiteral("   (") + QString::number(counts.value(cat)) + ")");
    }

    applyFilters();
}

void EquipmentPage::applyFilters()
{
    const QString search    = m_search->text().trimmed().toLower();
    const QString statut    = m_statutFilter->currentData().toString();
    const int     catId     = m_catGroup->checkedId();
    const QString categorie = (catId >= 0) ? EQUIPMENT_CATEGORIES[catId] : QString();

    const int prevId = currentId();
    m_model->removeRows(0, m_model->rowCount());

    const QList<Equipment> all = Equipment::all();
    for (const Equipment &e : all) {
        if (!categorie.isEmpty() && e.categorie != categorie) continue;
        if (!statut.isEmpty()    && e.statut    != statut)    continue;
        if (!search.isEmpty()) {
            if (!e.nom.toLower().contains(search) &&
                !e.code.toLower().contains(search) &&
                !e.localisation.toLower().contains(search) &&
                !e.fournisseurNom.toLower().contains(search))
                continue;
        }

        QList<QStandardItem *> row;
        auto makeItem = [&](const QString &txt) {
            auto *it = new QStandardItem(txt);
            it->setData(e.id, Qt::UserRole);
            it->setEditable(false);
            return it;
        };
        row << makeItem(e.code) << makeItem(e.nom) << makeItem(e.categorie)
            << makeItem(e.statut) << makeItem(e.localisation)
            << makeItem(e.derniereMaintenance.toString("dd/MM/yyyy"));

        m_model->appendRow(row);
    }

    if (prevId >= 0) selectById(prevId);
    updateDetail();
}

void EquipmentPage::updateDetail()
{
    const int id = currentId();
    const bool hasSelection = (id >= 0);
    m_btnEdit->setEnabled(hasSelection);
    m_btnDelete->setEnabled(hasSelection);

    if (!hasSelection) {
        m_detailTitle->setText(QStringLiteral("—"));
        m_detailBody->clear();
        return;
    }

    const auto opt = Equipment::find(id);
    if (!opt) return;
    const Equipment &e = *opt;

    m_detailTitle->setText(e.nom);

    const QString body =
        QString("<b>Code :</b> %1<br>"
                "<b>Catégorie :</b> %2<br>"
                "<b>Statut :</b> %3<br>"
                "<b>Localisation :</b> %4<br>"
                "<b>Fournisseur :</b> %7<br>"
                "<b>Maintenance :</b> %5<br>%6")
        .arg(e.code.isEmpty() ? "—" : e.code)
        .arg(e.categorie)
        .arg(e.statut)
        .arg(e.localisation)
        .arg(e.derniereMaintenance.toString("dd/MM/yyyy"))
        .arg(e.description.isEmpty() ? QString() :
             "<br><b>Description :</b><br>" + e.description)
        .arg(e.fournisseurNom);

    m_detailBody->setTextFormat(Qt::RichText);
    m_detailBody->setText(body);
}

void EquipmentPage::onAdd()
{
    EquipmentDialog dlg(Equipment{}, this);
    if (dlg.exec() != QDialog::Accepted) return;
    const int newId = Equipment::add(dlg.result());
    selectById(newId);
}

void EquipmentPage::onEdit()
{
    const int id = currentId();
    if (id < 0) return;
    const auto opt = Equipment::find(id);
    if (!opt) return;

    EquipmentDialog dlg(*opt, this);
    if (dlg.exec() != QDialog::Accepted) return;
    Equipment::update(dlg.result());
    selectById(id);
}

void EquipmentPage::onDelete()
{
    const int id = currentId();
    if (id < 0) return;
    const auto opt = Equipment::find(id);
    if (!opt) return;

    const int ret = QMessageBox::warning(
        this,
        QStringLiteral("Supprimer l'équipement"),
        QStringLiteral("Supprimer « %1 » ?\nCette action est irréversible.").arg(opt->nom),
        QMessageBox::Yes | QMessageBox::Cancel,
        QMessageBox::Cancel);

    if (ret != QMessageBox::Yes) return;

    QString err;
    if (!Equipment::remove(id, &err))
        QMessageBox::critical(this, QStringLiteral("Erreur"), err);
}

int EquipmentPage::currentId() const
{
    const QModelIndexList sel = m_table->selectionModel()->selectedRows();
    if (sel.isEmpty()) return -1;
    return sel.first().data(Qt::UserRole).toInt();
}

void EquipmentPage::selectById(int id)
{
    for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->item(row, 0)->data(Qt::UserRole).toInt() == id) {
            m_table->selectRow(row);
            m_table->scrollTo(m_model->index(row, 0));
            return;
        }
    }
}

// ============================================================
//  Plan du dépôt : réactions de la vue
// ============================================================
void EquipmentPage::onPlanMove(int id, const QString &nouvelleLocalisation)
{
    auto opt = Equipment::find(id);
    if (!opt) return;
    Equipment eq = *opt;
    const QString ancienne = eq.localisation;
    eq.localisation = nouvelleLocalisation.trimmed();

    // La mise à jour Oracle passe par le repository (Equipment::modifier)
    if (!Equipment::update(eq)) {
        QMessageBox::warning(this, QStringLiteral("Déplacement impossible"),
                             Equipment::lastError().isEmpty()
                                 ? QStringLiteral("Le déplacement a échoué.") : Equipment::lastError());
        m_plan->setEquipments(Equipment::all());       // remet la tuile à sa place
        return;
    }
    m_planInfo->setText(QStringLiteral("✔ <b>%1</b> déplacé<br>de <i>%2</i><br>vers <i>%3</i>")
                            .arg(eq.nom.toHtmlEscaped(), ancienne.toHtmlEscaped(), eq.localisation.toHtmlEscaped()));
}

void EquipmentPage::onPlanSelect(int id)
{
    const auto opt = Equipment::find(id);
    if (!opt) return;
    const Equipment &e = *opt;
    const bool retard = !Equipment::alertesMaintenance({e}).isEmpty();
    m_planInfo->setText(QStringLiteral(
        "<h3>%1 %2</h3>"
        "<b>Code :</b> %3<br><b>Catégorie :</b> %4<br>"
        "<b>Statut :</b> <span style='color:%5'>%6</span><br>"
        "<b>Étagère :</b> %7<br><b>Fournisseur :</b> %8<br>"
        "<b>Dernière maintenance :</b> %9%10")
        .arg(categoryIcon(e.categorie), e.nom.toHtmlEscaped(), e.code.toHtmlEscaped(),
             e.categorie.toHtmlEscaped(), Theme::levelColor(e.statut).name(), e.statut,
             e.localisation.toHtmlEscaped(), e.fournisseurNom.toHtmlEscaped(),
             e.derniereMaintenance.isValid() ? e.derniereMaintenance.toString(QStringLiteral("dd/MM/yyyy")) : QStringLiteral("—"),
             retard ? QStringLiteral("<br><span style='color:#E49740'>⚠ Maintenance en retard</span>") : QString()));
}

void EquipmentPage::onPlanAddRack()
{
    bool ok = false;
    const QString nom = QInputDialog::getText(this, QStringLiteral("Nouvelle étagère"),
                            QStringLiteral("Nom de l'étagère (ex : Dépôt Sfax) :"),
                            QLineEdit::Normal, QString(), &ok).trimmed();
    if (!ok) return;
    if (nom.isEmpty() || nom.size() > 100) {
        QMessageBox::warning(this, QStringLiteral("Nouvelle étagère"),
                             QStringLiteral("Le nom est obligatoire (100 caractères maximum)."));
        return;
    }
    if (!m_plan->addRack(nom))
        QMessageBox::information(this, QStringLiteral("Nouvelle étagère"),
                                 QStringLiteral("Cette étagère existe déjà."));
}

// ============================================================
//  PLAN DU DÉPÔT (StoragePlanWidget)
// ============================================================
namespace {

constexpr qreal TILE_W = 72, TILE_H = 82, GAP = 10, PAD = 14, HEADER_H = 36;
constexpr int   PAR_LIGNE = 4;                         // tuiles par ligne dans une étagère
constexpr qreal RACK_W = PAD * 2 + PAR_LIGNE * TILE_W + (PAR_LIGNE - 1) * GAP;
constexpr qreal RACK_GAP = 18;

QColor statutColor(const QString &statut) { return Theme::levelColor(statut); }

QString nomCourt(const QString &nom)
{
    return nom.size() > 11 ? nom.left(10) + QStringLiteral("…") : nom;
}

// ---------------------------------------------------------------
//  Tuile d'un équipement : déplaçable à la souris.
// ---------------------------------------------------------------
class EquipmentTile : public QGraphicsRectItem
{
public:
    EquipmentTile(const Equipment &eq, bool selectionne, StoragePlanWidget *plan)
        : QGraphicsRectItem(0, 0, TILE_W, TILE_H), m_eq(eq), m_plan(plan), m_sel(selectionne)
    {
        setFlag(ItemIsMovable);
        setFlag(ItemIsSelectable, false);
        setCursor(Qt::OpenHandCursor);
        setAcceptHoverEvents(true);
        setToolTip(QStringLiteral("%1 (%2)\n%3 — %4\nFournisseur : %5\nGlisser vers une autre étagère pour le déplacer")
                       .arg(eq.nom, eq.code, eq.categorie, eq.statut, eq.fournisseurNom));
    }

    int equipmentId() const { return m_eq.id; }

    void paint(QPainter *p, const QStyleOptionGraphicsItem *, QWidget *) override
    {
        p->setRenderHint(QPainter::Antialiasing);
        const QColor col = statutColor(m_eq.statut);
        p->setBrush(m_hover || m_sel ? QColor(0x14, 0x3D, 0x52) : QColor(0x0D, 0x2A, 0x3A));
        p->setPen(QPen(col, m_sel ? 3 : 2));
        p->drawRoundedRect(rect().adjusted(1, 1, -1, -1), 10, 10);

        QFont f = p->font();
        f.setPointSize(20);
        p->setFont(f);
        p->setPen(Theme::textColor());
        p->drawText(QRectF(0, 6, TILE_W, 38), Qt::AlignCenter, categoryIcon(m_eq.categorie));

        f.setPointSize(8);
        p->setFont(f);
        p->drawText(QRectF(2, 46, TILE_W - 4, 16), Qt::AlignCenter, nomCourt(m_eq.nom));
        p->setPen(Theme::mutedColor());
        p->drawText(QRectF(2, 62, TILE_W - 4, 16), Qt::AlignCenter, m_eq.code);
    }

protected:
    void hoverEnterEvent(QGraphicsSceneHoverEvent *) override { m_hover = true;  update(); }
    void hoverLeaveEvent(QGraphicsSceneHoverEvent *) override { m_hover = false; update(); }

    void mousePressEvent(QGraphicsSceneMouseEvent *e) override
    {
        m_start = e->scenePos();
        setZValue(100);                       // au-dessus des étagères pendant le glisser
        setCursor(Qt::ClosedHandCursor);
        QGraphicsRectItem::mousePressEvent(e);
    }
    void mouseMoveEvent(QGraphicsSceneMouseEvent *e) override
    {
        QGraphicsRectItem::mouseMoveEvent(e);
        m_plan->tileDragging(e->scenePos());
    }
    void mouseReleaseEvent(QGraphicsSceneMouseEvent *e) override
    {
        QGraphicsRectItem::mouseReleaseEvent(e);
        setCursor(Qt::OpenHandCursor);
        const bool clic = (e->scenePos() - m_start).manhattanLength() < 5;
        if (clic) {
            setPos(m_homePos);
            m_plan->tileClicked(m_eq.id);
        } else {
            m_plan->tileDropped(m_eq.id, e->scenePos());
        }
    }

public:
    void setHome(const QPointF &p) { m_homePos = p; setPos(p); }

private:
    Equipment m_eq;
    StoragePlanWidget *m_plan;
    bool m_sel;
    bool m_hover = false;
    QPointF m_start, m_homePos;
};

} // namespace

// ============================================================
StoragePlanWidget::StoragePlanWidget(QWidget *parent)
    : QGraphicsView(parent), m_scene(new QGraphicsScene(this)), m_pulse(new QTimer(this))
{
    setScene(m_scene);
    setRenderHint(QPainter::Antialiasing);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setBackgroundBrush(QColor(0x07, 0x15, 0x1F));
    setFrameShape(QFrame::NoFrame);
    setDragMode(QGraphicsView::NoDrag);

    // Les équipements en retard de maintenance clignotent doucement (badge ⚠).
    m_pulse->setInterval(700);
    connect(m_pulse, &QTimer::timeout, this, [this] {
        m_pulseOn = !m_pulseOn;
        for (auto *b : std::as_const(m_alertBadges)) b->setOpacity(m_pulseOn ? 1.0 : 0.25);
    });
    m_pulse->start();
}

void StoragePlanWidget::setEquipments(const QList<Equipment> &list)
{
    m_equipments = list;
    m_enRetard.clear();
    for (const auto &e : Equipment::alertesMaintenance(list)) m_enRetard.insert(e.id);
    rebuild();
}

bool StoragePlanWidget::rackExists(const QString &nom) const
{
    for (const auto &e : m_equipments)
        if (e.localisation.compare(nom, Qt::CaseInsensitive) == 0) return true;
    for (const auto &r : m_extraRacks)
        if (r.compare(nom, Qt::CaseInsensitive) == 0) return true;
    return false;
}

bool StoragePlanWidget::addRack(const QString &nom)
{
    const QString n = nom.trimmed();
    if (n.isEmpty() || rackExists(n)) return false;
    m_extraRacks << n;
    rebuild();
    return true;
}

void StoragePlanWidget::setSelected(int id) { m_selected = id; rebuild(); }

int StoragePlanWidget::colonnes() const
{
    const int w = viewport()->width() - 20;
    return std::max(1, int(w / (RACK_W + RACK_GAP)));
}

void StoragePlanWidget::resizeEvent(QResizeEvent *e)
{
    QGraphicsView::resizeEvent(e);
    if (colonnes() != m_colonnes) rebuild();       // on ne reconstruit que si le nombre de colonnes change
}

void StoragePlanWidget::wheelEvent(QWheelEvent *e)
{
    if (e->modifiers() & Qt::ControlModifier) {    // Ctrl + molette = zoom
        const qreal f = e->angleDelta().y() > 0 ? 1.12 : 1 / 1.12;
        scale(f, f);
        e->accept();
    } else {
        QGraphicsView::wheelEvent(e);
    }
}

void StoragePlanWidget::rebuild()
{
    m_scene->clear();
    m_racks.clear();
    m_alertBadges.clear();
    m_colonnes = colonnes();

    // 1) Étagères = localisations distinctes (+ étagères vides créées à la main)
    QStringList noms;
    for (const auto &e : std::as_const(m_equipments))
        if (!noms.contains(e.localisation, Qt::CaseInsensitive)) noms << e.localisation;
    m_extraRacks.erase(std::remove_if(m_extraRacks.begin(), m_extraRacks.end(),
        [&](const QString &r) { return noms.contains(r, Qt::CaseInsensitive); }), m_extraRacks.end());
    noms << m_extraRacks;
    std::sort(noms.begin(), noms.end(), [](const QString &a, const QString &b) {
        return a.compare(b, Qt::CaseInsensitive) < 0; });

    // 2) Disposition en grille
    qreal x = 0, y = 0, hLigne = 0;
    int col = 0;
    for (const QString &nom : std::as_const(noms)) {
        QList<Equipment> contenu;
        for (const auto &e : std::as_const(m_equipments))
            if (e.localisation.compare(nom, Qt::CaseInsensitive) == 0) contenu << e;

        const int lignes = std::max(1, int((contenu.size() + PAR_LIGNE - 1) / PAR_LIGNE));
        const qreal h = HEADER_H + PAD + lignes * TILE_H + (lignes - 1) * GAP + PAD;

        if (col == m_colonnes) { col = 0; x = 0; y += hLigne + RACK_GAP; hLigne = 0; }

        Rack r;
        r.nom = nom;
        r.rect = QRectF(x, y, RACK_W, h);
        r.item = m_scene->addRect(r.rect, QPen(QColor(0x1B, 0x4A, 0x5F), 1.5), QBrush(QColor(0x0A, 0x1F, 0x2D)));
        r.item->setZValue(0);
        m_racks << r;

        auto *titre = m_scene->addSimpleText(QStringLiteral("🗄  ") + nom);
        QFont f = titre->font(); f.setBold(true); f.setPointSize(10);
        titre->setFont(f);
        titre->setBrush(Theme::accentColor());
        titre->setPos(x + PAD, y + 8);
        titre->setZValue(1);

        auto *compteur = m_scene->addSimpleText(QString::number(contenu.size()));
        compteur->setBrush(Theme::mutedColor());
        compteur->setPos(x + RACK_W - PAD - compteur->boundingRect().width(), y + 9);
        compteur->setZValue(1);

        if (contenu.isEmpty()) {
            auto *vide = m_scene->addSimpleText(QStringLiteral("Étagère vide — déposez un équipement ici"));
            vide->setBrush(Theme::mutedColor());
            vide->setPos(x + PAD, y + HEADER_H + PAD + 22);
            vide->setZValue(1);
        }

        for (int i = 0; i < contenu.size(); ++i) {
            auto *tile = new EquipmentTile(contenu[i], contenu[i].id == m_selected, this);
            const qreal tx = x + PAD + (i % PAR_LIGNE) * (TILE_W + GAP);
            const qreal ty = y + HEADER_H + PAD + (i / PAR_LIGNE) * (TILE_H + GAP);
            m_scene->addItem(tile);
            tile->setHome(QPointF(tx, ty));
            tile->setZValue(2);

            if (m_enRetard.contains(contenu[i].id)) {
                auto *badge = m_scene->addSimpleText(QStringLiteral("⚠"));
                badge->setBrush(QColor(0xE4, 0x97, 0x40));
                badge->setPos(tx + TILE_W - 18, ty + 2);
                badge->setZValue(3);
                badge->setToolTip(QStringLiteral("Maintenance en retard (> 180 jours)"));
                m_alertBadges << badge;
            }
        }

        hLigne = std::max(hLigne, h);
        x += RACK_W + RACK_GAP;
        ++col;
    }
    m_scene->setSceneRect(m_scene->itemsBoundingRect().adjusted(-10, -10, 10, 10));
}

int StoragePlanWidget::rackIndexAt(const QPointF &p) const
{
    for (int i = 0; i < m_racks.size(); ++i)
        if (m_racks[i].rect.contains(p)) return i;
    return -1;
}

void StoragePlanWidget::highlightRack(int index)
{
    for (int i = 0; i < m_racks.size(); ++i) {
        const bool on = (i == index);
        m_racks[i].item->setPen(QPen(on ? Theme::accentColor() : QColor(0x1B, 0x4A, 0x5F), on ? 3 : 1.5));
        m_racks[i].item->setBrush(on ? QColor(0x0E, 0x35, 0x44) : QColor(0x0A, 0x1F, 0x2D));
    }
}

void StoragePlanWidget::tileDragging(const QPointF &scenePos)
{
    highlightRack(rackIndexAt(scenePos));
}

void StoragePlanWidget::tileDropped(int id, const QPointF &scenePos)
{
    const int idx = rackIndexAt(scenePos);
    QString cible;
    if (idx >= 0) cible = m_racks[idx].nom;

    QString actuelle;
    for (const auto &e : std::as_const(m_equipments)) if (e.id == id) { actuelle = e.localisation; break; }

    // On ne reconstruit pas dans le gestionnaire d'événement de la tuile elle-même
    // (elle serait supprimée pendant qu'elle s'exécute) : on attend la boucle suivante.
    QTimer::singleShot(0, this, [this, id, cible, actuelle] {
        if (!cible.isEmpty() && cible.compare(actuelle, Qt::CaseInsensitive) != 0)
            emit equipmentMoved(id, cible);       // la page met à jour Oracle puis rafraîchit
        rebuild();                                // remet tout en place (succès ou échec)
    });
}

void StoragePlanWidget::tileClicked(int id)
{
    m_selected = id;
    emit equipmentSelected(id);
    QTimer::singleShot(0, this, [this] { rebuild(); });
}

// ============================================================
//  FORMULAIRE (EquipmentDialog)
// ============================================================
EquipmentDialog::EquipmentDialog(const Equipment &eq, QWidget *parent)
    : QDialog(parent), m_eq(eq)
{
    const bool isNew = (eq.id == 0);
    setWindowTitle(isNew ? tr("Nouvel équipement") : tr("Modifier l'équipement"));
    setMinimumWidth(480);
    setModal(true);

    auto *root = new QVBoxLayout(this);
    root->setSpacing(14);
    root->setContentsMargins(20, 20, 20, 20);

    // --- Titre ---
    auto *titleLbl = new QLabel(isNew ? QStringLiteral("➕  Nouvel équipement")
                                      : QStringLiteral("✏️  Modifier l'équipement"));
    titleLbl->setObjectName("cardTitle");
    root->addWidget(titleLbl);

    // --- Formulaire ---
    auto *form = new QFormLayout;
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    m_nom = new QLineEdit(eq.nom);
    m_nom->setPlaceholderText("Ex : Thermomètre connecté");
    // Saisie filtrée : commence par une lettre, les chiffres sont refusés dès la frappe.
    InputFilters::appliquerFiltreNom(m_nom);
    form->addRow(QStringLiteral("Nom *"), m_nom);

    m_code = new QLineEdit(eq.code);
    m_code->setPlaceholderText("Ex : EQ-022");
    m_code->setMaxLength(20);
    form->addRow(QStringLiteral("Code"), m_code);

    m_categorie = new QComboBox;
    for (const QString &c : EQUIPMENT_CATEGORIES) m_categorie->addItem(c);
    if (!eq.categorie.isEmpty()) m_categorie->setCurrentText(eq.categorie);
    form->addRow(QStringLiteral("Catégorie *"), m_categorie);

    m_statut = new QComboBox;
    for (const QString &s : EQUIPMENT_STATUTS) m_statut->addItem(s);
    m_statut->setCurrentText(eq.statut);
    form->addRow(QStringLiteral("Statut *"), m_statut);

    // Fournisseur obligatoire (modèle physique : un équipement a exactement un fournisseur).
    m_fournisseur = new QComboBox;
    QString errF;
    const auto fournisseurs = Equipment::fournisseurs(&errF);
    for (const auto &f : fournisseurs) m_fournisseur->addItem(f.second, f.first);
    if (eq.idFournisseur > 0) {
        const int idx = m_fournisseur->findData(eq.idFournisseur);
        if (idx >= 0) m_fournisseur->setCurrentIndex(idx);
    } else {
        m_fournisseur->setCurrentIndex(-1);
        m_fournisseur->setPlaceholderText(QStringLiteral("Choisir un fournisseur…"));
    }
    form->addRow(QStringLiteral("Fournisseur *"), m_fournisseur);

    m_localisation = new QLineEdit(eq.localisation);
    m_localisation->setMaxLength(100);
    m_localisation->setPlaceholderText("Ex : ST-04, Tunis, Dépôt-1...");
    form->addRow(QStringLiteral("Localisation *"), m_localisation);

    m_date = new QDateEdit(eq.derniereMaintenance.isValid()
                            ? eq.derniereMaintenance
                            : QDate::currentDate());
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("dd/MM/yyyy"));
    form->addRow(QStringLiteral("Dernière maintenance"), m_date);

    m_description = new QTextEdit(eq.description);
    m_description->setPlaceholderText("Description optionnelle…");
    m_description->setFixedHeight(72);
    form->addRow(QStringLiteral("Description"), m_description);

    root->addLayout(form);

    // --- Erreurs ---
    m_errorLabel = new QLabel;
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setStyleSheet("color: #ff8a8b; font-size: 12px;");
    m_errorLabel->hide();
    root->addWidget(m_errorLabel);

    // --- Boutons ---
    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->button(QDialogButtonBox::Ok)->setObjectName("primary");
    box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Enregistrer"));
    box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Annuler"));
    connect(box, &QDialogButtonBox::accepted, this, &EquipmentDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(box);
}

void EquipmentDialog::accept()
{
    m_eq.nom           = m_nom->text().trimmed();
    m_eq.code          = m_code->text().trimmed();
    m_eq.categorie     = m_categorie->currentText();
    m_eq.statut        = m_statut->currentText();
    m_eq.localisation  = m_localisation->text().trimmed();
    m_eq.idFournisseur = m_fournisseur->currentData().toInt();   // 0 si rien de choisi
    m_eq.fournisseurNom = m_fournisseur->currentText();
    m_eq.derniereMaintenance = m_date->date();
    m_eq.description   = m_description->toPlainText().trimmed();

    const QStringList errs = Equipment::valider(m_eq, Equipment::all());
    if (!errs.isEmpty()) {
        m_errorLabel->setText("⚠  " + errs.join(QStringLiteral("\n⚠  ")));
        m_errorLabel->show();
        return;
    }
    QDialog::accept();
}
