#include "metiersfournisseurs.h"
#include "logo.h"
#include <QDateTime>
#include <QTextDocument>
#include <QUrl>
#include "planificationlivraisons.h"

#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QDate>
#include <QSystemTrayIcon>
#include <QApplication>
#include <QIcon>
#include <QStyle>
#include <QTimer>
#include <QWidget>
#include <QDebug>
#include <QFileDialog>
#include <QPdfWriter>
#include <QPainter>
#include <QPageSize>
#include <QFont>
#include <QFontMetrics>
#include <QStringList>
#include <QRect>

MetiersFournisseurs::MetiersFournisseurs(QObject *parent)
    : QObject(parent),
    timerAlertes(new QTimer(this)),
    trayIcon(nullptr)
{
    initialiserAlertesContrats();
}

MetiersFournisseurs::~MetiersFournisseurs()
{
    if (timerAlertes)
        timerAlertes->stop();
}

QSqlQueryModel *MetiersFournisseurs::rechercherParNom(
    const QString &nom)
{
    QSqlQuery query;

    query.prepare(
        "SELECT ID_FOURNISSEUR, NOM, EMAIL, TELEPHONE, "
        "ADRESSE, MATRICULE_FISCAL, VILLE, "
        "DATE_DEBUT_CONTRAT, DATE_FIN_CONTRAT "
        "FROM FOURNISSEUR "
        "WHERE UPPER(NOM) LIKE UPPER(:nom) "
        "ORDER BY NOM"
        );

    query.bindValue(":nom", "%" + nom + "%");

    if (!query.exec()) {
        qDebug() << "Erreur recherche :" << query.lastError().text();
    }

    QSqlQueryModel *model = new QSqlQueryModel(this);
    model->setQuery(query);

    return model;
}

QSqlQueryModel *MetiersFournisseurs::trierParVille()
{
    QSqlQueryModel *model = new QSqlQueryModel(this);

    model->setQuery(
        "SELECT ID_FOURNISSEUR, NOM, EMAIL, TELEPHONE, "
        "ADRESSE, MATRICULE_FISCAL, VILLE, "
        "DATE_DEBUT_CONTRAT, DATE_FIN_CONTRAT "
        "FROM FOURNISSEUR "
        "ORDER BY VILLE ASC, NOM ASC"
        );

    if (model->lastError().isValid()) {
        qDebug() << "Erreur tri ville :"
                 << model->lastError().text();
    }

    return model;
}

void MetiersFournisseurs::afficherStatistiques(QWidget *parent)
{
    QSqlQuery query;

    if (!query.exec(
            "SELECT COUNT(*), COUNT(DISTINCT VILLE) "
            "FROM FOURNISSEUR")) {
        QMessageBox::critical(
            parent,
            "Erreur statistiques",
            query.lastError().text()
            );
        return;
    }

    int total = 0;
    int villes = 0;

    if (query.next()) {
        total = query.value(0).toInt();
        villes = query.value(1).toInt();
    }

    QString message =
        "STATISTIQUES FOURNISSEURS\n\n"
        "Nombre total de fournisseurs : "
        + QString::number(total)
        + "\nNombre de villes couvertes : "
        + QString::number(villes);

    QMessageBox::information(
        parent,
        "Statistiques",
        message
        );
}

