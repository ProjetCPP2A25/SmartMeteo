#include "zone.h"
#include "inputfilters.h"
#include <algorithm>
#include <cmath>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include "theme.h"
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include "uihelpers.h"
#include <QBarCategoryAxis>
#include <QBarSet>
#include <QChart>
#include <QChartView>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLegend>
#include <QPieSeries>
#include <QPieSlice>
#include <QStackedBarSeries>
#include <QTableWidget>
#include <QValueAxis>
#include <QButtonGroup>
#include <QFrame>
#include <QStackedWidget>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QPageLayout>
#include <QPageSize>
#include <QPdfWriter>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTableView>
#include <QTextDocument>
#include <QStringConverter>
#include <QTextStream>
#include <QTimer>

// ============================================================
//  zone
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
        return QStringLiteral("Ce code de zone existe déjà : le code doit être unique.");
    if (has("ORA-02292", "2292"))
        return QStringLiteral("Des données (stations, interventions...) dépendent de cette zone.");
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

// Execute une requete deja preparee/liee ; en cas d'echec, remplit "erreur".
bool run(QSqlQuery &q, QString *erreur)
{
    if (q.exec()) return true;
    return fail(erreur, q.lastError());
}

Zone lireZone(const QSqlQuery &q)
{
    Zone z;
    z.id = q.value(0).toInt();
    z.nom = q.value(1).toString();
    z.code = q.value(2).toString();
    z.vulnerabilite = q.value(3).toDouble();
    z.latitude = q.value(4).toDouble();
    z.longitude = q.value(5).toDouble();
    z.statut = q.value(6).toString();
    z.nbStations = q.value(7).toInt();
    return z;
}

} // namespace

// ============================================================
//  CREATE
// ============================================================
bool Zone::ajouter(QString *erreur)
{
    // 1) Nouvelle cle primaire (sequence Oracle)
    QSqlQuery seq;
    seq.prepare(QStringLiteral("SELECT SEQ_ZONE.NEXTVAL FROM DUAL"));
    if (!run(seq, erreur)) return false;
    if (!seq.next()) return fail(erreur, seq.lastError());
    const int nouvelId = seq.value(0).toInt();

    // 2) Insertion (requete preparee)
    QSqlQuery q;
    q.prepare(QStringLiteral("INSERT INTO ZONE (ID_ZONE, NOM, CODE, VULNERABILITE, LATITUDE, LONGITUDE, STATUT, NB_STATIONS) "
                             "VALUES (:id, :nom, :code, :vuln, :lat, :lon, :statut, :nbst)"));
    q.bindValue(QStringLiteral(":id"), nouvelId);
    q.bindValue(QStringLiteral(":nom"), nom);
    q.bindValue(QStringLiteral(":code"), code);
    q.bindValue(QStringLiteral(":vuln"), vulnerabilite);
    q.bindValue(QStringLiteral(":lat"), latitude);
    q.bindValue(QStringLiteral(":lon"), longitude);
    q.bindValue(QStringLiteral(":statut"), statut);
    q.bindValue(QStringLiteral(":nbst"), nbStations);
    if (!run(q, erreur)) return false;

    id = nouvelId;
    return true;
}

// ============================================================
//  READ
// ============================================================
QList<Zone> Zone::afficher(QString *erreur)
{
    QList<Zone> out;
    QSqlQuery q;
    q.prepare(QStringLiteral("SELECT ID_ZONE, NOM, CODE, VULNERABILITE, LATITUDE, LONGITUDE, STATUT, NB_STATIONS "
                             "FROM ZONE ORDER BY ID_ZONE"));
    if (!run(q, erreur)) return out;
    while (q.next()) out << lireZone(q);
    return out;
}

// ============================================================
//  UPDATE
// ============================================================
bool Zone::modifier(QString *erreur) const
{
    // Mise a jour (requete preparee)
    QSqlQuery q;
    q.prepare(QStringLiteral("UPDATE ZONE SET NOM = :nom, CODE = :code, VULNERABILITE = :vuln, "
                             "LATITUDE = :lat, LONGITUDE = :lon, STATUT = :statut, NB_STATIONS = :nbst "
                             "WHERE ID_ZONE = :id"));
    q.bindValue(QStringLiteral(":nom"), nom);
    q.bindValue(QStringLiteral(":code"), code);
    q.bindValue(QStringLiteral(":vuln"), vulnerabilite);
    q.bindValue(QStringLiteral(":lat"), latitude);
    q.bindValue(QStringLiteral(":lon"), longitude);
    q.bindValue(QStringLiteral(":statut"), statut);
    q.bindValue(QStringLiteral(":nbst"), nbStations);
    q.bindValue(QStringLiteral(":id"), id);
    if (!run(q, erreur)) return false;
    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = QStringLiteral("Zone introuvable.");
        return false;
    }
    return true;
}

// ============================================================
//  DELETE
// ============================================================
bool Zone::supprimer(int id, QString *erreur)
{
    QSqlQuery q;
    q.prepare(QStringLiteral("DELETE FROM ZONE WHERE ID_ZONE = :id"));
    q.bindValue(QStringLiteral(":id"), id);
    if (!run(q, erreur)) return false;
    if (q.numRowsAffected() == 0) {
        if (erreur) *erreur = QStringLiteral("Zone introuvable.");
        return false;
    }
    return true;
}

// ============================================================
//  LISTE EN MEMOIRE (ex-ZoneRepository)
// ============================================================
namespace {
QList<Zone>                  s_liste;
QString                      s_derniereErreur;
QList<std::function<void()>> s_abonnes;
void notifier() { for (const auto &cb : s_abonnes) cb(); }
}

QList<Zone> Zone::all()       { return s_liste; }
QString     Zone::lastError() { return s_derniereErreur; }
void Zone::subscribe(std::function<void()> cb) { s_abonnes.append(std::move(cb)); }

bool Zone::reload()
{
    QString err;
    const QList<Zone> lue = afficher(&err);
    if (!err.isEmpty()) { s_derniereErreur = err; return false; }
    s_liste = lue;
    s_derniereErreur.clear();
    return true;
}

std::optional<Zone> Zone::find(int id)
{
    for (const Zone &z : s_liste)
        if (z.id == id) return z;
    return std::nullopt;
}

int Zone::add(Zone z)
{
    if (!z.ajouter(&s_derniereErreur)) return -1;
    reload();
    notifier();
    return z.id;
}

bool Zone::update(const Zone &z)
{
    if (!z.modifier(&s_derniereErreur)) return false;
    reload();
    notifier();
    return true;
}

