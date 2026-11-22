#include "fournisseur.h"
#include "equipment.h"
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include "theme.h"
#include "uihelpers.h"
#include <QButtonGroup>
#include <QComboBox>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include "inputfilters.h"
#include <QShowEvent>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QVBoxLayout>

// ============================================================
//  fournisseur
// ============================================================
namespace {

// Colonnes lues par afficher() ; l'ordre doit correspondre à lireFournisseur().
const char *const SELECT_COLONNES =
    "ID_FOURNISSEUR, NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE";

// ------------------------------------------------------------
//  Messages d'erreur lisibles (codes Oracle courants)
// ------------------------------------------------------------
QString messageErreur(const QSqlError &e)
{
    const QString txt = e.text();
    auto has = [&](const char *ora) { return txt.contains(QLatin1String(ora)); };

    if (has("ORA-00942"))
        return QStringLiteral("La table FOURNISSEUR est introuvable. Exécutez SQL/fournisseur_oracle.sql "
                              "avec l'utilisateur METEO (SQL Developer, F5).");
    if (has("ORA-00904"))
        return QStringLiteral("Une colonne n'existe pas : la table FOURNISSEUR n'a pas la bonne structure. "
                              "Ré-exécutez SQL/fournisseur_oracle.sql.\n\n%1").arg(txt);
    if (has("ORA-02292"))
        return QStringLiteral("Ce fournisseur fournit encore des équipements : supprimez ou réaffectez "
                              "d'abord ses équipements.");
    if (has("ORA-12899"))
        return QStringLiteral("Une valeur est trop longue pour sa colonne.");
    if (has("ORA-01438"))
        return QStringLiteral("Un nombre dépasse la précision autorisée par la colonne.");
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

Fournisseur lireFournisseur(const QSqlQuery &q)
{
    Fournisseur f;
    f.id        = q.value(0).toInt();
    f.nom       = q.value(1).toString();
    f.contact   = q.value(2).toString();
    f.telephone = q.value(3).toString();
    f.email     = q.value(4).toString();
    f.adresse   = q.value(5).toString();
    return f;
}

} // namespace

// ============================================================
//  CREATE
// ============================================================
bool Fournisseur::ajouter(QString *erreur)
{
    // 1) Nouvelle clé primaire (séquence Oracle)
    QSqlQuery seq;
    seq.prepare(QStringLiteral("SELECT SEQ_FOURNISSEUR.NEXTVAL FROM DUAL"));
    if (!run(seq, erreur)) return false;
    if (!seq.next()) return fail(erreur, seq.lastError());
    const int nouvelId = seq.value(0).toInt();
    seq.finish();

    // 2) Insertion (requête préparée)
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "INSERT INTO FOURNISSEUR (ID_FOURNISSEUR, NOM, CONTACT, TELEPHONE, EMAIL, ADRESSE) "
        "VALUES (:id, :nom, :contact, :tel, :email, :adresse)"));
    q.bindValue(QStringLiteral(":id"),      nouvelId);
    q.bindValue(QStringLiteral(":nom"),     nom);
    q.bindValue(QStringLiteral(":contact"), contact);
    q.bindValue(QStringLiteral(":tel"),     telephone);
    q.bindValue(QStringLiteral(":email"),   email);
    q.bindValue(QStringLiteral(":adresse"), adresse);
    if (!run(q, erreur)) return false;

    id = nouvelId;
    return true;
}

// ============================================================
//  READ
// ============================================================
QList<Fournisseur> Fournisseur::afficher(QString *erreur)
{
    QList<Fournisseur> out;
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT %1 FROM FOURNISSEUR ORDER BY ID_FOURNISSEUR")
                  .arg(QLatin1String(SELECT_COLONNES)));
    if (!run(q, erreur)) return out;
    while (q.next()) out << lireFournisseur(q);
    return out;
}

