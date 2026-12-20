#include "planificationlivraisons.h"

#include <QComboBox>
#include <QDateEdit>
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSqlError>
#include <QSqlQuery>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMap>
#include <QSettings>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>
#include <QtMath>

// Les livraisons sont enregistrées localement avec QSettings
// (registre Windows) : aucune table n'est ajoutée dans Oracle.
static QJsonArray lire()
{
    QSettings s("SmartSupply", "SmartSupply");
    return QJsonDocument::fromJson(s.value("livraisons").toByteArray()).array();
}

static void enregistrer(const QJsonArray &liste)
{
    QSettings s("SmartSupply", "SmartSupply");
    s.setValue("livraisons", QJsonDocument(liste).toJson(QJsonDocument::Compact));
}

static QDate versDate(const QJsonObject &o, const char *cle)
{
    return QDate::fromString(o.value(QLatin1String(cle)).toString(), Qt::ISODate);
}

// Noms des fournisseurs existants (lecture seule dans Oracle)
static QMap<int, QString> fournisseurs()
{
    QMap<int, QString> noms;
    QSqlQuery q("SELECT ID_FOURNISSEUR, NOM FROM FOURNISSEUR");
    while (q.next())
        noms.insert(q.value(0).toInt(), q.value(1).toString());
    return noms;
}

// Délai moyen réel en jours ; -1 sans historique. id = -1 : tous
static double moyenne(int id)
{
    const auto noms = fournisseurs();
    double total = 0;
    int n = 0;
    for (const QJsonValue &v : lire()) {
        const QJsonObject o = v.toObject();
        const int f = o["fournisseur"].toInt();
        const QDate reelle = versDate(o, "reelle");
        if (noms.contains(f) && (id == -1 || f == id) && reelle.isValid()) {
            total += versDate(o, "commande").daysTo(reelle);
            ++n;
        }
    }
    return n ? total / n : -1;
}

QDate PlanificationLivraisons::proposerDate(int idFournisseur, const QDate &commande)
{
    const double m = moyenne(idFournisseur);
    const int delai = m < 0 ? 7 : qMax(1, qCeil(m));
    const auto noms = fournisseurs();
    const QJsonArray liste = lire();

    QDate date = commande.addDays(delai);
    for (int essai = 0; essai < 60; ++essai, date = date.addDays(1)) {
        if (date.dayOfWeek() == Qt::Sunday)
            continue;
        int charge = 0;
        for (const QJsonValue &v : liste) {
            const QJsonObject o = v.toObject();
            if (noms.contains(o["fournisseur"].toInt())
                && !versDate(o, "reelle").isValid() && versDate(o, "prevue") == date)
                ++charge;
        }
        if (charge < 3)
            break;
    }
    return date;
}

QString PlanificationLivraisons::delaiMoyen()
{
    const double m = moyenne(-1);
    return m < 0 ? QString("—") : QString::number(m, 'f', 1) + " j";
}

QString PlanificationLivraisons::retards()
{
    const auto noms = fournisseurs();
    QString texte;
    for (const QJsonValue &v : lire()) {
        const QJsonObject o = v.toObject();
        const int f = o["fournisseur"].toInt();
        if (noms.contains(f) && !versDate(o, "reelle").isValid()
            && versDate(o, "prevue") < QDate::currentDate())
            texte += "Livraison en retard : " + o["produit"].toString()
                     + " (" + noms[f] + ")\n";
    }
    return texte;
}