bool Zone::remove(int id, QString *erreur)
{
    if (const auto z = find(id); z && z->nbStations > 0) {
        s_derniereErreur = QStringLiteral("Cette zone possède %1 station(s) rattachée(s) : elle ne peut pas être supprimée.")
                               .arg(z->nbStations);
        if (erreur) *erreur = s_derniereErreur;
        return false;
    }
    if (!supprimer(id, &s_derniereErreur)) {
        if (erreur) *erreur = s_derniereErreur;
        return false;
    }
    reload();
    notifier();
    return true;
}

// ============================================================
//  METIERS AVANCES (ex-ZoneService) : aucune dependance a l'UI
// ============================================================
namespace { double round1(double v) { return std::round(v * 10.0) / 10.0; } }

// ---------- Metier 1 ----------
double Zone::scoreVulnerabilite(double inondation, double densite, double incidents)
{
    // Poids configurables : 50 % inondation, 30 % densite, 20 % incidents
    const double s = 0.5 * inondation + 0.3 * densite + 0.2 * incidents;
    return round1(std::clamp(s, 0.0, 100.0));
}

QString Zone::niveau(double v)
{
    if (v >= 70.0) return QStringLiteral("Élevé");
    if (v >= 40.0) return QStringLiteral("Moyen");
    return QStringLiteral("Faible");
}

// ---------- Metier 2 ----------
double Zone::scorePriorite(const Zone &z)
{
    const double activite = std::min(100.0, z.interventionsActives * 25.0);
    return round1(0.7 * z.vulnerabilite + 0.3 * activite);
}

QList<Zone> Zone::classementPriorite(QList<Zone> zones)
{
    std::sort(zones.begin(), zones.end(), [](const Zone &a, const Zone &b) {
        return scorePriorite(a) > scorePriorite(b);
    });
    return zones;
}

// ---------- Metier 3 ----------
int Zone::stationsAttendues(const Zone &z)
{
    if (z.vulnerabilite >= 70.0) return 3;
    if (z.vulnerabilite >= 40.0) return 2;
    return 1;
}

bool Zone::sousCouverture(const Zone &z)
{
    return z.statut == QLatin1String("Active") && z.nbStations < stationsAttendues(z);
}

double Zone::couvertureReseau(const QList<Zone> &zones)
{
    int attendues = 0, couvertes = 0;
    for (const Zone &z : zones) {
        if (z.statut != QLatin1String("Active")) continue;
        const int a = stationsAttendues(z);
        attendues += a;
        couvertes += std::min(z.nbStations, a);
    }
    return attendues == 0 ? 0.0 : round1(100.0 * couvertes / attendues);
}

// ---------- Metier 4 ----------
bool Zone::coordonneesValides(const Zone &z)
{
    return z.latitude >= -90.0 && z.latitude <= 90.0
        && z.longitude >= -180.0 && z.longitude <= 180.0;
}

QStringList Zone::controleGeographique(const Zone &z)
{
    QStringList anomalies;
    if (!coordonneesValides(z)) {
        anomalies << QStringLiteral("Coordonnées hors de la plage géographique valide.");
        return anomalies;
    }
    if (z.latitude == 0.0 && z.longitude == 0.0)
        anomalies << QStringLiteral("Coordonnées (0, 0) : probablement non renseignées.");
    else if (z.latitude < 30.2 || z.latitude > 37.6 || z.longitude < 7.5 || z.longitude > 11.6)
        anomalies << QStringLiteral("Coordonnées en dehors de la Tunisie : à vérifier.");
    return anomalies;
}

// ---------- Validations CRUD ----------
QStringList Zone::valider(const Zone &z, const QList<Zone> &existantes)
{
    QStringList erreurs;
    if (z.nom.trimmed().isEmpty())
        erreurs << QStringLiteral("Le nom de la zone est obligatoire.");
    else if (!InputFilters::nomValide(z.nom))
        erreurs << QStringLiteral("Le nom de la zone ") + InputFilters::NOM_MESSAGE;
    if (z.code.trimmed().isEmpty())
        erreurs << QStringLiteral("Le code de la zone est obligatoire.");
    else {
        for (const Zone &e : existantes) {
            if (e.id != z.id && e.code.compare(z.code, Qt::CaseInsensitive) == 0) {
                erreurs << QStringLiteral("Ce code existe déjà (%1) : le code doit être unique.").arg(e.nom);
                break;
            }
        }
    }
    if (z.vulnerabilite < 0.0 || z.vulnerabilite > 100.0)
        erreurs << QStringLiteral("La vulnérabilité doit être comprise entre 0 et 100.");
    if (!coordonneesValides(z))
        erreurs << QStringLiteral("Les coordonnées doivent respecter une plage géographique valide.");
    if (z.statut != QLatin1String("Active") && z.statut != QLatin1String("Inactive"))
        erreurs << QStringLiteral("Le statut doit être Active ou Inactive.");
    return erreurs;
}

// ============================================================
//  zonespage
// ============================================================
// ============================================================
//  mapwidget
// ============================================================
MapWidget::MapWidget(QWidget *parent) : QWidget(parent)
{
    setMinimumSize(320, 220);
    setCursor(Qt::PointingHandCursor);
}

void MapWidget::setZones(const QList<Zone> &zones) { m_zones = zones; update(); }
void MapWidget::setSelected(int idZone)            { m_selected = idZone; update(); }

QPointF MapWidget::project(const Zone &z) const
{
    double minLat = 1e9, maxLat = -1e9, minLon = 1e9, maxLon = -1e9;
    for (const Zone &o : m_zones) {
        minLat = std::min(minLat, o.latitude);  maxLat = std::max(maxLat, o.latitude);
        minLon = std::min(minLon, o.longitude); maxLon = std::max(maxLon, o.longitude);
    }
    double dLat = std::max(maxLat - minLat, 0.2);
    double dLon = std::max(maxLon - minLon, 0.2);
    minLat -= dLat * 0.15; maxLat += dLat * 0.15; dLat = maxLat - minLat;
    minLon -= dLon * 0.15; maxLon += dLon * 0.15; dLon = maxLon - minLon;

    const QRectF area = QRectF(rect()).adjusted(28, 34, -86, -34);
    const double x = area.left()   + (z.longitude - minLon) / dLon * area.width();
    const double y = area.bottom() - (z.latitude  - minLat) / dLat * area.height();
    return QPointF(x, y);
}

