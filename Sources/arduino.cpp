#include "arduino.h"
#include <QSerialPortInfo>
#include <QSqlQuery>
#include <QSqlError>

Arduino::Arduino(QObject *parent) : QObject(parent)
{
    connect(&m_port, &QSerialPort::readyRead, this, &Arduino::lireDonnees);
}

bool Arduino::connecter()
{
    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : ports) {
        bool arduino = (info.vendorIdentifier() == 0x2341)               // Arduino officiel
                       || info.description().contains("Arduino", Qt::CaseInsensitive)
                       || info.description().contains("CH340", Qt::CaseInsensitive);
        if (!arduino) continue;

        m_port.setPort(info);
        m_port.setBaudRate(QSerialPort::Baud9600);          // meme valeur que Serial.begin(9600)
        m_port.setDataBits(QSerialPort::Data8);
        m_port.setParity(QSerialPort::NoParity);
        m_port.setStopBits(QSerialPort::OneStop);
        if (m_port.open(QIODevice::ReadOnly)) {
            m_nbCalib = 0; m_sommeCalib = 0; m_reference = 0;
            return true;
        }
        emit erreur("Port " + info.portName() + " occupe (fermez le Moniteur Serie de l'IDE Arduino).");
        return false;
    }
    emit erreur("Aucun Arduino detecte. Verifiez le cable USB.");
    return false;
}

void Arduino::deconnecter() { if (m_port.isOpen()) m_port.close(); }
bool Arduino::estConnecte() const { return m_port.isOpen(); }

QString Arduino::niveauPourValeur(int valeur, double reference)
{
    if (reference <= 0) return "Bon";
    if (valeur < reference * 1.3) return "Bon";
    if (valeur < reference * 1.8) return "Moyen";
    return "Mauvais";
}

void Arduino::lireDonnees()
{
    m_tampon += m_port.readAll();
    int fin;
    while ((fin = m_tampon.indexOf('\n')) != -1) {
        const QString ligne = QString::fromUtf8(m_tampon.left(fin)).trimmed();
        m_tampon.remove(0, fin + 1);
        if (!ligne.startsWith("AIR:")) continue;

        bool ok = false;
        const int valeur = ligne.mid(4).toInt(&ok);
        if (!ok) continue;

        // Calibration : les 10 premieres mesures donnent la reference "air propre"
        if (m_nbCalib < 10) {
            m_sommeCalib += valeur;
            if (++m_nbCalib == 10) m_reference = m_sommeCalib / 10.0;
            continue;
        }

        const QString niveau = niveauPourValeur(valeur, m_reference);
        emit mesureAir(valeur, niveau);

        // Ecriture Oracle seulement si le niveau change ou toutes les 10 s (pas 1 fois/seconde)
        const QDateTime now = QDateTime::currentDateTime();
        if (m_idZone >= 0 &&
            (niveau != m_dernierNiveau || !m_derniereEcriture.isValid()
             || m_derniereEcriture.secsTo(now) >= 10)) {
            QString err;
            if (!enregistrerMesure(m_idZone, niveau, &err)) emit erreur(err);
            m_dernierNiveau = niveau;
            m_derniereEcriture = now;
        }
    }
}

bool Arduino::enregistrerMesure(int idZone, const QString &niveau, QString *erreur)
{
    QSqlQuery q;
    q.prepare("UPDATE ZONE SET QUALITE_AIR = :q, DATE_MESURE = :d WHERE ID_ZONE = :id");
    q.bindValue(":q", niveau);
    q.bindValue(":d", QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")); // 19 car. <= VARCHAR2(20)
    q.bindValue(":id", idZone);
    if (!q.exec()) {
        if (erreur) *erreur = q.lastError().text();
        return false;
    }
    return true;
}