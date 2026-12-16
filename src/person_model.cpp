#include "person_model.h"

namespace faceorg {

PersonModel::PersonModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int PersonModel::rowCount(const QModelIndex &parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return persons_.size();
}

QVariant PersonModel::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= persons_.size()) {
        return {};
    }
    const PersonRecord &p = persons_[index.row()];
    switch (role) {
    case PersonIdRole: return static_cast<qlonglong>(p.id);
    case NameRole: return p.name;
    case DisplayNameRole:
        return p.name.trimmed().isEmpty()
                   ? QStringLiteral("Person #%1").arg(p.id)
                   : p.name;
    case PhotoCountRole: return p.photo_count;
    case FaceCountRole: return p.face_count;
    case RepresentativeFaceIdRole: return static_cast<qlonglong>(p.representative_face_id);
    case FaceThumbUrlRole:
        return (p.representative_face_id > 0)
                   ? QStringLiteral("image://photo/face/%1").arg(p.representative_face_id)
                   : QString();
    case SelectedRole: return selected_ids_.contains(p.id);
    default: return {};
    }
}

QHash<int, QByteArray> PersonModel::roleNames() const
{
    return {
        {PersonIdRole, "personId"},
        {NameRole, "name"},
        {DisplayNameRole, "displayName"},
        {PhotoCountRole, "photoCount"},
        {FaceCountRole, "faceCount"},
        {RepresentativeFaceIdRole, "representativeFaceId"},
        {FaceThumbUrlRole, "faceThumbUrl"},
        {SelectedRole, "selected"}
    };
}

void PersonModel::set_persons(QVector<PersonRecord> persons)
{
    beginResetModel();
    persons_ = std::move(persons);
    endResetModel();
    emit countChanged();
}

void PersonModel::set_selected_ids(const QSet<int64_t> &selected_ids)
{
    selected_ids_ = selected_ids;
    if (!persons_.isEmpty()) {
        emit dataChanged(index(0), index(persons_.size() - 1), {SelectedRole});
    }
}

} // namespace faceorg
