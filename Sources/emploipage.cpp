#include <algorithm>
#include "emploipage.h"
#include <QSqlQuery>
#include <QSqlError>
#include <QTextDocument>
#include <QPdfWriter>
#include <QPageSize>
#include <QLocale>
#include "uihelpers.h"
#include <QTableWidget>
#include <QHeaderView>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QLineEdit>
#include <QSqlDatabase>
#include <QMessageBox>
#include <QItemSelectionModel>
#include "mailconfig.h"
#include <QPlainTextEdit>
#include <QFormLayout>
#include <QStandardPaths>
#include <QDesktopServices>
#include <QUrl>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QGuiApplication>
#include <QSslSocket>
#include <QFile>
#include <QDateTime>
#include "inputfilters.h"
#include "theme.h"
#include <QButtonGroup>
#include <QDialog>
#include <QDialogButtonBox>
#include <QPainter>
#include <QStandardItemModel>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QTabWidget>
#include <QChart>
#include <QChartView>
#include <QPieSeries>
#include <QPieSlice>

// ============================================================
//  chargehoraire
// ============================================================
// ====================================================================================
//  Requêtes alignées sur SQL/personnel_oracle.sql et SQL/intervention_oracle.sql.
// ====================================================================================
//  Paramètres positionnels : 1 = fin période, 2 = début période, 3 = fin, 4 = début
static const char *SQL_CHARGE = R"(
SELECT a.ID_AGENT,
       a.NOM || ' ' || a.PRENOM,
       a.ROLE,
       NVL(z.NOM, '-'),
       NVL(a.QUART_TRAVAIL, '-'),
       COUNT(i.ID_INTERVENTION),
       NVL(SUM(GREATEST(0, (LEAST(NVL(i.DATE_FIN, i.DATE_DEBUT + 1), CAST(? AS DATE)) - GREATEST(i.DATE_DEBUT, CAST(? AS DATE))) * 24)), 0),
       a.EMAIL
FROM AGENT a
LEFT JOIN INTERVENTION i ON i.ID_INTERVENTION = a.ID_INTERVENTION
                        AND i.STATUT <> 'Annulée'
                        AND i.DATE_DEBUT < CAST(? AS DATE)
                        AND NVL(i.DATE_FIN, i.DATE_DEBUT + 1) > CAST(? AS DATE)
LEFT JOIN ZONE z ON z.ID_ZONE = i.ID_ZONE
GROUP BY a.ID_AGENT, a.NOM, a.PRENOM, a.ROLE, z.NOM, a.QUART_TRAVAIL, a.EMAIL
ORDER BY 7 DESC, a.NOM
)";

static const char *SQL_SLOTS = R"(
SELECT ID_INTERVENTION, DATE_DEBUT, NVL(DATE_FIN, DATE_DEBUT + 1), TYPE, STATUT
FROM INTERVENTION
WHERE ID_INTERVENTION = (SELECT ID_INTERVENTION FROM AGENT WHERE ID_AGENT = ?)
  AND STATUT <> 'Annulée'
  AND DATE_DEBUT < CAST(? AS DATE) AND NVL(DATE_FIN, DATE_DEBUT + 1) > CAST(? AS DATE)
ORDER BY DATE_DEBUT
)";
// ====================================================================================

ChargePeriod ChargeHoraire::periode(Mode mode)
{
    ChargePeriod p;
    const QDate today = QDate::currentDate();
    QLocale fr(QLocale::French);
    if (mode == SemaineCourante) {
        const QDate lundi = today.addDays(-(today.dayOfWeek() - 1));
        p.debut = QDateTime(lundi, QTime(0, 0));
        p.fin   = QDateTime(lundi.addDays(7), QTime(0, 0));
        p.label = QString("Semaine du %1 au %2").arg(lundi.toString("dd/MM/yyyy"), lundi.addDays(6).toString("dd/MM/yyyy"));
        p.capaciteHeures = HEURES_PAR_SEMAINE;
    } else {
        const QDate d1(today.year(), today.month(), 1);
        p.debut = QDateTime(d1, QTime(0, 0));
        p.fin   = QDateTime(d1.addMonths(1), QTime(0, 0));
        p.label = QString("Mois de %1 %2").arg(fr.monthName(today.month()), QString::number(today.year()));
        p.capaciteHeures = d1.daysInMonth() * HEURES_PAR_SEMAINE / 7.0;
    }
    return p;
}

QVector<ChargeRow> ChargeHoraire::charger(const ChargePeriod &p, QString *error)
{
    QVector<ChargeRow> rows;
    QSqlQuery q;
    q.prepare(SQL_CHARGE);
    q.addBindValue(p.fin);
    q.addBindValue(p.debut);
    q.addBindValue(p.fin);
    q.addBindValue(p.debut);
    if (!q.exec()) {
        if (error) *error = q.lastError().text();
        return rows;
    }
    while (q.next()) {
        ChargeRow r;
        r.id = q.value(0).toInt();
        r.nom = q.value(1).toString();
        r.role = q.value(2).toString();
        r.zone = q.value(3).toString();
        r.quart = q.value(4).toString();
        r.nbInterventions = q.value(5).toInt();
        r.heures = q.value(6).toDouble();
        r.email = q.value(7).toString();
        r.capacite = p.capaciteHeures;
        rows.append(r);
    }
    return rows;
}

QVector<ChargeSlot> ChargeHoraire::interventions(int idAgent, const ChargePeriod &p)
{
    QVector<ChargeSlot> out;
    QSqlQuery q;
    q.prepare(SQL_SLOTS);
    q.addBindValue(idAgent);
    q.addBindValue(p.fin);
    q.addBindValue(p.debut);
    if (!q.exec()) return out;
    while (q.next()) {
        ChargeSlot s;
        s.id = q.value(0).toInt();
        s.debut = q.value(1).toDateTime();
        s.fin = q.value(2).toDateTime();
        s.type = q.value(3).toString();
        s.statut = q.value(4).toString();
        const QDateTime a = qMax(s.debut, p.debut), b = qMin(s.fin, p.fin);
        s.heures = qMax<qint64>(0, a.secsTo(b)) / 3600.0;
        out.append(s);
    }
    return out;
}

