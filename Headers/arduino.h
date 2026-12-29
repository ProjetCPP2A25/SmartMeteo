#ifndef ARDUINO_H
#define ARDUINO_H

#include <QObject>
#include <QSerialPort>
#include <QString>
#include <QDateTime>

// Lit le capteur MQ-135 envoye par l'Arduino ("AIR:<valeur>") et met a jour une zone.
class Arduino : public QObject
{
    Q_OBJECT
public:
    explicit Arduino(QObject *parent = nullptr);
    bool connecter();                    // detecte automatiquement le port de l'Arduino
    void deconnecter();
    bool estConnecte() const;

    void setZoneId(int idZone) { m_idZone = idZone; }   // zone surveillee
    static QString niveauPourValeur(int valeur, double reference);

    // UPDATE ZONE SET QUALITE_AIR, DATE_MESURE WHERE ID_ZONE = id
    static bool enregistrerMesure(int idZone, const QString &niveau, QString *erreur = nullptr);

signals:
    // valeur brute (0-1023) + niveau "Bon" / "Moyen" / "Mauvais"
    void mesureAir(int valeur, const QString &niveau);
    void erreur(const QString &message);

private slots:
    void lireDonnees();

private:
    QSerialPort m_port;
    QByteArray  m_tampon;
    int         m_idZone = -1;

    // calibration : moyenne des 10 premieres mesures = air propre de reference
    double m_reference = 0;
    int    m_nbCalib = 0;
    double m_sommeCalib = 0;

    QString m_dernierNiveau;
    QDateTime m_derniereEcriture;
};

#endif // ARDUINO_H