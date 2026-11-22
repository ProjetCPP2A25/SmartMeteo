#pragma once
#include <QString>

// ====== Paramètres SMTP (à modifier) ======
// Gmail : activer la validation en 2 étapes puis créer un "Mot de passe d'application"
// (compte Google > Sécurité > Mots de passe des applications).
namespace MailConfig {
inline const QString host     = QStringLiteral("smtp.gmail.com");
inline const quint16 port     = 465;                       // SSL direct
inline const QString user     = QStringLiteral("votre.adresse@gmail.com");
inline const QString password = QStringLiteral("xxxx xxxx xxxx xxxx");
inline const QString fromName = QStringLiteral("Smart Weather");
}