bool ChargeHoraire::genererPdf(const ChargeRow &r, const ChargePeriod &p, const QString &path)
{
    const QVector<ChargeSlot> creneaux = interventions(r.id, p);
    const double pct = r.pourcentage();
    const QString couleur = pct > 100 ? "#c0392b" : (pct > 80 ? "#e67e22" : "#16a085");
    const QString niveau  = pct > 100 ? "Surcharge" : (pct > 80 ? "Charge élevée" : "Charge normale");
    auto esc = [](const QString &s) { return s.toHtmlEscaped(); };

    QString rows;
    for (const ChargeSlot &s : creneaux)
        rows += QString("<tr><td>#%1</td><td>%2</td><td>%3</td><td>%4</td><td>%5</td><td align='right'>%6 h</td></tr>")
                    .arg(s.id).arg(esc(s.type), esc(s.statut), s.debut.toString("dd/MM/yyyy HH:mm"),
                              s.fin.toString("dd/MM/yyyy HH:mm"), QString::number(s.heures, 'f', 1));
    if (rows.isEmpty())
        rows = "<tr><td colspan='6' align='center'><i>Aucune intervention planifiée sur cette période</i></td></tr>";

    const QString html = QString(R"(
<h1 style="color:#0b3d4f;">Smart Weather</h1>
<h2 style="color:#16a085;">Emploi du temps et charge horaire</h2>
<p><b>Période :</b> %1<br/><b>Édité le :</b> %2</p>
<table border="0" cellpadding="5" width="100%">
<tr><td width="30%"><b>Agent</b></td><td>%3</td></tr>
<tr><td><b>Rôle</b></td><td>%4</td></tr>
<tr><td><b>Zone affectée</b></td><td>%5</td></tr>
<tr><td><b>Quart de travail</b></td><td>%6</td></tr>
<tr><td><b>Interventions</b></td><td>%7</td></tr>
<tr><td><b>Charge horaire</b></td><td><b style="color:%8;">%9 h / %10 h (%11 %) — %12</b></td></tr>
</table>
<h3 style="color:#0b3d4f;">Détail des interventions</h3>
<table border="1" cellspacing="0" cellpadding="5" width="100%">
<tr bgcolor="#0b3d4f"><th><font color="white">N°</font></th><th><font color="white">Type</font></th>
<th><font color="white">Statut</font></th><th><font color="white">Début</font></th>
<th><font color="white">Fin</font></th><th><font color="white">Durée</font></th></tr>
%13
</table>
<p style="color:#777;font-size:9pt;">Capacité de référence : %14 h par semaine. Une intervention sans date de fin est comptée pour 24 h.</p>
)")
        .arg(esc(p.label), QDateTime::currentDateTime().toString("dd/MM/yyyy HH:mm"),
             esc(r.nom), esc(r.role), esc(r.zone), esc(r.quart))
        .arg(r.nbInterventions)
        .arg(couleur, QString::number(r.heures, 'f', 1), QString::number(r.capacite, 'f', 0),
             QString::number(pct, 'f', 0), niveau, rows)
        .arg(ChargeHoraire::HEURES_PAR_SEMAINE);

    QPdfWriter writer(path);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins(QMarginsF(15, 15, 15, 15), QPageLayout::Millimeter);
    QTextDocument doc;
    doc.setHtml(html);
    doc.print(&writer);
    return true;
}

// ============================================================
//  chargehorairepage
// ============================================================
namespace {
QString colorFor(double pct) { return pct > 100 ? "#e74c3c" : (pct > 80 ? "#f39c12" : "#1abc9c"); }
}

ChargeHorairePage::ChargeHorairePage(QWidget *parent) : QWidget(parent)
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(10);

    // --- En-tête : titre + période + actualiser ---
    auto *head = new QHBoxLayout;
    auto *title = new QLabel(QStringLiteral("Statistiques — charge horaire des agents"));
    title->setObjectName("cardTitle");
    m_period = new QComboBox;
    m_period->addItem("Semaine courante", ChargeHoraire::SemaineCourante);
    m_period->addItem("Mois courant", ChargeHoraire::MoisCourant);
    auto *btnRefresh = new QPushButton("⟳ Actualiser");
    head->addWidget(title);
    head->addStretch();
    head->addWidget(m_period);
    head->addWidget(btnRefresh);
    root->addLayout(head);

    // --- Cartes de synthèse ---
    auto *cards = new QHBoxLayout;
    cards->addWidget(makeKpiCard(QStringLiteral("👥"), QStringLiteral("Agents"), m_cAgents));
    cards->addWidget(makeKpiCard(QStringLiteral("⏱"), QStringLiteral("Heures planifiées"), m_cHeures));
    cards->addWidget(makeKpiCard(QStringLiteral("📊"), QStringLiteral("Charge moyenne"), m_cMoyenne));
    cards->addWidget(makeKpiCard(QStringLiteral("⚠"), QStringLiteral("Agents surchargés"), m_cSurcharge));
    root->addLayout(cards);

    m_info = new QLabel;
    m_info->setObjectName("muted");
    root->addWidget(m_info);

    // --- Tableau ---
    m_table = new QTableWidget(0, 8);
    m_table->setHorizontalHeaderLabels({"Agent", "Rôle", "Zone", "Quart", "Interv.", "Heures", "Charge", ""});
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(38);
    m_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Stretch);
    root->addWidget(m_table, 1);

    // --- Barre Explore : agent sélectionné + e-mail du destinataire ---
    auto *bar = new QFrame;
    bar->setObjectName("card");
    auto *barLay = new QHBoxLayout(bar);
    barLay->setContentsMargins(14, 10, 14, 10);
    auto *barLbl = new QLabel(QStringLiteral("Envoyer l'emploi du temps + charge horaire (PDF) à :"));
    m_mail = new QLineEdit;
    m_mail->setPlaceholderText(QStringLiteral("e-mail du destinataire (sélectionnez un agent)"));
    m_btnExplore = new QPushButton(QStringLiteral("Explore"));
    m_btnExplore->setObjectName("primary");
    m_btnExplore->setEnabled(false);
    barLay->addWidget(barLbl);
    barLay->addWidget(m_mail, 1);
    barLay->addWidget(m_btnExplore);
    root->addWidget(bar);
    connect(m_table, &QTableWidget::itemSelectionChanged, this, &ChargeHorairePage::onSelection);
    connect(m_btnExplore, &QPushButton::clicked, this, [this] {
        const int r = m_table->currentRow();
        if (r >= 0) ouvrirExplore(r, m_mail->text());
    });

    connect(btnRefresh, &QPushButton::clicked, this, &ChargeHorairePage::actualiser);
    connect(m_period, QOverload<int>::of(&QComboBox::currentIndexChanged), this, &ChargeHorairePage::actualiser);
    actualiser();
}

void ChargeHorairePage::actualiser()
{
    m_p = ChargeHoraire::periode(static_cast<ChargeHoraire::Mode>(m_period->currentData().toInt()));
    QString err;
    m_rows = ChargeHoraire::charger(m_p, &err);

    m_info->setText(err.isEmpty()
        ? QString("%1 — capacité de référence : %2 h par agent").arg(m_p.label).arg(m_p.capaciteHeures, 0, 'f', 0)
        : "<span style='color:#e74c3c'>Erreur Oracle : " + err.toHtmlEscaped() + "</span>");

    if (err.isEmpty() && m_rows.isEmpty()) {
        QSqlQuery c(QSqlDatabase::database());
        const bool ok = c.exec("SELECT COUNT(*) FROM AGENT") && c.next();
        m_info->setText(!ok
            ? QStringLiteral("<span style='color:#e74c3c'>Connexion Oracle indisponible ou table AGENT introuvable.</span>")
            : QStringLiteral("<span style='color:#f39c12'>La table AGENT d'Oracle est vide : exécutez SQL/install_all.sql "
                             "(ou personnel_oracle.sql) avec l'utilisateur METEO.</span>"));
    }
    m_mail->clear();
    m_btnExplore->setEnabled(false);
    m_table->setRowCount(m_rows.size());
    double total = 0, somme = 0;
    int surcharge = 0;

    for (int i = 0; i < m_rows.size(); ++i) {
        const ChargeRow &r = m_rows[i];
        total += r.heures;
        somme += r.pourcentage();
        if (r.pourcentage() > 100) ++surcharge;

        auto item = [&](const QString &t, Qt::Alignment a = Qt::AlignLeft | Qt::AlignVCenter) {
            auto *it = new QTableWidgetItem(t);
            it->setTextAlignment(a);
            return it;
        };
        m_table->setItem(i, 0, item(r.nom));
        m_table->setItem(i, 1, item(r.role));
        m_table->setItem(i, 2, item(r.zone));
        m_table->setItem(i, 3, item(r.quart));
        m_table->setItem(i, 4, item(QString::number(r.nbInterventions), Qt::AlignCenter));
        m_table->setItem(i, 5, item(QString::number(r.heures, 'f', 1) + " h", Qt::AlignCenter));

        auto *bar = new QProgressBar;
        bar->setRange(0, 100);
        bar->setValue(qMin(100, qRound(r.pourcentage())));
        bar->setFormat(QString::number(r.pourcentage(), 'f', 0) + " %");
        bar->setAlignment(Qt::AlignCenter);
        bar->setFixedHeight(20);
        bar->setStyleSheet(QString("QProgressBar{border:1px solid #1d4a5c;border-radius:9px;background:#0b1e29;color:white;}"
                                   "QProgressBar::chunk{border-radius:8px;background:%1;}").arg(colorFor(r.pourcentage())));
        auto *barHost = new QWidget;
        auto *bl = new QHBoxLayout(barHost);
        bl->setContentsMargins(6, 0, 6, 0);
        bl->addWidget(bar);
        m_table->setCellWidget(i, 6, barHost);

        auto *btn = new QPushButton("Explore");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setObjectName("primary");
        auto *btnHost = new QWidget;
        auto *hl = new QHBoxLayout(btnHost);
        hl->setContentsMargins(4, 3, 4, 3);
        hl->addWidget(btn);
        m_table->setCellWidget(i, 7, btnHost);

        connect(btn, &QPushButton::clicked, this, [this, i] { ouvrirExplore(i, QString()); });
    }

    m_cAgents->setText(QString::number(m_rows.size()));
    m_cHeures->setText(QString::number(total, 'f', 0) + " h");
    m_cMoyenne->setText(m_rows.isEmpty() ? "—" : QString::number(somme / m_rows.size(), 'f', 0) + " %");
    m_cSurcharge->setText(QString::number(surcharge));
    m_cSurcharge->setStyleSheet(surcharge ? "color:#e74c3c;" : "");
}

