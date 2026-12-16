#pragma once

#include "database.h"

#include <QAbstractListModel>
#include <QVector>

namespace faceorg {

class FaceModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        FaceIdRole = Qt::UserRole + 1,
        PhotoIdRole,
        BboxXRole,
        BboxYRole,
        BboxWRole,
        BboxHRole,
        PersonIdRole,
        PersonDisplayNameRole,
        QualityRole,
        FaceThumbUrlRole
    };

    explicit FaceModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void set_faces(QVector<FaceRecord> faces);

signals:
    void countChanged();

private:
    QVector<FaceRecord> faces_;
};

} // namespace faceorg
