#pragma once

#include <QString>

namespace faceorg {

class AppPaths {
public:
    static QString data_dir();
    static QString database_path();
    static QString thumbs_dir();
    static QString faces_dir();
    static QString config_path();
    static QString models_dir();
    static void ensure_directories();
};

} // namespace faceorg
