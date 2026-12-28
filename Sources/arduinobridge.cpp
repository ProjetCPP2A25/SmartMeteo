#include "arduinobridge.h"

#include <QSerialPortInfo>

ArduinoBridge::ArduinoBridge(QObject *parent) : QObject(parent)
{
    connect(&m_port, &QSerialPort::readyRead, this, &ArduinoBridge::onReadyRead);
    connect(&m_port, &QSerialPort::errorOccurred, this, &ArduinoBridge::onError);
}

ArduinoBridge::~ArduinoBridge()
{
    fermer();
}

QStringList ArduinoBridge::portsDisponibles()
{
    QStringList l;
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &p : ports)
        l << p.portName();
    return l;
}

bool ArduinoBridge::ouvrir(const QString &port, qint32 baud, QString *err)
{
    fermer();
    m_port.setPortName(port);
    m_port.setBaudRate(baud);
    m_port.setDataBits(QSerialPort::Data8);
    m_port.setParity(QSerialPort::NoParity);
    m_port.setStopBits(QSerialPort::OneStop);
    m_port.setFlowControl(QSerialPort::NoFlowControl);
    if (!m_port.open(QIODevice::ReadOnly)) {
        if (err) *err = m_port.errorString();
        return false;
    }
    m_tampon.clear();
    return true;
}

void ArduinoBridge::fermer()
{
    if (m_port.isOpen())
        m_port.close();
    m_tampon.clear();
}

void ArduinoBridge::onReadyRead()
{
    m_tampon += m_port.readAll();
    int pos;
    while ((pos = m_tampon.indexOf('\n')) >= 0) {
        const QString ligne = QString::fromUtf8(m_tampon.left(pos)).trimmed();
        m_tampon.remove(0, pos + 1);
        if (!ligne.isEmpty())
            traiterLigne(ligne);
    }
    if (m_tampon.size() > 4096)      // ligne sans fin : on repart de zéro
        m_tampon.clear();
}

void ArduinoBridge::onError(QSerialPort::SerialPortError e)
{
    // ResourceError : câble USB débranché pendant la lecture.
    if (e == QSerialPort::ResourceError || e == QSerialPort::DeviceNotFoundError || e == QSerialPort::PermissionError) {
        const QString msg = m_port.errorString();
        fermer();
        emit erreur(msg);
    }
}

void ArduinoBridge::injecter(const QString &ligne)
{
    traiterLigne(ligne.trimmed());
}

void ArduinoBridge::traiterLigne(const QString &ligne)
{
    const Trame t = parse(ligne);
    if (t.valide)
        emit trameRecue(t, ligne);
    else
        emit ligneInvalide(ligne);
}

ArduinoBridge::Trame ArduinoBridge::parse(const QString &ligne)
{
    Trame t;
    const QStringList parts = ligne.trimmed().split(QLatin1Char(';'), Qt::SkipEmptyParts);
    if (parts.size() < 3) return t;

    const QString type = parts.first().trimmed().toUpper();
    if (type != QLatin1String("MESURE") && type != QLatin1String("ALERTE")) return t;

    bool hasZone = false, hasTemp = false;
    for (int k = 1; k < parts.size(); ++k) {
        const int eq = parts.at(k).indexOf(QLatin1Char('='));
        if (eq <= 0) return Trame();
        const QString key = parts.at(k).left(eq).trimmed().toUpper();
        QString val = parts.at(k).mid(eq + 1).trimmed();
        val.replace(QLatin1Char(','), QLatin1Char('.'));       // « 42,5 » accepté
        bool ok = false;
        if (key == QLatin1String("ZONE")) {
            t.zone = val.toInt(&ok);
            if (!ok || t.zone <= 0) return Trame();
            hasZone = true;
        } else if (key == QLatin1String("TEMP")) {
            t.temp = val.toDouble(&ok);
            if (!ok || t.temp < -50 || t.temp > 100) return Trame();   // valeur aberrante du capteur
            hasTemp = true;
        }   // toute autre clé (ex. HUM d'un ancien firmware) est ignorée
    }
    if (!hasZone || !hasTemp) return Trame();
    t.type = type;
    t.valide = true;
    return t;
}