void MapWidget::paintEvent(QPaintEvent *)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF r = QRectF(rect()).adjusted(1, 1, -1, -1);
    QPainterPath clip;
    clip.addRoundedRect(r, 12, 12);
    p.setClipPath(clip);

    QLinearGradient g(r.topLeft(), r.bottomRight());
    g.setColorAt(0, QColor(12, 44, 60));
    g.setColorAt(1, QColor(6, 22, 32));
    p.fillPath(clip, g);

    // grille
    p.setPen(QPen(QColor(255, 255, 255, 16), 1));
    for (int x = 0; x < width(); x += 36)  p.drawLine(x, 0, x, height());
    for (int y = 0; y < height(); y += 36) p.drawLine(0, y, width(), y);

    // marqueurs
    for (const Zone &z : m_zones) {
        const QPointF pt = project(z);
        const QColor c = Theme::levelColor(Zone::niveau(z.vulnerabilite));
        const bool inactive = z.statut != QLatin1String("Active");

        p.setPen(Qt::NoPen);
        p.setBrush(QColor(c.red(), c.green(), c.blue(), inactive ? 25 : 55));
        p.drawEllipse(pt, 17, 17);
        p.setBrush(inactive ? QColor(110, 130, 140) : c);
        p.drawEllipse(pt, 8, 8);

        if (z.id == m_selected) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(Qt::white, 2));
            p.drawEllipse(pt, 14, 14);
        }
        p.setPen(Theme::textColor());
        p.drawText(QPointF(pt.x() + 15, pt.y() + 4), z.nom);
    }

    // titre + legende
    p.setPen(Theme::mutedColor());
    p.drawText(QPointF(14, 22), QStringLiteral("Carte des zones"));
    const QStringList levels = {QStringLiteral("Faible"), QStringLiteral("Moyen"), QStringLiteral("Élevé")};
    int lx = 14;
    for (const QString &l : levels) {
        p.setPen(Qt::NoPen);
        p.setBrush(Theme::levelColor(l));
        p.drawEllipse(QPointF(lx + 5, height() - 16), 5, 5);
        p.setPen(Theme::mutedColor());
        p.drawText(QPointF(lx + 15, height() - 12), l);
        lx += 80;
    }

    p.setClipping(false);
    p.setBrush(Qt::NoBrush);
    p.setPen(QPen(QColor(0x17, 0x47, 0x5a), 1));
    p.drawRoundedRect(r, 12, 12);
}

void MapWidget::mousePressEvent(QMouseEvent *e)
{
    int best = -1;
    double bestDist = 20.0;   // rayon de clic en pixels
    for (const Zone &z : m_zones) {
        const QPointF d = project(z) - e->position();
        const double dist = std::hypot(d.x(), d.y());
        if (dist < bestDist) { bestDist = dist; best = z.id; }
    }
    if (best != -1) emit zoneClicked(best);
}

// ============================================================
//  zonedialog
// ============================================================
ZoneDialog::ZoneDialog(const QList<Zone> &existantes, const Zone *zone, QWidget *parent)
    : QDialog(parent), m_existantes(existantes)
{
    if (zone) m_zone = *zone;
    setWindowTitle(zone ? QStringLiteral("Modifier la zone") : QStringLiteral("Nouvelle zone"));
    setMinimumWidth(480);

    m_nom = new QLineEdit(m_zone.nom);
    InputFilters::appliquerFiltreNom(m_nom);
    m_code = new QLineEdit(m_zone.code);
    m_code->setPlaceholderText(QStringLiteral("ex : ZN-07"));

    m_lat = new QDoubleSpinBox; m_lat->setRange(-90, 90);   m_lat->setDecimals(5); m_lat->setValue(m_zone.latitude);
    m_lon = new QDoubleSpinBox; m_lon->setRange(-180, 180); m_lon->setDecimals(5); m_lon->setValue(m_zone.longitude);

    m_statut = new QComboBox;
    m_statut->addItems({QStringLiteral("Active"), QStringLiteral("Inactive")});
    m_statut->setCurrentText(m_zone.statut);

    m_nbStations = new QSpinBox; m_nbStations->setRange(0, 9999); m_nbStations->setValue(m_zone.nbStations);
    m_vuln = new QDoubleSpinBox; m_vuln->setRange(0, 100); m_vuln->setDecimals(1); m_vuln->setValue(m_zone.vulnerabilite);
    m_niveauLabel = new QLabel;

    auto *form = new QFormLayout;
    form->setSpacing(10);
    form->addRow(QStringLiteral("Nom *"), m_nom);
    form->addRow(QStringLiteral("Code *"), m_code);
    form->addRow(QStringLiteral("Latitude"), m_lat);
    form->addRow(QStringLiteral("Longitude"), m_lon);
    form->addRow(QStringLiteral("Statut"), m_statut);
    form->addRow(QStringLiteral("Nombre de stations"), m_nbStations);
    form->addRow(QStringLiteral("Vulnérabilité (0-100)"), m_vuln);
    form->addRow(QString(), m_niveauLabel);

    // --- Calculateur de score (metier 1) ---
    auto *box = new QGroupBox(QStringLiteral("Calculateur de score de vulnérabilité"));
    auto *bf = new QFormLayout(box);
    m_inond = new QSpinBox; m_inond->setRange(0, 100); m_inond->setValue(50);
    m_dens  = new QSpinBox; m_dens->setRange(0, 100);  m_dens->setValue(50);
    m_incid = new QSpinBox; m_incid->setRange(0, 100); m_incid->setValue(50);
    auto *calc = new QPushButton(QStringLiteral("Calculer le score"));
    bf->addRow(QStringLiteral("Exposition aux inondations (50 %)"), m_inond);
    bf->addRow(QStringLiteral("Densité de population (30 %)"), m_dens);
    bf->addRow(QStringLiteral("Historique d'incidents (20 %)"), m_incid);
    bf->addRow(QString(), calc);

    m_error = new QLabel;
    m_error->setStyleSheet("color:#ff8a8b;");
    m_error->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    buttons->button(QDialogButtonBox::Ok)->setText(QStringLiteral("Enregistrer"));
    buttons->button(QDialogButtonBox::Ok)->setObjectName("primary");
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Annuler"));

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(20, 20, 20, 20);
    root->setSpacing(14);
    root->addLayout(form);
    root->addWidget(box);
    root->addWidget(m_error);
    root->addWidget(buttons);

    connect(calc, &QPushButton::clicked, this, &ZoneDialog::calculerScore);
    connect(m_vuln, &QDoubleSpinBox::valueChanged, this, &ZoneDialog::updateNiveau);
    connect(buttons, &QDialogButtonBox::accepted, this, &ZoneDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateNiveau();
}

void ZoneDialog::updateNiveau()
{
    const QString n = Zone::niveau(m_vuln->value());
    m_niveauLabel->setText(QStringLiteral("Niveau : <b style='color:%1'>%2</b>")
                               .arg(Theme::levelColor(n).name(), n));
}

void ZoneDialog::calculerScore()
{
    m_vuln->setValue(Zone::scoreVulnerabilite(m_inond->value(), m_dens->value(), m_incid->value()));
}

void ZoneDialog::accept()
{
    Zone z = m_zone;   // garde id, nbStations, interventionsActives
    z.nom = m_nom->text().trimmed();
    z.code = m_code->text().trimmed().toUpper();
    z.latitude = m_lat->value();
    z.longitude = m_lon->value();
    z.statut = m_statut->currentText();
    z.nbStations = m_nbStations->value();
    z.vulnerabilite = m_vuln->value();

    const QStringList erreurs = Zone::valider(z, m_existantes);
    if (!erreurs.isEmpty()) {
        m_error->setText(QStringLiteral("• ") + erreurs.join(QStringLiteral("\n• ")));
        return;
    }

    // Metier 4 : anomalies geographiques -> avertissement, l'utilisateur decide
    const QStringList anomalies = Zone::controleGeographique(z);
    if (!anomalies.isEmpty()) {
        const auto rep = QMessageBox::question(this, QStringLiteral("Anomalie géographique"),
            anomalies.join('\n') + QStringLiteral("\n\nEnregistrer quand même ?"));
        if (rep != QMessageBox::Yes) return;
    }

    m_zone = z;
    QDialog::accept();
}

// ============================================================
//  zonedetailsdialog
// ============================================================
ZoneDetailsDialog::ZoneDetailsDialog(const Zone &z,
                                     int rang, int nbZones, QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("Détails de la zone — %1").arg(z.nom));
    resize(560, 480);

    const QString niv = Zone::niveau(z.vulnerabilite);
    const QString nivHtml = QStringLiteral("<b style='color:%1'>%2</b>").arg(Theme::levelColor(niv).name(), niv);
    const bool sous = Zone::sousCouverture(z);
    const QString couvHtml = sous
        ? QStringLiteral("<b style='color:%1'>Insuffisante</b>").arg(Theme::levelColor("Insuffisante").name())
        : QStringLiteral("<b style='color:%1'>Suffisante</b>").arg(Theme::levelColor("OK").name());

    auto *title = new QLabel(z.nom);
    title->setObjectName("title");
    auto *sub = new QLabel(QStringLiteral("Code %1  •  %2").arg(z.code, z.statut));
    sub->setObjectName("muted");

    auto row = [](const QString &k, const QString &v) {
        return QStringLiteral("<tr><td style='color:#8fb3c2; padding-right:18px; padding-bottom:6px'>%1</td>"
                              "<td style='padding-bottom:6px'>%2</td></tr>").arg(k, v);
    };
    QString html = QStringLiteral("<table>");
    html += row("Vulnérabilité", QStringLiteral("%1 / 100  (%2)").arg(z.vulnerabilite).arg(nivHtml));
    html += row("Coordonnées", QStringLiteral("%1 ; %2").arg(z.latitude, 0, 'f', 5).arg(z.longitude, 0, 'f', 5));
    html += row("Stations", QStringLiteral("%1 présente(s) / %2 attendue(s) — %3")
                                .arg(z.nbStations).arg(Zone::stationsAttendues(z)).arg(couvHtml));
    html += row("Interventions actives", QString::number(z.interventionsActives));
    html += row("Score de priorité", QStringLiteral("%1  (rang %2 sur %3)")
                                         .arg(Zone::scorePriorite(z)).arg(rang).arg(nbZones));
    const QStringList anomalies = Zone::controleGeographique(z);
    html += row("Cohérence géographique", anomalies.isEmpty()
                    ? QStringLiteral("<span style='color:#3fc98f'>Aucune anomalie</span>")
                    : QStringLiteral("<span style='color:#e49740'>%1</span>").arg(anomalies.join("<br>")));
    html += QStringLiteral("</table>");

    auto *info = new QLabel(html);
    info->setTextFormat(Qt::RichText);
    info->setWordWrap(true);

    auto *close = new QPushButton(QStringLiteral("Fermer"));
    connect(close, &QPushButton::clicked, this, &QDialog::accept);

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(22, 20, 22, 20);
    root->setSpacing(12);
    root->addWidget(title);
    root->addWidget(sub);
    root->addWidget(info);
    root->addStretch(1);
    root->addWidget(close, 0, Qt::AlignRight);
}

