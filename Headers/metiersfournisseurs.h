#ifndef METIERSFOURNISSEURS_H
#define METIERSFOURNISSEURS_H

#include <QObject>
#include <QString>
#include <QSqlQueryModel>
#include <QSet>

class QWidget;
class QTimer;
class QSystemTrayIcon;

class MetiersFournisseurs : public QObject
{
    Q_OBJECT

public:
    explicit MetiersFournisseurs(QObject *parent = nullptr);
    ~MetiersFournisseurs();

    QSqlQueryModel *rechercherParNom(const QString &nom);
    QSqlQueryModel *trierParVille();

    void afficherStatistiques(QWidget *parent = nullptr);
    void exporterPDF(QWidget *parent = nullptr);
    void genererBonAchat(QWidget *parent, int idFournisseur);

    void initialiserAlertesContrats();
    void verifierContrats();
    void envoyerNotificationWindows(
        const QString &titre,
        const QString &message
        );
    void afficherAlertesContrats(QWidget *parent = nullptr);

private:
    QTimer *timerAlertes;
    QSystemTrayIcon *trayIcon;
    QSet<QString> alertesDejaEnvoyees;
};

#endif