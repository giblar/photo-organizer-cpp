#include "photo_model.h"

namespace faceorg {

PhotoModel::PhotoModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PhotoModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return photos_.size();
}

QVariant PhotoModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= photos_.size()) {
        return {};
    }
    const PhotoRecord &p = photos_[index.row()];
    switch (role) {
    case PhotoIdRole: return static_cast<qlonglong>(p.id);
    case PathRole: return p.path;
    case FilenameRole: return p.filename;
    case FolderRole: return p.folder;
    case FileSizeRole: return static_cast<qlonglong>(p.file_size);
    case WidthRole: return p.width;
    case HeightRole: return p.height;
    case TakenAtRole: return p.taken_at;
    case HasFacesRole: return p.has_faces;
    case FaceScannedRole: return p.face_scanned;
    case MissingRole: return p.missing;
    case PreviewUnavailableRole: return p.preview_unavailable;
    case ThumbUrlRole: return QStringLiteral("image://photo/thumb/%1").arg(p.id);
    case FullUrlRole: return QStringLiteral("image://photo/full/%1").arg(p.id);
    default: return {};
    }
}

QHash<int, QByteArray> PhotoModel::roleNames() const
{
    return {
        {PhotoIdRole, "photoId"},
        {PathRole, "path"},
        {FilenameRole, "filename"},
        {FolderRole, "folder"},
        {FileSizeRole, "fileSize"},
        {WidthRole, "photoWidth"},
        {HeightRole, "photoHeight"},
        {TakenAtRole, "takenAt"},
        {HasFacesRole, "hasFaces"},
        {FaceScannedRole, "faceScanned"},
        {MissingRole, "missing"},
        {PreviewUnavailableRole, "previewUnavailable"},
        {ThumbUrlRole, "thumbUrl"},
        {FullUrlRole, "fullUrl"}
    };
}

void PhotoModel::set_photos(QVector<PhotoRecord> photos)
{
    beginResetModel();
    photos_ = std::move(photos);
    endResetModel();
    emit countChanged();
}

QVariantMap PhotoModel::get(int row) const
{
    QVariantMap m;
    if (row < 0 || row >= photos_.size()) {
        return m;
    }
    const PhotoRecord &p = photos_[row];
    m[QStringLiteral("photoId")] = static_cast<qlonglong>(p.id);
    m[QStringLiteral("path")] = p.path;
    m[QStringLiteral("filename")] = p.filename;
    m[QStringLiteral("folder")] = p.folder;
    m[QStringLiteral("fileSize")] = static_cast<qlonglong>(p.file_size);
    m[QStringLiteral("photoWidth")] = p.width;
    m[QStringLiteral("photoHeight")] = p.height;
    m[QStringLiteral("takenAt")] = p.taken_at;
    m[QStringLiteral("hasFaces")] = p.has_faces;
    m[QStringLiteral("missing")] = p.missing;
    m[QStringLiteral("previewUnavailable")] = p.preview_unavailable;
    m[QStringLiteral("thumbUrl")] = QStringLiteral("image://photo/thumb/%1").arg(p.id);
    m[QStringLiteral("fullUrl")] = QStringLiteral("image://photo/full/%1").arg(p.id);
    return m;
}

} // namespace faceorg
