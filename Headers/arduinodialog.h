#pragma once
#include "arduinobridge.h"

#include <QDialog>

class QComboBox;
class QDoubleSpinBox;
class QLabel;
class QPlainTextEdit;
class QPushButton;

// Fenêtre « Capteur Arduino » : connexion au port série, affichage de la température en direct,
// création automatique d'une intervention (INSERT Oracle) quand une trame ALERTE arrive.
class ArduinoDialog : public QDialog {
    Q_OBJECT
public:
    explicit ArduinoDialog(QWidget *parent = nullptr);

signals:
    void interventionCreee(int idIntervention);

private slots:
    void onConnecter();
    void onActualiserPorts();
    void onTrame(const ArduinoBridge::Trame &t, const QString &brut);
    void onLigneInvalide(const QString &brut);
    void onSimuler();

private:
    void log(const QString &texte);
    void setConnecte(bool on);

    ArduinoBridge *m_bridge = nullptr;
    QComboBox *m_ports = nullptr, *m_baud = nullptr, *m_simZone = nullptr;
    QDoubleSpinBox *m_simTemp = nullptr;
    QPushButton *m_btnConnect = nullptr;
    QLabel *m_lblTemp = nullptr, *m_lblZone = nullptr, *m_lblEtat = nullptr;
    QPlainTextEdit *m_log = nullptr;
};