// ============================================================
//  UPDATE
// ============================================================
bool Fournisseur::modifier(QString *erreur) const
{
    // Mise à jour (requête préparée)
    QSqlQuery q;
    q.prepare(QStringLiteral(
        "UPDATE FOURNISSEUR SET NOM = :nom, CONTACT = :contact, TELEPHONE = :tel, "
        "EMAIL = :email, ADRESSE = :adresse WHERE ID_FOURNISSEUR = :id"));
    q.bindValue(QStringLiteral(":nom"),     nom);
    q.bindValue(QStringLiteral(":contact"), contact);
    q.bindValue(QStringLiteral(":tel"),     telephone);
    q.bindValue(QStringLiteral(":email"),   email);
    q.bindValue(QStringLiteral(":adresse"), adresse);
    q.bindValue(QStringLiteral(":id"),      id);
    if (!run(q, erreur)) return false;

    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = QStringLiteral("Fournisseur introuvable.");
        return false;
    }
    return true;
}

// ============================================================
//  DELETE
// ============================================================
bool Fournisseur::supprimer(int id, QString *erreur)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("DELETE FROM FOURNISSEUR WHERE ID_FOURNISSEUR = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    if (!run(q, erreur)) return false;
    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = QStringLiteral("Fournisseur introuvable.");
        return false;
    }
    return true;
}

// ============================================================
//  LISTE EN MÉMOIRE (ex-FournisseurRepository)
// ============================================================
namespace {
QList<Fournisseur>           s_liste;
QString                      s_derniereErreur;
QList<std::function<void()>> s_abonnes;
void notifier() { for (const auto &cb : s_abonnes) cb(); }
}

QList<Fournisseur> Fournisseur::all()       { return s_liste; }
QString            Fournisseur::lastError() { return s_derniereErreur; }
void Fournisseur::subscribe(std::function<void()> cb) { s_abonnes.append(std::move(cb)); }

bool Fournisseur::reload()
{
    QString err;
    const QList<Fournisseur> liste = afficher(&err);
    if (!err.isEmpty()) { s_derniereErreur = err; return false; }   // on garde l'ancienne liste
    s_liste = liste;
    s_derniereErreur.clear();
    return true;
}

std::optional<Fournisseur> Fournisseur::find(int id)
{
    for (const Fournisseur &f : s_liste)
        if (f.id == id) return f;
    return std::nullopt;
}

int Fournisseur::add(Fournisseur f)
{
    if (!f.ajouter(&s_derniereErreur)) return -1;
    reload();
    notifier();
    return f.id;
}

bool Fournisseur::update(const Fournisseur &f)
{
    if (!f.modifier(&s_derniereErreur)) return false;
    reload();
    notifier();
    return true;
}

bool Fournisseur::remove(int id, QString *erreur)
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
//  smartsupply : page "Fournisseurs"
// ============================================================
namespace {

QString esc(const QString &s) { return s.toHtmlEscaped(); }

// Nombre d'équipements fournis par un fournisseur (liste d'équipements en mémoire)
int nbEquipements(int idFournisseur)
{
    int n = 0;
    for (const Equipment &e : Equipment::all())
        if (e.idFournisseur == idFournisseur) ++n;
    return n;
}

// Indices des colonnes
constexpr int COL_NOM     = 0;
constexpr int COL_CONTACT = 1;
constexpr int COL_TEL     = 2;
constexpr int COL_EMAIL   = 3;
constexpr int COL_ADRESSE = 4;
constexpr int COL_EQUIP   = 5;
constexpr int COL_COUNT   = 6;

// Rôle utilisé pour trier (texte affiché ≠ valeur de tri)
constexpr int SORT_ROLE = Qt::UserRole + 1;

} // namespace

