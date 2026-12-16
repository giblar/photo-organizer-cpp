#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

namespace faceorg {

struct ClusterFaceItem {
    int64_t face_id = 0;
    int64_t existing_person_id = 0; // >0 if already assigned to a named person
    bool existing_person_named = false;
    double quality = 0.0;
    std::vector<float> embedding; // L2-normalized 512-dim
};

struct NewCluster {
    int64_t representative_face_id = 0;
    std::vector<int64_t> face_ids;
};

struct ClusterResult {
    // Faces assigned to already-existing named persons: face_id -> person_id
    std::unordered_map<int64_t, int64_t> assigned_to_existing;
    // Newly discovered DBSCAN clusters
    std::vector<NewCluster> new_clusters;
    // Noise / low-quality faces that remain Unknown (person_id = NULL)
    std::vector<int64_t> unknown_face_ids;
};

class ClusterEngine {
public:
    static float cosine_distance(const std::vector<float> &a, const std::vector<float> &b);

    // Cosine DBSCAN (O(N) memory, row-by-row dot products)
    // Default eps = 0.35, min_samples = 5, min_quality = 0.45 (PRD F-12, E-06)
    static ClusterResult cluster_faces(const std::vector<ClusterFaceItem> &items,
                                       float eps = 0.35f,
                                       int min_samples = 5,
                                       double min_quality = 0.45);
};

} // namespace faceorg
