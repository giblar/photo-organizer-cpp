#pragma once

#include "database.h"

#include <QAbstractListModel>
#include <QSet>
#include <QVector>

namespace faceorg {

class PersonModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        PersonIdRole = Qt::UserRole + 1,
        NameRole,
        DisplayNameRole,
        PhotoCountRole,
        FaceCountRole,
        RepresentativeFaceIdRole,
        FaceThumbUrlRole,
        SelectedRole
    };

    explicit PersonModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void set_persons(QVector<PersonRecord> persons);
    void set_selected_ids(const QSet<int64_t> &selected_ids);

signals:
    void countChanged();

private:
    QVector<PersonRecord> persons_;
    QSet<int64_t> selected_ids_;
};

} // namespace faceorg