// =====================================================================
//  FournisseurDialog
// =====================================================================
FournisseurDialog::FournisseurDialog(const Fournisseur &f, QWidget *parent)
    : QDialog(parent), m_f(f)
{
    const bool isNew = (f.id == 0);
    setWindowTitle(isNew ? QStringLiteral("Nouveau fournisseur") : QStringLiteral("Modifier le fournisseur"));
    setMinimumWidth(460);
    setModal(true);

    auto *root = new QVBoxLayout(this);
    root->setSpacing(14);
    root->setContentsMargins(20, 20, 20, 20);

    auto *titleLbl = new QLabel(isNew ? QStringLiteral("➕  Nouveau fournisseur")
                                      : QStringLiteral("✏️  Modifier le fournisseur"));
    titleLbl->setObjectName(QStringLiteral("cardTitle"));
    root->addWidget(titleLbl);

    auto *form = new QFormLayout;
    form->setSpacing(10);
    form->setLabelAlignment(Qt::AlignRight | Qt::AlignVCenter);
    form->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);

    m_nom = new QLineEdit(f.nom);
    InputFilters::appliquerFiltreNom(m_nom);          // commence par une lettre, pas de chiffres
    m_nom->setPlaceholderText(QStringLiteral("Ex : Meteo Sensors TN"));
    form->addRow(QStringLiteral("Nom *"), m_nom);

    m_contact = new QLineEdit(f.contact);
    m_contact->setMaxLength(100);
    form->addRow(QStringLiteral("Contact"), m_contact);

    m_telephone = new QLineEdit(f.telephone);
    m_telephone->setMaxLength(30);
    m_telephone->setPlaceholderText(QStringLiteral("71000000"));
    form->addRow(QStringLiteral("Téléphone"), m_telephone);

    m_email = new QLineEdit(f.email);
    m_email->setMaxLength(100);
    m_email->setPlaceholderText(QStringLiteral("nom@societe.tn"));
    form->addRow(QStringLiteral("E-mail"), m_email);

    m_adresse = new QLineEdit(f.adresse);
    m_adresse->setMaxLength(200);
    form->addRow(QStringLiteral("Adresse"), m_adresse);

    root->addLayout(form);

    m_errorLabel = new QLabel;
    m_errorLabel->setWordWrap(true);
    m_errorLabel->setStyleSheet(QStringLiteral("color: #ff8a8b; font-size: 12px;"));
    m_errorLabel->hide();
    root->addWidget(m_errorLabel);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    box->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("primary"));
    box->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Enregistrer"));
    box->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Annuler"));
    connect(box, &QDialogButtonBox::accepted, this, &FournisseurDialog::accept);
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(box);
}

void FournisseurDialog::accept()
{
    m_f.nom       = m_nom->text().trimmed();
    m_f.contact   = m_contact->text().trimmed();
    m_f.telephone = m_telephone->text().trimmed();
    m_f.email     = m_email->text().trimmed();
    m_f.adresse   = m_adresse->text().trimmed();

    QStringList errs;
    if (m_f.nom.isEmpty())
        errs << QStringLiteral("Le nom du fournisseur est obligatoire.");
    else if (!InputFilters::nomValide(m_f.nom))
        errs << QStringLiteral("Le nom du fournisseur ") + InputFilters::NOM_MESSAGE;
    if (!m_f.email.isEmpty() && !m_f.email.contains(QLatin1Char('@')))
        errs << QStringLiteral("L'adresse e-mail doit contenir un @.");
    if (!m_f.telephone.isEmpty() &&
        !QRegularExpression(QStringLiteral("^[0-9 +]{8,15}$")).match(m_f.telephone).hasMatch())
        errs << QStringLiteral("Le téléphone doit contenir 8 à 15 chiffres.");

    if (!errs.isEmpty()) {
        m_errorLabel->setText(QStringLiteral("⚠  ") + errs.join(QStringLiteral("\n⚠  ")));
        m_errorLabel->show();
        return;
    }
    QDialog::accept();
}

