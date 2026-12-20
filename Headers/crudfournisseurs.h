
#ifndef CRUDFOURNISSEURS_H
#define CRUDFOURNISSEURS_H

#include <QObject>
#include <QString>
#include <QSqlQueryModel>
#include <QDate>

class CrudFournisseurs : public QObject
{
    Q_OBJECT

public:
    explicit CrudFournisseurs(QObject *parent = nullptr);

    QSqlQueryModel *afficher();

    bool ajouter(const QString &nom,
                 const QString &email,
                 const QString &telephone,
                 const QString &adresse,
                 const QString &matricule,
                 const QString &ville,
                 const QDate &dateDebut,
                 const QDate &dateFin,
                 const QString &type = QStringLiteral("Maintenance"));

    bool modifier(int id,
                  const QString &nom,
                  const QString &email,
                  const QString &telephone,
                  const QString &adresse,
                  const QString &matricule,
                  const QString &ville,
                  const QDate &dateDebut,
                  const QDate &dateFin,
                  const QString &type = QStringLiteral("Maintenance"));

    bool supprimer(int id);

    QString derniereErreur;
};

#endif // CRUDFOURNISSEURS_H