// ============================================================
//  coveragepage
// ============================================================
namespace {

QTableWidget *makeTable(const QStringList &headers)
{
    auto *t = new QTableWidget(0, headers.size());
    t->setHorizontalHeaderLabels(headers);
    t->verticalHeader()->hide();
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionMode(QAbstractItemView::NoSelection);
    t->setAlternatingRowColors(true);
    t->setShowGrid(false);
    t->verticalHeader()->setDefaultSectionSize(34);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    return t;
}

// Enleve les anciennes series/axes avant de reconstruire un graphique
void clearChart(QChart *chart)
{
    chart->removeAllSeries();
    const auto axes = chart->axes();
    for (QAbstractAxis *a : axes) {
        chart->removeAxis(a);
        delete a;
    }
}

QChartView *makeChartView(const QString &title)
{
    auto *chart = new QChart;
    chart->setTitle(title);
    chart->setTitleBrush(QBrush(Theme::textColor()));
    chart->setBackgroundVisible(false);
    chart->legend()->setLabelColor(Theme::textColor());
    chart->legend()->setAlignment(Qt::AlignBottom);
    auto *view = new QChartView(chart);
    view->setRenderHint(QPainter::Antialiasing);
    view->setBackgroundBrush(Qt::transparent);
    view->setStyleSheet("background: transparent; border: none;");
    return view;
}

QTableWidgetItem *coloredItem(const QString &text, const QColor &color)
{
    auto *it = new QTableWidgetItem(text);
    it->setForeground(color);
    return it;
}

} // namespace