void ChargeHorairePage::onSelection()
{
    const int r = m_table->currentRow();
    const bool ok = r >= 0 && r < m_rows.size();
    m_btnExplore->setEnabled(ok);
    if (ok) m_mail->setText(m_rows[r].email);
}

void ChargeHorairePage::ouvrirExplore(int row, const QString &mail)
{
    if (row < 0 || row >= m_rows.size()) return;
    ChargeRow r = m_rows[row];
    if (!mail.trimmed().isEmpty()) r.email = mail.trimmed();
    ExploreDialog dlg(r, m_p, this);
    dlg.exec();
}

// ============================================================
//  exploredialog
// ============================================================
ExploreDialog::ExploreDialog(const ChargeRow &row, const ChargePeriod &period, QWidget *parent)
    : QDialog(parent), m_row(row), m_period(period)
{
    setWindowTitle("Explore — envoyer l'emploi du temps par e-mail");
    setMinimumWidth(520);

    QString safe = row.nom; safe.replace(QRegularExpression("[^A-Za-z0-9]+"), "_");
    m_pdfPath = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
                    .filePath(QString("emploi_%1_%2.pdf").arg(safe).arg(row.id));
    const bool ok = ChargeHoraire::genererPdf(m_row, m_period, m_pdfPath);

    auto *title = new QLabel(QString("<b style='font-size:15px'>%1</b><br/>%2 — %3")
                                 .arg(row.nom.toHtmlEscaped(), row.role.toHtmlEscaped(), period.label.toHtmlEscaped()));
    m_to = new QLineEdit(row.email); m_to->setPlaceholderText("destinataire@exemple.com");
    m_subject = new QLineEdit(QString("Emploi du temps et charge horaire — %1").arg(row.nom));
    m_body = new QPlainTextEdit(QString(
        "Bonjour,\n\nVeuillez trouver ci-joint l'emploi du temps et la charge horaire de %1 (%2).\n"
        "Charge : %3 h sur %4 h (%5 %), %6 intervention(s).\n\nCordialement,\nSmart Weather")
        .arg(row.nom, period.label, QString::number(row.heures, 'f', 1), QString::number(row.capacite, 'f', 0),
             QString::number(row.pourcentage(), 'f', 0)).arg(row.nbInterventions));
    m_body->setMinimumHeight(150);

    auto *pdfLabel = new QLabel(ok ? QString("📎 %1").arg(QFileInfo(m_pdfPath).fileName()) : "⚠ PDF non généré");
    auto *btnPdf = new QPushButton("Aperçu du PDF");
    auto *btnSend = new QPushButton("Envoyer");
    auto *btnCancel = new QPushButton("Annuler");
    btnSend->setDefault(true);
    btnSend->setEnabled(ok);
    m_status = new QLabel;
    m_status->setWordWrap(true);

    auto *form = new QFormLayout;
    form->addRow("À :", m_to);
    form->addRow("Objet :", m_subject);
    form->addRow("Message :", m_body);
    form->addRow("Pièce jointe :", pdfLabel);

    auto *btns = new QHBoxLayout;
    btns->addWidget(btnPdf);
    btns->addStretch();
    btns->addWidget(btnCancel);
    btns->addWidget(btnSend);

    auto *lay = new QVBoxLayout(this);
    lay->addWidget(title);
    lay->addLayout(form);
    lay->addWidget(m_status);
    lay->addLayout(btns);

    connect(btnPdf, &QPushButton::clicked, this, &ExploreDialog::ouvrirPdf);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);
    connect(btnSend, &QPushButton::clicked, this, &ExploreDialog::envoyer);
}

void ExploreDialog::ouvrirPdf()
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_pdfPath));
}

void ExploreDialog::envoyer()
{
    const QString to = m_to->text().trimmed();
    static const QRegularExpression re(R"(^[^\s@]+@[^\s@]+\.[^\s@]+$)");
    if (!re.match(to).hasMatch()) {
        QMessageBox::warning(this, "Adresse invalide", "Veuillez saisir une adresse e-mail valide.");
        m_to->setFocus();
        return;
    }
    m_status->setText("Envoi en cours...");
    QGuiApplication::setOverrideCursor(Qt::WaitCursor);
    QGuiApplication::processEvents();

    QString err;
    SmtpClient smtp(MailConfig::host, MailConfig::port, MailConfig::user, MailConfig::password);
    const bool ok = smtp.send(MailConfig::fromName, to, m_subject->text(), m_body->toPlainText(), m_pdfPath, &err);
    QGuiApplication::restoreOverrideCursor();

    if (ok) {
        QMessageBox::information(this, "E-mail envoyé", QString("Le PDF a été envoyé à %1.").arg(to));
        accept();
    } else {
        m_status->setText("<span style='color:#e74c3c'>Échec : " + err.toHtmlEscaped() + "</span>");
    }
}

// ============================================================
//  smtpclient
// ============================================================
SmtpClient::SmtpClient(const QString &host, quint16 port, const QString &user, const QString &password)
    : m_host(host), m_user(user), m_password(password), m_port(port) {}

bool SmtpClient::readReply(QSslSocket &s, int &code, QString &text)
{
    text.clear();
    while (true) {
        if (!s.canReadLine() && !s.waitForReadyRead(20000)) return false;
        while (s.canReadLine()) {
            const QString line = QString::fromUtf8(s.readLine()).trimmed();
            text += line + "\n";
            if (line.size() >= 3 && (line.size() == 3 || line[3] == ' ')) {
                code = line.left(3).toInt();
                return true;
            }
        }
    }
}

bool SmtpClient::command(QSslSocket &s, const QByteArray &cmd, int expected, QString *error)
{
    if (!cmd.isEmpty()) {
        s.write(cmd + "\r\n");
        if (!s.waitForBytesWritten(15000)) { if (error) *error = "Envoi impossible."; return false; }
    }
    int code = 0; QString text;
    if (!readReply(s, code, text)) { if (error) *error = "Pas de réponse du serveur SMTP."; return false; }
    if (code != expected) { if (error) *error = "Erreur SMTP " + QString::number(code) + " : " + text.trimmed(); return false; }
    return true;
}