void MetiersFournisseurs::exporterPDF(QWidget *parent)
{
    QString chemin = QFileDialog::getSaveFileName(
        parent,
        "Exporter les fournisseurs",
        "Liste_Fournisseurs_"
            + QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss") + ".pdf",
        "Fichiers PDF (*.pdf)"
        );

    if (chemin.isEmpty())
        return;

    if (!chemin.endsWith(".pdf", Qt::CaseInsensitive))
        chemin += ".pdf";

    QSqlQuery query;

    query.prepare(
        "SELECT NOM, EMAIL, TELEPHONE, VILLE, "
        "DATE_DEBUT_CONTRAT, DATE_FIN_CONTRAT "
        "FROM FOURNISSEUR ORDER BY NOM"
        );

    if (!query.exec()) {
        QMessageBox::critical(
            parent,
            "Erreur",
            query.lastError().text()
            );
        return;
    }

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setResolution(96);

    QPainter painter(&pdf);

    if (!painter.isActive()) {
        QMessageBox::critical(
            parent,
            "Erreur",
            "Impossible de créer le PDF."
            );
        return;
    }

    QRect page = pdf.pageLayout().paintRectPixels(
        pdf.resolution()
        );

    int x = page.left() + 30;
    int y = page.top() + 50;
    int largeur = page.width() - 60;

    QStringList entetes = {
        "Nom", "Email", "Telephone",
        "Ville", "Debut contrat", "Fin contrat"
    };

    int largeurColonne = largeur / entetes.size();
    int hauteurLigne = 35;

    painter.setFont(QFont("Arial", 16, QFont::Bold));
    painter.drawText(x, y, "Liste des fournisseurs");
    painter.drawImage(QRect(x + largeur - 70, y - 45, 70, 70), imageLogo());

    y += 45;

    auto dessinerEntetes = [&]() {
        painter.setFont(QFont("Arial", 8, QFont::Bold));

        for (int i = 0; i < entetes.size(); ++i) {
            QRect cellule(
                x + i * largeurColonne,
                y,
                largeurColonne,
                hauteurLigne
                );

            painter.drawRect(cellule);
            painter.drawText(
                cellule.adjusted(3, 3, -3, -3),
                Qt::AlignLeft | Qt::AlignVCenter,
                entetes[i]
                );
        }

        y += hauteurLigne;
        painter.setFont(QFont("Arial", 8));
    };

    dessinerEntetes();

    while (query.next()) {
        if (y + hauteurLigne > page.bottom() - 30) {
            pdf.newPage();
            painter.drawImage(QRect(x + largeur - 70, page.top() + 5, 70, 70),
                              imageLogo());   // logo sur chaque page
            y = page.top() + 95;
            dessinerEntetes();
        }

        QStringList valeurs = {
            query.value(0).toString(),
            query.value(1).toString(),
            query.value(2).toString(),
            query.value(3).toString(),
            query.value(4).toDate().toString("dd/MM/yyyy"),
            query.value(5).toDate().toString("dd/MM/yyyy")
        };

        for (int i = 0; i < valeurs.size(); ++i) {
            QRect cellule(
                x + i * largeurColonne,
                y,
                largeurColonne,
                hauteurLigne
                );

            painter.drawRect(cellule);

            painter.drawText(
                cellule.adjusted(3, 3, -3, -3),
                Qt::AlignLeft | Qt::AlignVCenter,
                painter.fontMetrics().elidedText(
                    valeurs[i],
                    Qt::ElideRight,
                    largeurColonne - 8
                    )
                );
        }

        y += hauteurLigne;
    }

    painter.end();

    QMessageBox::information(
        parent,
        "Export PDF",
        "Le PDF a été créé avec succès."
        );
}

void MetiersFournisseurs::initialiserAlertesContrats()
{
    if (QSystemTrayIcon::isSystemTrayAvailable()) {
        trayIcon = new QSystemTrayIcon(this);

        QIcon icone = QApplication::windowIcon();

        if (icone.isNull()) {
            icone = QApplication::style()->standardIcon(
                QStyle::SP_MessageBoxWarning
                );
        }

        trayIcon->setIcon(icone);
        trayIcon->setToolTip(
            "SmartSupply - Alertes contrats"
            );
        trayIcon->show();
    }

    connect(
        timerAlertes,
        &QTimer::timeout,
        this,
        &MetiersFournisseurs::verifierContrats
        );

    timerAlertes->start(60000);

    // Première vérification une fois l'application lancée
    QTimer::singleShot(1500, this, &MetiersFournisseurs::verifierContrats);
}

