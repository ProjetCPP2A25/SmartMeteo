#include "supplier.h"
#include "logo.h"
#include "crudfournisseurs.h"
#include "metiersfournisseurs.h"
#include "planificationlivraisons.h"
#include "arduino.h"

#include <QAbstractItemView>
#include <QComboBox>
#include <QDate>
#include <QDateEdit>
#include <QDateTime>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QGridLayout>
#include <QIcon>
#include <QPixmap>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlQueryModel>
#include <QTableView>
#include <QTimer>
#include <QVBoxLayout>

static QPixmap logoApplication()
{
    return QPixmap::fromImage(imageLogo());
}

// Affiche un modèle dans le tableau et libère l'ancien
static void afficherModele(QTableView *tableau, QSqlQueryModel *model)
{
    QAbstractItemModel *ancien = tableau->model();

    const QStringList titres = {
        "ID", "Nom", "Email", "Téléphone", "Adresse",
        "Matricule fiscal", "Ville", "Début contrat", "Fin contrat"
    };
    for (int i = 0; i < titres.size(); ++i)
        model->setHeaderData(i, Qt::Horizontal, titres[i]);

    tableau->setModel(model);
    tableau->setColumnHidden(0, true);   // ID utilisé en interne, non affiché
    tableau->resizeColumnsToContents();

    if (ancien && ancien != model)
        ancien->deleteLater();
}

Supplier::Supplier(QWidget *parent)
    : QWidget(parent)
{
    crud = new CrudFournisseurs(this);
    metiers = new MetiersFournisseurs(this);
    horloge = new QTimer(this);

    construireInterface();
    appliquerStyle();

    connect(horloge, &QTimer::timeout, this, &Supplier::mettreAJourHorloge);
    horloge->start(1000);
    mettreAJourHorloge();

    actualiser();
    demarrerArduino();
}

Supplier::~Supplier()
{
}

void Supplier::demarrerArduino()
{
    arduino = new Arduino(this);

    // Zone surveillée : la première zone de la table ZONE
    QSqlQuery q;
    if (q.exec("SELECT MIN(ID_ZONE) FROM ZONE") && q.next() && !q.value(0).isNull())
        arduino->setZoneId(q.value(0).toInt());

    connect(arduino, &Arduino::mesureAir, this, [this](int valeur, const QString &niveau) {
        labelAir->setText(QString("%1  (%2)").arg(niveau).arg(valeur));
        const QString couleur = (niveau == "Bon") ? "#2ecc71"
                                : (niveau == "Moyen") ? "#f39c12" : "#ff6b6b";
        labelAir->setStyleSheet("color:" + couleur + "; font-weight:bold;");

        // Notification Windows quand l'air se dégrade
        if (niveau != dernierNiveauAir && niveau != "Bon") {
            QSystemTrayIcon *tray = new QSystemTrayIcon(QIcon(logoApplication()), this);
            tray->show();
            tray->showMessage("Qualité de l'air",
                              "Air " + niveau + " (valeur " + QString::number(valeur) + ")",
                              QSystemTrayIcon::Warning, 5000);
            QTimer::singleShot(8000, tray, &QObject::deleteLater);
        }
        dernierNiveauAir = niveau;
    });
    connect(arduino, &Arduino::erreur, this, [this](const QString &message) {
        labelAir->setText("Capteur : " + message);
        labelAir->setStyleSheet("color:#86a0b5;");
    });

    arduino->connecter();
}