static QByteArray wrap76(const QByteArray &b64)
{
    QByteArray out;
    for (int i = 0; i < b64.size(); i += 76) out += b64.mid(i, 76) + "\r\n";
    return out;
}

bool SmtpClient::send(const QString &fromName, const QString &to, const QString &subject,
                      const QString &body, const QString &attachmentPath, QString *error)
{
    QSslSocket s;
    s.connectToHostEncrypted(m_host, m_port);
    if (!s.waitForEncrypted(20000)) {
        if (error) *error = "Connexion au serveur SMTP impossible : " + s.errorString();
        return false;
    }
    if (!command(s, {}, 220, error)) return false;
    if (!command(s, "EHLO smartweather", 250, error)) return false;
    if (!command(s, "AUTH LOGIN", 334, error)) return false;
    if (!command(s, m_user.toUtf8().toBase64(), 334, error)) return false;
    if (!command(s, QString(m_password).remove(' ').toUtf8().toBase64(), 235, error)) {
        if (error) *error += "\n(Vérifiez l'adresse et le mot de passe d'application dans Headers/mailconfig.h)";
        return false;
    }
    if (!command(s, "MAIL FROM:<" + m_user.toUtf8() + ">", 250, error)) return false;
    if (!command(s, "RCPT TO:<" + to.toUtf8() + ">", 250, error)) return false;
    if (!command(s, "DATA", 354, error)) return false;

    const QByteArray boundary = "SW_" + QByteArray::number(QDateTime::currentMSecsSinceEpoch());
    auto enc = [](const QString &t) { return "=?UTF-8?B?" + t.toUtf8().toBase64() + "?="; };

    QByteArray msg;
    msg += "From: " + enc(fromName) + " <" + m_user.toUtf8() + ">\r\n";
    msg += "To: <" + to.toUtf8() + ">\r\n";
    msg += "Subject: " + enc(subject) + "\r\n";
    msg += "Date: " + QDateTime::currentDateTimeUtc().toString("ddd, dd MMM yyyy HH:mm:ss +0000").toUtf8() + "\r\n";
    msg += "MIME-Version: 1.0\r\n";
    msg += "Content-Type: multipart/mixed; boundary=\"" + boundary + "\"\r\n\r\n";

    msg += "--" + boundary + "\r\n";
    msg += "Content-Type: text/plain; charset=UTF-8\r\nContent-Transfer-Encoding: base64\r\n\r\n";
    msg += wrap76(body.toUtf8().toBase64());

    QFile f(attachmentPath);
    if (!attachmentPath.isEmpty() && f.open(QIODevice::ReadOnly)) {
        const QString name = QFileInfo(attachmentPath).fileName();
        msg += "--" + boundary + "\r\n";
        msg += "Content-Type: application/pdf; name=\"" + name.toUtf8() + "\"\r\n";
        msg += "Content-Transfer-Encoding: base64\r\n";
        msg += "Content-Disposition: attachment; filename=\"" + name.toUtf8() + "\"\r\n\r\n";
        msg += wrap76(f.readAll().toBase64());
    }
    msg += "--" + boundary + "--\r\n.\r\n";

    s.write(msg);
    if (!s.waitForBytesWritten(60000)) { if (error) *error = "Envoi du message interrompu."; return false; }
    if (!command(s, {}, 250, error)) return false;
    command(s, "QUIT", 221, nullptr);
    s.disconnectFromHost();
    return true;
}

// ============================================================
//  emploipage
// ============================================================
// Badge delegate for agent status
class AgentStatutDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter *p, const QStyleOptionViewItem &opt, const QModelIndex &idx) const override {
        const QString statut = idx.data().toString();
        QColor bg, fg;
        if (statut == QLatin1String("En service")) {
            bg = QColor(0x3F, 0xC9, 0x8F, 50); fg = QColor(0x3F, 0xC9, 0x8F);
        } else if (statut == QLatin1String("Disponible")) {
            bg = QColor(0x19, 0xC6, 0xB7, 50); fg = QColor(0x19, 0xC6, 0xB7);
        } else if (statut == QLatin1String("En congé")) {
            bg = QColor(0xE4, 0x97, 0x40, 50); fg = QColor(0xE4, 0x97, 0x40);
        } else {
            bg = QColor(0xE0, 0x5A, 0x5B, 50); fg = QColor(0xE0, 0x5A, 0x5B);
        }

        p->save();
        p->setRenderHint(QPainter::Antialiasing);
        if (opt.state & QStyle::State_Selected)
            p->fillRect(opt.rect, QColor(0x12, 0x58, 0x6a, 120));

        QRect r = opt.rect.adjusted(8, 6, -8, -6);
        p->setBrush(bg);
        p->setPen(QPen(fg, 1));
        p->drawRoundedRect(r, 9, 9);
        p->setPen(fg);
        QFont f = opt.font;
        f.setWeight(QFont::DemiBold);
        p->setFont(f);
        p->drawText(r, Qt::AlignCenter, statut);
        p->restore();
    }
};

