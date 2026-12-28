#include "connection.h"

#include <QDebug>
#include <QSqlError>
#include <QSqlQuery>
#include <QStringList>

Connection::Connection() {
    // Connexion par defaut de Qt : toutes les QSqlQuery du projet l'utilisent.
    db = QSqlDatabase::addDatabase("QODBC");
}

Connection::~Connection() {
    if (db.isOpen()) {
        db.close();
    }
}

Connection& Connection::createInstance() {
    static Connection instance;
    return instance;
}

bool Connection::createConnection() {
    m_lastError.clear();

    // 1) Le pilote Qt « QODBC » doit exister (plugin qsqlodbc installe avec Qt).
    if (!QSqlDatabase::isDriverAvailable("QODBC")) {
        m_lastError = QStringLiteral("Le pilote Qt « QODBC » est introuvable.\n"
                                     "Pilotes disponibles : %1\n"
                                     "Installez le module Qt « Qt SQL / ODBC » ou utilisez le kit MinGW 64 bits.")
                          .arg(QSqlDatabase::drivers().join(QStringLiteral(", ")));
        qDebug() << "Echec de la connexion :" << m_lastError;
        return false;
    }

    // 2) Deja ouverte (ex. 2e appel) : rien a refaire.
    if (db.isOpen()) {
        return true;
    }

    db.setDatabaseName("source2A");   // source de donnees ODBC (64 bits)
    db.setUserName("meteo5");
    db.setPassword("meteo5");

    if (!db.open()) {
        m_lastError = db.lastError().text()
                    + QStringLiteral("\n\nA verifier :\n"
                                     " - source ODBC 64 bits nommee « source2A » (Administrateur ODBC 64 bits)\n"
                                     " - services Windows OracleServiceXE et OracleXETNSListener demarres\n"
                                     " - utilisateur meteo5 / mot de passe meteo5 (SQL/00_create_user.sql)");
        qDebug() << "Echec de la connexion :" << m_lastError;
        return false;
    }

    // 3) Test reel : une requete simple doit repondre.
    QSqlQuery test(db);
    if (!test.exec("SELECT 1 FROM DUAL")) {
        m_lastError = QStringLiteral("Connexion ouverte mais la requete de test a echoue :\n")
                    + test.lastError().text();
        qDebug() << "Echec de la connexion :" << m_lastError;
        db.close();
        return false;
    }

    qDebug() << "Connexion Oracle etablie (utilisateur meteo5)";
    return true;
}
