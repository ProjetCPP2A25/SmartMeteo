#include "arduinodialog.h"
#include "interventionservice.h"
#include "interventiontheme.h"

#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

ArduinoDialog::ArduinoDialog(QWidget *parent) : QDialog(parent)
{
    setStyleSheet(InterventionTheme::styleSheet());
    setWindowTitle(tr("Capteur Arduino — alerte canicule"));
    resize(640, 640);

    m_bridge = new ArduinoBridge(this);
    connect(m_bridge, &ArduinoBridge::trameRecue, this, &ArduinoDialog::onTrame);
    connect(m_bridge, &ArduinoBridge::ligneInvalide, this, &ArduinoDialog::onLigneInvalide);
    connect(m_bridge, &ArduinoBridge::erreur, this, [this](const QString &m) {
        setConnecte(false);
        log(tr("Erreur série : %1").arg(m));
    });

    // --- connexion ---
    m_ports = new QComboBox;
    m_baud = new QComboBox;
    m_baud->addItems({QStringLiteral("9600"), QStringLiteral("19200"), QStringLiteral("115200")});
    auto *btnRefresh = new QPushButton(tr("Actualiser"));
    connect(btnRefresh, &QPushButton::clicked, this, &ArduinoDialog::onActualiserPorts);
    m_btnConnect = new QPushButton(tr("Connecter"));
    m_btnConnect->setObjectName(QStringLiteral("ok"));
    connect(m_btnConnect, &QPushButton::clicked, this, &ArduinoDialog::onConnecter);

    auto *connRow = new QHBoxLayout;
    connRow->addWidget(new QLabel(tr("Port :")));
    connRow->addWidget(m_ports, 1);
    connRow->addWidget(btnRefresh);
    connRow->addWidget(new QLabel(tr("Baud :")));
    connRow->addWidget(m_baud);
    connRow->addWidget(m_btnConnect);

    // --- affichage en direct ---
    m_lblTemp = new QLabel(QStringLiteral("-- °C"));
    m_lblTemp->setStyleSheet(QStringLiteral("font-size:42px;font-weight:700;"));
    m_lblTemp->setAlignment(Qt::AlignCenter);
    m_lblZone = new QLabel(tr("Zone : --"));
    m_lblEtat = new QLabel(tr("Déconnecté"));
    auto *liveBox = new QGroupBox(tr("Mesure en direct"));
    auto *liveLay = new QVBoxLayout(liveBox);
    liveLay->addWidget(m_lblTemp);
    auto *sub = new QHBoxLayout;
    sub->addWidget(m_lblZone);
    sub->addStretch();
    sub->addWidget(m_lblEtat);
    liveLay->addLayout(sub);

    // --- simulation (sans carte) ---
    m_simZone = new QComboBox;
    for (const ZoneItem &z : InterventionService::zones())
        m_simZone->addItem(z.nom, z.id);
    m_simTemp = new QDoubleSpinBox;
    m_simTemp->setRange(-20, 80);
    m_simTemp->setDecimals(1);
    m_simTemp->setValue(42.5);
    m_simTemp->setSuffix(QStringLiteral(" °C"));
    auto *btnSim = new QPushButton(tr("Simuler une alerte"));
    btnSim->setObjectName(QStringLiteral("warn"));
    connect(btnSim, &QPushButton::clicked, this, &ArduinoDialog::onSimuler);
    auto *simBox = new QGroupBox(tr("Test sans carte Arduino"));
    auto *simLay = new QHBoxLayout(simBox);
    simLay->addWidget(m_simZone, 1);
    simLay->addWidget(m_simTemp);
    simLay->addWidget(btnSim);

    m_log = new QPlainTextEdit;
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(500);

    auto *root = new QVBoxLayout(this);
    root->addLayout(connRow);
    root->addWidget(liveBox);
    root->addWidget(simBox);
    root->addWidget(new QLabel(tr("Journal")));
    root->addWidget(m_log, 1);

    onActualiserPorts();
    log(tr("Format attendu : ALERTE;ZONE=3;TEMP=42.5  (MESURE;... pour une simple mesure)"));
}

void ArduinoDialog::log(const QString &texte)
{
    m_log->appendPlainText(QStringLiteral("[%1] %2").arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")), texte));
}

void ArduinoDialog::setConnecte(bool on)
{
    m_btnConnect->setText(on ? tr("Déconnecter") : tr("Connecter"));
    m_ports->setEnabled(!on);
    m_baud->setEnabled(!on);
    m_lblEtat->setText(on ? tr("Connecté") : tr("Déconnecté"));
}

void ArduinoDialog::onActualiserPorts()
{
    const QString courant = m_ports->currentText();
    m_ports->clear();
    m_ports->addItems(ArduinoBridge::portsDisponibles());
    const int k = m_ports->findText(courant);
    if (k >= 0) m_ports->setCurrentIndex(k);
}

void ArduinoDialog::onConnecter()
{
    if (m_bridge->estOuvert()) {
        m_bridge->fermer();
        setConnecte(false);
        log(tr("Port fermé."));
        return;
    }
    if (m_ports->currentText().isEmpty()) {
        QMessageBox::warning(this, tr("Arduino"), tr("Aucun port série détecté. Branchez l'Arduino (USB) puis cliquez sur « Actualiser »."));
        return;
    }
    QString err;
    if (!m_bridge->ouvrir(m_ports->currentText(), m_baud->currentText().toInt(), &err)) {
        QMessageBox::critical(this, tr("Arduino"),
                              tr("Impossible d'ouvrir %1 :\n%2\n\n(Fermez le Moniteur série de l'IDE Arduino : il occupe le port.)")
                                  .arg(m_ports->currentText(), err));
        return;
    }
    setConnecte(true);
    log(tr("Connecté à %1 (%2 bauds).").arg(m_ports->currentText(), m_baud->currentText()));
}

void ArduinoDialog::onTrame(const ArduinoBridge::Trame &t, const QString &brut)
{
    m_lblTemp->setText(QStringLiteral("%1 °C").arg(t.temp, 0, 'f', 1));
    m_lblTemp->setStyleSheet(QStringLiteral("font-size:42px;font-weight:700;color:%1;")
                                 .arg(t.type == QLatin1String("ALERTE") ? QStringLiteral("#E05A5B") : QStringLiteral("#3FC98F")));
    m_lblZone->setText(tr("Zone : %1").arg(t.zone));

    if (t.type != QLatin1String("ALERTE"))
        return;                                  // simple mesure : affichage seulement

    log(tr("Reçu : %1").arg(brut));
    const AlerteResult r = InterventionService::creerDepuisAlerte(t.zone, t.temp);
    if (!r.ok) {
        log(tr("Échec base de données : %1").arg(r.message));
        return;
    }
    log(r.message);
    if (r.creee || r.idIntervention > 0)
        emit interventionCreee(r.idIntervention);
}

void ArduinoDialog::onLigneInvalide(const QString &brut)
{
    log(tr("Trame ignorée (format invalide) : %1").arg(brut));
}

void ArduinoDialog::onSimuler()
{
    const int zone = m_simZone->currentData().toInt();
    if (zone <= 0) {
        QMessageBox::warning(this, tr("Simulation"), tr("Aucune zone disponible."));
        return;
    }
    m_bridge->injecter(QStringLiteral("ALERTE;ZONE=%1;TEMP=%2")
                           .arg(zone).arg(m_simTemp->value(), 0, 'f', 1));
}