void PlanificationLivraisons::ouvrir(QWidget *parent)
{
    QDialog d(parent);
    d.setWindowTitle("Planification des livraisons");
    d.resize(820, 560);

    auto *layout = new QVBoxLayout(&d);
    auto *form = new QFormLayout();
    auto *fournisseur = new QComboBox();
    auto *produit = new QLineEdit();
    auto *commande = new QDateEdit(QDate::currentDate());
    auto *prevue = new QDateEdit();
    commande->setCalendarPopup(true);
    prevue->setCalendarPopup(true);

    QSqlQuery f("SELECT ID_FOURNISSEUR, NOM FROM FOURNISSEUR ORDER BY NOM");
    while (f.next())
        fournisseur->addItem(f.value(1).toString(), f.value(0).toInt());

    form->addRow("Fournisseur :", fournisseur);
    form->addRow("Produit :", produit);
    form->addRow("Date commande :", commande);
    form->addRow("Date prévue (proposée) :", prevue);
    layout->addLayout(form);

    auto *vue = new QTableView();
    auto *modele = new QStandardItemModel(&d);
    vue->setModel(modele);
    vue->setSelectionBehavior(QAbstractItemView::SelectRows);
    vue->setSelectionMode(QAbstractItemView::SingleSelection);
    vue->setEditTriggers(QAbstractItemView::NoEditTriggers);
    vue->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    layout->addWidget(vue);

    auto charger = [modele]() {
        modele->clear();
        modele->setHorizontalHeaderLabels({"Fournisseur", "Produit", "Prévue", "Livrée"});
        const auto noms = fournisseurs();
        const QJsonArray liste = lire();
        for (int i = 0; i < liste.size(); ++i) {
            const QJsonObject o = liste[i].toObject();
            const int f = o["fournisseur"].toInt();
            if (!noms.contains(f))
                continue;
            QList<QStandardItem *> ligne = {
                new QStandardItem(noms[f]),
                new QStandardItem(o["produit"].toString()),
                new QStandardItem(versDate(o, "prevue").toString("dd/MM/yyyy")),
                new QStandardItem(versDate(o, "reelle").toString("dd/MM/yyyy"))
            };
            ligne[0]->setData(i, Qt::UserRole); // position dans la liste
            modele->appendRow(ligne);
        }
    };
    auto proposer = [=]() {
        prevue->setDate(proposerDate(fournisseur->currentData().toInt(), commande->date()));
    };
    QObject::connect(fournisseur, &QComboBox::currentIndexChanged, &d, proposer);
    QObject::connect(commande, &QDateEdit::dateChanged, &d, proposer);
    proposer();
    charger();

    auto *boutons = new QHBoxLayout();
    auto *planifier = new QPushButton("Planifier");
    auto *livree = new QPushButton("Marquer livrée");
    auto *annuler = new QPushButton("Supprimer");
    boutons->addWidget(planifier);
    boutons->addWidget(livree);
    boutons->addWidget(annuler);
    layout->addLayout(boutons);

    QObject::connect(planifier, &QPushButton::clicked, &d, [&]() {
        if (fournisseur->currentIndex() < 0 || produit->text().trimmed().isEmpty()
            || prevue->date() < commande->date()) {
            QMessageBox::warning(&d, "Validation", "Vérifiez le fournisseur, le produit et les dates.");
            return;
        }
        const int id = fournisseur->currentData().toInt();
        QSqlQuery c;
        c.prepare("SELECT DATE_FIN_CONTRAT FROM FOURNISSEUR WHERE ID_FOURNISSEUR = :id");
        c.bindValue(":id", id);
        if (c.exec() && c.next() && !c.value(0).isNull()
            && prevue->date() > c.value(0).toDate()) {
            QMessageBox::warning(&d, "Contrat", "La date prévue dépasse la fin du contrat.");
            return;
        }
        QJsonArray liste = lire();
        liste.append(QJsonObject{
            {"fournisseur", id},
            {"produit", produit->text().trimmed()},
            {"commande", commande->date().toString(Qt::ISODate)},
            {"prevue", prevue->date().toString(Qt::ISODate)}
        });
        enregistrer(liste);
        produit->clear();
        charger();
        proposer();
    });

    auto agir = [&](bool supprimer) {
        const QModelIndex i = vue->currentIndex();
        if (!i.isValid()) {
            QMessageBox::warning(&d, "Attention", "Sélectionnez une livraison.");
            return;
        }
        const int pos = modele->item(i.row(), 0)->data(Qt::UserRole).toInt();
        QJsonArray liste = lire();
        if (supprimer) {
            liste.removeAt(pos);
        } else {
            QJsonObject o = liste[pos].toObject();
            o["reelle"] = QDate::currentDate().toString(Qt::ISODate);
            liste[pos] = o;
        }
        enregistrer(liste);
        charger();
        proposer();
    };
    QObject::connect(livree, &QPushButton::clicked, &d, [&]() {
        const QModelIndex i = vue->currentIndex();
        if (i.isValid() && !modele->item(i.row(), 3)->text().isEmpty())
            return; // déjà livrée
        agir(false);
    });
    QObject::connect(annuler, &QPushButton::clicked, &d, [&]() {
        if (QMessageBox::question(&d, "Confirmation", "Supprimer cette livraison ?") == QMessageBox::Yes)
            agir(true);
    });

    d.exec();
}