EmploiPage::EmploiPage(QWidget *parent) : QWidget(parent)
{
    initSampleData();

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // Title
    auto *titleRow = new QHBoxLayout;
    auto *pageTitle = new QLabel(QStringLiteral("📅  Gestion d'emploi du temps & Personnel"));
    pageTitle->setObjectName("title");
    auto *pageSub = new QLabel(QStringLiteral("Planning des équipes et affectation des agents sur le terrain"));
    pageSub->setObjectName("muted");
    titleRow->addWidget(pageTitle);
    titleRow->addWidget(pageSub, 1);
    root->addLayout(titleRow);

    // Tab Widget
    auto *tabs = new QTabWidget;
    tabs->setDocumentMode(true);

    // ============================================================
    //  TAB 1: GESTION
    // ============================================================
    auto *gestionTab = new QWidget;
    auto *gestionLayout = new QHBoxLayout(gestionTab);
    gestionLayout->setContentsMargins(0, 0, 0, 0);
    gestionLayout->setSpacing(12);

    // LEFT: Role filter sidebar
    auto *rolePanel = new QFrame;
    rolePanel->setObjectName("catPanel");
    rolePanel->setFixedWidth(210);
    auto *roleV = new QVBoxLayout(rolePanel);
    roleV->setContentsMargins(12, 14, 12, 14);
    roleV->setSpacing(6);

    auto *roleTitle = new QLabel(QStringLiteral("Rôles & Postes"));
    roleTitle->setObjectName("cardTitle");
    roleV->addWidget(roleTitle);

    m_roleGroup = new QButtonGroup(this);
    m_roleGroup->setExclusive(true);

    const QStringList roles = {"Tous les rôles", "Technicien Météo", "Météorologue", "Superviseur", "Agent de terrain"};
    for (int i = 0; i < roles.size(); ++i) {
        auto *btn = new QPushButton((i == 0 ? "🗂  " : "👤  ") + roles[i]);
        btn->setObjectName("catBtn");
        btn->setCheckable(true);
        if (i == 0) btn->setChecked(true);
        m_roleGroup->addButton(btn, i);
        roleV->addWidget(btn);
    }
    roleV->addStretch(1);
    connect(m_roleGroup, &QButtonGroup::idClicked, this, [this](int) { applyFilters(); });

    gestionLayout->addWidget(rolePanel);

    // CENTER: Table & Filters
    auto *centerCard = new QFrame;
    centerCard->setObjectName("card");
    auto *centerV = new QVBoxLayout(centerCard);
    centerV->setContentsMargins(14, 12, 14, 12);
    centerV->setSpacing(10);

    auto *filterRow = new QHBoxLayout;
    m_search = new QLineEdit;
    m_search->setPlaceholderText("🔍  Rechercher agent, zone, rôle...");
    filterRow->addWidget(m_search, 1);

    m_statutFilter = new QComboBox;
    m_statutFilter->addItem(QStringLiteral("Tous les statuts"), QString());
    m_statutFilter->addItems({"En service", "Disponible", "En congé", "Formation"});
    m_statutFilter->setFixedWidth(180);
    filterRow->addWidget(m_statutFilter);
    centerV->addLayout(filterRow);

    m_model = new QStandardItemModel(0, 5, this);
    m_model->setHorizontalHeaderLabels({"Nom & Prénom", "Rôle", "Statut", "Zone Affectée", "Quart de travail"});

    m_table = new QTableView;
    m_table->setModel(m_model);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->hide();
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_table->horizontalHeader()->resizeSection(2, 140);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_table->setItemDelegateForColumn(2, new AgentStatutDelegate(this));
    m_table->setMinimumHeight(300);
    centerV->addWidget(m_table, 1);

    auto *actRow = new QHBoxLayout;
    auto *btnAdd = new QPushButton(QStringLiteral("➕  Nouvel agent"));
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

    // RIGHT: Details
    QVBoxLayout *detailL = nullptr;
    auto *detailCard = makeCard(detailL);
    detailCard->setFixedWidth(240);
    auto *dHdr = new QLabel(QStringLiteral("Fiche Agent"));
    dHdr->setObjectName("cardTitle");
    detailL->addWidget(dHdr);
    detailL->addWidget(makeSeparator());

    m_detailTitle = new QLabel(QStringLiteral("—"));
    m_detailTitle->setStyleSheet("font-weight: 600; color: #e6f1f5;");
    detailL->addWidget(m_detailTitle);

    m_detailBody = new QLabel;
    m_detailBody->setWordWrap(true);
    m_detailBody->setObjectName("muted");
    detailL->addWidget(m_detailBody, 1);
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
    kpiRow->addWidget(makeKpiCard("👥", "Total Agents", m_kpiTotal));
    kpiRow->addWidget(makeKpiCard("⚡", "En service", m_kpiService));
    kpiRow->addWidget(makeKpiCard("✅", "Disponibles", m_kpiDispo));
    kpiRow->addWidget(makeKpiCard("🏖", "En congé", m_kpiConge));

    auto *kpiContainer = new QWidget;
    auto *kpiL = new QHBoxLayout(kpiContainer);
    kpiL->setContentsMargins(0,0,0,0);
    kpiL->addLayout(kpiRow);
    statsLayout->addWidget(kpiContainer, 0, Qt::AlignHCenter);

    // Chart Card
    auto *chartCard = new QFrame;
    chartCard->setObjectName("card");
    chartCard->setFixedWidth(300);
    auto *chartV = new QVBoxLayout(chartCard);
    chartV->setContentsMargins(14, 12, 14, 12);
    chartV->setSpacing(8);

    auto *chartTitle = new QLabel(QStringLiteral("Disponibilité des équipes"));
    chartTitle->setObjectName("cardTitle");
    chartTitle->setAlignment(Qt::AlignCenter);
    chartV->addWidget(chartTitle);

    m_pieSeries = new QPieSeries;
    m_pieSeries->setHoleSize(0.52);
    m_pieSeries->setPieSize(0.82);

    auto *chart = new QChart;
    chart->addSeries(m_pieSeries);
    chart->setBackgroundBrush(Qt::transparent);
    chart->setMargins({0, 0, 0, 0});
    chart->legend()->hide();

    m_chartView = new QChartView(chart);
    m_chartView->setRenderHint(QPainter::Antialiasing);
    m_chartView->setBackgroundBrush(Qt::transparent);
    m_chartView->setFixedHeight(220);

    m_chartCenter = new QLabel(m_chartView);
    m_chartCenter->setAlignment(Qt::AlignCenter);
    m_chartCenter->setAttribute(Qt::WA_TransparentForMouseEvents);
    m_chartCenter->setStyleSheet("color: white; font-size: 16px; font-weight: 700; background: transparent;");
    m_chartCenter->setGeometry(0, 0, 300, 220);

    chartV->addWidget(m_chartView);
    statsLayout->addWidget(chartCard, 0, Qt::AlignHCenter);
    statsLayout->addStretch(1);

    tabs->addTab(statsTab, QStringLiteral("Statistiques"));

    // ============================================================
    // TAB 3 : METIER AVANCE - AFFECTATION INTELLIGENTE
    // Ajouté sans modifier le fonctionnement des deux onglets existants.
    // ============================================================
    // Sous-onglets : affectation + statistiques de charge horaire (bouton Explore -> PDF par e-mail)
    auto *affTabs = new QTabWidget;
    affTabs->addTab(creerOngletAffectation(), QStringLiteral("Affectation"));
    m_chargePage = new ChargeHorairePage;
    auto *chargeTab = new QWidget;
    auto *chargeLay = new QVBoxLayout(chargeTab);
    chargeLay->setContentsMargins(12, 12, 12, 12);
    chargeLay->addWidget(m_chargePage);
    affTabs->addTab(chargeTab, QStringLiteral("Statistiques — charge horaire"));
    connect(affTabs, &QTabWidget::currentChanged, this, [this](int i) {
        if (i == 1 && m_chargePage) m_chargePage->actualiser();
    });
    tabs->addTab(affTabs, QStringLiteral("Affectation intelligente"));

    root->addWidget(tabs, 1);

    // Connections
    connect(m_search, &QLineEdit::textChanged, this, &EmploiPage::applyFilters);
    connect(m_statutFilter, &QComboBox::currentIndexChanged, this, &EmploiPage::applyFilters);
    connect(m_table->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this]() {
        const int id = currentId();
        const bool hasSel = (id >= 0);
        m_btnEdit->setEnabled(hasSel);
        m_btnDelete->setEnabled(hasSel);

        if (!hasSel) {
            m_detailTitle->setText(QStringLiteral("—"));
            m_detailBody->clear();
            return;
        }
        for (const auto &a : m_agents) {
            if (a.id == id) {
                m_detailTitle->setText(a.prenom + " " + a.nom);
                m_detailBody->setText(QString("<b>Rôle :</b> %1<br>"
                                              "<b>Statut :</b> %2<br>"
                                              "<b>Zone :</b> %3<br>"
                                              "<b>Quart :</b> %4")
                                      .arg(a.role, a.statut, a.zoneAffectee, a.quartTravail));
                break;
            }
        }
    });

    connect(btnAdd, &QPushButton::clicked, this, &EmploiPage::onAddAgent);
    connect(m_btnEdit, &QPushButton::clicked, this, &EmploiPage::onEditAgent);
    connect(m_btnDelete, &QPushButton::clicked, this, &EmploiPage::onDeleteAgent);

    refresh();
    chargerInterventionsAffectation();
}

void EmploiPage::initSampleData() {
    m_agents = {
        {m_nextId++, "Ben Salah", "Ahmed", "Technicien Météo", "En service", "Tunis Nord", "Matin (06h-14h)"},
        {m_nextId++, "Trabelsi", "Sana", "Météorologue", "Disponible", "Sfax Côte", "Après-midi (14h-22h)"},
        {m_nextId++, "Jlassi", "Karim", "Agent de terrain", "En service", "Tunis Nord", "Matin (06h-14h)"},
        {m_nextId++, "Gharbi", "Meriam", "Superviseur", "Disponible", "Kairouan Plaine", "Matin (06h-14h)"},
        {m_nextId++, "Kouki", "Yasmine", "Météorologue", "En service", "Gabès Industriel", "Après-midi (14h-22h)"},
        {m_nextId++, "Nouioui", "Adem", "Technicien Météo", "En congé", "Tunis Nord", "Nuit (22h-06h)"},
        {m_nextId++, "Ghandour", "Aweb", "Agent de terrain", "En service", "Sfax Côte", "Matin (06h-14h)"},
        {m_nextId++, "Eddine", "Bader", "Superviseur", "Formation", "Kairouan Plaine", "Après-midi (14h-22h)"}
    };
}

