#include "crudfournisseurs.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>

CrudFournisseurs::CrudFournisseurs(QObject *parent)
    : QObject(parent)
{
}

QSqlQueryModel *CrudFournisseurs::afficher()
{
    auto *model = new QSqlQueryModel(this);

    // Les noms de colonnes sont ceux du modele physique commun
    // (SQL/fournisseur_oracle.sql) : DATE_DEBUT et DATE_FIN.
    model->setQuery(
        "SELECT ID_FOURNISSEUR, NOM, EMAIL, TELEPHONE, ADRESSE, "
        "MATRICULE_FISCAL, VILLE, DATE_DEBUT, DATE_FIN "
        "FROM FOURNISSEUR"
        );

    if (model->lastError().isValid())
        qDebug() << "Erreur affichage :" << model->lastError().text();

    model->setHeaderData(0, Qt::Horizontal, "ID");
    model->setHeaderData(1, Qt::Horizontal, "Nom");
    model->setHeaderData(2, Qt::Horizontal, "Email");
    model->setHeaderData(3, Qt::Horizontal, "Téléphone");
    model->setHeaderData(4, Qt::Horizontal, "Adresse");
    model->setHeaderData(5, Qt::Horizontal, "Matricule fiscal");
    model->setHeaderData(6, Qt::Horizontal, "Ville");
    model->setHeaderData(7, Qt::Horizontal, "Début contrat");
    model->setHeaderData(8, Qt::Horizontal, "Fin contrat");

    return model;
}

bool CrudFournisseurs::ajouter(
    const QString &nom,
    const QString &email,
    const QString &telephone,
    const QString &adresse,
    const QString &matricule,
    const QString &ville,
    const QDate &dateDebut,
    const QDate &dateFin,
    const QString &type)
{
    if (!dateDebut.isValid() || !dateFin.isValid()
        || dateFin < dateDebut) {
        derniereErreur = "Dates de contrat invalides.";
        return false;
    }

    QSqlQuery query;

    // ID_FOURNISSEUR est rempli par le trigger TRG_FOURNISSEUR_ID.
    // TYPE est obligatoire (NOT NULL + CHECK) dans le modele commun.
    query.prepare(
        "INSERT INTO FOURNISSEUR "
        "(NOM, TYPE, EMAIL, TELEPHONE, ADRESSE, MATRICULE_FISCAL, "
        "VILLE, DATE_DEBUT, DATE_FIN) "
        "VALUES (:nom, :type, :email, :telephone, :adresse, :matricule, "
        ":ville, :dateDebut, :dateFin)"
        );

    query.bindValue(":nom", nom);
    query.bindValue(":type", type);
    query.bindValue(":email", email);
    query.bindValue(":telephone", telephone);
    query.bindValue(":adresse", adresse);
    query.bindValue(":matricule", matricule);
    query.bindValue(":ville", ville);
    query.bindValue(":dateDebut", dateDebut);
    query.bindValue(":dateFin", dateFin);

    if (!query.exec()) {
        derniereErreur = query.lastError().text();
        return false;
    }

    return true;
}

bool CrudFournisseurs::modifier(
    int id,
    const QString &nom,
    const QString &email,
    const QString &telephone,
    const QString &adresse,
    const QString &matricule,
    const QString &ville,
    const QDate &dateDebut,
    const QDate &dateFin,
    const QString &type)
{
    if (!dateDebut.isValid() || !dateFin.isValid()
        || dateFin < dateDebut) {
        derniereErreur = "Dates de contrat invalides.";
        return false;
    }

    QSqlQuery query;

    query.prepare(
        "UPDATE FOURNISSEUR SET "
        "NOM = :nom, "
        "TYPE = :type, "
        "EMAIL = :email, "
        "TELEPHONE = :telephone, "
        "ADRESSE = :adresse, "
        "MATRICULE_FISCAL = :matricule, "
        "VILLE = :ville, "
        "DATE_DEBUT = :dateDebut, "
        "DATE_FIN = :dateFin "
        "WHERE ID_FOURNISSEUR = :id"
        );

    query.bindValue(":nom", nom);
    query.bindValue(":type", type);
    query.bindValue(":email", email);
    query.bindValue(":telephone", telephone);
    query.bindValue(":adresse", adresse);
    query.bindValue(":matricule", matricule);
    query.bindValue(":ville", ville);
    query.bindValue(":dateDebut", dateDebut);
    query.bindValue(":dateFin", dateFin);
    query.bindValue(":id", id);

    if (!query.exec()) {
        derniereErreur = query.lastError().text();
        return false;
    }

    return true;
}

bool CrudFournisseurs::supprimer(int id)
{
    QSqlQuery query;

    query.prepare(
        "DELETE FROM FOURNISSEUR "
        "WHERE ID_FOURNISSEUR = :id"
        );

    query.bindValue(":id", id);

    if (!query.exec()) {
        derniereErreur = query.lastError().text();
        return false;
    }

    return true;
}