void MetiersFournisseurs::verifierContrats()
{
    QSqlQuery query;

    query.prepare(
        "SELECT ID_FOURNISSEUR, NOM, DATE_FIN_CONTRAT "
        "FROM FOURNISSEUR "
        "WHERE DATE_FIN_CONTRAT IS NOT NULL"
        );

    if (!query.exec()) {
        qDebug() << "Erreur alertes :"
                 << query.lastError().text();
        return;
    }

    QDate aujourdHui = QDate::currentDate();

    QStringList nouvelles;

    while (query.next()) {
        int id = query.value(0).toInt();
        QString nom = query.value(1).toString();
        QDate dateFin = query.value(2).toDate();

        if (!dateFin.isValid())
            continue;

        int jours = aujourdHui.daysTo(dateFin);

        QString titre;
        QString message;

        if (jours < 0) {
            titre = "Contrat expiré";
            message = "Le contrat de " + nom + " est expiré.";
        }
        else if (jours <= 7) {
            titre = "Urgence contrat";
            message = "Le contrat de " + nom
                      + " expire dans "
                      + QString::number(jours)
                      + " jour(s).";
        }
        else if (jours <= 15) {
            titre = "Contrat bientôt expiré";
            message = "Le contrat de " + nom
                      + " expire dans "
                      + QString::number(jours)
                      + " jours.";
        }
        else if (jours <= 30) {
            titre = "Rappel contrat";
            message = "Le contrat de " + nom
                      + " expire dans "
                      + QString::number(jours)
                      + " jours.";
        }
        else {
            continue;
        }

        QString cle = QString::number(id)
                      + "_"
                      + dateFin.toString("yyyyMMdd");

        if (alertesDejaEnvoyees.contains(cle))
            continue;

        nouvelles << message;
        alertesDejaEnvoyees.insert(cle);
    }

    const QStringList lignes = PlanificationLivraisons::retards().split('\n', Qt::SkipEmptyParts);
    for (const QString &l : lignes) {
        if (!alertesDejaEnvoyees.contains(l)) {
            nouvelles << l;
            alertesDejaEnvoyees.insert(l);
        }
    }

    if (!nouvelles.isEmpty())
        envoyerNotificationWindows("SmartSupply - Alertes", nouvelles.join("\n"));
}

void MetiersFournisseurs::envoyerNotificationWindows(
    const QString &titre,
    const QString &message)
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        qDebug() << "Notifications Windows indisponibles.";
        return;
    }

    if (!trayIcon) {
        trayIcon = new QSystemTrayIcon(this);

        trayIcon->setIcon(
            QApplication::style()->standardIcon(
                QStyle::SP_MessageBoxWarning
                )
            );

        trayIcon->setToolTip("SmartSupply");
        trayIcon->show();
    }

    trayIcon->showMessage(
        titre,
        message,
        QSystemTrayIcon::Warning,
        10000
        );
}

void MetiersFournisseurs::afficherAlertesContrats(
    QWidget *parent)
{
    QSqlQuery query;

    query.prepare(
        "SELECT NOM, DATE_FIN_CONTRAT "
        "FROM FOURNISSEUR "
        "WHERE DATE_FIN_CONTRAT IS NOT NULL "
        "ORDER BY DATE_FIN_CONTRAT"
        );

    if (!query.exec()) {
        QMessageBox::critical(
            parent,
            "Erreur alertes",
            query.lastError().text()
            );
        return;
    }

    QString message;
    QDate aujourdHui = QDate::currentDate();

    while (query.next()) {
        QString nom = query.value(0).toString();
        QDate dateFin = query.value(1).toDate();

        if (!dateFin.isValid())
            continue;

        int jours = aujourdHui.daysTo(dateFin);

        if (jours < 0) {
            message += nom + " : contrat expiré\n";
        }
        else if (jours <= 30) {
            message += nom
                       + " : expiration dans "
                       + QString::number(jours)
                       + " jour(s)\n";
        }
    }

    message += PlanificationLivraisons::retards();

    if (message.isEmpty()) {
        message = "Aucune alerte de contrat pour le moment.";
    }

    // Notification Windows ; fenêtre seulement si indisponible
    if (QSystemTrayIcon::isSystemTrayAvailable() && QSystemTrayIcon::supportsMessages())
        envoyerNotificationWindows("SmartSupply - Alertes", message);
    else
        QMessageBox::information(parent, "Alertes", message);
}

