#include "cluster_engine.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <unordered_map>

namespace faceorg {

namespace {
void l2_normalize_vec(std::vector<float> &v)
{
    double sum = 0.0;
    for (float x : v) {
        sum += static_cast<double>(x) * static_cast<double>(x);
    }
    const double n = std::sqrt(sum);
    if (n > 1e-12) {
        const float inv = static_cast<float>(1.0 / n);
        for (float &x : v) {
            x *= inv;
        }
    }
}
} // namespace

float ClusterEngine::cosine_distance(const std::vector<float> &a, const std::vector<float> &b)
{
    if (a.empty() || a.size() != b.size()) {
        return 2.0f;
    }
    float dot = 0.0f;
    const size_t n = a.size();
    for (size_t i = 0; i < n; ++i) {
        dot += a[i] * b[i];
    }
    return 1.0f - std::clamp(dot, -1.0f, 1.0f);
}

ClusterResult ClusterEngine::cluster_faces(const std::vector<ClusterFaceItem> &items,
                                           float eps,
                                           int min_samples,
                                           double min_quality)
{
    ClusterResult result;
    if (items.empty()) {
        return result;
    }

    // 1. Build centroids for existing named persons so manual naming is preserved
    std::unordered_map<int64_t, std::vector<float>> named_centroids;
    std::unordered_map<int64_t, int> named_counts;

    for (const auto &it : items) {
        if (it.existing_person_id > 0 && it.existing_person_named && !it.embedding.empty()) {
            auto &centroid = named_centroids[it.existing_person_id];
            if (centroid.empty()) {
                centroid.assign(it.embedding.size(), 0.0f);
            }
            if (centroid.size() == it.embedding.size()) {
                for (size_t i = 0; i < centroid.size(); ++i) {
                    centroid[i] += it.embedding[i];
                }
                named_counts[it.existing_person_id]++;
            }
        }
    }
    for (auto &[pid, vec] : named_centroids) {
        l2_normalize_vec(vec);
    }

    // 2. Partition unclustered faces:
    //    - Low quality -> Unknown (E-06)
    //    - Close to an existing named person centroid -> assign to that person
    //    - Remaining -> DBSCAN pool
    std::vector<const ClusterFaceItem *> pool;
    pool.reserve(items.size());

    for (const auto &it : items) {
        if (it.existing_person_id > 0 && it.existing_person_named) {
            continue; // keep existing named assignment untouched
        }
        if (it.embedding.empty() || it.quality < min_quality) {
            result.unknown_face_ids.push_back(it.face_id);
            continue;
        }

        int64_t best_pid = 0;
        float best_dist = eps;
        for (const auto &[pid, centroid] : named_centroids) {
            const float d = cosine_distance(it.embedding, centroid);
            if (d <= best_dist) {
                best_dist = d;
                best_pid = pid;
            }
        }

        if (best_pid > 0) {
            result.assigned_to_existing[it.face_id] = best_pid;
        } else {
            pool.push_back(&it);
        }
    }

    const int n = static_cast<int>(pool.size());
    if (n == 0) {
        return result;
    }

    // 3. O(N)-memory DBSCAN over pool using on-the-fly cosine distance
    // labels: -2 = unvisited, -1 = noise, >= 0 = cluster id
    std::vector<int> labels(n, -2);
    int current_cluster = 0;

    auto region_query = [&](int idx) {
        std::vector<int> neighbors;
        const auto &emb = pool[idx]->embedding;
        for (int j = 0; j < n; ++j) {
            if (cosine_distance(emb, pool[j]->embedding) <= eps) {
                neighbors.push_back(j);
            }
        }
        return neighbors;
    };

    for (int i = 0; i < n; ++i) {
        if (labels[i] != -2) {
            continue;
        }

        auto neighbors = region_query(i);
        if (static_cast<int>(neighbors.size()) < min_samples) {
            labels[i] = -1; // noise
            continue;
        }

        const int cid = current_cluster++;
        labels[i] = cid;

        std::queue<int> seeds;
        for (int nb : neighbors) {
            if (nb != i) {
                seeds.push(nb);
            }
        }

        while (!seeds.empty()) {
            const int q = seeds.front();
            seeds.pop();

            if (labels[q] == -1) {
                labels[q] = cid; // border point
            }
            if (labels[q] != -2) {
                continue;
            }
            labels[q] = cid;

            auto q_neighbors = region_query(q);
            if (static_cast<int>(q_neighbors.size()) >= min_samples) {
                for (int nb : q_neighbors) {
                    if (labels[nb] == -2 || labels[nb] == -1) {
                        seeds.push(nb);
                    }
                }
            }
        }
    }

    // 4. Collect clusters & pick highest-quality representative face for each
    std::vector<NewCluster> clusters(current_cluster);
    std::vector<double> best_quality(current_cluster, -1.0);

    for (int i = 0; i < n; ++i) {
        const int cid = labels[i];
        if (cid < 0) {
            result.unknown_face_ids.push_back(pool[i]->face_id);
        } else {
            clusters[cid].face_ids.push_back(pool[i]->face_id);
            if (pool[i]->quality > best_quality[cid]) {
                best_quality[cid] = pool[i]->quality;
                clusters[cid].representative_face_id = pool[i]->face_id;
            }
        }
    }

    for (auto &c : clusters) {
        if (!c.face_ids.empty()) {
            result.new_clusters.push_back(std::move(c));
        }
    }

    return result;
}

} // namespace faceorg
