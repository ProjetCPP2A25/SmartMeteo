
#ifndef FOURNISSEUR_H
#define FOURNISSEUR_H

#include <QString>
#include <QSqlQuery>
#include <QSqlQueryModel>

class Fournisseur
{
private:
    int id;
    QString nom;
    QString email;
    QString telephone;
    QString adresse;
    QString matricule;
    QString ville;

public:
    Fournisseur();

    Fournisseur(int, QString, QString, QString,
                QString, QString, QString);

    bool ajouter();
    QSqlQueryModel* afficher();
    bool modifier();
    bool supprimer(int);
};

#endif
