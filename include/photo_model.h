#pragma once

#include "database.h"

#include <QAbstractListModel>
#include <QVector>

namespace faceorg {

class PhotoModel : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
public:
    enum Roles {
        PhotoIdRole = Qt::UserRole + 1,
        PathRole,
        FilenameRole,
        FolderRole,
        FileSizeRole,
        WidthRole,
        HeightRole,
        TakenAtRole,
        HasFacesRole,
        FaceScannedRole,
        MissingRole,
        PreviewUnavailableRole,
        ThumbUrlRole,
        FullUrlRole
    };

    explicit PhotoModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    QHash<int, QByteArray> roleNames() const override;

    void set_photos(QVector<PhotoRecord> photos);
    Q_INVOKABLE QVariantMap get(int row) const;

signals:
    void countChanged();

private:
    QVector<PhotoRecord> photos_;
};

} // namespace faceorg