void EmploiPage::refresh() {
    int total = m_agents.size();
    int service = 0, dispo = 0, conge = 0;
    for (const auto &a : m_agents) {
        if (a.statut == "En service") service++;
        else if (a.statut == "Disponible") dispo++;
        else if (a.statut == "En congé") conge++;
    }

    m_kpiTotal->setText(QString::number(total));
    m_kpiService->setText(QString::number(service));
    m_kpiDispo->setText(QString::number(dispo));
    m_kpiConge->setText(QString::number(conge));

    m_pieSeries->clear();
    auto addSlice = [&](int val, const QColor &col) {
        if (val <= 0) return;
        auto *sl = m_pieSeries->append(QString::number(val), val);
        sl->setColor(col);
        sl->setBorderColor(Qt::transparent);
    };
    addSlice(service, QColor(0x3F, 0xC9, 0x8F));
    addSlice(dispo, QColor(0x19, 0xC6, 0xB7));
    addSlice(conge, QColor(0xE4, 0x97, 0x40));

    int pct = total > 0 ? (service * 100 / total) : 0;
    m_chartCenter->setText(QString("%1%\nEn service").arg(pct));

    applyFilters();
}

void EmploiPage::applyFilters() {
    const QString search = m_search->text().trimmed().toLower();
    const QString statut = m_statutFilter->currentText();
    const int roleId = m_roleGroup->checkedId();
    const QStringList roles = {"", "Technicien Météo", "Météorologue", "Superviseur", "Agent de terrain"};
    const QString selectedRole = (roleId > 0 && roleId < roles.size()) ? roles[roleId] : QString();

    m_model->removeRows(0, m_model->rowCount());

    for (const auto &a : m_agents) {
        if (!selectedRole.isEmpty() && a.role != selectedRole) continue;
        if (m_statutFilter->currentIndex() > 0 && a.statut != statut) continue;
        if (!search.isEmpty() && !a.nom.toLower().contains(search) &&
            !a.prenom.toLower().contains(search) &&
            !a.zoneAffectee.toLower().contains(search) &&
            !a.role.toLower().contains(search)) continue;

        QList<QStandardItem*> row;
        auto makeIt = [&](const QString &txt) {
            auto *it = new QStandardItem(txt);
            it->setData(a.id, Qt::UserRole);
            it->setEditable(false);
            return it;
        };
        row << makeIt(a.prenom + " " + a.nom)
            << makeIt(a.role)
            << makeIt(a.statut)
            << makeIt(a.zoneAffectee)
            << makeIt(a.quartTravail);
        m_model->appendRow(row);
    }
}

int EmploiPage::currentId() const {
    const auto sel = m_table->selectionModel()->selectedRows();
    if (sel.isEmpty()) return -1;
    return sel.first().data(Qt::UserRole).toInt();
}

void EmploiPage::onAddAgent() {
    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Ajouter un agent"));
    dlg.resize(380, 260);

    auto *fl = new QFormLayout(&dlg);
    auto *nomE = new QLineEdit;
    auto *prenomE = new QLineEdit;
    InputFilters::appliquerFiltreNom(nomE);
    InputFilters::appliquerFiltreNom(prenomE);
    auto *roleC = new QComboBox;
    roleC->addItems({"Technicien Météo", "Météorologue", "Superviseur", "Agent de terrain"});
    auto *statutC = new QComboBox;
    statutC->addItems({"En service", "Disponible", "En congé", "Formation"});
    auto *zoneE = new QLineEdit;
    zoneE->setText("Tunis Nord");
    auto *quartC = new QComboBox;
    quartC->addItems({"Matin (06h-14h)", "Après-midi (14h-22h)", "Nuit (22h-06h)"});

    fl->addRow("Nom :", nomE);
    fl->addRow("Prénom :", prenomE);
    fl->addRow("Rôle :", roleC);
    fl->addRow("Statut :", statutC);
    fl->addRow("Zone affectée :", zoneE);
    fl->addRow("Quart :", quartC);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    fl->addRow(box);

    if (dlg.exec() == QDialog::Accepted && !nomE->text().trimmed().isEmpty()) {
        m_agents.append({m_nextId++, nomE->text().trimmed(), prenomE->text().trimmed(),
                        roleC->currentText(), statutC->currentText(),
                        zoneE->text().trimmed(), quartC->currentText()});
        refresh();
    }
}

void EmploiPage::onEditAgent() {
    int id = currentId();
    if (id < 0) return;

    int idx = -1;
    for (int i = 0; i < m_agents.size(); ++i) {
        if (m_agents[i].id == id) { idx = i; break; }
    }
    if (idx < 0) return;

    AgentEmploi &a = m_agents[idx];

    QDialog dlg(this);
    dlg.setWindowTitle(QStringLiteral("Modifier l'agent"));
    dlg.resize(380, 260);

    auto *fl = new QFormLayout(&dlg);
    auto *nomE = new QLineEdit(a.nom);
    auto *prenomE = new QLineEdit(a.prenom);
    InputFilters::appliquerFiltreNom(nomE);
    InputFilters::appliquerFiltreNom(prenomE);
    auto *roleC = new QComboBox;
    roleC->addItems({"Technicien Météo", "Météorologue", "Superviseur", "Agent de terrain"});
    roleC->setCurrentText(a.role);
    auto *statutC = new QComboBox;
    statutC->addItems({"En service", "Disponible", "En congé", "Formation"});
    statutC->setCurrentText(a.statut);
    auto *zoneE = new QLineEdit(a.zoneAffectee);
    auto *quartC = new QComboBox;
    quartC->addItems({"Matin (06h-14h)", "Après-midi (14h-22h)", "Nuit (22h-06h)"});
    quartC->setCurrentText(a.quartTravail);

    fl->addRow("Nom :", nomE);
    fl->addRow("Prénom :", prenomE);
    fl->addRow("Rôle :", roleC);
    fl->addRow("Statut :", statutC);
    fl->addRow("Zone affectée :", zoneE);
    fl->addRow("Quart :", quartC);

    auto *box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    fl->addRow(box);

    if (dlg.exec() == QDialog::Accepted) {
        a.nom = nomE->text().trimmed();
        a.prenom = prenomE->text().trimmed();
        a.role = roleC->currentText();
        a.statut = statutC->currentText();
        a.zoneAffectee = zoneE->text().trimmed();
        a.quartTravail = quartC->currentText();
        refresh();
    }
}