CoveragePage::CoveragePage(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // ---- Indicateurs ----
    auto *kpis = new QHBoxLayout;
    kpis->setSpacing(14);
    kpis->addWidget(makeKpiCard(QStringLiteral("📶"), QStringLiteral("Couverture réseau"), m_kpiCouverture));
    kpis->addWidget(makeKpiCard(QStringLiteral("⚠"), QStringLiteral("Zones sous-couvertes"), m_kpiSous));
    kpis->addWidget(makeKpiCard(QStringLiteral("🎯"), QStringLiteral("Zone prioritaire n°1"), m_kpiTop));
    root->addLayout(kpis);

    // ---- Grille 2 x 2 ----
    auto *grid = new QGridLayout;
    grid->setSpacing(14);

    QVBoxLayout *l1 = nullptr;
    QFrame *c1 = makeCard(l1);
    auto *t1 = new QLabel(QStringLiteral("Couverture par zone (stations présentes / attendues)"));
    t1->setObjectName("cardTitle");
    m_coverageTable = makeTable({QStringLiteral("Zone"), QStringLiteral("Stations"),
                                 QStringLiteral("Attendues"), QStringLiteral("État")});
    l1->addWidget(t1);
    l1->addWidget(m_coverageTable, 1);

    QVBoxLayout *l2 = nullptr;
    QFrame *c2 = makeCard(l2);
    auto *t2 = new QLabel(QStringLiteral("Priorité territoriale (classement)"));
    t2->setObjectName("cardTitle");
    m_rankTable = makeTable({QStringLiteral("Rang"), QStringLiteral("Zone"),
                             QStringLiteral("Score priorité"), QStringLiteral("Niveau")});
    l2->addWidget(t2);
    l2->addWidget(m_rankTable, 1);

    QVBoxLayout *l3 = nullptr;
    QFrame *c3 = makeCard(l3);
    m_barView = makeChartView(QStringLiteral("Score de vulnérabilité par zone"));
    l3->addWidget(m_barView);

    QVBoxLayout *l4 = nullptr;
    QFrame *c4 = makeCard(l4);
    m_pieView = makeChartView(QStringLiteral("Répartition par niveau"));
    l4->addWidget(m_pieView);

    grid->addWidget(c1, 0, 0);
    grid->addWidget(c2, 0, 1);
    grid->addWidget(c3, 1, 0);
    grid->addWidget(c4, 1, 1);
    grid->setRowStretch(0, 1);
    grid->setRowStretch(1, 1);
    root->addLayout(grid, 1);

    Zone::subscribe([this]{ refresh(); });
    refresh();
}

void CoveragePage::refresh()
{
    const QList<Zone> zones = Zone::all();
    QList<Zone> actives;
    for (const Zone &z : zones)
        if (z.statut == QLatin1String("Active")) actives << z;

    // ---- Tableau couverture (metier 3) ----
    int nbSous = 0;
    m_coverageTable->setRowCount(actives.size());
    for (int i = 0; i < actives.size(); ++i) {
        const Zone &z = actives[i];
        const bool sous = Zone::sousCouverture(z);
        if (sous) ++nbSous;
        m_coverageTable->setItem(i, 0, new QTableWidgetItem(z.nom));
        m_coverageTable->setItem(i, 1, new QTableWidgetItem(QString::number(z.nbStations)));
        m_coverageTable->setItem(i, 2, new QTableWidgetItem(QString::number(Zone::stationsAttendues(z))));
        m_coverageTable->setItem(i, 3, coloredItem(sous ? QStringLiteral("Insuffisante") : QStringLiteral("Suffisante"),
                                                   Theme::levelColor(sous ? QStringLiteral("Insuffisante") : QStringLiteral("OK"))));
    }

    // ---- Classement priorite (metier 2) ----
    const QList<Zone> ranking = Zone::classementPriorite(actives);
    m_rankTable->setRowCount(ranking.size());
    for (int i = 0; i < ranking.size(); ++i) {
        const Zone &z = ranking[i];
        const QString niv = Zone::niveau(z.vulnerabilite);
        m_rankTable->setItem(i, 0, new QTableWidgetItem(QString::number(i + 1)));
        m_rankTable->setItem(i, 1, new QTableWidgetItem(z.nom));
        m_rankTable->setItem(i, 2, new QTableWidgetItem(QString::number(Zone::scorePriorite(z))));
        m_rankTable->setItem(i, 3, coloredItem(niv, Theme::levelColor(niv)));
    }

    // ---- Indicateurs ----
    m_kpiCouverture->setText(QStringLiteral("%1 %").arg(Zone::couvertureReseau(zones)));
    m_kpiSous->setText(QString::number(nbSous));
    m_kpiTop->setText(ranking.isEmpty() ? QStringLiteral("—") : ranking.first().nom);

    rebuildBarChart(actives);
    rebuildPieChart(actives);
}

void CoveragePage::rebuildBarChart(const QList<Zone> &zones)
{
    QChart *chart = m_barView->chart();
    clearChart(chart);

    // 3 series (Faible / Moyen / Eleve) empilees => une barre par zone, coloree selon son niveau
    const QStringList niveaux = {QStringLiteral("Faible"), QStringLiteral("Moyen"), QStringLiteral("Élevé")};
    QList<QBarSet *> sets;
    for (const QString &n : niveaux) {
        auto *s = new QBarSet(n);
        s->setColor(Theme::levelColor(n));
        s->setBorderColor(Qt::transparent);
        sets << s;
    }
    QStringList categories;
    for (const Zone &z : zones) {
        categories << z.nom;
        const QString n = Zone::niveau(z.vulnerabilite);
        for (int i = 0; i < niveaux.size(); ++i) *sets[i] << (niveaux[i] == n ? z.vulnerabilite : 0.0);
    }

    auto *series = new QStackedBarSeries;
    for (QBarSet *s : sets) series->append(s);
    series->setBarWidth(0.6);
    chart->addSeries(series);

    auto *axisX = new QBarCategoryAxis;
    axisX->append(categories);
    axisX->setLabelsColor(Theme::mutedColor());
    axisX->setGridLineVisible(false);
    chart->addAxis(axisX, Qt::AlignBottom);
    series->attachAxis(axisX);

    auto *axisY = new QValueAxis;
    axisY->setRange(0, 100);
    axisY->setLabelFormat("%d");
    axisY->setLabelsColor(Theme::mutedColor());
    axisY->setGridLineColor(QColor(255, 255, 255, 28));
    chart->addAxis(axisY, Qt::AlignLeft);
    series->attachAxis(axisY);
}

void CoveragePage::rebuildPieChart(const QList<Zone> &zones)
{
    QChart *chart = m_pieView->chart();
    clearChart(chart);

    int count[3] = {0, 0, 0};
    const QStringList niveaux = {QStringLiteral("Faible"), QStringLiteral("Moyen"), QStringLiteral("Élevé")};
    for (const Zone &z : zones) {
        const int i = niveaux.indexOf(Zone::niveau(z.vulnerabilite));
        if (i >= 0) ++count[i];
    }

    auto *series = new QPieSeries;
    series->setHoleSize(0.45);
    for (int i = 0; i < 3; ++i) {
        if (count[i] == 0) continue;
        QPieSlice *slice = series->append(QStringLiteral("%1 (%2)").arg(niveaux[i]).arg(count[i]), count[i]);
        slice->setColor(Theme::levelColor(niveaux[i]));
        slice->setBorderColor(QColor(12, 35, 51));
        slice->setLabelVisible(true);
        slice->setLabelColor(Theme::textColor());
    }
    chart->addSeries(series);
}

