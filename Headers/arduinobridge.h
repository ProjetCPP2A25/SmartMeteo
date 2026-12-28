#pragma once
#include <QByteArray>
#include <QObject>
#include <QSerialPort>
#include <QString>
#include <QStringList>

// Pont série Arduino -> Qt (scénario « Input »).
//
// Trames envoyées par l'Arduino (une par ligne, terminée par \n) :
//     MESURE;ZONE=3;TEMP=31.5      mesure périodique
//     ALERTE;ZONE=3;TEMP=42.5      seuil dépassé -> création d'une intervention
class ArduinoBridge : public QObject {
    Q_OBJECT
public:
    struct Trame {
        bool valide = false;
        QString type;        // « MESURE » ou « ALERTE »
        int zone = 0;
        double temp = 0.0;
    };

    explicit ArduinoBridge(QObject *parent = nullptr);
    ~ArduinoBridge() override;

    static Trame parse(const QString &ligne);        // pure : testable sans carte
    static QStringList portsDisponibles();

    bool ouvrir(const QString &port, qint32 baud, QString *err = nullptr);
    void fermer();
    bool estOuvert() const { return m_port.isOpen(); }

    // Injecte une ligne comme si elle venait du port série (mode simulation, sans carte).
    void injecter(const QString &ligne);

signals:
    void trameRecue(const ArduinoBridge::Trame &t, const QString &brut);
    void ligneInvalide(const QString &brut);
    void erreur(const QString &message);

private slots:
    void onReadyRead();
    void onError(QSerialPort::SerialPortError e);

private:
    void traiterLigne(const QString &ligne);

    QSerialPort m_port;
    QByteArray m_tampon;
};