void Supplier::construireInterface()
{
    setWindowTitle("Gestion des fournisseurs");
    resize(1280, 720);
    setMinimumSize(1100, 640);

    auto *racine = new QHBoxLayout(this);
    racine->setContentsMargins(0, 0, 0, 0);
    racine->setSpacing(0);

    // ---------- Menu latéral ----------
    auto *menu = new QFrame();
    menu->setObjectName("menu");
    menu->setFixedWidth(220);

    auto *layoutMenu = new QVBoxLayout(menu);
    layoutMenu->setContentsMargins(12, 24, 12, 16);
    layoutMenu->setSpacing(8);

    auto *logo = new QLabel();
    logo->setPixmap(logoApplication().scaled(
        110, 110, Qt::KeepAspectRatio, Qt::SmoothTransformation));
    setWindowIcon(QIcon(logoApplication()));
    logo->setAlignment(Qt::AlignCenter);
    layoutMenu->addWidget(logo);
    layoutMenu->addSpacing(30);

    const QStringList pages = {
        "Gestion d'emploi", "Stations && Zones", "Interventions",
        "Équipements", "Fournisseurs"
    };
    for (const QString &nomPage : pages) {
        auto *b = new QPushButton(nomPage);
        b->setObjectName("nav");
        b->setCheckable(true);
        b->setAutoExclusive(true);
        b->setChecked(nomPage == "Fournisseurs");
        b->setEnabled(nomPage == "Fournisseurs"); // autres modules à relier
        layoutMenu->addWidget(b);
    }
    layoutMenu->addStretch();
    racine->addWidget(menu);

    // ---------- Contenu ----------
    auto *contenu = new QVBoxLayout();
    contenu->setContentsMargins(24, 14, 16, 14);
    contenu->setSpacing(10);
    racine->addLayout(contenu, 1);

    // Bandeau météo (valeurs fixes)
    auto *bandeau = new QHBoxLayout();
    bandeau->setSpacing(28);

    auto ajouterMeteo = [bandeau](const QString &titre, const QString &valeur) {
        auto *bloc = new QVBoxLayout();
        bloc->setSpacing(2);
        auto *t = new QLabel(titre);
        t->setObjectName("discret");
        auto *v = new QLabel(valeur);
        v->setObjectName("meteo");
        bloc->addWidget(t);
        bloc->addWidget(v);
        bandeau->addLayout(bloc);
    };
    ajouterMeteo("Tunis · Partiellement nuageux", "22°C");
    ajouterMeteo("Humidité", "68%");
    ajouterMeteo("Vent", "18 km/h");
    ajouterMeteo("Précipitations", "0 mm");

    // Qualité de l'air (capteur MQ-135 via Arduino)
    auto *blocAir = new QVBoxLayout();
    blocAir->setSpacing(2);
    auto *titreAir = new QLabel("Qualité de l'air");
    titreAir->setObjectName("discret");
    labelAir = new QLabel("Capteur non connecté");
    labelAir->setObjectName("meteo");
    blocAir->addWidget(titreAir);
    blocAir->addWidget(labelAir);
    bandeau->addLayout(blocAir);
    bandeau->addStretch();

    dateHeure = new QLabel();
    dateHeure->setObjectName("meteo");
    bandeau->addWidget(dateHeure);

    auto *cloche = new QPushButton("🔔");
    cloche->setObjectName("cloche");
    connect(cloche, &QPushButton::clicked, this, &Supplier::afficherAlertes);
    bandeau->addWidget(cloche);
    contenu->addLayout(bandeau);

    auto *titre = new QLabel("Fournisseurs");
    titre->setObjectName("titre");
    contenu->addWidget(titre);

    auto *sousTitre = new QLabel(
        "Gestion des fournisseurs, de leurs contrats et de leur évaluation");
    sousTitre->setObjectName("discret");
    contenu->addWidget(sousTitre);

    // ---------- Cartes ----------
    totalFournisseurs = new QLabel("0");
    villesCouvertes = new QLabel("0");
    noteMoyenne = new QLabel("—");
    delaiMoyen = new QLabel("—");

    auto *cartes = new QHBoxLayout();
    cartes->setSpacing(16);

    auto ajouterCarte = [cartes](const QString &texte, QLabel *valeur) {
        auto *carte = new QFrame();
        carte->setObjectName("carte");
        carte->setFixedHeight(100);
        auto *l = new QVBoxLayout(carte);
        l->setContentsMargins(20, 12, 16, 12);
        auto *t = new QLabel(texte);
        t->setObjectName("discret");
        valeur->setObjectName("valeur");
        l->addWidget(t);
        l->addStretch();
        l->addWidget(valeur);
        cartes->addWidget(carte, 1);
    };
    ajouterCarte("Total fournisseurs", totalFournisseurs);
    ajouterCarte("Villes couvertes", villesCouvertes);
    ajouterCarte("Note moyenne", noteMoyenne);
    ajouterCarte("Délai moyen de livraison", delaiMoyen);
    contenu->addLayout(cartes);

    auto *bas = new QHBoxLayout();
    bas->setSpacing(16);
    contenu->addLayout(bas, 1);

    // ---------- Panneau liste ----------
    auto *panneauListe = new QFrame();
    panneauListe->setObjectName("carte");
    panneauListe->setFixedWidth(240);
    auto *layoutListe = new QVBoxLayout(panneauListe);
    layoutListe->setContentsMargins(14, 14, 14, 14);
    layoutListe->setSpacing(8);

    auto *titreListe = new QLabel("Fournisseurs");
    titreListe->setObjectName("section");
    recherche = new QLineEdit();
    recherche->setPlaceholderText("Rechercher ...");
    listeFournisseurs = new QListWidget();
    listeFournisseurs->setSpacing(4);

    layoutListe->addWidget(titreListe);
    layoutListe->addWidget(recherche);
    layoutListe->addWidget(listeFournisseurs, 1);
    bas->addWidget(panneauListe);

    // ---------- Panneau tableau ----------
    auto *panneauTable = new QFrame();
    panneauTable->setObjectName("carte");
    auto *layoutTable = new QVBoxLayout(panneauTable);
    layoutTable->setContentsMargins(14, 14, 14, 14);
    layoutTable->setSpacing(8);

    auto *titreTable = new QLabel("Fournisseurs");
    titreTable->setObjectName("section");
    layoutTable->addWidget(titreTable);

    auto *ligneTri = new QHBoxLayout();
    auto *labelTri = new QLabel("Trier par ville :");
    labelTri->setObjectName("discret");
    triVille = new QComboBox();
    triVille->addItems({"Aucun tri", "Ville (A → Z)"});
    triVille->setMinimumWidth(260);
    ligneTri->addWidget(labelTri);
    ligneTri->addWidget(triVille);
    ligneTri->addStretch();
    layoutTable->addLayout(ligneTri);

    tableau = new QTableView();
    tableau->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableau->setSelectionMode(QAbstractItemView::SingleSelection);
    tableau->setEditTriggers(QAbstractItemView::NoEditTriggers);
    tableau->setAlternatingRowColors(true);
    tableau->setShowGrid(false);
    tableau->verticalHeader()->setVisible(false);
    tableau->verticalHeader()->setDefaultSectionSize(32);
    tableau->horizontalHeader()->setMinimumHeight(36);
    tableau->horizontalHeader()->setStretchLastSection(true);
    tableau->setMinimumHeight(130);
    layoutTable->addWidget(tableau, 1);

    // ---------- Boutons ----------
    auto *boutons = new QGridLayout();   // 2 lignes de 4 boutons
    boutons->setSpacing(8);

    btnAlertes = new QPushButton("Alertes contrats");
    auto *btnContrat = new QPushButton("Bon d'achat");
    btnExporter = new QPushButton("Exporter PDF");
    btnStatistiques = new QPushButton("Statistiques");
    auto *btnDetails = new QPushButton("Détails");
    auto *btnLivraisons = new QPushButton("Planifier livraisons");
    connect(btnLivraisons, &QPushButton::clicked, this, [this]() {
        PlanificationLivraisons::ouvrir(this);
        mettreAJourStatistiques();
    });
    btnAjouter = new QPushButton("Ajouter");
    btnAjouter->setObjectName("principal");
    btnModifier = new QPushButton("Modifier");
    btnSupprimer = new QPushButton("Supprimer");
    btnSupprimer->setObjectName("danger");

    for (QPushButton *b : {btnAlertes, btnContrat, btnExporter, btnStatistiques,
                           btnDetails, btnAjouter, btnModifier, btnSupprimer}) {
        const int n = boutons->count();
        b->setMinimumHeight(36);
        boutons->addWidget(b, n / 4, n % 4);
    }

    boutons->addWidget(btnLivraisons, 2, 0, 1, 4);
    layoutTable->addLayout(boutons);
    bas->addWidget(panneauTable, 1);

    // ---------- Connexions ----------
    connect(btnAjouter, &QPushButton::clicked, this, &Supplier::ajouter);
    connect(btnModifier, &QPushButton::clicked, this, &Supplier::modifier);
    connect(btnSupprimer, &QPushButton::clicked, this, &Supplier::supprimer);
    connect(btnStatistiques, &QPushButton::clicked, this, &Supplier::statistiques);
    connect(btnExporter, &QPushButton::clicked, this, &Supplier::exporter);
    connect(btnAlertes, &QPushButton::clicked, this, &Supplier::afficherAlertes);

    // Détails : colonnes lues dans la ligne sélectionnée
    auto montrer = [this](const QString &entete, const QList<int> &colonnes) {
        if (idSelectionne() == -1) {
            QMessageBox::warning(this, "Attention", "Sélectionnez un fournisseur.");
            return;
        }
        const int ligne = tableau->currentIndex().row();
        QAbstractItemModel *m = tableau->model();
        QString texte;
        for (int c : colonnes) {
            const QVariant v = m->index(ligne, c).data();
            const QString valeur = (c >= 7) ? v.toDate().toString("dd/MM/yyyy")
                                            : v.toString();
            texte += m->headerData(c, Qt::Horizontal).toString()
                     + " : " + valeur + "\n";
        }
        QMessageBox::information(this, entete, texte);
    };
    connect(btnContrat, &QPushButton::clicked, this, [this]() {
        const int id = idSelectionne();
        if (id == -1)
            QMessageBox::warning(this, "Attention", "Sélectionnez un fournisseur.");
        else
            metiers->genererBonAchat(this, id);
    });
    connect(btnDetails, &QPushButton::clicked, this,
            [montrer]() { montrer("Détails", {1, 2, 3, 4, 5, 6, 7, 8}); });

    connect(recherche, &QLineEdit::textChanged, this, &Supplier::rechercher);
    connect(triVille, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (index == 1)
            trierVille();
        else
            actualiser();
    });
    connect(listeFournisseurs, &QListWidget::currentRowChanged,
            this, &Supplier::selectionnerFournisseur);
}