// ============================================================
//  zonesmodule
// ============================================================
ZonesModule::ZonesModule(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // ---- Bandeau titre (comme la figure 3 du cahier) ----
    auto *banner = new QFrame;
    banner->setObjectName("card");
    auto *h = new QHBoxLayout(banner);
    h->setContentsMargins(18, 12, 18, 12);
    h->setSpacing(14);

    auto *icon = new QLabel(QStringLiteral("📡"));
    icon->setObjectName("kpiIcon");
    icon->setFixedSize(48, 48);
    icon->setAlignment(Qt::AlignCenter);

    auto *titles = new QVBoxLayout;
    titles->setSpacing(0);
    auto *title = new QLabel(QStringLiteral("Stations & Zones"));
    title->setObjectName("title");
    auto *sub = new QLabel(QStringLiteral("Gestion des zones géographiques et des stations météo"));
    sub->setObjectName("muted");
    titles->addWidget(title);
    titles->addWidget(sub);

    auto *tabZones = new QPushButton(QStringLiteral("Zones"));
    auto *tabCov = new QPushButton(QStringLiteral("Analyse couverture"));
    for (auto *b : {tabZones, tabCov}) {
        b->setObjectName("tab");
        b->setCheckable(true);
    }
    tabZones->setChecked(true);
    auto *group = new QButtonGroup(this);
    group->setExclusive(true);
    group->addButton(tabZones, 0);
    group->addButton(tabCov, 1);

    h->addWidget(icon);
    h->addLayout(titles, 1);
    h->addWidget(tabZones);
    h->addWidget(tabCov);
    root->addWidget(banner);

    // ---- Pages ----
    auto *stack = new QStackedWidget;
    stack->addWidget(new ZonesPage);
    stack->addWidget(new CoveragePage);
    root->addWidget(stack, 1);

    connect(group, &QButtonGroup::idClicked, stack, &QStackedWidget::setCurrentIndex);
}

// ============================================================
//  zonespage
// ============================================================
namespace {
enum Col { ColCode, ColNom, ColVuln, ColNiveau, ColStations, ColCouverture, ColStatut, ColCount };
}

// ------------------------------------------------------------
//  Proxy : recherche instantanee + filtres combines (statut, niveau)
//  Le tri se fait en cliquant sur l'en-tete d'une colonne.
// ------------------------------------------------------------
class ZoneFilterProxy : public QSortFilterProxyModel
{
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setCriteria(const QString &text, const QString &statut, const QString &niveau)
    {
        m_text = text; m_statut = statut; m_niveau = niveau;
        invalidateFilter();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex &parent) const override
    {
        const QAbstractItemModel *m = sourceModel();
        auto cell = [&](int c) { return m->index(row, c, parent).data().toString(); };

        if (!m_text.isEmpty()) {
            QStringList all;
            for (int c = 0; c < m->columnCount(); ++c) all << cell(c);
            if (!all.join(' ').contains(m_text, Qt::CaseInsensitive)) return false;
        }
        if (m_statut != QLatin1String("Tous") && cell(ColStatut) != m_statut) return false;
        if (m_niveau != QLatin1String("Tous") && cell(ColNiveau) != m_niveau) return false;
        return true;
    }

private:
    QString m_text, m_statut = QStringLiteral("Tous"), m_niveau = QStringLiteral("Tous");
};

// ------------------------------------------------------------
ZonesPage::ZonesPage(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // ---- 1) Indicateurs ----
    auto *kpis = new QHBoxLayout;
    kpis->setSpacing(14);
    kpis->addWidget(makeKpiCard(QStringLiteral("🗺"), QStringLiteral("Zones"), m_kpiZones));
    kpis->addWidget(makeKpiCard(QStringLiteral("✅"), QStringLiteral("Zones actives"), m_kpiActives));
    kpis->addWidget(makeKpiCard(QStringLiteral("📶"), QStringLiteral("Couverture réseau"), m_kpiCouverture));
    kpis->addWidget(makeKpiCard(QStringLiteral("🕒"), QStringLiteral("Dernière mise à jour"), m_kpiMaj));
    root->addLayout(kpis);

    // ---- 2) Barre d'outils ----
    m_search = new QLineEdit;
    m_search->setPlaceholderText(QStringLiteral("🔍  Rechercher une zone (nom, code, niveau...)"));
    m_search->setClearButtonEnabled(true);
    m_statutBox = new QComboBox;
    m_statutBox->addItems({QStringLiteral("Tous"), QStringLiteral("Active"), QStringLiteral("Inactive")});
    m_niveauBox = new QComboBox;
    m_niveauBox->addItems({QStringLiteral("Tous"), QStringLiteral("Faible"), QStringLiteral("Moyen"), QStringLiteral("Élevé")});
    auto *btnPdf = new QPushButton(QStringLiteral("Exporter PDF"));
    auto *btnCsv = new QPushButton(QStringLiteral("Exporter CSV"));
    auto *btnNew = new QPushButton(QStringLiteral("＋  Nouvelle zone"));
    btnNew->setObjectName("primary");

    auto *bar = new QHBoxLayout;
    bar->setSpacing(10);
    bar->addWidget(m_search, 1);
    bar->addWidget(new QLabel(QStringLiteral("Statut")));
    bar->addWidget(m_statutBox);
    bar->addWidget(new QLabel(QStringLiteral("Niveau")));
    bar->addWidget(m_niveauBox);
    bar->addWidget(btnPdf);
    bar->addWidget(btnCsv);
    bar->addWidget(btnNew);
    root->addLayout(bar);

    // ---- 3) Contenu : tableau (gauche) + carte & detail (droite) ----
    // Tableau
    QVBoxLayout *tl = nullptr;
    QFrame *tableCard = makeCard(tl);
    auto *tTitle = new QLabel(QStringLiteral("Liste des zones"));
    tTitle->setObjectName("cardTitle");
    tl->addWidget(tTitle);

    m_model = new QStandardItemModel(0, ColCount, this);
    m_model->setHorizontalHeaderLabels({QStringLiteral("Code"), QStringLiteral("Zone"),
        QStringLiteral("Vulnérabilité"), QStringLiteral("Niveau"), QStringLiteral("Stations"),
        QStringLiteral("Couverture"), QStringLiteral("Statut")});
    m_proxy = new ZoneFilterProxy(this);
    m_proxy->setSourceModel(m_model);

    m_table = new QTableView;
    m_table->setModel(m_proxy);
    m_table->setSortingEnabled(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->verticalHeader()->setDefaultSectionSize(38);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_table->sortByColumn(ColCode, Qt::AscendingOrder);
    tl->addWidget(m_table, 1);

    // Carte
    m_map = new MapWidget;

    // Panneau de detail
    QVBoxLayout *dl = nullptr;
    QFrame *detailCard = makeCard(dl);
    m_detailTitle = new QLabel;
    m_detailTitle->setObjectName("cardTitle");
    m_detailBody = new QLabel;
    m_detailBody->setTextFormat(Qt::RichText);
    m_detailBody->setWordWrap(true);
    m_detailBody->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    m_btnEdit = new QPushButton(QStringLiteral("Modifier"));
    m_btnDelete = new QPushButton(QStringLiteral("Supprimer"));
    m_btnDelete->setObjectName("danger");
    m_btnDetails = new QPushButton(QStringLiteral("Voir détails"));
    m_btnDetails->setObjectName("primary");
    auto *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_btnEdit);
    btnRow->addWidget(m_btnDelete);
    dl->addWidget(m_detailTitle);
    dl->addWidget(m_detailBody, 1);
    dl->addLayout(btnRow);
    dl->addWidget(m_btnDetails);

    auto *right = new QVBoxLayout;
    right->setSpacing(14);
    right->addWidget(m_map, 3);
    right->addWidget(detailCard, 4);

    auto *content = new QHBoxLayout;
    content->setSpacing(14);
    content->addWidget(tableCard, 3);
    content->addLayout(right, 2);
    root->addLayout(content, 1);

    // ---- Connexions (signaux -> slots) ----
    connect(m_search, &QLineEdit::textChanged, this, &ZonesPage::applyFilters);
    connect(m_statutBox, &QComboBox::currentTextChanged, this, &ZonesPage::applyFilters);
    connect(m_niveauBox, &QComboBox::currentTextChanged, this, &ZonesPage::applyFilters);
    connect(btnNew, &QPushButton::clicked, this, &ZonesPage::onAdd);
    connect(btnPdf, &QPushButton::clicked, this, &ZonesPage::exportPdf);
    connect(btnCsv, &QPushButton::clicked, this, &ZonesPage::exportCsv);
    connect(m_btnEdit, &QPushButton::clicked, this, &ZonesPage::onEdit);
    connect(m_btnDelete, &QPushButton::clicked, this, &ZonesPage::onDelete);
    connect(m_btnDetails, &QPushButton::clicked, this, &ZonesPage::onDetails);
    connect(m_table, &QTableView::doubleClicked, this, &ZonesPage::onEdit);
    connect(m_table->selectionModel(), &QItemSelectionModel::currentRowChanged, this, &ZonesPage::updateDetail);
    connect(m_map, &MapWidget::zoneClicked, this, &ZonesPage::selectZoneById);
    Zone::subscribe([this]{ refresh(); });

    refresh();

    // Echec du chargement (ex. table ZONE absente) : on le dit au lieu d'afficher une liste vide
    if (!Zone::lastError().isEmpty())
        QTimer::singleShot(0, this, [this] {
            QMessageBox::warning(this, QStringLiteral("Chargement des zones impossible"),
                QStringLiteral("%1\n\nVérifiez que le script SQL/zones_oracle.sql a bien été exécuté "
                               "avec l'utilisateur de la source ODBC (meteo).").arg(Zone::lastError()));
        });
}

