/**
 * @file ray_intersect.cpp
 * @brief Ray-mesh intersection testing for spatial queries.
 *
 * Implements the Moller-Trumbore ray-triangle intersection algorithm
 * and provides model-level intersection against all mesh triangles.
 */
#include "mesh_geometry.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace granny {

/**
 * @brief Tests ray-triangle intersection using the Moller-Trumbore algorithm.
 * @param origin Ray origin (3 floats).
 * @param direction Ray direction (3 floats).
 * @param v0 First vertex of the triangle.
 * @param v1 Second vertex of the triangle.
 * @param v2 Third vertex of the triangle.
 * @param t_out Output: distance along the ray to the intersection.
 * @param u_out Output: barycentric coordinate u.
 * @param v_out Output: barycentric coordinate v.
 * @return True if the ray intersects the triangle.
 */
bool RayTriangleIntersect(const float origin[3], const float direction[3],
                          const float v0[3], const float v1[3], const float v2[3],
                          float *t_out, float *u_out, float *v_out) {
  const float EPSILON = 1e-7f;
  float edge1[3] = {v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2]};
  float edge2[3] = {v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2]};

  float pvec[3] = {
    direction[1] * edge2[2] - direction[2] * edge2[1],
    direction[2] * edge2[0] - direction[0] * edge2[2],
    direction[0] * edge2[1] - direction[1] * edge2[0]
  };
  float det = edge1[0] * pvec[0] + edge1[1] * pvec[1] + edge1[2] * pvec[2];
  if (det > -EPSILON && det < EPSILON) return false;
  float inv_det = 1.0f / det;

  float tvec[3] = {origin[0] - v0[0], origin[1] - v0[1], origin[2] - v0[2]};
  float u = (tvec[0] * pvec[0] + tvec[1] * pvec[1] + tvec[2] * pvec[2]) * inv_det;
  if (u < 0.0f || u > 1.0f) return false;

  float qvec[3] = {
    tvec[1] * edge1[2] - tvec[2] * edge1[1],
    tvec[2] * edge1[0] - tvec[0] * edge1[2],
    tvec[0] * edge1[1] - tvec[1] * edge1[0]
  };
  float v = (direction[0] * qvec[0] + direction[1] * qvec[1] + direction[2] * qvec[2]) * inv_det;
  if (v < 0.0f || u + v > 1.0f) return false;

  float t = (edge2[0] * qvec[0] + edge2[1] * qvec[1] + edge2[2] * qvec[2]) * inv_det;
  if (t > EPSILON) {
    *t_out = t;
    *u_out = u;
    *v_out = v;
    return true;
  }
  return false;
}

/**
 * @brief Tests a ray against all triangles in a model and collects intersections.
 *
 * Iterates every mesh in the model, tests each triangle with Moller-Trumbore,
 * and stores hits sorted by distance in the lock's results list.
 *
 * @param model Model to test against (can be nullptr).
 * @param origin Ray origin (3 floats).
 * @param direction Ray direction (3 floats).
 * @param lock RayIntersectionLock whose Results are populated with sorted hits.
 */
void RayIntersectModel(const Model *model, const float origin[3],
                       const float direction[3], RayIntersectionLock &lock) {
  lock.Results.clear();
  lock.NextIndex = 0;

  if (model == nullptr || model->Meshes == nullptr || model->MeshCount == 0) return;

  for (uint32_t m = 0; m < model->MeshCount; ++m) {
    const uint8_t *entry = model->Meshes + static_cast<size_t>(m) * 0x30;

    MaterializedMesh *mesh = nullptr;
    std::memcpy(&mesh, entry + 0x04, sizeof(mesh));
    if (mesh == nullptr) continue;

    const float *positions = nullptr;
    std::memcpy(&positions, entry + 0x1C, sizeof(positions));
    uint32_t vertex_count = 0;
    std::memcpy(&vertex_count, entry + 0x18, sizeof(vertex_count));
    if (positions == nullptr || vertex_count == 0) continue;

    // ModelMeshEntry +0x24 is the normal channel, the counterpart of the
    // +0x1C position channel used above. It was never read here, so every
    // reported intersection carried a placeholder normal.
    const float *normals = nullptr;
    std::memcpy(&normals, entry + 0x24, sizeof(normals));
    uint32_t normal_count = 0;
    std::memcpy(&normal_count, entry + 0x20, sizeof(normal_count));

    if (mesh->Indices.empty()) continue;
    uint32_t index_count = mesh->IndexCount;
    if (index_count < 3) continue;
    const uint16_t *indices = mesh->Indices.data();
    if (indices == nullptr) continue;

    uint32_t tri_count = index_count / 3;
    for (uint32_t t = 0; t < tri_count; ++t) {
      uint16_t i0 = indices[t * 3 + 0];
      uint16_t i1 = indices[t * 3 + 1];
      uint16_t i2 = indices[t * 3 + 2];

      if (i0 >= vertex_count || i1 >= vertex_count || i2 >= vertex_count) continue;

      const float *v0 = &positions[i0 * 3];
      const float *v1 = &positions[i1 * 3];
      const float *v2 = &positions[i2 * 3];

      float t_hit, u, v;
      if (RayTriangleIntersect(origin, direction, v0, v1, v2, &t_hit, &u, &v)) {
        RayIntersection result{};
        result.Position[0] = v0[0] + u * (v1[0] - v0[0]) + v * (v2[0] - v0[0]);
        result.Position[1] = v0[1] + u * (v1[1] - v0[1]) + v * (v2[1] - v0[1]);
        result.Position[2] = v0[2] + u * (v1[2] - v0[2]) + v * (v2[2] - v0[2]);
        // Barycentric interpolation of the three vertex normals, the same
        // (u, v) blend the position above uses. Falls back to the triangle's
        // geometric normal when the mesh carries no normal channel.
        if (normals != nullptr && i0 < normal_count && i1 < normal_count &&
            i2 < normal_count) {
          const float *n0 = &normals[i0 * 3];
          const float *n1 = &normals[i1 * 3];
          const float *n2 = &normals[i2 * 3];
          for (int c = 0; c < 3; ++c) {
            result.Normal[c] = n0[c] + u * (n1[c] - n0[c]) + v * (n2[c] - n0[c]);
          }
        } else {
          const float e1[3] = {v1[0] - v0[0], v1[1] - v0[1], v1[2] - v0[2]};
          const float e2[3] = {v2[0] - v0[0], v2[1] - v0[1], v2[2] - v0[2]};
          result.Normal[0] = e1[1] * e2[2] - e1[2] * e2[1];
          result.Normal[1] = e1[2] * e2[0] - e1[0] * e2[2];
          result.Normal[2] = e1[0] * e2[1] - e1[1] * e2[0];
        }
        {
          const float len_sq = result.Normal[0] * result.Normal[0] +
                               result.Normal[1] * result.Normal[1] +
                               result.Normal[2] * result.Normal[2];
          if (len_sq > 0.0f) {
            const float inv = 1.0f / std::sqrt(len_sq);
            result.Normal[0] *= inv;
            result.Normal[1] *= inv;
            result.Normal[2] *= inv;
          }
        }
        result.Distance = t_hit;
        result.MeshIndex = m;
        result.TriangleIndex = t;
        lock.Results.push_back(result);
      }
    }
  }

  std::sort(lock.Results.begin(), lock.Results.end(),
            [](const RayIntersection &a, const RayIntersection &b) {
              return a.Distance < b.Distance;
            });
}

} // namespace granny