void Supplier::appliquerStyle()
{
    setStyleSheet(R"(
        QWidget { background: #07131f; color: #e8f1f8; font-family: "Segoe UI"; font-size: 14px; }
        QLabel { background: transparent; }
        QFrame#menu { background: #0a1a29; border-right: 1px solid #14314a; }
        QPushButton#nav { background: transparent; border: 1px solid transparent;
            text-align: left; padding: 10px 14px; font-size: 15px; color: #e8f1f8; }
        QPushButton#nav:checked { background: #143a4d; border: 1px solid #19d3c5; border-radius: 12px; }
        QFrame#carte { background: #0c2133; border: 1px solid #163750; border-radius: 16px; }
        QFrame#carte QLabel { border: none; }
        QLabel#titre { font-size: 26px; font-weight: bold; }
        QLabel#section { font-size: 17px; font-weight: bold; }
        QLabel#discret { color: #86a0b5; font-size: 15px; }
        QLabel#meteo { font-size: 18px; }
        QLabel#valeur { font-size: 28px; font-weight: bold; }
        QPushButton#cloche { background: transparent; border: none; font-size: 28px; }
        QLineEdit, QComboBox, QDateEdit { background: #0c2133; border: 1px solid #1b405c;
            border-radius: 8px; padding: 6px 10px; min-height: 22px; }
        QListWidget { background: transparent; border: none; outline: none; }
        QListWidget::item { background: #07131f; padding: 6px 10px; }
        QListWidget::item:selected { background: #143a4d; }
        QTableView { background: #0c2133; alternate-background-color: #102a40;
            border: none; selection-background-color: #18566a; }
        QHeaderView::section { background: #07131f; color: #b9cfe0; border: none;
            padding: 0 10px; font-weight: bold; }
        QPushButton { background: #0c2133; border: 1px solid #1b405c;
            border-radius: 8px; padding: 4px 10px; }
        QPushButton:hover { border-color: #19d3c5; }
        QPushButton:disabled { color: #62788a; }
        QPushButton#principal { background: #19d3c5; color: #06202a; border: none; font-weight: bold; }
        QPushButton#danger { color: #ff6b6b; border: 1px solid #a83a46; }
        QScrollBar:vertical { background: #07131f; width: 12px; }
        QScrollBar:horizontal { background: #07131f; height: 12px; }
        QScrollBar::handle { background: #3a5a72; border-radius: 6px; min-width: 30px; min-height: 30px; }
        QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
        QScrollBar::add-page, QScrollBar::sub-page { background: none; }
    )");
}

void Supplier::actualiser()
{
    if (!recherche->text().isEmpty()) {
        rechercher(recherche->text());
    } else if (triVille->currentIndex() == 1) {
        trierVille();
    } else {
        afficherModele(tableau, crud->afficher());
        remplirListeFournisseurs();
    }
    mettreAJourStatistiques();
}

void Supplier::rechercher(const QString &texte)
{
    afficherModele(tableau, metiers->rechercherParNom(texte));
    triVille->blockSignals(true);
    triVille->setCurrentIndex(0);   // la recherche trie par nom
    triVille->blockSignals(false);
    remplirListeFournisseurs();
}

void Supplier::trierVille()
{
    // La recherche et le tri sont exclusifs : on vide la recherche
    recherche->blockSignals(true);
    recherche->clear();
    recherche->blockSignals(false);

    afficherModele(tableau, metiers->trierParVille());
    remplirListeFournisseurs();
}

// La liste reflète le contenu du tableau
void Supplier::remplirListeFournisseurs()
{
    listeFournisseurs->clear();
    QAbstractItemModel *m = tableau->model();

    for (int i = 0; m && i < m->rowCount(); ++i) {
        auto *item = new QListWidgetItem(
            "●  " + m->index(i, 1).data().toString()
            + "\n     " + m->index(i, 6).data().toString());
        item->setData(Qt::UserRole, m->index(i, 0).data().toInt());
        listeFournisseurs->addItem(item);
    }

}

int Supplier::idSelectionne() const
{
    if (!tableau->selectionModel())
        return -1;

    const QModelIndex courant = tableau->currentIndex();
    if (!courant.isValid())
        return -1;

    return tableau->model()->index(courant.row(), 0).data().toInt();
}

void Supplier::selectionnerFournisseur(int ligne)
{
    QListWidgetItem *item = listeFournisseurs->item(ligne);
    if (!item || !tableau->model())
        return;

    const int id = item->data(Qt::UserRole).toInt();
    for (int i = 0; i < tableau->model()->rowCount(); ++i) {
        if (tableau->model()->index(i, 0).data().toInt() == id) {
            tableau->selectRow(i);
            break;
        }
    }
}

void Supplier::ouvrirFormulaire(bool edition)
{
    const int id = edition ? idSelectionne() : -1;
    if (edition && id == -1) {
        QMessageBox::warning(this, "Attention", "Sélectionnez un fournisseur.");
        return;
    }

    QDialog dialog(this);
    dialog.setWindowTitle(edition ? "Modifier fournisseur" : "Ajouter fournisseur");
    dialog.setMinimumWidth(480);

    auto *layout = new QVBoxLayout(&dialog);
    auto *form = new QFormLayout();

    QLineEdit nom, email, telephone, adresse, matricule, ville;
    QDateEdit dateDebut, dateFin;
    dateDebut.setCalendarPopup(true);
    dateFin.setCalendarPopup(true);
    dateDebut.setDate(QDate::currentDate());
    dateFin.setDate(QDate::currentDate().addYears(1));

    if (edition) {
        QSqlQuery query;
        query.prepare(
            "SELECT NOM, EMAIL, TELEPHONE, ADRESSE, MATRICULE_FISCAL, VILLE, "
            "DATE_DEBUT_CONTRAT, DATE_FIN_CONTRAT "
            "FROM FOURNISSEUR WHERE ID_FOURNISSEUR = :id");
        query.bindValue(":id", id);

        if (!query.exec() || !query.next()) {
            QMessageBox::critical(this, "Erreur", query.lastError().text());
            return;
        }
        nom.setText(query.value(0).toString());
        email.setText(query.value(1).toString());
        telephone.setText(query.value(2).toString());
        adresse.setText(query.value(3).toString());
        matricule.setText(query.value(4).toString());
        ville.setText(query.value(5).toString());
        if (!query.value(6).isNull())
            dateDebut.setDate(query.value(6).toDate());
        if (!query.value(7).isNull())
            dateFin.setDate(query.value(7).toDate());
    }

    form->addRow("Nom :", &nom);
    form->addRow("Email :", &email);
    form->addRow("Téléphone :", &telephone);
    form->addRow("Adresse :", &adresse);
    form->addRow("Matricule fiscal :", &matricule);
    form->addRow("Ville :", &ville);
    form->addRow("Début contrat :", &dateDebut);
    form->addRow("Fin contrat :", &dateFin);
    layout->addLayout(form);

    auto *boutons = new QDialogButtonBox(
        QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    layout->addWidget(boutons);
    connect(boutons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(boutons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    if (dialog.exec() != QDialog::Accepted)
        return;

    if (nom.text().trimmed().isEmpty()) {
        QMessageBox::warning(this, "Validation", "Le nom est obligatoire.");
        return;
    }

    const bool ok = edition
                        ? crud->modifier(id, nom.text(), email.text(), telephone.text(),
                                         adresse.text(), matricule.text(), ville.text(),
                                         dateDebut.date(), dateFin.date())
                        : crud->ajouter(nom.text(), email.text(), telephone.text(),
                                        adresse.text(), matricule.text(), ville.text(),
                                        dateDebut.date(), dateFin.date());

    if (ok) {
        actualiser();
        QMessageBox::information(this, "Succès", "Opération effectuée.");
    } else {
        QMessageBox::critical(this, "Erreur", "L'opération a échoué :\n" + crud->derniereErreur);
    }
}

void Supplier::ajouter()
{
    ouvrirFormulaire(false);
}

void Supplier::modifier()
{
    ouvrirFormulaire(true);
}

void Supplier::supprimer()
{
    const int id = idSelectionne();
    if (id == -1) {
        QMessageBox::warning(this, "Attention", "Sélectionnez un fournisseur.");
        return;
    }
    if (QMessageBox::question(this, "Confirmation",
                              "Voulez-vous vraiment supprimer ce fournisseur ?")
        != QMessageBox::Yes)
        return;

    if (crud->supprimer(id))
        actualiser();
    else
        QMessageBox::critical(this, "Erreur", "Suppression impossible :\n" + crud->derniereErreur);
}

void Supplier::mettreAJourStatistiques()
{
    delaiMoyen->setText(PlanificationLivraisons::delaiMoyen());

    QSqlQuery query;
    if (query.exec("SELECT COUNT(*), COUNT(DISTINCT UPPER(VILLE)) FROM FOURNISSEUR")
        && query.next()) {
        totalFournisseurs->setText(query.value(0).toString());
        villesCouvertes->setText(query.value(1).toString());
    }
}

void Supplier::statistiques()
{
    metiers->afficherStatistiques(this);
}

void Supplier::exporter()
{
    metiers->exporterPDF(this);
}

void Supplier::mettreAJourHorloge()
{
    dateHeure->setText(QLocale(QLocale::French).toString(
        QDateTime::currentDateTime(), "ddd d MMM yyyy    HH:mm"));
}

void Supplier::afficherAlertes()
{
    metiers->afficherAlertesContrats(this);
}