void EmploiPage::onDeleteAgent() {
    int id = currentId();
    if (id < 0) return;

    if (QMessageBox::question(this, "Supprimer agent", "Voulez-vous vraiment supprimer cet agent ?",
                                                            QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
        for (int i = 0; i < m_agents.size(); ++i) {
            if (m_agents[i].id == id) { m_agents.removeAt(i); break; }
        }
        refresh();
    }
}


// Construit le nouvel onglet métier en reprenant les cartes et objets de style
// déjà utilisés dans le reste de l'application (card, cardTitle, muted, primary).
QWidget *EmploiPage::creerOngletAffectation()
{
    auto *tab = new QWidget;
    auto *layout = new QVBoxLayout(tab);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(12);

    auto *introCard = new QFrame;
    introCard->setObjectName("card");
    auto *introLayout = new QVBoxLayout(introCard);
    introLayout->setContentsMargins(16, 14, 16, 14);
    auto *title = new QLabel(QStringLiteral("Affectation intelligente des agents"));
    title->setObjectName("cardTitle");
    auto *subtitle = new QLabel(QStringLiteral(
        "Analyse la disponibilité, la zone et la charge de travail avant d'affecter un agent à une intervention."));
    subtitle->setObjectName("muted");
    subtitle->setWordWrap(true);
    introLayout->addWidget(title);
    introLayout->addWidget(subtitle);
    layout->addWidget(introCard);

    auto *selectionCard = new QFrame;
    selectionCard->setObjectName("card");
    auto *selectionLayout = new QVBoxLayout(selectionCard);
    selectionLayout->setContentsMargins(16, 14, 16, 14);
    selectionLayout->setSpacing(8);
    auto *selectionTitle = new QLabel(QStringLiteral("1. Choisir une intervention"));
    selectionTitle->setObjectName("cardTitle");
    selectionLayout->addWidget(selectionTitle);

    auto *selectionRow = new QHBoxLayout;
    m_interventionCombo = new QComboBox;
    m_interventionCombo->setMinimumWidth(300);
    m_interventionCombo->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    selectionRow->addWidget(m_interventionCombo, 1);
    m_btnAnalyser = new QPushButton(QStringLiteral("Analyser les disponibilités"));
    m_btnAnalyser->setObjectName("primary");
    selectionRow->addWidget(m_btnAnalyser);
    selectionLayout->addLayout(selectionRow);
    layout->addWidget(selectionCard);

    auto *resultsCard = new QFrame;
    resultsCard->setObjectName("card");
    auto *resultsLayout = new QVBoxLayout(resultsCard);
    resultsLayout->setContentsMargins(16, 14, 16, 14);
    resultsLayout->setSpacing(8);
    auto *resultsTitle = new QLabel(QStringLiteral("2. Agents recommandés"));
    resultsTitle->setObjectName("cardTitle");
    resultsLayout->addWidget(resultsTitle);

    m_affectationInfo = new QLabel(QStringLiteral(
        "Sélectionne une intervention puis clique sur « Analyser les disponibilités »."));
    m_affectationInfo->setObjectName("muted");
    m_affectationInfo->setWordWrap(true);
    resultsLayout->addWidget(m_affectationInfo);

    m_agentsRecommandesModel = new QStandardItemModel(0, 5, this);
    m_agentsRecommandesModel->setHorizontalHeaderLabels({
        QStringLiteral("Agent"), QStringLiteral("Rôle"),
        QStringLiteral("Quart"), QStringLiteral("Intervention actuelle"),
        QStringLiteral("Adéquation rôle")});
    m_agentsRecommandesTable = new QTableView;
    m_agentsRecommandesTable->setModel(m_agentsRecommandesModel);
    m_agentsRecommandesTable->setAlternatingRowColors(true);
    m_agentsRecommandesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_agentsRecommandesTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_agentsRecommandesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_agentsRecommandesTable->setShowGrid(false);
    m_agentsRecommandesTable->verticalHeader()->hide();
    m_agentsRecommandesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_agentsRecommandesTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_agentsRecommandesTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_agentsRecommandesTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_agentsRecommandesTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    m_agentsRecommandesTable->setMinimumHeight(250);
    resultsLayout->addWidget(m_agentsRecommandesTable, 1);

    auto *actionRow = new QHBoxLayout;
    actionRow->addStretch(1);
    m_btnAffecter = new QPushButton(QStringLiteral("Affecter l'agent sélectionné"));
    m_btnAffecter->setObjectName("primary");
    m_btnAffecter->setEnabled(false);
    actionRow->addWidget(m_btnAffecter);
    resultsLayout->addLayout(actionRow);
    layout->addWidget(resultsCard, 1);

    connect(m_btnAnalyser, &QPushButton::clicked,
            this, &EmploiPage::analyserDisponibilites);
    connect(m_btnAffecter, &QPushButton::clicked,
            this, &EmploiPage::affecterAgentSelectionne);
    connect(m_agentsRecommandesTable->selectionModel(),
            &QItemSelectionModel::selectionChanged, this, [this]() {
        m_btnAffecter->setEnabled(
            !m_agentsRecommandesTable->selectionModel()->selectedRows().isEmpty());
    });
    connect(m_interventionCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this]() {
        m_agentsRecommandesModel->removeRows(0, m_agentsRecommandesModel->rowCount());
        m_btnAffecter->setEnabled(false);
        m_affectationInfo->setText(QStringLiteral(
            "Intervention sélectionnée. Clique sur « Analyser les disponibilités » pour calculer les recommandations."));
    });

    return tab;
}

void EmploiPage::chargerInterventionsAffectation()
{
    if (!m_interventionCombo)
        return;

    m_interventionCombo->clear();
    QSqlDatabase db = QSqlDatabase::database();
    if (!db.isValid() || !db.isOpen()) {
        m_interventionCombo->addItem(QStringLiteral("Connexion Oracle indisponible"), -1);
        m_interventionCombo->setEnabled(false);
        if (m_affectationInfo)
            m_affectationInfo->setText(QStringLiteral(
                "Impossible de charger les interventions : vérifie la connexion Oracle."));
        return;
    }

    QSqlQuery query(db);
    query.prepare(R"(
        SELECT i.ID_INTERVENTION, i.TYPE, i.STATUT, i.DATE_DEBUT,
               z.NOM, i.ID_ZONE
        FROM INTERVENTION i
        JOIN ZONE z ON z.ID_ZONE = i.ID_ZONE
        WHERE i.STATUT IN ('Planifiée', 'En cours')
        ORDER BY i.DATE_DEBUT, i.ID_INTERVENTION
    )");
    if (!query.exec()) {
        m_interventionCombo->addItem(QStringLiteral("Erreur de chargement Oracle"), -1);
        m_interventionCombo->setEnabled(false);
        if (m_affectationInfo)
            m_affectationInfo->setText(QStringLiteral("Erreur Oracle : %1").arg(query.lastError().text()));
        return;
    }

    while (query.next()) {
        const int id = query.value(0).toInt();
        const QString label = QStringLiteral("#%1 — %2 | %3 | %4 | %5")
            .arg(id)
            .arg(query.value(1).toString())
            .arg(query.value(4).toString())
            .arg(query.value(2).toString())
            .arg(query.value(3).toDateTime().toString("dd/MM/yyyy HH:mm"));
        m_interventionCombo->addItem(label, id);
    }

    m_interventionCombo->setEnabled(m_interventionCombo->count() > 0);
    if (m_interventionCombo->count() == 0) {
        m_interventionCombo->addItem(QStringLiteral("Aucune intervention planifiée ou en cours"), -1);
        m_interventionCombo->setEnabled(false);
    }
}