// Bon d'achat PDF d'un fournisseur (avec le logo)
void MetiersFournisseurs::genererBonAchat(QWidget *parent, int idFournisseur)
{
    QSqlQuery q;
    q.prepare("SELECT NOM, MATRICULE_FISCAL, ADRESSE, VILLE, EMAIL, TELEPHONE "
              "FROM FOURNISSEUR WHERE ID_FOURNISSEUR = :id");
    q.bindValue(":id", idFournisseur);
    if (!q.exec() || !q.next()) {
        QMessageBox::critical(parent, "Erreur", q.lastError().text());
        return;
    }

    const QDateTime maintenant = QDateTime::currentDateTime();
    const QString numero = "BA-" + maintenant.toString("yyyyMMdd-HHmmss");

    const QString chemin = QFileDialog::getSaveFileName(
        parent, "Enregistrer le bon d'achat", numero + ".pdf", "Fichiers PDF (*.pdf)");
    if (chemin.isEmpty())
        return;

    auto v = [&q](int i) { return q.value(i).toString().toHtmlEscaped(); };

    QString html =
        "<table width='100%'><tr>"
        "<td width='90'><img src='logo' width='75' height='75'></td>"
        "<td><h1 style='color:#0b6e7b; margin-bottom:0'>BON D'ACHAT</h1>"
        "<span style='color:#555555'>SmartWeather</span></td>"
        "<td align='right'><b>N° : " + numero + "</b><br>Date : "
        + maintenant.toString("dd/MM/yyyy") + "</td></tr></table><hr>"
                                              "<h3 style='color:#0b6e7b'>Fournisseur</h3>"
                                              "<table cellpadding='4'>"
                                              "<tr><td><b>Nom :</b></td><td>" + v(0) + "</td></tr>"
                 "<tr><td><b>Matricule fiscal :</b></td><td>" + v(1) + "</td></tr>"
                 "<tr><td><b>Adresse :</b></td><td>" + v(2) + ", " + v(3) + "</td></tr>"
                               "<tr><td><b>Email :</b></td><td>" + v(4) + "</td></tr>"
                 "<tr><td><b>Téléphone :</b></td><td>" + v(5) + "</td></tr></table>"
                 "<h3 style='color:#0b6e7b'>Articles commandés</h3>"
                 "<table width='100%' border='1' cellspacing='0' cellpadding='6'>"
                 "<tr bgcolor='#0b6e7b' style='color:white'>"
                 "<th>N°</th><th width='35%'>Désignation</th><th width='20%'>Code</th>"
                 "<th width='25%'>Catégorie</th><th width='10%'>Qté</th></tr>";

    for (int i = 1; i <= 10; ++i)
        html += "<tr><td align='center'>" + QString::number(i)
                + "</td><td></td><td></td><td></td><td></td></tr>";

    html += "</table><br><br><table width='100%'><tr>"
            "<td><b>Signature du responsable :</b></td>"
            "<td align='right'><b>Cachet du fournisseur :</b></td></tr></table>";

    QPdfWriter pdf(chemin);
    pdf.setPageSize(QPageSize(QPageSize::A4));
    pdf.setResolution(96);

    QTextDocument doc;
    doc.addResource(QTextDocument::ImageResource, QUrl("logo"), imageLogo());
    doc.setHtml(html);
    doc.print(&pdf);

    QMessageBox::information(parent, "Bon d'achat", "Le PDF a été créé.");
}