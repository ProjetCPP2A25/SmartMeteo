#ifndef SUPPLIER_H
#define SUPPLIER_H

#include <QWidget>

class QLineEdit;
class QComboBox;
class QTableView;
class QPushButton;
class QLabel;
class QListWidget;
class QTimer;
class CrudFournisseurs;
class MetiersFournisseurs;
class Arduino;

class Supplier : public QWidget
{
    Q_OBJECT

public:
    explicit Supplier(QWidget *parent = nullptr);
    ~Supplier() override;

private slots:
    void actualiser();
    void rechercher(const QString &texte = QString());
    void trierVille();
    void ajouter();
    void modifier();
    void supprimer();
    void statistiques();
    void exporter();
    void selectionnerFournisseur(int ligne);
    void mettreAJourHorloge();
    void afficherAlertes();

private:
    void construireInterface();
    void appliquerStyle();
    void remplirListeFournisseurs();
    int idSelectionne() const;
    void ouvrirFormulaire(bool edition);
    void mettreAJourStatistiques();
    void demarrerArduino();

    QLineEdit *recherche = nullptr;
    QComboBox *triVille = nullptr;
    QTableView *tableau = nullptr;
    QListWidget *listeFournisseurs = nullptr;

    QLabel *dateHeure = nullptr;
    QLabel *totalFournisseurs = nullptr;
    QLabel *villesCouvertes = nullptr;
    QLabel *noteMoyenne = nullptr;
    QLabel *delaiMoyen = nullptr;
    QLabel *labelAir = nullptr;

    QPushButton *btnAjouter = nullptr;
    QPushButton *btnModifier = nullptr;
    QPushButton *btnSupprimer = nullptr;
    QPushButton *btnStatistiques = nullptr;
    QPushButton *btnExporter = nullptr;
    QPushButton *btnAlertes = nullptr;

    CrudFournisseurs *crud = nullptr;
    MetiersFournisseurs *metiers = nullptr;
    QTimer *horloge = nullptr;
    Arduino *arduino = nullptr;
    QString dernierNiveauAir;
};

#endif