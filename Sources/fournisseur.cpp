
#include "fournisseur.h"
#include <QSqlError>
#include <QDebug>


Fournisseur::Fournisseur()
{
    id = 0;
}


Fournisseur::Fournisseur(int id, QString nom, QString email,
                         QString telephone, QString adresse,
                         QString matricule, QString ville)
{
    this->id = id;
    this->nom = nom;
    this->email = email;
    this->telephone = telephone;
    this->adresse = adresse;
    this->matricule = matricule;
    this->ville = ville;
}


bool Fournisseur::ajouter()
{
    QSqlQuery query;

    query.prepare(
        "INSERT INTO FOURNISSEUR "
        "(ID_FOURNISSEUR, NOM, EMAIL, TELEPHONE, ADRESSE, MATRICULE_FISCAL, VILLE) "
        "VALUES (:id, :nom, :email, :tel, :adresse, :matricule, :ville)"
        );

    query.bindValue(":id", id);
    query.bindValue(":nom", nom);
    query.bindValue(":email", email);
    query.bindValue(":tel", telephone);
    query.bindValue(":adresse", adresse);
    query.bindValue(":matricule", matricule);
    query.bindValue(":ville", ville);

    if (!query.exec()) {
        qDebug() << "Erreur ajout :" << query.lastError().text();
        return false;
    }

    return true;
}


QSqlQueryModel* Fournisseur::afficher()
{
    QSqlQueryModel *model = new QSqlQueryModel();

    model->setQuery(
        "SELECT ID_FOURNISSEUR, NOM, EMAIL, TELEPHONE, "
        "ADRESSE, MATRICULE_FISCAL, VILLE "
        "FROM FOURNISSEUR ORDER BY ID_FOURNISSEUR"
        );

    if (model->lastError().isValid()) {
        qDebug() << "Erreur affichage :"
                 << model->lastError().text();
    }

    model->setHeaderData(0, Qt::Horizontal, QObject::tr("ID"));
    model->setHeaderData(1, Qt::Horizontal, QObject::tr("Nom"));
    model->setHeaderData(2, Qt::Horizontal, QObject::tr("Email"));
    model->setHeaderData(3, Qt::Horizontal, QObject::tr("Téléphone"));
    model->setHeaderData(4, Qt::Horizontal, QObject::tr("Adresse"));
    model->setHeaderData(5, Qt::Horizontal, QObject::tr("Matricule fiscal"));
    model->setHeaderData(6, Qt::Horizontal, QObject::tr("Ville"));

    return model;
}


bool Fournisseur::modifier()
{
    QSqlQuery query;

    query.prepare(
        "UPDATE FOURNISSEUR SET "
        "NOM = :nom, "
        "EMAIL = :email, "
        "TELEPHONE = :tel, "
        "ADRESSE = :adresse, "
        "MATRICULE_FISCAL = :matricule, "
        "VILLE = :ville "
        "WHERE ID_FOURNISSEUR = :id"
        );

    query.bindValue(":id", id);
    query.bindValue(":nom", nom);
    query.bindValue(":email", email);
    query.bindValue(":tel", telephone);
    query.bindValue(":adresse", adresse);
    query.bindValue(":matricule", matricule);
    query.bindValue(":ville", ville);

    if (!query.exec()) {
        qDebug() << "Erreur modification :"
                 << query.lastError().text();
        return false;
    }

    return true;
}


bool Fournisseur::supprimer(int id)
{
    QSqlQuery query;

    query.prepare(
        "DELETE FROM FOURNISSEUR "
        "WHERE ID_FOURNISSEUR = :id"
        );

    query.bindValue(":id", id);

    if (!query.exec()) {
        qDebug() << "Erreur suppression :"
                 << query.lastError().text();
        return false;
    }

    return true;
}