// =====================================================================
//  SmartSupply — page Fournisseurs
// =====================================================================
SmartSupply::SmartSupply(QWidget *parent)
    : QWidget(parent)
{
    // ── Root layout ─────────────────────────────────────────────
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // ── Titre ───────────────────────────────────────────────────
    auto *titleRow = new QHBoxLayout;
    auto *pageTitle = new QLabel(QStringLiteral("🏢  Fournisseurs"));
    pageTitle->setObjectName(QStringLiteral("title"));
    auto *pageSub = new QLabel(QStringLiteral("Gestion des fournisseurs et des équipements qu'ils fournissent"));
    pageSub->setObjectName(QStringLiteral("muted"));
    titleRow->addWidget(pageTitle);
    titleRow->addWidget(pageSub, 1);
    root->addLayout(titleRow);

    // ── Bandeau d'erreur (visible seulement si la lecture Oracle échoue) ──
    m_errBanner = new QLabel;
    m_errBanner->setWordWrap(true);
    m_errBanner->setStyleSheet(QStringLiteral(
        "color: #ff8a8b; background: #3a1d26; border: 1px solid #cc4e4f; "
        "border-radius: 8px; padding: 8px 12px;"));
    m_errBanner->hide();
    root->addWidget(m_errBanner);

    // ── KPI row ─────────────────────────────────────────────────
    auto *kpiRow = new QHBoxLayout;
    kpiRow->setSpacing(12);
    kpiRow->addWidget(makeKpiCard(QStringLiteral("🏢"), QStringLiteral("Fournisseurs"),        m_kpiTotal));
    kpiRow->addWidget(makeKpiCard(QStringLiteral("📦"), QStringLiteral("Équipements fournis"), m_kpiEquip));
    kpiRow->addWidget(makeKpiCard(QStringLiteral("🗑"), QStringLiteral("Sans équipement"),     m_kpiLibres));
    root->addLayout(kpiRow);

    // ── Corps : tableau | détail ────────────────────────────────
    auto *body = new QHBoxLayout;
    body->setSpacing(12);

    // CENTER : tableau + actions
    auto *centerCard = new QFrame;
    centerCard->setObjectName(QStringLiteral("card"));
    auto *centerV = new QVBoxLayout(centerCard);
    centerV->setContentsMargins(14, 12, 14, 12);
    centerV->setSpacing(10);

    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("🔍  Rechercher par nom, contact, e-mail, adresse…"));
    centerV->addWidget(m_search);

    m_model = new QStandardItemModel(0, COL_COUNT, this);
    m_model->setHorizontalHeaderLabels({QStringLiteral("Fournisseur"), QStringLiteral("Contact"),
                                        QStringLiteral("Téléphone"),   QStringLiteral("E-mail"),
                                        QStringLiteral("Adresse"),     QStringLiteral("Équipements")});
    m_model->setSortRole(SORT_ROLE);

    m_table = new QTableView;
    m_table->setModel(m_model);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSortingEnabled(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(COL_NOM,     QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(COL_CONTACT, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_TEL,     QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_EMAIL,   QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_ADRESSE, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(COL_EQUIP,   QHeaderView::ResizeToContents);
    m_table->setMinimumHeight(300);
    m_table->sortByColumn(COL_NOM, Qt::AscendingOrder);
    centerV->addWidget(m_table, 1);

    auto *actRow = new QHBoxLayout;
    actRow->setSpacing(8);
    auto *btnAdd = new QPushButton(QStringLiteral("➕  Nouveau fournisseur"));
    btnAdd->setObjectName(QStringLiteral("primary"));
    actRow->addWidget(btnAdd);
    actRow->addStretch(1);

    m_btnEdit = new QPushButton(QStringLiteral("✏  Modifier"));
    m_btnEdit->setEnabled(false);
    actRow->addWidget(m_btnEdit);

    m_btnDelete = new QPushButton(QStringLiteral("🗑  Supprimer"));
    m_btnDelete->setObjectName(QStringLiteral("danger"));
    m_btnDelete->setEnabled(false);
    actRow->addWidget(m_btnDelete);
    centerV->addLayout(actRow);

    body->addWidget(centerCard, 1);

    // RIGHT : détail
    QVBoxLayout *detailLayout = nullptr;
    auto *detailCard = makeCard(detailLayout);
    detailCard->setFixedWidth(300);
    auto *detailHdr = new QLabel(QStringLiteral("Détail"));
    detailHdr->setObjectName(QStringLiteral("cardTitle"));
    detailLayout->addWidget(detailHdr);
    detailLayout->addWidget(makeSeparator());

    m_detailTitle = new QLabel(QStringLiteral("—"));
    m_detailTitle->setWordWrap(true);
    m_detailTitle->setStyleSheet(QStringLiteral("font-weight: 600; color: #e6f1f5;"));
    detailLayout->addWidget(m_detailTitle);

    m_detailBody = new QLabel;
    m_detailBody->setWordWrap(true);
    m_detailBody->setObjectName(QStringLiteral("muted"));
    m_detailBody->setAlignment(Qt::AlignTop);
    m_detailBody->setTextFormat(Qt::RichText);
    detailLayout->addWidget(m_detailBody);
    detailLayout->addStretch(1);

    body->addWidget(detailCard);
    root->addLayout(body, 1);

    // ── Connexions ──────────────────────────────────────────────
    Fournisseur::subscribe([this]{ refresh(); });
    Equipment::subscribe([this]{ refresh(); });     // le nombre d'équipements change avec la liste d'équipements
    connect(m_search, &QLineEdit::textChanged, this, &SmartSupply::applyFilters);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this, &SmartSupply::updateDetail);
    connect(btnAdd,      &QPushButton::clicked, this, &SmartSupply::onAdd);
    connect(m_btnEdit,   &QPushButton::clicked, this, &SmartSupply::onEdit);
    connect(m_btnDelete, &QPushButton::clicked, this, &SmartSupply::onDelete);
    connect(m_table, &QTableView::doubleClicked, this, [this](const QModelIndex &) { onEdit(); });

    refresh();
}

void SmartSupply::showEvent(QShowEvent *e)
{
    QWidget::showEvent(e);
    // Relit Oracle à chaque fois qu'on ouvre l'onglet : on voit aussi les lignes
    // ajoutées depuis SQL Developer (à condition qu'elles soient COMMITées).
    Fournisseur::reload();
    Equipment::reload();
    refresh();
}

// ---------------------------------------------------------------
void SmartSupply::refresh()
{
    const QList<Fournisseur> all = Fournisseur::all();

    // Bandeau d'erreur
    if (Fournisseur::lastError().isEmpty()) {
        m_errBanner->hide();
    } else {
        m_errBanner->setText(QStringLiteral("⚠  Lecture des fournisseurs impossible :\n") + Fournisseur::lastError());
        m_errBanner->show();
    }

    // KPIs
    int sansEquip = 0;
    for (const Fournisseur &f : all)
        if (nbEquipements(f.id) == 0) ++sansEquip;
    m_kpiTotal->setText(QString::number(all.size()));
    m_kpiEquip->setText(QString::number(Equipment::all().size()));
    m_kpiLibres->setText(QString::number(sansEquip));

    applyFilters();
}

void SmartSupply::applyFilters()
{
    const QString search = m_search->text().trimmed().toLower();

    const int prevId = currentId();
    m_model->removeRows(0, m_model->rowCount());

    for (const Fournisseur &f : Fournisseur::all()) {
        if (!search.isEmpty()
            && !f.nom.toLower().contains(search)
            && !f.contact.toLower().contains(search)
            && !f.email.toLower().contains(search)
            && !f.adresse.toLower().contains(search))
            continue;

        auto makeItem = [&](const QString &txt, const QVariant &sortKey) {
            auto *it = new QStandardItem(txt);
            it->setData(f.id, Qt::UserRole);
            it->setData(sortKey, SORT_ROLE);
            it->setEditable(false);
            return it;
        };
        const int nb = nbEquipements(f.id);
        m_model->appendRow({makeItem(f.nom,       f.nom.toLower()),
                            makeItem(f.contact,   f.contact.toLower()),
                            makeItem(f.telephone, f.telephone),
                            makeItem(f.email,     f.email.toLower()),
                            makeItem(f.adresse,   f.adresse.toLower()),
                            makeItem(QString::number(nb), nb)});
    }

    // QStandardItemModel ne se retrie pas tout seul après appendRow
    m_model->sort(m_table->horizontalHeader()->sortIndicatorSection(),
                  m_table->horizontalHeader()->sortIndicatorOrder());

    if (prevId >= 0) selectById(prevId);
    updateDetail();
}

void SmartSupply::updateDetail()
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

    const auto opt = Fournisseur::find(id);
    if (!opt) return;
    const Fournisseur &f = *opt;

    m_detailTitle->setText(f.nom);

    auto val = [](const QString &s) { return s.isEmpty() ? QStringLiteral("—") : esc(s); };
    auto ligne = [](const QString &label, const QString &html) {
        return QStringLiteral("<b>") + label + QStringLiteral(" :</b> ") + html + QStringLiteral("<br>");
    };

    QString body;
    body += ligne(QStringLiteral("Contact"),   val(f.contact));
    body += ligne(QStringLiteral("Tél."),      val(f.telephone));
    body += ligne(QStringLiteral("E-mail"),    val(f.email));
    body += ligne(QStringLiteral("Adresse"),   val(f.adresse));

    // Équipements fournis par ce fournisseur
    QString liste;
    int nb = 0;
    for (const Equipment &e : Equipment::all()) {
        if (e.idFournisseur != id) continue;
        ++nb;
        liste += QStringLiteral("• ") + esc(e.nom) + QStringLiteral(" (") + esc(e.code) + QStringLiteral(")<br>");
    }
    body += QStringLiteral("<br><b>Équipements fournis (%1) :</b><br>").arg(nb)
            + (liste.isEmpty() ? QStringLiteral("—") : liste);
    m_detailBody->setText(body);
}

