#pragma once
#include <QList>
#include <functional>
#include <optional>
#include <QString>
#include <QStringList>
#include <QDialog>
#include <QWidget>

class QLabel;
class QLineEdit;
class QPushButton;
class QShowEvent;
class QStandardItemModel;
class QTableView;

// ---------------------------------------------------------------
//  Entité FOURNISSEUR  (table FOURNISSEUR de la base Oracle)
//  FOURNISSEUR(id_fournisseur, nom, contact, telephone, email, adresse)
//  (modèle physique donné par l'enseignante)
//
//  Architecture modèle-vue : TOUTES les requêtes SQL sont ici
//  (Sources/fournisseur.cpp). Aucune requête dans la page ni dans le
//  repository. Toutes les requêtes sont PRÉPARÉES (prepare + bindValue).
// ---------------------------------------------------------------
struct Fournisseur {
    int     id = 0;                      // 0 = nouveau fournisseur
    QString nom;
    QString contact;
    QString telephone;
    QString email;
    QString adresse;

    // ---------------- CRUD (Oracle) ----------------
    // Chaque méthode retourne true si la requête a réussi.
    // En cas d'échec, *erreur reçoit un message lisible.

    // Create : insère le fournisseur, renseigne this->id.
    bool ajouter(QString *erreur = nullptr);
    // Update : met à jour la ligne.
    bool modifier(QString *erreur = nullptr) const;
    // Delete : supprime le fournisseur.
    static bool supprimer(int id, QString *erreur = nullptr);
    // Read : tous les fournisseurs, triés par id.
    static QList<Fournisseur> afficher(QString *erreur = nullptr);

    // ---------------- Liste en mémoire (ex-repository) ----------------
    // La dernière liste lue est gardée en mémoire ; elle est relue après chaque
    // ajout / modification / suppression, puis les pages abonnées sont prévenues.
    static QList<Fournisseur>         all();
    static std::optional<Fournisseur> find(int id);
    static int     add(Fournisseur f);                   // nouvel id, ou -1
    static bool    update(const Fournisseur &f);
    static bool    remove(int id, QString *erreur = nullptr);
    static bool    reload();                             // relit la table FOURNISSEUR
    static QString lastError();                          // pourquoi la lecture a échoué
    static void    subscribe(std::function<void()> cb);  // appelé après chaque modification
};

#ifndef SMARTSUPPLY_H
#define SMARTSUPPLY_H



// ---------------------------------------------------------------
//  Formulaire Ajouter / Modifier (même principe que EquipmentDialog :
//  le dialogue ne touche pas à la base, il renvoie result() à la page)
// ---------------------------------------------------------------
class FournisseurDialog : public QDialog
{
    Q_OBJECT
public:
    FournisseurDialog(const Fournisseur &f, QWidget *parent = nullptr);
    Fournisseur result() const { return m_f; }
    void accept() override;

private:
    Fournisseur m_f;

    QLineEdit *m_nom, *m_contact, *m_telephone, *m_email, *m_adresse;
    QLabel    *m_errorLabel;
};

// ---------------------------------------------------------------
//  SmartSupply : page "Fournisseurs"
//    - KPI row (fournisseurs / équipements fournis / sans équipement)
//    - Tableau CRUD avec recherche (centre)
//    - Panneau détail avec les équipements fournis (droite)
// ---------------------------------------------------------------
class SmartSupply : public QWidget
{
    Q_OBJECT
public:
    explicit SmartSupply(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *e) override;   // relit la base à chaque affichage de l'onglet

private slots:
    void refresh();
    void applyFilters();
    void updateDetail();
    void onAdd();
    void onEdit();
    void onDelete();

private:
    int  currentId() const;   // id de la ligne sélectionnée (-1 si aucune)
    void selectById(int id);

    QLabel *m_errBanner;

    // KPIs
    QLabel *m_kpiTotal, *m_kpiEquip, *m_kpiLibres;

    // Recherche
    QLineEdit *m_search;

    // Tableau
    QTableView         *m_table;
    QStandardItemModel *m_model;

    // Actions
    QPushButton *m_btnEdit, *m_btnDelete;

    // Panneau détail
    QLabel *m_detailTitle, *m_detailBody;
};

#endif // SMARTSUPPLY_H
