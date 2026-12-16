#include "face_model.h"

namespace faceorg {

FaceModel::FaceModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int FaceModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return faces_.size();
}

QVariant FaceModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= faces_.size()) {
        return {};
    }
    const FaceRecord &f = faces_[index.row()];
    switch (role) {
    case FaceIdRole: return static_cast<qlonglong>(f.id);
    case PhotoIdRole: return static_cast<qlonglong>(f.photo_id);
    case BboxXRole: return f.bbox_x;
    case BboxYRole: return f.bbox_y;
    case BboxWRole: return f.bbox_w;
    case BboxHRole: return f.bbox_h;
    case PersonIdRole: return static_cast<qlonglong>(f.person_id);
    case PersonDisplayNameRole:
        if (f.person_id <= 0) {
            return QStringLiteral("Unknown");
        }
        return f.person_name.trimmed().isEmpty()
                   ? QStringLiteral("Person #%1").arg(f.person_id)
                   : f.person_name;
    case QualityRole: return f.quality;
    case FaceThumbUrlRole: return QStringLiteral("image://photo/face/%1").arg(f.id);
    default: return {};
    }
}

QHash<int, QByteArray> FaceModel::roleNames() const
{
    return {
        {FaceIdRole, "faceId"},
        {PhotoIdRole, "photoId"},
        {BboxXRole, "bboxX"},
        {BboxYRole, "bboxY"},
        {BboxWRole, "bboxW"},
        {BboxHRole, "bboxH"},
        {PersonIdRole, "personId"},
        {PersonDisplayNameRole, "personDisplayName"},
        {QualityRole, "quality"},
        {FaceThumbUrlRole, "faceThumbUrl"}
    };
}

void FaceModel::set_faces(QVector<FaceRecord> faces)
{
    beginResetModel();
    faces_ = std::move(faces);
    endResetModel();
    emit countChanged();
}

} // namespace faceorg