// ---------------------------------------------------------------
void SmartSupply::onAdd()
{
    FournisseurDialog dlg(Fournisseur{}, this);
    if (dlg.exec() != QDialog::Accepted) return;

    const int newId = Fournisseur::add(dlg.result());
    if (newId < 0) {
        QMessageBox::critical(this, QStringLiteral("Enregistrement impossible"), Fournisseur::lastError());
        return;
    }
    selectById(newId);
}

void SmartSupply::onEdit()
{
    const int id = currentId();
    if (id < 0) return;
    const auto opt = Fournisseur::find(id);
    if (!opt) return;

    FournisseurDialog dlg(*opt, this);
    if (dlg.exec() != QDialog::Accepted) return;

    if (!Fournisseur::update(dlg.result())) {
        QMessageBox::critical(this, QStringLiteral("Enregistrement impossible"), Fournisseur::lastError());
        return;
    }
    selectById(id);
}

void SmartSupply::onDelete()
{
    const int id = currentId();
    if (id < 0) return;
    const auto opt = Fournisseur::find(id);
    if (!opt) return;

    const int ret = QMessageBox::warning(
        this,
        QStringLiteral("Supprimer le fournisseur"),
        QStringLiteral("Supprimer « %1 » ?\nCette action est irréversible.").arg(opt->nom),
        QMessageBox::Yes | QMessageBox::Cancel,
        QMessageBox::Cancel);
    if (ret != QMessageBox::Yes) return;

    QString err;
    if (!Fournisseur::remove(id, &err))
        QMessageBox::critical(this, QStringLiteral("Suppression impossible"), err);
}

// ---------------------------------------------------------------
int SmartSupply::currentId() const
{
    const QModelIndexList sel = m_table->selectionModel()->selectedRows();
    if (sel.isEmpty()) return -1;
    return sel.first().data(Qt::UserRole).toInt();
}

void SmartSupply::selectById(int id)
{
    for (int row = 0; row < m_model->rowCount(); ++row) {
        if (m_model->item(row, 0)->data(Qt::UserRole).toInt() == id) {
            m_table->selectRow(row);
            m_table->scrollTo(m_model->index(row, 0));
            return;
        }
    }
}