void EmploiPage::analyserDisponibilites()
{
    m_agentsRecommandesModel->removeRows(0, m_agentsRecommandesModel->rowCount());
    m_btnAffecter->setEnabled(false);
    const int idIntervention = m_interventionCombo->currentData().toInt();
    if (idIntervention <= 0) {
        QMessageBox::information(this, QStringLiteral("Affectation intelligente"),
                                 QStringLiteral("Choisis une intervention valide."));
        return;
    }

    QSqlDatabase db = QSqlDatabase::database();
    QSqlQuery intervention(db);
    intervention.prepare(R"(
        SELECT TYPE, DATE_DEBUT, DATE_FIN, STATUT
        FROM INTERVENTION WHERE ID_INTERVENTION = :id
    )");
    intervention.bindValue(":id", idIntervention);
    if (!intervention.exec() || !intervention.next()) {
        QMessageBox::warning(this, QStringLiteral("Erreur Oracle"),
            QStringLiteral("Impossible de lire l'intervention : %1").arg(intervention.lastError().text()));
        return;
    }
    const QString typeInterv = intervention.value(0).toString();
    const QDateTime debut = intervention.value(1).toDateTime();
    QDateTime fin = intervention.value(2).toDateTime();
    const QString statut = intervention.value(3).toString();
    if (statut != QStringLiteral("Planifiée") && statut != QStringLiteral("En cours")) {
        m_affectationInfo->setText(QStringLiteral("Cette intervention ne peut pas recevoir une nouvelle affectation."));
        return;
    }
    // Pour une intervention sans date de fin, on utilise une durée estimée d'un jour.
    // Cette règle est affichée explicitement et peut être adaptée aux consignes du projet.
    if (!fin.isValid() || fin <= debut)
        fin = debut.addDays(1);

    // Règle du modèle : un agent a AU PLUS UNE intervention (AGENT.ID_INTERVENTION).
    // Est candidat : un agent "Disponible" sans intervention, ou dont l'intervention est terminée/annulée.
    QSqlQuery query(db);
    query.prepare(R"(
        SELECT a.ID_AGENT, a.NOM, a.PRENOM, a.ROLE, NVL(a.QUART_TRAVAIL, '-')
        FROM AGENT a
        LEFT JOIN INTERVENTION cur ON cur.ID_INTERVENTION = a.ID_INTERVENTION
        WHERE a.STATUT = 'Disponible'
          AND (a.ID_INTERVENTION IS NULL OR cur.STATUT IN ('Terminée', 'Annulée'))
        ORDER BY a.NOM, a.PRENOM
    )");
    if (!query.exec()) {
        m_affectationInfo->setText(QStringLiteral("Erreur Oracle : %1").arg(query.lastError().text()));
        return;
    }

    // Adéquation du rôle : le superviseur convient aux inspections, l'agent de terrain au reste.
    const QString roleIdeal = (typeInterv == QStringLiteral("Inspection") || typeInterv == QStringLiteral("Autre"))
        ? QStringLiteral("Superviseur") : QStringLiteral("Agent de terrain");
    struct Cand { int id; QString nom, role, quart; bool ideal; };
    QVector<Cand> cands;
    while (query.next()) {
        Cand c{query.value(0).toInt(),
               query.value(2).toString() + " " + query.value(1).toString(),
               query.value(3).toString(), query.value(4).toString(), false};
        c.ideal = c.role == roleIdeal;
        cands.append(c);
    }
    std::stable_sort(cands.begin(), cands.end(), [](const Cand &x, const Cand &y) { return x.ideal && !y.ideal; });

    int count = 0;
    for (const Cand &c : cands) {
        auto makeItem = [&c](const QString &text) {
            auto *item = new QStandardItem(text);
            item->setData(c.id, Qt::UserRole);
            item->setEditable(false);
            return item;
        };
        QList<QStandardItem*> row;
        row << makeItem(c.nom) << makeItem(c.role) << makeItem(c.quart)
            << makeItem(QStringLiteral("Libre"))
            << makeItem(c.ideal ? QStringLiteral("Excellente") : QStringLiteral("À considérer"));
        m_agentsRecommandesModel->appendRow(row);
        ++count;
    }

    if (count == 0) {
        m_affectationInfo->setText(QStringLiteral(
            "Aucun agent Disponible sans intervention en cours. Libère un agent (intervention terminée) ou change son statut."));
    } else {
        m_affectationInfo->setText(QStringLiteral(
            "%1 agent(s) disponible(s). Le classement favorise le rôle adapté au type d'intervention. Sélectionne un agent pour l'affecter.").arg(count));
    }
}

void EmploiPage::affecterAgentSelectionne()
{
    const int idIntervention = m_interventionCombo->currentData().toInt();
    const auto selected = m_agentsRecommandesTable->selectionModel()->selectedRows();
    if (idIntervention <= 0 || selected.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("Affectation"),
                                 QStringLiteral("Sélectionne une intervention et un agent."));
        return;
    }
    const int idAgent = selected.first().data(Qt::UserRole).toInt();
    if (QMessageBox::question(this, QStringLiteral("Confirmer l'affectation"),
        QStringLiteral("Confirmer l'affectation de cet agent à l'intervention #%1 ?").arg(idIntervention),
        QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
        return;

    QSqlDatabase db = QSqlDatabase::database();
    if (!db.transaction()) {
        QMessageBox::warning(this, QStringLiteral("Oracle"), db.lastError().text());
        return;
    }

    QSqlQuery intervention(db);
    intervention.prepare(R"(
        SELECT ID_INTERVENTION, DATE_DEBUT, DATE_FIN, STATUT
        FROM INTERVENTION WHERE ID_INTERVENTION = :id FOR UPDATE
    )");
    intervention.bindValue(":id", idIntervention);
    if (!intervention.exec() || !intervention.next()) {
        const QString err = intervention.lastError().text();
        db.rollback();
        QMessageBox::warning(this, QStringLiteral("Affectation impossible"),
            QStringLiteral("Intervention introuvable ou erreur Oracle : %1").arg(err));
        return;
    }
    const QString statut = intervention.value(3).toString();
    if (statut != QStringLiteral("Planifiée") && statut != QStringLiteral("En cours")) {
        db.rollback();
        QMessageBox::warning(this, QStringLiteral("Affectation impossible"),
                             QStringLiteral("L'intervention n'est plus affectable."));
        chargerInterventionsAffectation();
        return;
    }
    QSqlQuery controle(db);
    controle.prepare(R"(
        SELECT a.ID_AGENT
        FROM AGENT a
        LEFT JOIN INTERVENTION cur ON cur.ID_INTERVENTION = a.ID_INTERVENTION
        WHERE a.ID_AGENT = :agent
          AND a.STATUT = 'Disponible'
          AND (a.ID_INTERVENTION IS NULL OR cur.STATUT IN ('Terminée', 'Annulée'))
        FOR UPDATE OF a.ID_AGENT
    )");
    controle.bindValue(":agent", idAgent);
    if (!controle.exec() || !controle.next()) {
        const QString err = controle.lastError().text();
        db.rollback();
        QMessageBox::warning(this, QStringLiteral("Affectation refusée"),
            err.isEmpty() ? QStringLiteral("L'agent n'est plus disponible : il a déjà une intervention.") : err);
        analyserDisponibilites();
        return;
    }

    QSqlQuery update(db);
    update.prepare("UPDATE AGENT SET ID_INTERVENTION = :interv WHERE ID_AGENT = :agent");
    update.bindValue(":interv", idIntervention);
    update.bindValue(":agent", idAgent);
    if (!update.exec() || update.numRowsAffected() != 1) {
        const QString err = update.lastError().text();
        db.rollback();
        QMessageBox::warning(this, QStringLiteral("Erreur Oracle"), err);
        return;
    }

    if (!db.commit()) {
        const QString err = db.lastError().text();
        db.rollback();
        QMessageBox::warning(this, QStringLiteral("Erreur Oracle"), err);
        return;
    }

    QMessageBox::information(this, QStringLiteral("Affectation réussie"),
        QStringLiteral("L'agent a été affecté à l'intervention (AGENT.ID_INTERVENTION mis à jour)."));
    chargerInterventionsAffectation();
    m_agentsRecommandesModel->removeRows(0, m_agentsRecommandesModel->rowCount());
    m_affectationInfo->setText(QStringLiteral("Affectation enregistrée dans Oracle."));
    m_btnAffecter->setEnabled(false);
    if (m_chargePage)
        m_chargePage->actualiser();
}
