#ifndef PLANIFICATIONLIVRAISONS_H
#define PLANIFICATIONLIVRAISONS_H

#include <QDate>
#include <QString>

class QWidget;

class PlanificationLivraisons
{
public:
    // Date proposée : délai moyen du fournisseur, hors dimanche,
    // avec au maximum 3 livraisons par jour
    static QDate proposerDate(int idFournisseur, const QDate &commande);
    static QString delaiMoyen();
    static QString retards();
    static void ouvrir(QWidget *parent);
};

#endif