// ------------------------------------------------------------
void ZonesPage::refresh()
{
    const int keepId = currentZoneId();
    const QList<Zone> zones = Zone::all();

    m_model->removeRows(0, m_model->rowCount());
    for (const Zone &z : zones) {
        const QString niv = Zone::niveau(z.vulnerabilite);
        const bool sous = Zone::sousCouverture(z);

        auto *code = new QStandardItem(z.code);
        code->setData(z.id, Qt::UserRole);            // on garde l'id cache dans la 1ere cellule
        auto *nom = new QStandardItem(z.nom);
        auto *vuln = new QStandardItem;
        vuln->setData(z.vulnerabilite, Qt::DisplayRole);  // nombre => tri numerique
        auto *nivItem = new QStandardItem(niv);
        nivItem->setForeground(Theme::levelColor(niv));
        auto *st = new QStandardItem;
        st->setData(z.nbStations, Qt::DisplayRole);
        auto *cov = new QStandardItem(sous ? QStringLiteral("Insuffisante") : QStringLiteral("OK"));
        cov->setForeground(Theme::levelColor(sous ? QStringLiteral("Insuffisante") : QStringLiteral("OK")));
        auto *statut = new QStandardItem(z.statut);
        statut->setForeground(z.statut == QLatin1String("Active") ? Theme::levelColor("OK") : Theme::mutedColor());

        QList<QStandardItem *> row{code, nom, vuln, nivItem, st, cov, statut};
        for (auto *it : row) it->setEditable(false);
        m_model->appendRow(row);
    }

    m_kpiZones->setText(QString::number(zones.size()));
    int actives = 0;
    for (const Zone &z : zones) if (z.statut == QLatin1String("Active")) ++actives;
    m_kpiActives->setText(QStringLiteral("%1 / %2").arg(actives).arg(zones.size()));
    m_kpiCouverture->setText(QStringLiteral("%1 %").arg(Zone::couvertureReseau(zones)));
    m_kpiMaj->setText(QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"));

    m_map->setZones(zones);
    if (keepId != -1) selectZoneById(keepId);
    updateDetail();
}

void ZonesPage::applyFilters()
{
    m_proxy->setCriteria(m_search->text().trimmed(), m_statutBox->currentText(), m_niveauBox->currentText());
}

int ZonesPage::currentZoneId() const
{
    const QModelIndex idx = m_table->currentIndex();
    if (!idx.isValid()) return -1;
    const QModelIndex src = m_proxy->mapToSource(idx);
    return m_model->item(src.row(), ColCode)->data(Qt::UserRole).toInt();
}

void ZonesPage::selectZoneById(int id)
{
    for (int r = 0; r < m_proxy->rowCount(); ++r) {
        const QModelIndex src = m_proxy->mapToSource(m_proxy->index(r, 0));
        if (m_model->item(src.row(), ColCode)->data(Qt::UserRole).toInt() == id) {
            m_table->setCurrentIndex(m_proxy->index(r, 0));
            m_table->selectRow(r);
            return;
        }
    }
}

void ZonesPage::updateDetail()
{
    const int id = currentZoneId();
    const auto zone = Zone::find(id);
    m_btnEdit->setEnabled(zone.has_value());
    m_btnDelete->setEnabled(zone.has_value());
    m_btnDetails->setEnabled(zone.has_value());
    m_map->setSelected(id);

    if (!zone) {
        m_detailTitle->setText(QStringLiteral("Détail de la zone"));
        m_detailBody->setText(QStringLiteral("<span style='color:#8fb3c2'>Sélectionnez une zone dans le tableau "
                                             "ou sur la carte.</span>"));
        return;
    }
    const Zone &z = *zone;
    const QString niv = Zone::niveau(z.vulnerabilite);
    const bool sous = Zone::sousCouverture(z);
    const QList<Zone> ranking = Zone::classementPriorite(Zone::all());
    int rang = 0;
    for (int i = 0; i < ranking.size(); ++i) if (ranking[i].id == z.id) rang = i + 1;

    auto row = [](const QString &k, const QString &v) {
        return QStringLiteral("<tr><td style='color:#8fb3c2; padding-right:14px; padding-bottom:5px'>%1</td>"
                              "<td style='padding-bottom:5px'>%2</td></tr>").arg(k, v);
    };
    QString html = QStringLiteral("<table>");
    html += row("Code", z.code);
    html += row("Niveau", QStringLiteral("<b style='color:%1'>%2</b> (%3/100)")
                              .arg(Theme::levelColor(niv).name(), niv).arg(z.vulnerabilite));
    html += row("Coordonnées", QStringLiteral("%1 ; %2").arg(z.latitude, 0, 'f', 4).arg(z.longitude, 0, 'f', 4));
    html += row("Stations", QStringLiteral("%1 / %2 attendues — %3").arg(z.nbStations)
                                .arg(Zone::stationsAttendues(z))
                                .arg(sous ? QStringLiteral("<b style='color:#e05a5b'>insuffisante</b>")
                                          : QStringLiteral("<b style='color:#3fc98f'>OK</b>")));
    html += row("Priorité", QStringLiteral("rang %1 / %2").arg(rang).arg(ranking.size()));
    html += row("Statut", z.statut);
    html += QStringLiteral("</table>");

    m_detailTitle->setText(QStringLiteral("Détail de la zone — %1").arg(z.nom));
    m_detailBody->setText(html);
}

// ------------------------------------------------------------
//  CRUD
// ------------------------------------------------------------
void ZonesPage::onAdd()
{
    ZoneDialog dlg(Zone::all(), nullptr, this);
    if (dlg.exec() != QDialog::Accepted) return;

    const int id = Zone::add(dlg.zone());
    if (id < 0) {
        QMessageBox::critical(this, QStringLiteral("Ajout non effectué"), Zone::lastError());
        return;
    }
    selectZoneById(id);   // le tableau est deja rafraichi (signal changed)
    QMessageBox::information(this, QStringLiteral("OK"), QStringLiteral("Ajout effectué."));
}

void ZonesPage::onEdit()
{
    const auto zone = Zone::find(currentZoneId());
    if (!zone) return;
    ZoneDialog dlg(Zone::all(), &*zone, this);
    if (dlg.exec() != QDialog::Accepted) return;

    if (Zone::update(dlg.zone()))
        QMessageBox::information(this, QStringLiteral("OK"), QStringLiteral("Modification effectuée."));
    else
        QMessageBox::critical(this, QStringLiteral("Modification non effectuée"), Zone::lastError());
}

void ZonesPage::onDelete()
{
    const auto zone = Zone::find(currentZoneId());
    if (!zone) return;

    const auto rep = QMessageBox::question(this, QStringLiteral("Confirmer la suppression"),
        QStringLiteral("Supprimer définitivement la zone « %1 » ?").arg(zone->nom));
    if (rep != QMessageBox::Yes) return;

    QString erreur;
    if (Zone::remove(zone->id, &erreur)) {
        QMessageBox::information(this, QStringLiteral("OK"), QStringLiteral("Suppression effectuée."));
        return;
    }

    // Regle du cahier : pas de suppression si des donnees dependent de la zone -> on propose la desactivation
    const auto r2 = QMessageBox::question(this, QStringLiteral("Suppression impossible"),
        erreur + QStringLiteral("\n\nVoulez-vous la désactiver à la place ?"));
    if (r2 != QMessageBox::Yes) return;

    Zone z = *zone;
    z.statut = QStringLiteral("Inactive");
    if (!Zone::update(z))
        QMessageBox::critical(this, QStringLiteral("Modification non effectuée"), Zone::lastError());
}

void ZonesPage::onDetails()
{
    const auto zone = Zone::find(currentZoneId());
    if (!zone) return;
    const QList<Zone> ranking = Zone::classementPriorite(Zone::all());
    int rang = 0;
    for (int i = 0; i < ranking.size(); ++i) if (ranking[i].id == zone->id) rang = i + 1;
    ZoneDetailsDialog dlg(*zone, rang, ranking.size(), this);
    dlg.exec();
}

// ------------------------------------------------------------
//  Export (on exporte ce qui est affiche : filtres et tri pris en compte)
// ------------------------------------------------------------
QList<QStringList> ZonesPage::visibleRows() const
{
    QList<QStringList> rows;
    for (int r = 0; r < m_proxy->rowCount(); ++r) {
        QStringList cells;
        for (int c = 0; c < ColCount; ++c) cells << m_proxy->index(r, c).data().toString();
        rows << cells;
    }
    return rows;
}

void ZonesPage::exportCsv()
{
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exporter en CSV"),
                                                      QStringLiteral("zones.csv"), QStringLiteral("CSV (*.csv)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, QStringLiteral("Export"), QStringLiteral("Impossible d'écrire le fichier."));
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out.setGenerateByteOrderMark(true);   // pour qu'Excel lise bien les accents
    QStringList head;
    for (int c = 0; c < ColCount; ++c) head << m_model->headerData(c, Qt::Horizontal).toString();
    out << head.join(';') << "\n";
    for (const QStringList &r : visibleRows()) out << r.join(';') << "\n";
    QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Fichier CSV généré avec succès."));
}

void ZonesPage::exportPdf()
{
    const QString path = QFileDialog::getSaveFileName(this, QStringLiteral("Exporter en PDF"),
                                                      QStringLiteral("zones.pdf"), QStringLiteral("PDF (*.pdf)"));
    if (path.isEmpty()) return;

    QString html = QStringLiteral("<h2>Smart Weather Management — Liste des zones</h2>"
                                  "<p>Généré le %1</p>"
                                  "<table border='1' cellspacing='0' cellpadding='6' width='100%'><tr>")
                       .arg(QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"));
    for (int c = 0; c < ColCount; ++c)
        html += QStringLiteral("<th bgcolor='#dfeef5'>%1</th>").arg(m_model->headerData(c, Qt::Horizontal).toString());
    html += QStringLiteral("</tr>");
    for (const QStringList &r : visibleRows()) {
        html += QStringLiteral("<tr>");
        for (const QString &cell : r) html += QStringLiteral("<td>%1</td>").arg(cell.toHtmlEscaped());
        html += QStringLiteral("</tr>");
    }
    html += QStringLiteral("</table>");

    QPdfWriter writer(path);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&writer);
    QMessageBox::information(this, QStringLiteral("Export"), QStringLiteral("Fichier PDF généré avec succès."));
}
